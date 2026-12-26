/**
 * fiAssetManager.hpp — the folders that relative file names are looked up in
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "fiStreamBuf.h"

/**
 * fiAssetManager — one object, at 0x825D0080 (0x608 bytes)
 *
 * A relative name is looked for in each root, in the current folder. "$/name"
 * leaves the current folder out. Folders and roots end with '/' or are empty.
 * PushFolder enters a folder relative to the current one; callers leave it
 * again by decrementing m_folderDepth.
 */
struct fiAssetManager {
    static constexpr int kMaxRoots = 4;
    static constexpr int kMaxFolders = 8;
    static constexpr int kPathSize = 0x80;

    char m_roots[kMaxRoots][kPathSize];         // +0x000
    char m_folders[kMaxFolders][kPathSize];     // +0x200  the current one is the last
    int32_t m_folderDepth;                      // +0x600
    int32_t m_rootCount;                        // +0x604
};

// @ 0x825D0080  fiAssetManager: 4 roots and 8 folders of 0x80 bytes, folder depth, number of roots
extern fiAssetManager g_assetManager;

/** Sets the roots, a list with ';' in it. The option -path takes precedence. @ 0x822E26E8 */
void fiAssetManager_SetRoots(fiAssetManager* manager, const char* paths);

/** Enters a folder; "$/name" starts from the root. @ 0x822E2E60 */
void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);

/** Writes the current folder below the first root; `out` must have 0x200
 * bytes; `outSize` is not used. @ 0x822E2D30 */
void fiAssetManager_GetFolder(const fiAssetManager* manager, char* out, int outSize);

/**
 * Makes a file name. The extension is only added if the name does not have it
 * already. @ 0x822E2B50
 */
void fiAssetManager_BuildPath(fiAssetManager* manager, char* out, int outSize,
                              const char* name, const char* extension, int root);

/** Opens name.extension in the first root that has it, or returns null. @ 0x822E3040 */
extern "C" fiStream* fiStream_OpenAll(fiAssetManager* manager, const char* name, const char* extension,
                                            int unused, bool isReadOnly);

/** Makes a file in the first root. @ 0x822E30B8 */
fiStream* fiAssetManager_Create(fiAssetManager* manager, const char* name, const char* extension);

/** True if name.extension can be opened. @ 0x822E3118 */
bool fiAssetManager_Exists(fiAssetManager* manager, const char* name, const char* extension);

/** The part of a path after the last slash. @ 0x822E3170 */
const char* fiAssetManager_GetFileName(const char* path);

/**
 * Copies a path without the last slash and what follows; a path without a
 * slash is copied whole. `out` may be `path`. @ 0x822E31E0
 */
void fiAssetManager_RemoveFileName(char* out, int outSize, const char* path);
