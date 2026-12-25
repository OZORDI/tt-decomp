/**
 * resource_files.hpp — what the host does with resource files; see src/platform/resource_files.cpp
 * Rockstar Presents Table Tennis
 */
#pragma once

#include "platform/platform.h"
#include "rage/resource_memory.hpp"

struct fiStreamBuf;

#if TT_PLATFORM_XBOX360
// Not functions, so that nothing of them is left in the code of the game.
#define hostResource_Load(stream, header, base, size, ppImage) false
#define hostResource_Reload(stream, header) false
#define hostResource_ReportMissing(name) static_cast<void>(0)
#else
/**
 * rage_LoadResource calls it with the header, already in the byte order of the host. True: the host has dealt with the
 * file and closed it, and *ppImage is what rage_LoadResource has to return, null if the file cannot be used. False: the
 * game goes on.
 */
bool hostResource_Load(fiStreamBuf* stream, const pgResourceHeader& header, uint32_t* base, uint32_t* size, void** ppImage);
/** The same for rage_ReloadResource, which returns null if this is true. */
bool hostResource_Reload(fiStreamBuf* stream, const pgResourceHeader& header);
/** There is no such file: ends the program with its name, because most callers use the object without a check. */
[[noreturn]] void hostResource_ReportMissing(const char* name);
#endif
