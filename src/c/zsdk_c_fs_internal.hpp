/**
 * @file zsdk_c_fs_internal.hpp
 * @brief Internal layout of the zsdk_fs_t handle, shared by the C ABI bridges that take a FileSystem.
 */

#ifndef ZSDK_C_FS_INTERNAL_HPP
#define ZSDK_C_FS_INTERNAL_HPP

#include "zsdk/c/zsdk_c_fs.h"
#include "zsdk/fs/filesystem.hpp"

struct zsdk_fs_t {
    zsdk::fs::FileSystem fs;
};

#endif /* ZSDK_C_FS_INTERNAL_HPP */
