#include "zsdk/c/zsdk_c_core.h"
#include "zsdk/debug/memory_tracker.hpp"

#include <string.h>

using zsdk::debug::MemorySubsystem;
using zsdk::debug::MemoryTracker;

extern "C" {

void* zsdk_lua_allocator(void*, void* ptr, size_t, size_t size) {
    return MemoryTracker::Realloc(MemorySubsystem::Lua, ptr, size);
}

void* zsdk_memory_alloc(size_t size) {
    return MemoryTracker::Alloc(MemorySubsystem::User, size);
}

void* zsdk_memory_alloc_aligned(size_t size, size_t alignment) {
    return MemoryTracker::AllocAligned(MemorySubsystem::User, size, alignment);
}

void* zsdk_memory_calloc(size_t count, size_t size) {
    if (count && size > SIZE_MAX / count) return nullptr;
    const size_t bytes = count * size;
    void* ptr = zsdk_memory_alloc(bytes);
    if (ptr) memset(ptr, 0, bytes);
    return ptr;
}

void* zsdk_memory_realloc(void* ptr, size_t size) {
    return MemoryTracker::Realloc(MemorySubsystem::User, ptr, size);
}

void zsdk_memory_free(void* ptr) {
    MemoryTracker::Free(MemorySubsystem::User, ptr);
}

uint32_t zsdk_memory_ram_used(void) {
    zsdk::debug::MemorySnapshot snap;
    zsdk::debug::MemoryTracker::GetSnapshot(snap);
    return snap.totalRamBytes;
}

uint32_t zsdk_memory_vram_used(void) {
    zsdk::debug::MemorySnapshot snap;
    zsdk::debug::MemoryTracker::GetSnapshot(snap);
    return snap.totalVramBytes;
}

uint32_t zsdk_memory_budget(void) {
    return zsdk::debug::MemoryTracker::GetBudgetBytes();
}

} // extern "C"
