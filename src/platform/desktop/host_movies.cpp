/**
 * host_movies.cpp - no decoder for movies on the desktop systems yet
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The game goes on without a movie that cannot be opened.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_log.h"
#include "platform/host_movies.hpp"

hostMovie* hostMovie_Open(const char* /*path*/, hostMovieInfo& /*info*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
    return nullptr;
}

bool hostMovie_ReadFrame(hostMovie* /*movie*/, const hostMoviePlanes& /*planes*/) {
    return false;
}

uint32_t hostMovie_ReadSound(hostMovie* /*movie*/, float* /*samples*/, uint32_t /*count*/) {
    return 0;
}

void hostMovie_Close(hostMovie* /*movie*/) {}

#endif  // TT_PLATFORM_DESKTOP
