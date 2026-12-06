/** Opt-in C allocator names for a translation unit. Include after other headers. */
#ifndef ZSDK_TRACKED_HEAP_H
#define ZSDK_TRACKED_HEAP_H

#include <stdlib.h>
#include "zsdk/c/zsdk_c_core.h"

#define malloc  zsdk_memory_alloc
#define calloc  zsdk_memory_calloc
#define realloc zsdk_memory_realloc
#define free    zsdk_memory_free

#endif
