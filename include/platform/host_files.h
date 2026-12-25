/**
 * host_files.h - where the files of the game are on the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/xam/kernel_file.c, which stands for the kernel's file functions, is the only user.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/** The folder that stands for the disc. The environment variable TT_GAME_PATH goes before the platform's own choice. */
const char* hostFiles_GetGameFolder(void);
/** The folder that stands for the cache partition; the caller creates it. TT_CACHE_PATH goes before the platform's choice. */
const char* hostFiles_GetCacheFolder(void);

#ifdef __cplusplus
}
#endif
