/**
 * @file memory_tracker.cpp
 * @brief Tracked heap & VRAM allocator implementation backed by BREW MALLOC/FREE.
 */

#include "zsdk/debug/memory_tracker.hpp"

#if !defined(__GNUC__) && !defined(__clang__)
    #include <atomic>
#endif
#include <new>
#include <string.h>

#if ZSDK_PLATFORM_ZEEBO
    #include "AEEStdLib.h"
    /* Match BREW's mod_malloc.c: ordinary libc heap blocks must not be zeroed. */
    #define ZSDK_RAW_MALLOC(sz)      MALLOC(static_cast<uint32>(sz) | ALLOC_NO_ZMEM)
    #define ZSDK_RAW_REALLOC(p, sz)  REALLOC((p), static_cast<uint32>(sz) | ALLOC_NO_ZMEM)
    #define ZSDK_RAW_FREE(p)         FREE(p)
#else
    #include <stdlib.h>
    #define ZSDK_RAW_MALLOC(sz)      ::malloc(sz)
    #define ZSDK_RAW_REALLOC(p, sz)  ::realloc((p), (sz))
    #define ZSDK_RAW_FREE(p)         ::free(p)
#endif

namespace zsdk {
namespace debug {

namespace {

struct alignas(max_align_t) AllocHeader {
    uint32_t size;
    uint32_t alignment;
    uint32_t offset;
    uint8_t subsystem;
};

// A tracker lock must never allocate: global allocators can call it before main.
// Avoid std::atomic on GCC/Clang targets: the Zeebo toolchain ships no
// libatomic, and at -O0 (the default CMake build type) atomic exchange would
// become an undefined __atomic_exchange_4 reference. The legacy __sync
// builtins expand inline on those targets instead.
#if defined(_MSC_VER)
std::atomic<uint32_t> g_lock{0};

void LockSnapshot() { while (g_lock.exchange(1, std::memory_order_acquire)) {} }
void UnlockSnapshot() { g_lock.store(0, std::memory_order_release); }
#elif defined(__GNUC__) || defined(__clang__)
uint32_t g_lock = 0;

// __sync lock builtins only expand inline when the target guarantees
// LDREX/STREX (ARMv6K); under a generic -march=armv6/v5 build they become
// libatomic libcalls, which this toolchain does not provide. The Zeebo CPU
// is an ARM1136 (ARMv6K), so compile just the lock helpers for that arch.
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)
    #define ZSDK_LOCK_TARGET __attribute__((target("arch=armv6k")))
#else
    #define ZSDK_LOCK_TARGET
#endif

// On ARM, avoid LDREX/STREX and the CP15 DMB that __sync_lock_release emits:
// the Zeebx Dynarmic JIT aborts on both (missing global monitor for the
// exclusives, unimplemented coprocessor op for the barrier). SWP is a single
// atomic swap available since ARMv4, and BREW thread switching is
// cooperative, so a compiler barrier plus a plain store is enough to release.
#if defined(__arm__) && defined(__GNUC__) && !defined(__clang__)
ZSDK_LOCK_TARGET void LockSnapshot() {
    register uint32_t *ptr asm("r0") = &g_lock;
    register uint32_t val asm("r1") = 1u;
    uint32_t old;
    __asm__ volatile(
        "1:\n\tswp r2, r1, [r0]\n\tcmp r2, #0\n\tbne 1b\n"
        : "+r"(ptr), "+r"(val), "=r"(old)
        :
        : "r2", "cc", "memory");
    (void)old;
}
ZSDK_LOCK_TARGET void UnlockSnapshot() { __asm__ volatile("" ::: "memory"); g_lock = 0; }
#else
ZSDK_LOCK_TARGET void LockSnapshot() { while (__sync_lock_test_and_set(&g_lock, 1u)) {} }
ZSDK_LOCK_TARGET void UnlockSnapshot() { __sync_lock_release(&g_lock); }
#endif

#undef ZSDK_LOCK_TARGET
#else
std::atomic<uint32_t> g_lock{0};

void LockSnapshot() { while (g_lock.exchange(1, std::memory_order_acquire)) {} }
void UnlockSnapshot() { g_lock.store(0, std::memory_order_release); }
#endif

struct SnapshotLock {
    SnapshotLock() { LockSnapshot(); }
    ~SnapshotLock() { UnlockSnapshot(); }
};

#if !ZSDK_ENABLE_MEMORY_TRACKING
// Without accounting, ordinary allocations use the raw allocator directly.
// Over-aligned allocations still need a header so their base and alignment can
// be recovered by Realloc/Free; this unbounded registry identifies those blocks
// without reading allocator metadata in front of raw allocations. Nodes come
// from the raw allocator, so registration fails only on genuine out-of-memory.
struct OverAlignedAllocation {
    void* ptr;
    OverAlignedAllocation* next;
};
OverAlignedAllocation* g_overalignedAllocations = nullptr;

bool IsOverAlignedAllocation(void* ptr) {
    for (OverAlignedAllocation* node = g_overalignedAllocations; node; node = node->next) {
        if (node->ptr == ptr) return true;
    }
    return false;
}

bool RegisterOverAlignedAllocation(void* ptr) {
    auto* node = static_cast<OverAlignedAllocation*>(ZSDK_RAW_MALLOC(sizeof(OverAlignedAllocation)));
    if (!node) return false;
    node->ptr = ptr;
    node->next = g_overalignedAllocations;
    g_overalignedAllocations = node;
    return true;
}

bool UnregisterOverAlignedAllocation(void* ptr) {
    OverAlignedAllocation** link = &g_overalignedAllocations;
    while (OverAlignedAllocation* node = *link) {
        if (node->ptr == ptr) {
            *link = node->next;
            ZSDK_RAW_FREE(node);
            return true;
        }
        link = &node->next;
    }
    return false;
}

void UpdateOverAlignedAllocation(void* oldPtr, void* newPtr) {
    for (OverAlignedAllocation* node = g_overalignedAllocations; node; node = node->next) {
        if (node->ptr == oldPtr) {
            node->ptr = newPtr;
            return;
        }
    }
    RegisterOverAlignedAllocation(newPtr);
}

bool MayBeOverAlignedAllocation(void* ptr) {
    const uintptr_t address = reinterpret_cast<uintptr_t>(ptr);
    const uintptr_t boundary = alignof(max_align_t) * 2;
    return boundary != 0 && (address % boundary) == 0;
}
#endif

size_t StorageSize(size_t size, size_t alignment) {
    const size_t overhead = sizeof(AllocHeader) + alignment - 1;
#if ZSDK_PLATFORM_ZEEBO
    /* The high size bit carries ALLOC_NO_ZMEM through MALLOC/REALLOC. */
    const size_t limit = static_cast<size_t>(ALLOC_NO_ZMEM - 1u);
#else
    const size_t limit = UINT32_MAX;
#endif
    return overhead <= limit && size <= limit - overhead ? size + overhead : 0;
}

AllocHeader* HeaderFor(void* raw, size_t alignment) {
    const uintptr_t start = reinterpret_cast<uintptr_t>(raw) + sizeof(AllocHeader);
    const uintptr_t aligned = (start + alignment - 1) & ~(static_cast<uintptr_t>(alignment) - 1);
    return reinterpret_cast<AllocHeader*>(aligned) - 1;
}

#if ZSDK_ENABLE_MEMORY_TRACKING
void UpdateRam(MemorySnapshot& snapshot, uint8_t idx, uint32_t previous, uint32_t current) {
    snapshot.totalRamBytes = snapshot.totalRamBytes - previous + current;
    if (snapshot.totalRamBytes > snapshot.peakRamBytes) {
        snapshot.peakRamBytes = snapshot.totalRamBytes;
    }
    if (idx < static_cast<uint8_t>(MemorySubsystem::Count)) {
        auto& sub = snapshot.subsystems[idx];
        sub.currentBytes = sub.currentBytes - previous + current;
        if (sub.currentBytes > sub.peakBytes) {
            sub.peakBytes = sub.currentBytes;
        }
        if (previous == 0) ++sub.allocationCount;
        if (current == 0) --sub.allocationCount;
    }
}
#endif

MemorySnapshot g_snapshot = {
    0, 0, 0, 0, ZSDK_DEFAULT_MEMORY_LIMIT_BYTES, {}
};

#if ZSDK_PLATFORM_WINDOWS
bool g_strictBudget = true;
#endif

bool WouldExceedStrictBudget(uint64_t additionalBytes) {
#if ZSDK_PLATFORM_WINDOWS
    if (!g_strictBudget) {
        return false;
    }
    const uint64_t used = static_cast<uint64_t>(g_snapshot.totalRamBytes) +
                          static_cast<uint64_t>(g_snapshot.totalVramBytes);
    return (used + additionalBytes) > static_cast<uint64_t>(g_snapshot.budgetBytes);
#else
    ZSDK_UNUSED(additionalBytes);
    return false;
#endif
}

} // namespace

void MemoryTracker::SetBudgetBytes(uint32_t budgetBytes) {
    SnapshotLock lock;
    g_snapshot.budgetBytes = (budgetBytes > 0u) ? budgetBytes : ZSDK_DEFAULT_MEMORY_LIMIT_BYTES;
}

uint32_t MemoryTracker::GetBudgetBytes() {
    SnapshotLock lock;
    return g_snapshot.budgetBytes;
}

void MemoryTracker::SetStrictBudget(bool enabled) {
    SnapshotLock lock;
#if ZSDK_PLATFORM_WINDOWS
    g_strictBudget = enabled;
#else
    ZSDK_UNUSED(enabled);
#endif
}

bool MemoryTracker::IsStrictBudget() {
    SnapshotLock lock;
#if ZSDK_PLATFORM_WINDOWS
    return g_strictBudget;
#else
    return false;
#endif
}

bool MemoryTracker::CanAllocateVram(uint32_t bytes) {
    SnapshotLock lock;
    return !WouldExceedStrictBudget(static_cast<uint64_t>(bytes));
}

void* MemoryTracker::Alloc(MemorySubsystem subsystem, size_t size) {
    return AllocAligned(subsystem, size, alignof(max_align_t));
}

void* MemoryTracker::AllocAligned(MemorySubsystem subsystem, size_t size, size_t alignment) {
    if (!size || !alignment || (alignment & (alignment - 1)) || alignment > UINT32_MAX / 2) {
        return nullptr;
    }
#if !ZSDK_ENABLE_MEMORY_TRACKING
    if (alignment <= alignof(max_align_t)) {
        ZSDK_UNUSED(subsystem);
        return ZSDK_RAW_MALLOC(size);
    }
#endif
    if (alignment < alignof(AllocHeader)) alignment = alignof(AllocHeader);
    const size_t storageSize = StorageSize(size, alignment);
    if (!storageSize) return nullptr;
    const uint8_t idx = static_cast<uint8_t>(subsystem);
#if ZSDK_ENABLE_MEMORY_TRACKING
    SnapshotLock lock;
    if (size > UINT32_MAX - g_snapshot.totalRamBytes || WouldExceedStrictBudget(size)) {
        return nullptr;
    }
#endif
    void* raw = ZSDK_RAW_MALLOC(storageSize);
    if (!raw) return nullptr;
    auto* hdr = HeaderFor(raw, alignment);
    const size_t offset = reinterpret_cast<char*>(hdr) - static_cast<char*>(raw);
    ::new (hdr) AllocHeader{static_cast<uint32_t>(size), static_cast<uint32_t>(alignment),
                            static_cast<uint32_t>(offset), idx};
#if ZSDK_ENABLE_MEMORY_TRACKING
    UpdateRam(g_snapshot, idx, 0, static_cast<uint32_t>(size));
#else
    {
        SnapshotLock lock;
        if (!RegisterOverAlignedAllocation(hdr + 1)) {
            ZSDK_RAW_FREE(raw);
            return nullptr;
        }
    }
#endif
    return hdr + 1;
}

void* MemoryTracker::Realloc(MemorySubsystem subsystem, void* ptr, size_t newSize) {
    if (!ptr) return Alloc(subsystem, newSize);
    if (!newSize) {
        Free(subsystem, ptr);
        return nullptr;
    }
#if !ZSDK_ENABLE_MEMORY_TRACKING
    bool overaligned = false;
    if (MayBeOverAlignedAllocation(ptr)) {
        SnapshotLock lock;
        overaligned = IsOverAlignedAllocation(ptr);
    }
    if (!overaligned) {
        return ZSDK_RAW_REALLOC(ptr, newSize);
    }
#endif
    auto* hdr = static_cast<AllocHeader*>(ptr) - 1;
    const AllocHeader old = *hdr;
    const size_t storageSize = StorageSize(newSize, old.alignment);
    if (!storageSize) return nullptr;
#if ZSDK_ENABLE_MEMORY_TRACKING
    SnapshotLock lock;
    if (newSize > old.size) {
        const size_t growth = newSize - old.size;
        if (growth > UINT32_MAX - g_snapshot.totalRamBytes || WouldExceedStrictBudget(growth)) {
            return nullptr;
        }
    }
#endif
    if (newSize == old.size) {
        return ptr;
    }

    // Copy into a freshly allocated block instead of reallocating in place:
    // after a shrink/move the preserved prefix is laid out from the old raw
    // base, so the user bytes (which start after the old header) are not
    // guaranteed to survive intact at their old offset. Allocating the new
    // block first keeps the old block valid until the copy is complete and
    // preserves realloc failure semantics (old block untouched on failure).
    auto* raw = reinterpret_cast<char*>(hdr) - old.offset;
    void* newRaw = ZSDK_RAW_MALLOC(storageSize);
    if (!newRaw) {
        if (newSize > old.size) return nullptr;
        // Lua requires shrinking an existing block to succeed even if a
        // smaller allocation cannot be obtained; keep the old block and
        // record the smaller logical size.
        hdr->size = static_cast<uint32_t>(newSize);
#if ZSDK_ENABLE_MEMORY_TRACKING
        UpdateRam(g_snapshot, old.subsystem, static_cast<uint32_t>(old.size), static_cast<uint32_t>(newSize));
#endif
        return hdr + 1;
    }

    auto* newHdr = HeaderFor(newRaw, old.alignment);
    const size_t count = old.size < newSize ? old.size : newSize;
    memcpy(newHdr + 1, hdr + 1, count);
    const size_t offset = reinterpret_cast<char*>(newHdr) - static_cast<char*>(newRaw);
    ::new (newHdr) AllocHeader{static_cast<uint32_t>(newSize), old.alignment,
                               static_cast<uint32_t>(offset), old.subsystem};
#if !ZSDK_ENABLE_MEMORY_TRACKING
    {
        SnapshotLock lock;
        UpdateOverAlignedAllocation(ptr, newHdr + 1);
    }
#endif
    ZSDK_RAW_FREE(raw);
#if ZSDK_ENABLE_MEMORY_TRACKING
    UpdateRam(g_snapshot, old.subsystem, static_cast<uint32_t>(old.size), static_cast<uint32_t>(newSize));
#endif
    return newHdr + 1;
}

void MemoryTracker::Free(MemorySubsystem subsystem, void* ptr) {
    ZSDK_UNUSED(subsystem);
    if (!ptr) return;
#if !ZSDK_ENABLE_MEMORY_TRACKING
    bool overaligned = false;
    if (MayBeOverAlignedAllocation(ptr)) {
        SnapshotLock lock;
        overaligned = UnregisterOverAlignedAllocation(ptr);
    }
    if (!overaligned) {
        ZSDK_RAW_FREE(ptr);
        return;
    }
#endif
    auto* hdr = static_cast<AllocHeader*>(ptr) - 1;
#if ZSDK_ENABLE_MEMORY_TRACKING
    {
        SnapshotLock lock;
        UpdateRam(g_snapshot, hdr->subsystem, static_cast<uint32_t>(hdr->size), 0);
    }
#endif
    ZSDK_RAW_FREE(reinterpret_cast<char*>(hdr) - hdr->offset);
}

void MemoryTracker::RecordVramAlloc(uint32_t bytes) {
#if ZSDK_ENABLE_MEMORY_TRACKING
    SnapshotLock lock;
    g_snapshot.totalVramBytes += bytes;
    if (g_snapshot.totalVramBytes > g_snapshot.peakVramBytes) {
        g_snapshot.peakVramBytes = g_snapshot.totalVramBytes;
    }
#else
    ZSDK_UNUSED(bytes);
#endif
}

void MemoryTracker::RecordVramFree(uint32_t bytes) {
#if ZSDK_ENABLE_MEMORY_TRACKING
    SnapshotLock lock;
    g_snapshot.totalVramBytes = (g_snapshot.totalVramBytes >= bytes)
                                    ? (g_snapshot.totalVramBytes - bytes)
                                    : 0u;
#else
    ZSDK_UNUSED(bytes);
#endif
}

void MemoryTracker::GetSnapshot(MemorySnapshot& outSnapshot) {
    SnapshotLock lock;
    outSnapshot = g_snapshot;
}

const char* MemoryTracker::GetSubsystemName(MemorySubsystem subsystem) {
    switch (subsystem) {
        case MemorySubsystem::Core:       return "CORE";
        case MemorySubsystem::Graphics:   return "GFX";
        case MemorySubsystem::Audio:      return "AUD";
        case MemorySubsystem::Filesystem: return "FS";
        case MemorySubsystem::Input:      return "INP";
        case MemorySubsystem::Network:    return "NET";
        case MemorySubsystem::User:       return "USR";
        case MemorySubsystem::Lua:        return "LUA";
        default:                          return "UNK";
    }
}

} // namespace debug
} // namespace zsdk
