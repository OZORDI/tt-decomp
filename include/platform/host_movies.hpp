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

    enum { kMaxSoundTracks = 4 };
    uint32_t m_soundTrackCount;
    uint32_t m_soundChannelCounts[kMaxSoundTracks];
    uint32_t m_soundRate;       // samples in a second, the same for all tracks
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
/**
 * The next samples of the sound, which also starts again after the last. The channels of all tracks lie side by side. Does not
 * wait and can be called in the thread of the sound output. Returns the number of moments, less than `count` if no more are
 * decoded.
 */
uint32_t hostMovie_ReadSound(hostMovie* movie, float* samples, uint32_t count);
void hostMovie_Close(hostMovie* movie);
