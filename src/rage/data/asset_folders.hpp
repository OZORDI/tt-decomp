/**
 * asset_folders.hpp — the stack of folders in which files are looked for
 */
#pragma once

#include <cstdint>

struct fiAssetManager {
    char    m_folders[12][0x80];
    int32_t m_folderDepth;      // +0x600
};

extern fiAssetManager g_assetManager;   // @ 0x825D0080

/** Enters a folder. Callers leave it by decrementing m_folderDepth. @ 0x822E2E60 */
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);
