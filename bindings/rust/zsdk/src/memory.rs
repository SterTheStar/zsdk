//! Routes Rust heap allocations through the ZSDK tracker.

use core::alloc::{GlobalAlloc, Layout};
use zsdk_sys::core::{zsdk_memory_alloc_aligned, zsdk_memory_free, zsdk_memory_realloc};

/// Install in the final executable with
/// `#[global_allocator] static HEAP: zsdk::memory::TrackedAllocator = zsdk::memory::TrackedAllocator;`.
pub struct TrackedAllocator;

unsafe impl GlobalAlloc for TrackedAllocator {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        unsafe { zsdk_memory_alloc_aligned(layout.size(), layout.align()).cast() }
    }

    unsafe fn dealloc(&self, ptr: *mut u8, _layout: Layout) {
        unsafe { zsdk_memory_free(ptr.cast()) }
    }

    unsafe fn realloc(&self, ptr: *mut u8, _layout: Layout, new_size: usize) -> *mut u8 {
        unsafe { zsdk_memory_realloc(ptr.cast(), new_size).cast() }
    }
}

#[cfg(feature = "tracked-heap")]
#[global_allocator]
static HEAP: TrackedAllocator = TrackedAllocator;
