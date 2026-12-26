/**
 * content_drives.h - the packages of content that are mounted as drives
 * Rockstar Presents Table Tennis
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Creates a folder of the host and those above it. */
bool Content_MakeFolders(const char* path);

/**
 * If `path` starts with a drive that XContentCreate has mounted, gives the folder on the host and the length of the
 * drive's name with its colon.
 */
bool Content_GetFolderOfDrive(const char* path, char* folder, size_t folderSize, size_t* prefixLength);

#ifdef __cplusplus
}
#endif
