/**
 * install_setup.mm — what the installer (src/installer) needs of Apple's systems
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/install_setup.hpp"

#include "platform/apple/app_files.hpp"
#include "platform/apple/device_shaders.hpp"
#include "platform/apple/movie_converter.hpp"
#include "platform/host_files.h"

#include "installer/asset_store.hpp"

#include <algorithm>

#include <sys/sysctl.h>
#include <unistd.h>

#import <Foundation/Foundation.h>

namespace {

int CountFastCores() {
    int count = 0;
    size_t size = sizeof(count);
    if (sysctlbyname("hw.perflevel0.logicalcpu", &count, &size, nullptr, 0) != 0 || count < 1) {
        count = static_cast<int>(NSProcessInfo.processInfo.activeProcessorCount);
    }
    return std::clamp(count, 1, 12);
}

}  // namespace

installer::InstallPlace installSetup_GetPlace() {
    installer::InstallPlace place;
    place.m_root = appFiles_GetInstallFolder();
    place.m_game = hostFiles_GetGameFolder();
    place.m_archives = appFiles_GetConvertedFolder();
    place.m_movies = place.m_archives + "/../movies/v" + std::to_string(kMovieVersion);
    place.m_shaders = deviceShaders_GetFolder();
    place.m_mods = appFiles_GetModsFolder();
    return place;
}

installer::InstallTools installSetup_GetTools() {
    installer::InstallTools tools;
    tools.m_compileShader = deviceShaders_Compile;
    tools.m_hasShader = deviceShaders_Has;
    tools.m_convertMovie = movieConverter_Convert;
    const int cores = CountFastCores();
    // A thread that converts can hold 200 MB. A phone ends an app that takes too much.
    tools.m_threads = TT_PLATFORM_IOS ? std::min(cores, 2) : std::min(cores, 6);
    tools.m_shaderThreads = cores;
    tools.m_movieThreads = TT_PLATFORM_IOS ? 1 : 3;
    return tools;
}

installer::InstallState installSetup_GetState(const installer::InstallPlace& place) {
#if TT_PLATFORM_IOS
    const char* const pLibrary = "/../shaders/shaders-ios.metallib";
#else
    const char* const pLibrary = "/../shaders/shaders-macos.metallib";
#endif
    return installer::GetInstallState(place, access((place.m_archives + pLibrary).c_str(), R_OK) == 0);
}

uint64_t installSetup_GetFreeSpace(const installer::InstallPlace& place) {
    NSURL* url = [NSURL fileURLWithPath:@(place.m_root.c_str())].URLByStandardizingPath;
    while (![url checkResourceIsReachableAndReturnError:nil] && url.pathComponents.count > 1) {
        url = url.URLByDeletingLastPathComponent;       // before the first installation the folder is not there
    }
    NSNumber* free = nil;
    // Counts what the system would delete to make room.
    [url getResourceValue:&free forKey:NSURLVolumeAvailableCapacityForImportantUsageKey error:nil];
    if (free.unsignedLongLongValue == 0) {      // some disks do not know it
        [url getResourceValue:&free forKey:NSURLVolumeAvailableCapacityKey error:nil];
    }
    return free.unsignedLongLongValue;
}

void installSetup_PrepareFolders(const installer::InstallPlace& place) {
    installer::MakeFolders(place.m_root);
    for (const std::string& folder : {place.m_archives + "/..", place.m_game}) {
        installer::MakeFolders(folder);
        NSURL* const url = [NSURL fileURLWithPath:@(folder.c_str())].URLByStandardizingPath;
        [url setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
    }
}

#endif  // TT_PLATFORM_APPLE
