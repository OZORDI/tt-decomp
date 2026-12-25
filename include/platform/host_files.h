/**
 * host_files.h - where the files of the game are on the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/xam/kernel_file.c, which stands for the kernel's file functions, is the main user.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360
#define hostFiles_GetProgramName(name) (name)
#define hostFiles_GetPosition(distance) (distance)
#else

#include <stdbool.h>
#include <stdint.h>

/** A place in a file, counted from its beginning, as SetFilePointer gets it: 32 bits with a sign. A converted archive can
 *  have more than 2 GB, and the game's archive code keeps places without a sign, so that is what they are. */
#define hostFiles_GetPosition(distance) ((int64_t)(uint32_t)(distance))

#ifdef __cplusplus
extern "C" {
#endif

/** The folder that stands for the disc. The environment variable TT_GAME_PATH goes before the platform's own choice. */
const char* hostFiles_GetGameFolder(void);
/** The folder that stands for the cache partition; the caller creates it. TT_CACHE_PATH goes before the platform's choice. */
const char* hostFiles_GetCacheFolder(void);

/** The folder for the players' settings and saved games; the caller creates it. */
const char* hostFiles_GetSavedDataFolder(void);

/** True if the folder of the game has its archives, false with the loose stand-in files of tools/host. */
bool hostFiles_HasArchives(void);
/** The name that the game gets for itself. With archives it is that of a program on the disc, because only then does the
 *  game open them (IsStartedFromDisc). Ends the program with a message if there are no files of the game at all. */
const char* hostFiles_GetProgramName(const char* name);

/** The host's file behind a handle of the game, for the libraries that open files themselves. False: it is not a file.
 *  In src/xam/kernel_file.c, the same for all platforms. */
bool hostFiles_GetPathOfHandle(uint32_t handle, char* path, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif  /* TT_PLATFORM_XBOX360 */
