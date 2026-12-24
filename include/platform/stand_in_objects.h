/**
 * stand_in_objects.h - see src/platform/stand_in_objects.cpp
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * For each file that was opened to read it. If it names a stand-in object, the file is closed and the result is a file
 * with the image of that object. -1 for a file that cannot be used, which is closed too.
 */
int hostStandIn_Open(int descriptor);

#ifdef __cplusplus
}
#endif
