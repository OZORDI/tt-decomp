/**
 * host_files.mm — where the files are on macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Started in the folder of the project, the program uses the folders there, as on other
 * hosts. An app has no such folder: it looks for "gamefiles" and "converted" among its own resources and then in
 * Application Support, and saves in Application Support, since the system may empty the folder for caches.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_files.h"

#include "platform/apple/app_files.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

#include <unistd.h>

#import <Foundation/Foundation.h>

namespace {

struct Folders {
    std::string m_game;
    std::string m_converted;
    std::string m_cache;
    std::string m_savedData;
};

std::string GetVariable(const char* name) {
    const char* const value = std::getenv(name);
    return value != nullptr ? value : "";
}

bool Exists(const std::string& path) {
    return access(path.c_str(), F_OK) == 0;
}

/** A folder of the system for this program. It exists afterwards. */
std::string GetSystemFolder(NSSearchPathDirectory directory) {
    NSFileManager* const files = NSFileManager.defaultManager;
    NSURL* const parent = [files URLForDirectory:directory inDomain:NSUserDomainMask appropriateForURL:nil create:YES
                                           error:nil];
    NSURL* const folder =
        [parent URLByAppendingPathComponent:NSBundle.mainBundle.bundleIdentifier ?: @"TableTennis" isDirectory:YES];
    [files createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nil];
    return folder.path.UTF8String ?: ".";
}

Folders Find() {
    @autoreleasepool {
        Folders folders;
        const bool isInProject = Exists("gamefiles/assets") || Exists("converted/assets") || Exists("assets");
        if (isInProject) {
            folders = {Exists("gamefiles/assets") ? "gamefiles" : ".", "converted/assets", "cache", "cache/saved"};
        } else {
            const std::string support = GetSystemFolder(NSApplicationSupportDirectory);
            const char* const pResources = NSBundle.mainBundle.resourcePath.UTF8String;
            const std::string resources = pResources != nullptr ? pResources : ".";
            const std::string root = Exists(resources + "/converted/assets") ? resources : support;
            folders = {root + "/gamefiles", root + "/converted/assets", GetSystemFolder(NSCachesDirectory),
                       support + "/saved"};
        }
        if (const std::string game = GetVariable("TT_GAME_PATH"); !game.empty()) {
            folders.m_game = game;
        }
        if (const std::string converted = GetVariable("TT_CONVERTED_PATH"); !converted.empty()) {
            folders.m_converted = converted;
        }
        if (const std::string cache = GetVariable("TT_CACHE_PATH"); !cache.empty()) {
            folders.m_cache = cache;
            folders.m_savedData = cache + "/saved";
        }
        return folders;
    }
}

const Folders& GetFolders() {
    static const Folders& s_folders = *new Folders(Find());     // other threads can still ask at the end of the program
    return s_folders;
}

}  // namespace

const char* appFiles_GetConvertedFolder() {
    return GetFolders().m_converted.c_str();
}

const char* hostFiles_GetGameFolder() {
    return GetFolders().m_game.c_str();
}

const char* hostFiles_GetCacheFolder() {
    return GetFolders().m_cache.c_str();
}

const char* hostFiles_GetSavedDataFolder() {
    return GetFolders().m_savedData.c_str();
}

bool hostFiles_HasArchives() {
    return Exists(GetFolders().m_game + "/assets/assets.rpf");
}

const char* hostFiles_GetProgramName(const char* name) {
    if (hostFiles_HasArchives()) {
        return "A:\\default.xex";    // as the console names it, see sysParam::GetArguments
    }
    if (!Exists(GetFolders().m_game + "/assets")) {
        std::fprintf(stderr, "[host] there are no files of the game in the folder \"%s\". TT_GAME_PATH has to name the "
                             "folder in which assets/assets.rpf is.\n", hostFiles_GetGameFolder());
        std::exit(2);
    }
    return name;
}

#endif  // TT_PLATFORM_APPLE
