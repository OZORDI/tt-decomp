/**
 * host_assets.c - no converted files on this platform yet: the game reads its own archives
 * Rockstar Presents Table Tennis
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_assets.h"

#include <stddef.h>

hostAssetResult hostAsset_Open(const char* path, hostAsset** ppAsset)
{
    (void)path;
    *ppAsset = NULL;
    return HOST_ASSET_ORIGINAL;
}

void        hostAsset_Close(hostAsset* asset) { (void)asset; }
int64_t     hostAsset_GetSize(const hostAsset* asset) { (void)asset; return 0; }
const char* hostAsset_GetPath(const hostAsset* asset) { (void)asset; return ""; }

int64_t hostAsset_Read(const hostAsset* asset, void* buffer, uint32_t size, int64_t offset)
{
    (void)asset; (void)buffer; (void)size; (void)offset;
    return -1;
}

#endif
