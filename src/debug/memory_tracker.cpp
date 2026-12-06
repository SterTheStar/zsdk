/**
 * @file memory_tracker.cpp
 * @brief Tracked heap & VRAM allocator implementation backed by BREW MALLOC/FREE.
 */

#include "zsdk/debug/memory_tracker.hpp"

#include <atomic>
#include <new>
#include <string.h>

#if ZSDK_PLATFORM_ZEEBO
    #include "AEEStdLib.h"
    #define ZSDK_RAW_MALLOC(sz)      MALLOC(static_cast<uint32>(sz))
    #define ZSDK_RAW_REALLOC(p, sz)  REALLOC((p), static_cast<uint32>(sz))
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
    size_t size;
    size_t alignment;
    size_t offset;
    uint8_t subsystem;
};

// A tracker lock must never allocate: global allocators can call it before main.
std::atomic<uint32_t> g_lock{0};
struct SnapshotLock {
    SnapshotLock() { while (g_lock.exchange(1, std::memory_order_acquire)) {} }
    ~SnapshotLock() { g_lock.store(0, std::memory_order_release); }
};

size_t StorageSize(size_t size, size_t alignment) {
    const size_t overhead = sizeof(AllocHeader) + alignment - 1;
    const size_t limit = UINT32_MAX;
    return overhead <= limit && size <= limit - overhead ? size + overhead : 0;
}

AllocHeader* HeaderFor(void* raw, size_t alignment) {
    const uintptr_t start = reinterpret_cast<uintptr_t>(raw) + sizeof(AllocHeader);
    const uintptr_t aligned = (start + alignment - 1) & ~(static_cast<uintptr_t>(alignment) - 1);
    return reinterpret_cast<AllocHeader*>(aligned) - 1;
}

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
    ::new (hdr) AllocHeader{size, alignment, offset, idx};
#if ZSDK_ENABLE_MEMORY_TRACKING
    UpdateRam(g_snapshot, idx, 0, static_cast<uint32_t>(size));
#endif
    return hdr + 1;
}

void* MemoryTracker::Realloc(MemorySubsystem subsystem, void* ptr, size_t newSize) {
    if (!ptr) return Alloc(subsystem, newSize);
    if (!newSize) {
        Free(subsystem, ptr);
        return nullptr;
    }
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
    auto* raw = reinterpret_cast<char*>(hdr) - old.offset;
    void* resized = ZSDK_RAW_REALLOC(raw, storageSize);
    if (!resized && newSize > old.size) return nullptr;
    if (resized) {
        hdr = HeaderFor(resized, old.alignment);
        const size_t count = old.size < newSize ? old.size : newSize;
        memmove(hdr + 1, static_cast<char*>(resized) + old.offset + sizeof(AllocHeader), count);
        const size_t offset = reinterpret_cast<char*>(hdr) - static_cast<char*>(resized);
        ::new (hdr) AllocHeader{newSize, old.alignment, offset, old.subsystem};
    } else {
        // Lua requires shrinking an existing block to succeed even if realloc fails.
        hdr->size = newSize;
    }
#if ZSDK_ENABLE_MEMORY_TRACKING
    UpdateRam(g_snapshot, old.subsystem, static_cast<uint32_t>(old.size), static_cast<uint32_t>(newSize));
#endif
    return hdr + 1;
}

void MemoryTracker::Free(MemorySubsystem subsystem, void* ptr) {
    ZSDK_UNUSED(subsystem);
    if (!ptr) return;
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
