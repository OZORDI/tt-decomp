/**
 * app_files.cpp — where the converted files are, for a program that is started from a folder
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/app_files.hpp"

#include <cstdlib>

const char* appFiles_GetConvertedFolder() {
    const char* const pFolder = std::getenv("TT_CONVERTED_PATH");
    return pFolder != nullptr && *pFolder != '\0' ? pFolder : "converted/assets";
}

const char* appFiles_GetInstallFolder() { return ""; }
const char* appFiles_GetModsFolder() { return ""; }

#endif  // TT_PLATFORM_DESKTOP
