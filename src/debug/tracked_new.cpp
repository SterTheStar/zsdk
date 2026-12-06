/** Optional global C++ allocation operators. Compile into the final executable. */
#include "zsdk/debug/memory_tracker.hpp"
#include <new>
#include <stdlib.h>

namespace {
using zsdk::debug::MemorySubsystem;
using zsdk::debug::MemoryTracker;

void* Allocate(size_t size, size_t alignment) {
    return MemoryTracker::AllocAligned(MemorySubsystem::User, size ? size : 1, alignment);
}

void* AllocateOrFail(size_t size, size_t alignment) {
    for (;;) {
        if (void* ptr = Allocate(size, alignment)) return ptr;
        if (auto handler = std::get_new_handler()) {
            handler();
        } else {
#if defined(__cpp_exceptions) || defined(_CPPUNWIND)
            throw std::bad_alloc();
#else
            abort();
#endif
        }
    }
}

void Release(void* ptr) noexcept { MemoryTracker::Free(MemorySubsystem::User, ptr); }
constexpr size_t kDefaultAlignment = alignof(max_align_t);
}

void* operator new(size_t size) { return AllocateOrFail(size, kDefaultAlignment); }
void* operator new(size_t size, const std::nothrow_t&) noexcept { return Allocate(size, kDefaultAlignment); }
void operator delete(void* ptr) noexcept { Release(ptr); }
void operator delete(void* ptr, size_t) noexcept { Release(ptr); }
void operator delete(void* ptr, const std::nothrow_t&) noexcept { Release(ptr); }

#if defined(__cpp_aligned_new)
void* operator new(size_t size, std::align_val_t align) { return AllocateOrFail(size, static_cast<size_t>(align)); }
void* operator new(size_t size, std::align_val_t align, const std::nothrow_t&) noexcept {
    return Allocate(size, static_cast<size_t>(align));
}
void operator delete(void* ptr, std::align_val_t) noexcept { Release(ptr); }
void operator delete(void* ptr, size_t, std::align_val_t) noexcept { Release(ptr); }
void operator delete(void* ptr, std::align_val_t, const std::nothrow_t&) noexcept { Release(ptr); }
#endif

void* operator new[](size_t size) { return AllocateOrFail(size, kDefaultAlignment); }
void* operator new[](size_t size, const std::nothrow_t&) noexcept { return Allocate(size, kDefaultAlignment); }
void operator delete[](void* ptr) noexcept { Release(ptr); }
void operator delete[](void* ptr, size_t) noexcept { Release(ptr); }
void operator delete[](void* ptr, const std::nothrow_t&) noexcept { Release(ptr); }

#if defined(__cpp_aligned_new)
void* operator new[](size_t size, std::align_val_t align) { return AllocateOrFail(size, static_cast<size_t>(align)); }
void* operator new[](size_t size, std::align_val_t align, const std::nothrow_t&) noexcept {
    return Allocate(size, static_cast<size_t>(align));
}
void operator delete[](void* ptr, std::align_val_t) noexcept { Release(ptr); }
void operator delete[](void* ptr, size_t, std::align_val_t) noexcept { Release(ptr); }
void operator delete[](void* ptr, std::align_val_t, const std::nothrow_t&) noexcept { Release(ptr); }
#endif
