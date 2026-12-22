/**
 * fiAssetManager.hpp — the folders that relative file names are looked up in
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "fiStreamBuf.h"

/**
 * fiAssetManager — one object, at 0x825D0080 (0x688 bytes)
 *
 * m_folders is a stack: PushFolder enters a folder relative to the current
 * one, and callers leave it again by decrementing m_folderDepth. m_roots are
 * the places tried one after the other when a file is opened.
 */
struct fiAssetManager {
    static constexpr int kMaxFolders = 12;
    static constexpr int kPathSize = 0x80;

    char m_folders[kMaxFolders][kPathSize];     // +0x000  see the note in fiAssetManager.cpp
    int32_t m_folderDepth;                      // +0x600
    int32_t m_rootCount;                        // +0x604
};

extern fiAssetManager g_assetManager;                                               // @ 0x825D0080

void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);        // @ 0x822E2E60

/** Opens name.extension in the first root that has it, or returns null. @ 0x822E3040 */
extern "C" fiStreamBuf* fiStreamBuf_OpenAll(fiAssetManager* manager, const char* name, const char* extension,
                                            int unused, int isReadOnly);

/** True if name.extension can be opened. @ 0x822E3118 */
bool fiAssetManager_Exists(fiAssetManager* manager, const char* name, const char* extension);
