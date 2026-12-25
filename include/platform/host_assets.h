/**
 * host_assets.h - the game's archives after tools/assets has converted them for the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/xam/kernel_file.c is the only user: an archive that is opened by its old name is read
 * from the converted files. The code of the game above it does not see a difference.
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct hostAsset hostAsset;

typedef enum hostAssetResult {
    HOST_ASSET_ORIGINAL,    /* not an archive, or that of the sound banks, or this platform has no converted files: open the file itself */
    HOST_ASSET_OPENED,
    HOST_ASSET_REFUSED      /* missing or out of date; the reason has been given and which command to run */
} hostAssetResult;

/** path: below the folder of the game, with slashes. *ppAsset is set if the archive is opened. */
hostAssetResult hostAsset_Open(const char* path, hostAsset** ppAsset);
void            hostAsset_Close(hostAsset* asset);
int64_t         hostAsset_GetSize(const hostAsset* asset);
/** The name of a file on the host whose times and attributes count for the archive. */
const char*     hostAsset_GetPath(const hostAsset* asset);
/** Returns the number of bytes, less than `size` only at the end, or -1. Can be called by several threads. */
int64_t         hostAsset_Read(const hostAsset* asset, void* buffer, uint32_t size, int64_t offset);

#ifdef __cplusplus
}
#endif
