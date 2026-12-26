/**
 * resource_files.hpp — what the host does with resource files; see src/platform/resource_files.cpp
 * Rockstar Presents Table Tennis
 */
#pragma once

#include "platform/platform.h"
#include "rage/resource_memory.hpp"

struct fiStream;

#if TT_PLATFORM_XBOX360
// Not functions, so that nothing of them is left in the code of the game.
#define hostResource_Load(stream, header, base, size, ppImage) false
#define hostResource_Reload(stream, header) false
#define hostResource_ReportMissing(name) static_cast<void>(0)
#define hostResource_ReportNotStreamed(name) static_cast<void>(0)
#define hostResource_GetMemorySize(size) (size)
#define hostResource_IsThere(object) true
#define hostResource_DeletesOnce() false
#else
/**
 * rage_LoadBuild calls it with the header, already in the byte order of the host. True: the host has dealt with the
 * file and closed it, and *ppImage is what rage_LoadBuild has to return, null if the file cannot be used. False: the
 * game goes on.
 */
bool hostResource_Load(fiStream* stream, const pgResourceHeader& header, uint32_t* base, uint32_t* size, void** ppImage);
/** The same for rage_ReloadBuild, which returns null if this is true. */
bool hostResource_Reload(fiStream* stream, const pgResourceHeader& header);
/** There is no such file. If the game's archives are used, this ends the program with the name, because most callers use the object without a check. */
void hostResource_ReportMissing(const char* name);
/** pgFileLoad_Start cannot open the file. Writes its name once and returns: the game goes on, without what is in the file.
 *  For a character it is hostResource_ReportMissing. */
void hostResource_ReportNotStreamed(const char* name);
/** The memory for a resource file. Converted files are larger than the originals, for which the game's sizes were made:
 *  8 bytes for each pointer, which is 15% for a crowd with its many small animations. tools/assets/rules.py has the same limit. */
constexpr uint32_t hostResource_GetMemorySize(uint32_t size) {
    return size + size / 4;
}
/** For the places where the game reads from an object that a file may not have. The console can read near address 0. */
constexpr bool hostResource_IsThere(const void* object) {
    return object != nullptr;
}
/** For an object that the game deletes twice. The console finds the destructor of its base class there, the host nothing. */
constexpr bool hostResource_DeletesOnce() {
    return true;
}
#endif
