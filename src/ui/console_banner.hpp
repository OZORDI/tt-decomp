/**
 * console_banner.hpp — the picture with which the console shows the game to other players
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The name of the class is ours; the log calls the picture a "custom xenon banner".
 */
#pragma once

#include <cstdint>

namespace rage {
class grcTexture;
}
using rage::grcTexture;

/** 0x28 bytes. The object is at *0x8271A830. */
class ConsoleBanner {
public:
    /** Loads a picture and gives it to the console. @ 0x8230A3A0 */
    void Load();
    /** Releases the pictures. @ 0x8230A318 */
    void Clear();

private:
    grcTexture* m_pTextures[8];     // +0x00  not checked for overflow
    int32_t m_count = 0;            // +0x20
    int32_t m_active = -1;          // +0x24  the picture that the console has
};
