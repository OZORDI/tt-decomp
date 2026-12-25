/**
 * host_files.c - where the files of the game are, for a program that is started from a folder
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Also used on macOS until src/platform/apple has its own.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP || TT_PLATFORM_MACOS

#include "platform/host_files.h"

#include <stddef.h>
#include <stdlib.h>
#include <unistd.h>

static const char* GetVariable(const char* name)
{
    const char* const value = getenv(name);
    return value != NULL && value[0] != '\0' ? value : NULL;
}

const char* hostFiles_GetGameFolder(void)
{
    const char* const folder = GetVariable("TT_GAME_PATH");
    if (folder != NULL) {
        return folder;
    }
    return access("gamefiles/assets", F_OK) == 0 ? "gamefiles" : ".";
}

const char* hostFiles_GetCacheFolder(void)
{
    const char* const folder = GetVariable("TT_CACHE_PATH");
    return folder != NULL ? folder : "cache";
}

#endif
