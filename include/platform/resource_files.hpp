/**
 * resource_files.hpp — what the host does with resource files; see src/platform/resource_files.cpp
 * Rockstar Presents Table Tennis
 */
#pragma once

#include "rage/resource_memory.hpp"

struct fiStreamBuf;

/** Whether the file is a stand-in for a missing Flash movie. */
bool hostResource_IsStandIn(const pgResourceHeader& header);
/** Says once that the files of the console cannot be used. */
void hostResource_Refuse();
/** The image of a movie that shows nothing, as rage_LoadResource returns it. The header has been read. */
void* hostResource_CreateEmptyMovie(fiStreamBuf* stream, uint32_t* base, uint32_t* size);
