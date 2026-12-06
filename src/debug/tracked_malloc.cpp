/** Tracked libc allocator. Compile into the final executable (Zeebo only).
 *
 * When ZSDK_TRACK_APP_HEAP is on, the app target gets this TU instead of the
 * BREW CRT mod_malloc.c, so every libc allocation in the executable — C, C++
 * (malloc family), Rust's System allocator fallback, and the BREW CRT itself —
 * is accounted by the MemoryTracker under MemorySubsystem::User and shows up
 * in the debug overlay. Allocations made with the raw BREW MALLOC/FREE macros
 * stay on the raw heap and must be released with FREE, as before.
 */
#include "zsdk/debug/memory_tracker.hpp"

#include <stddef.h>
#include <string.h>

namespace {
using zsdk::debug::MemorySubsystem;
using zsdk::debug::MemoryTracker;

void* TrackedAlloc(size_t size) {
    return MemoryTracker::Alloc(MemorySubsystem::User, size ? size : 1);
}

void* TrackedCalloc(size_t count, size_t size) {
    if (count && size > static_cast<size_t>(-1) / count) return nullptr;
    const size_t bytes = count * size;
    void* ptr = TrackedAlloc(bytes);
    if (ptr) memset(ptr, 0, bytes);
    return ptr;
}
} // namespace

extern "C" {

void* malloc(size_t size) { return TrackedAlloc(size); }

void* calloc(size_t count, size_t size) { return TrackedCalloc(count, size); }

void* realloc(void* ptr, size_t size) {
    return MemoryTracker::Realloc(MemorySubsystem::User, ptr, size);
}

void free(void* ptr) { MemoryTracker::Free(MemorySubsystem::User, ptr); }

void* memalign(size_t alignment, size_t size) {
    return MemoryTracker::AllocAligned(MemorySubsystem::User, size ? size : 1, alignment);
}

void* aligned_alloc(size_t alignment, size_t size) { return memalign(alignment, size); }

int posix_memalign(void** memptr, size_t alignment, size_t size) {
    if (alignment < sizeof(void*) || (alignment & (alignment - 1))) return 22; /* EINVAL */
    void* ptr = memalign(alignment, size);
    if (!ptr) return 12; /* ENOMEM */
    *memptr = ptr;
    return 0;
}

void* valloc(size_t size) { return memalign(4096, size); }

/* Route newlib reentrant allocators (used by printf/snprintf) to the tracker. */
void* _malloc_r(void*, size_t size) { return TrackedAlloc(size); }

void _free_r(void*, void* ptr) { MemoryTracker::Free(MemorySubsystem::User, ptr); }

void* _realloc_r(void*, void* ptr, size_t size) {
    return MemoryTracker::Realloc(MemorySubsystem::User, ptr, size);
}

void* _calloc_r(void*, size_t count, size_t size) { return TrackedCalloc(count, size); }

} // extern "C"
