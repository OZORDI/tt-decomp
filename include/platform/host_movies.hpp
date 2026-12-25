/**
 * host_movies.hpp - decodes the movies of the game on the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/platform/movies.cpp, which stands for the Bink library, is the only user. The movies have
 * been converted ahead of time by tools/assets/movies.py.
 */
#pragma once

#include <cstdint>

struct hostMovie;

struct hostMovieInfo {
    uint32_t m_width, m_height;
    uint32_t m_frameCount;
    uint32_t m_frameRate;       // frames in a second
    uint32_t m_soundTrackCount;
};

/** One byte for each point; the two planes with the colors have half the width and half the height. */
struct hostMoviePlanes {
    uint8_t* m_pLuminance;
    uint32_t m_luminancePitch;
    uint8_t* m_pRed;            // Cr
    uint32_t m_redPitch;
    uint8_t* m_pBlue;           // Cb
    uint32_t m_bluePitch;
};

/** path: a file on the host. Null if it cannot be read; the reason has been given. */
hostMovie* hostMovie_Open(const char* path, hostMovieInfo& info);
/** The next frame; the first one follows after the last. False: there is none now, and the planes keep what they have. */
bool hostMovie_ReadFrame(hostMovie* movie, const hostMoviePlanes& planes);
void hostMovie_Close(hostMovie* movie);
