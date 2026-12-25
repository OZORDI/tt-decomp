/**
 * host_files.h - where the files of the game are on the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/xam/kernel_file.c, which stands for the kernel's file functions, is the only user.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The folder that stands for the disc. The environment variable TT_GAME_PATH goes before the platform's own choice. */
const char* hostFiles_GetGameFolder(void);
/** The folder that stands for the cache partition; the caller creates it. TT_CACHE_PATH goes before the platform's choice. */
const char* hostFiles_GetCacheFolder(void);

/** The host's file behind a handle of the game, for the libraries that open files themselves. False: it is not a file.
 *  In src/xam/kernel_file.c, the same for all platforms. */
bool hostFiles_GetPathOfHandle(uint32_t handle, char* path, uint32_t size);

#ifdef __cplusplus
}
#endif
