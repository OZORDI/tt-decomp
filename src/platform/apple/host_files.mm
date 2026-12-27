/**
 * host_files.mm — where the files are on macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Everything is in one folder, as on the console's hard disk: "TableTennis" in Application
 * Support. The installer fills it at the first start (src/installer), or a developer with tools/assets/install.py. It holds
 *   game       the sound banks, which stay as they are on the disc
 *   converted  the converted archives, movies and shaders
 *   Mods       changed files of the player
 *   saves      profiles, settings and saved games
 *   cache      what the game puts on its cache partition
 * On iOS the player sees it in the app Files, as "Game" (game and converted), "Mods" and "Saves". An app that brings its files
 * along has "game" and "converted" among its resources. Started in the folder of the project or of a check, the program uses
 * the folders there, as on other hosts. TT_DATA_PATH names another folder for all of it.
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
    std::string m_install;      // empty if the files are not those of the installer
    std::string m_mods;
};

std::string GetVariable(const char* name) {
    const char* const value = std::getenv(name);
    return value != nullptr ? value : "";
}

bool Exists(const std::string& path) {
    return access(path.c_str(), F_OK) == 0;
}

/** The game's folder in a folder of the system. It exists afterwards. */
std::string GetSystemFolder(NSSearchPathDirectory directory) {
    NSFileManager* const files = NSFileManager.defaultManager;
    NSURL* const parent = [files URLForDirectory:directory inDomain:NSUserDomainMask appropriateForURL:nil create:YES
                                           error:nil];
    NSURL* const folder = [parent URLByAppendingPathComponent:@"TableTennis" isDirectory:YES];
    [files createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nil];
    return folder.path.UTF8String ?: ".";
}

#if TARGET_OS_IPHONE
/** What the app Files shows as "Table Tennis". */
std::string GetDocuments() {
    NSURL* const folder = [NSFileManager.defaultManager URLForDirectory:NSDocumentDirectory inDomain:NSUserDomainMask appropriateForURL:nil
                                                                 create:YES error:nil];
    return folder.path.UTF8String ?: ".";
}
#endif

Folders Find() {
    @autoreleasepool {
        Folders folders;
        const bool isInProject = Exists("gamefiles/assets") || Exists("converted/assets") || Exists("assets");
        const std::string data = GetVariable("TT_DATA_PATH");
        const char* const pResources = NSBundle.mainBundle.resourcePath.UTF8String;
        const std::string resources = pResources != nullptr ? pResources : ".";
        if (!data.empty()) {
            folders = {data + "/game", data + "/converted/assets", data + "/cache", data + "/saves", data, data + "/Mods"};
        } else if (isInProject) {
            folders = {Exists("gamefiles/assets") ? "gamefiles" : ".", "converted/assets", "cache", "cache/saved", "", ""};
        } else {
#if TARGET_OS_IPHONE
            const std::string documents = GetDocuments(), install = documents + "/Game";
            folders = {install + "/game", install + "/converted/assets", GetSystemFolder(NSCachesDirectory), documents + "/Saves", install,
                       documents + "/Mods"};
#else
            const std::string install = GetSystemFolder(NSApplicationSupportDirectory);
            folders = {install + "/game", install + "/converted/assets", install + "/cache", install + "/saves", install, install + "/Mods"};
#endif
            if (Exists(resources + "/converted/assets")) {
                folders.m_game = resources + "/game";
                folders.m_converted = resources + "/converted/assets";
                folders.m_install = folders.m_mods = "";
            }
        }
        if (const std::string game = GetVariable("TT_GAME_PATH"); !game.empty()) {
            folders.m_game = game;
            folders.m_install = folders.m_mods = "";
        }
        if (const std::string converted = GetVariable("TT_CONVERTED_PATH"); !converted.empty()) {
            folders.m_converted = converted;
            folders.m_install = folders.m_mods = "";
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

const char* appFiles_GetInstallFolder() {
    return GetFolders().m_install.c_str();
}

const char* appFiles_GetModsFolder() {
    return GetFolders().m_mods.c_str();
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
    // The installer does not keep the archive itself.
    return Exists(GetFolders().m_game + "/assets/assets.rpf") || Exists(GetFolders().m_converted + "/assets/assets.rpf.map");
}

const char* hostFiles_GetProgramName(const char* name) {
    if (hostFiles_HasArchives()) {
        return "A:\\default.xex";    // as the console names it, see sysParam::GetArguments
    }
    if (!Exists(GetFolders().m_game + "/assets")) {
        std::fprintf(stderr, "[host] there are no files of the game in the folder \"%s\". Run python3 -m "
                             "tools.assets.install, or name the folder in which assets/assets.rpf is in TT_GAME_PATH.\n", hostFiles_GetGameFolder());
        std::exit(2);
    }
    return name;
}

#endif  // TT_PLATFORM_APPLE
