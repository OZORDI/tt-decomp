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
#include <stdio.h>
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

static bool Exists(const char* name)
{
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", hostFiles_GetGameFolder(), name);
    return access(path, F_OK) == 0;
}

bool hostFiles_HasArchives(void)
{
    return Exists("assets/assets.rpf");
}

const char* hostFiles_GetProgramName(const char* name)
{
    if (hostFiles_HasArchives()) {
        return "A:\\default.xex";    // as the console names it, see sysParam::GetArguments
    }
    if (!Exists("assets")) {
        fprintf(stderr, "[host] there are no files of the game in the folder \"%s\". TT_GAME_PATH has to name the folder in "
                        "which assets/assets.rpf is.\n", hostFiles_GetGameFolder());
        exit(2);
    }
    return name;
}

const char* hostFiles_GetCacheFolder(void)
{
    const char* const folder = GetVariable("TT_CACHE_PATH");
    return folder != NULL ? folder : "cache";
}

const char* hostFiles_GetSavedDataFolder(void)
{
    static char s_path[1024];           // the same text each time, so several threads can write it
    snprintf(s_path, sizeof(s_path), "%s/saved", hostFiles_GetCacheFolder());
    return s_path;
}

#endif
