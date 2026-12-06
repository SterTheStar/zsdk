#include "zsdk/c/zsdk_c_core.h"
#include "zsdk/debug/memory_tracker.hpp"
#include <new>

#if ZSDK_ENABLE_LUA_VM
extern "C" {
#include "lua.h"
}
#endif

int main() {
    using zsdk::debug::MemoryTracker;
    const auto baseline = zsdk_memory_ram_used();
    auto* bytes = static_cast<unsigned char*>(zsdk_memory_alloc_aligned(64, 256));
    if (!bytes || reinterpret_cast<uintptr_t>(bytes) % 256 || zsdk_memory_ram_used() != baseline + 64) return 1;
    bytes[63] = 42;
    bytes = static_cast<unsigned char*>(zsdk_memory_realloc(bytes, 4096));
    if (!bytes || reinterpret_cast<uintptr_t>(bytes) % 256 || bytes[63] != 42 || zsdk_memory_ram_used() != baseline + 4096) return 2;
    MemoryTracker::SetBudgetBytes(1);
    if (zsdk_memory_realloc(bytes, 8192) || bytes[63] != 42) return 3;
    bytes = static_cast<unsigned char*>(zsdk_memory_realloc(bytes, 64));
    if (!bytes || bytes[63] != 42 || zsdk_memory_ram_used() != baseline + 64) return 4;
    zsdk_memory_free(bytes);
    MemoryTracker::SetBudgetBytes(0);

    void* (*volatile allocate)(size_t) = ::operator new;
    void* ptr = allocate(64);
    if (zsdk_memory_ram_used() != baseline + 64) return 5;
    ::operator delete(ptr);
    if (zsdk_memory_ram_used() != baseline) return 6;
#if ZSDK_ENABLE_LUA_VM
    lua_State* state = lua_newstate(zsdk_lua_allocator, nullptr);
    if (!state || zsdk_memory_ram_used() <= baseline) return 7;
    lua_createtable(state, 1024, 0);
    lua_close(state);
    if (zsdk_memory_ram_used() != baseline) return 8;
#endif
    return 0;
}
