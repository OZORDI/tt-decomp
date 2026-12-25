/**
 * bink_player.hpp — decodes and draws a Bink movie
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class has no RTTI, its name and those of its methods are not known.
 */
#pragma once

#include <cstdint>

#include "graphics/fxl_effect.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/at_array.hpp"
#include "rage/fiStreamBuf.h"

namespace rage {
class grmShader;
}
using rage::grmShader;

// ── Bink library ─────────────────────────────────────────────────────────────

/** The start of the library's state of a movie. */
struct BINK {
    uint32_t Width;                     // +0x00
    uint32_t Height;                    // +0x04
    uint32_t Frames;                    // +0x08
    uint32_t FrameNum;                  // +0x0C  counts from 1
    uint32_t LastFrameNum;              // +0x10
    uint32_t FrameRate;                 // +0x14
    uint8_t m_reserved[0xB8];  // purpose unknown
    int32_t NumTracks;                  // +0xD0
};

/** One of the pictures that make a frame. */
struct BINKPLANE {
    int32_t Allocate;                   // +0x00  0: the movie does not have it
    void* Buffer;                       // +0x04
    uint32_t BufferPitch;               // +0x08
};

enum BINKPLANETYPE { BINK_PLANE_Y, BINK_PLANE_CR, BINK_PLANE_CB, BINK_PLANE_ALPHA, BINK_PLANE_COUNT };

struct BINKFRAMEBUFFERS {
    enum { MAX_FRAMES = 2 };

    int32_t TotalFrames;                // +0x00
    uint32_t YABufferWidth;             // +0x04  luminance and alpha
    uint32_t YABufferHeight;            // +0x08
    uint32_t cRcBBufferWidth;           // +0x0C  the two colours
    uint32_t cRcBBufferHeight;          // +0x10
    int32_t FrameNum;                   // +0x14  the frame that was decoded last
    BINKPLANE Frames[MAX_FRAMES][BINK_PLANE_COUNT];     // +0x18
};

extern "C" {
void BinkSetVolume(BINK* bink, uint32_t trackId, int32_t volume);                           // @ 0x8259DEF0
void BinkClose(BINK* bink);                                                                 // @ 0x8259E930
}

// ─────────────────────────────────────────────────────────────────────────────

/** 0x130 bytes */
class binkPlayer {
public:
    /** The coordinates of the picture, in vectors of 16 bytes. */
    struct alignas(16) Corner {
        float m_x, m_y, m_z;
        float m_w;
    };
    enum { CORNER_COUNT = 4 };

    /** `flags` is not used. @ 0x824203D8 */
    binkPlayer(fiStream* file, uint32_t flags);
    ~binkPlayer();                                                          // @ 0x82420590

    /** Replaces the movie. The last two arguments are not used. @ 0x824206E0 */
    void Open(fiStream* file, uint32_t flags, int32_t bufferSize);
    /** Decodes the next frame if it is time for it. @ 0x82420F90 */
    void Update();
    /** Updates and draws the movie with the current viewport. @ 0x82421150 */
    void Draw();

    BINK* m_pBink;                          // +0x000
    BINKFRAMEBUFFERS m_frameBuffers;        // +0x004
    atArray<grcTexture*> m_textures;        // +0x07C  BINK_PLANE_COUNT for each frame, null: not in the movie
    atArray<grcTextureLock> m_locks;        // +0x084  same places
    Corner m_corners[CORNER_COUNT];         // +0x090  on the screen
    Corner m_textureCorners[CORNER_COUNT];  // +0x0D0
    grmShader* m_pShader;                   // +0x110
    bool m_reservedFlag;                    // +0x114  false, not read; purpose unknown
    bool m_isPlaying;                       // +0x115
    bool m_isLooping;                       // +0x116
    int32_t m_trackCount;                   // +0x118
    FXLHANDLE m_planeVars[BINK_PLANE_COUNT];    // +0x11C  textures of the shader

private:
    grcTexture* CreatePlane(BINKPLANE& plane, grcTextureLock& lock, uint32_t width, uint32_t height);
    void CreateTextures();
};

extern binkPlayer* g_pBinkPlayer;               // @ 0x82606624
