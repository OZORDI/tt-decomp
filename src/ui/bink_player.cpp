/**
 * bink_player.cpp — decodes and draws a Bink movie
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Bink decodes a frame into up to four planes: luminance, two colours and alpha.
 * Each plane is a texture, and a shader puts them together.
 */

#include "bink_player.hpp"

#include "game/audio/pong_audio_manager.hpp"
#include "graphics/grc_immediate.hpp"
#include "graphics/grc_texture.hpp"
#include "platform/host_frame_time.hpp"
#include "rage/audio/aud_control_mgr.hpp"
#include "rage/fiDevice.hpp"
#include "rage/grmodel/grm_shader.hpp"

/** The Xbox SDK's XVIDEO_MODE. */
struct XVideoMode {
    uint32_t m_width;           // +0x00
    uint32_t m_height;          // +0x04
    uint32_t m_isInterlaced;    // +0x08
    uint32_t m_isWideScreen;    // +0x0C
    uint32_t m_isHiDef;         // +0x10
    float m_refreshRate;        // +0x14
    uint32_t m_reserved[6];     // +0x18
};
extern "C" void XGetVideoMode(XVideoMode* mode);    // @ 0x82585F0C

extern "C" {
using BINKSNDOPEN = void* (*)(void* param);
/** Opens the sound of XAudio. */
void* BinkOpenXAudio(void* param);                                                          // @ 0x8259F7A0
int32_t BinkSetSoundSystem(BINKSNDOPEN open, void* param);                                  // @ 0x8259C458
void BinkSetSoundTrack(uint32_t trackCount, uint32_t* trackIds);                            // @ 0x8259C998
BINK* BinkOpen(const char* nameOrHandle, uint32_t flags);                                   // @ 0x8259CCE8
void BinkGetFrameBuffersInfo(BINK* bink, BINKFRAMEBUFFERS* frameBuffers);                   // @ 0x8259CBF0
void BinkRegisterFrameBuffers(BINK* bink, BINKFRAMEBUFFERS* frameBuffers);                  // @ 0x8259CCD8
void BinkSetMixBins(BINK* bink, uint32_t trackId, uint32_t* mixBins, uint32_t count);       // @ 0x8259DF80
int32_t BinkDoFrame(BINK* bink);                                                            // @ 0x8259E1D0
void BinkNextFrame(BINK* bink);                                                             // @ 0x8259E770
}

int32_t g_binkFrame = 0;                        // @ 0x826066F0  the frame whose textures are drawn
int32_t g_binkUpdatesSinceFrame = 0;            // @ 0x826066F4

namespace {

constexpr uint32_t kFileFlags = 0x08200000;     // of Open, not used
constexpr int32_t kFileBufferSize = 0x8000;
/** The name is a handle, the sound tracks are chosen, the frame buffers are ours; the others are not known. */
constexpr uint32_t kBinkOpenFlags = 0x08A04400;
constexpr int32_t kFullVolume = 0x8000;

}  // namespace

/** binkPlayer::binkPlayer @ 0x824203D8 | size: 0x1B8 */
binkPlayer::binkPlayer(fiStream* file, uint32_t) {
    m_isPlaying = false;
    m_trackCount = 0;
    m_pShader = nullptr;
    m_pBink = nullptr;
    m_isLooping = true;

    for (int i = 0; i < CORNER_COUNT; ++i) {
        m_corners[i].m_x = (i & 1) != 0 ? 1.0f : 0.0f;
        m_corners[i].m_y = (i & 2) != 0 ? 1.0f : 0.0f;
        m_corners[i].m_z = 0.0f;
    }
    for (int i = 0; i < CORNER_COUNT; ++i) {
        m_textureCorners[i] = m_corners[i];
    }

    if (static_cast<pongAudioManager*>(g_pAudioManager)->m_isEnabled) {
        BinkSetSoundSystem(BinkOpenXAudio, nullptr);
    }
    Open(file, kFileFlags, kFileBufferSize);

    m_pShader = g_pGrmShaderFactory->Create("rage_bink", 0, nullptr);
    m_pShader->Load("rage_bink", 0, nullptr, nullptr);
    m_planeVars[BINK_PLANE_Y] = m_pShader->m_effect.LookupVar("YPlane", true);
    m_planeVars[BINK_PLANE_CR] = m_pShader->m_effect.LookupVar("cRPlane", true);
    m_planeVars[BINK_PLANE_CB] = m_pShader->m_effect.LookupVar("cBPlane", true);
    m_planeVars[BINK_PLANE_ALPHA] = m_pShader->m_effect.LookupVar("APlane", true);
}

/** binkPlayer::~binkPlayer @ 0x82420590 | size: 0x14C */
binkPlayer::~binkPlayer() {
    if (m_pBink != nullptr) {
        BinkClose(m_pBink);
    }
    for (grcTexture* texture : m_textures) {
        if (texture != nullptr) {
            texture->Release();
        }
    }
    delete m_pShader;
}

/** Makes the texture of a plane and lets the library write into it. Inlined four times in the original. */
grcTexture* binkPlayer::CreatePlane(BINKPLANE& plane, grcTextureLock& lock, uint32_t width, uint32_t height) {
    grcImage* image = nullptr;
    if (width != 0 && height != 0) {
        image = new grcImage;
        image->m_format = grcImage::kL8Linear;
        image->m_type = grcImage::kStandard;
        image->m_width = static_cast<uint16_t>(width);
        image->m_height = static_cast<uint16_t>(height);
        image->m_depth = 1;
        image->m_stride = static_cast<uint16_t>(width);
        image->m_pBits = ::operator new(width * height);
        image->m_pNextMip = nullptr;
        image->m_pNextLayer = nullptr;
    }
    grcTexture* const texture = g_pGrcTextureFactory->Create(image);
    texture->LockRect(0, 0, lock);
    plane.Buffer = lock.m_pBits;
    plane.BufferPitch = lock.m_pitch;
    texture->UnlockRect(lock);
    if (image != nullptr && --image->m_refCount == 0) {     // the original has no check for null
        delete image;
    }
    return texture;
}

/** Expanded inline in the original. */
void binkPlayer::CreateTextures() {
    for (grcTexture* texture : m_textures) {
        if (texture != nullptr) {
            texture->Release();
        }
    }
    const int count = m_frameBuffers.TotalFrames * BINK_PLANE_COUNT;
    m_textures.Resize(count);
    m_locks.Resize(count);
    for (int i = 0; i < count; ++i) {
        m_textures[i] = nullptr;
    }

    for (int frame = 0; frame < m_frameBuffers.TotalFrames; ++frame) {
        for (int i = 0; i < BINK_PLANE_COUNT; ++i) {
            BINKPLANE& plane = m_frameBuffers.Frames[frame][i];
            if (plane.Allocate == 0) {
                continue;
            }
            const bool isColor = i == BINK_PLANE_CR || i == BINK_PLANE_CB;
            const int index = frame * BINK_PLANE_COUNT + i;
            m_textures[index] = CreatePlane(
                plane, m_locks[index], isColor ? m_frameBuffers.cRcBBufferWidth : m_frameBuffers.YABufferWidth,
                isColor ? m_frameBuffers.cRcBBufferHeight : m_frameBuffers.YABufferHeight);
        }
    }
}

/**
 * binkPlayer::Open @ 0x824206E0 | size: 0x8AC
 *
 * A movie with frames of the same size as the last one uses the same textures.
 */
void binkPlayer::Open(fiStream* file, uint32_t, int32_t) {
    const BINKFRAMEBUFFERS previous = m_frameBuffers;
    if (m_pBink != nullptr) {
        BinkClose(m_pBink);
    }
    uint32_t trackIds[] = {0, 1, 2, 3};
    BinkSetSoundTrack(4, trackIds);

    const intptr_t handle = file->m_pDevice->GetSystemHandle(file->m_handle);
    m_pBink = BinkOpen(reinterpret_cast<const char*>(handle), kBinkOpenFlags);
    if (m_pBink != nullptr) {
        m_trackCount = m_pBink->NumTracks;
        if (m_trackCount != 0) {
            // Front left, front right, center, bass, back left, back right.
            uint32_t speakers[] = {0, 1, 2, 3, 4, 5};
            if (m_trackCount == 1) {
                BinkSetMixBins(m_pBink, 0, &speakers[0], 2);
            } else {
                BinkSetMixBins(m_pBink, 0, &speakers[0], 2);
                BinkSetMixBins(m_pBink, 1, &speakers[2], 1);
                BinkSetMixBins(m_pBink, 2, &speakers[3], 1);
                BinkSetMixBins(m_pBink, 3, &speakers[4], 2);
            }
            if (m_pBink != nullptr) {
                for (int i = 0; i < m_trackCount; ++i) {
                    BinkSetVolume(m_pBink, i, kFullVolume);
                }
            }
        }

        m_reservedFlag = false;
        BinkGetFrameBuffersInfo(m_pBink, &m_frameBuffers);
        if (previous.TotalFrames == m_frameBuffers.TotalFrames &&
            previous.YABufferWidth == m_frameBuffers.YABufferWidth &&
            previous.YABufferHeight == m_frameBuffers.YABufferHeight &&
            previous.cRcBBufferWidth == m_frameBuffers.cRcBBufferWidth &&
            previous.cRcBBufferHeight == m_frameBuffers.cRcBBufferHeight) {
            for (int frame = 0; frame < m_frameBuffers.TotalFrames; ++frame) {
                for (int i = 0; i < BINK_PLANE_COUNT; ++i) {
                    m_frameBuffers.Frames[frame][i].Buffer = previous.Frames[frame][i].Buffer;
                    m_frameBuffers.Frames[frame][i].BufferPitch = previous.Frames[frame][i].BufferPitch;
                }
            }
        } else {
            CreateTextures();
        }
        BinkRegisterFrameBuffers(m_pBink, &m_frameBuffers);
    }
    g_binkUpdatesSinceFrame = 2;
}

/**
 * binkPlayer::Update @ 0x82420F90 | size: 0x1C0
 *
 * A movie as fast as the screen gets a new frame every time, a slower one every
 * second time.
 */
void binkPlayer::Update() {
    if (m_pBink == nullptr || !m_isPlaying) {
        ++g_binkUpdatesSinceFrame;
        return;
    }
    if (!m_isLooping && m_pBink->FrameNum >= m_pBink->Frames) {
        m_isPlaying = false;
        m_frameBuffers.FrameNum = 0;
        BinkClose(m_pBink);
        m_pBink = nullptr;
        return;
    }

    if (!hostFrameTime_IsMovieDue(static_cast<float>(m_pBink->FrameRate))) {
        return;
    }
    XVideoMode mode;
    XGetVideoMode(&mode);
    const bool isFullSpeed = static_cast<float>(m_pBink->FrameRate) >= mode.m_refreshRate - 0.1f;
    if (!isFullSpeed && g_binkUpdatesSinceFrame <= 1 && hostFrameTime_IsConsoleStep()) {
        ++g_binkUpdatesSinceFrame;
        return;
    }

    int32_t frame = m_frameBuffers.FrameNum + 1;
    if (frame >= m_frameBuffers.TotalFrames) {
        frame = 0;
    }
    g_binkFrame = frame;
    // The first locks are used for every frame.
    for (int i = 0; i < BINK_PLANE_COUNT; ++i) {
        if (grcTexture* const texture = m_textures[frame * BINK_PLANE_COUNT + i]) {
            texture->LockRect(0, 0, m_locks[i]);
        }
    }
    BinkDoFrame(m_pBink);
    for (int i = 0; i < BINK_PLANE_COUNT; ++i) {
        if (grcTexture* const texture = m_textures[frame * BINK_PLANE_COUNT + i]) {
            // The original writes the pixels from the data cache to the memory here.
            texture->UnlockRect(m_locks[i]);
        }
    }
    BinkNextFrame(m_pBink);
    g_binkUpdatesSinceFrame = 1;
}

/** binkPlayer::Draw @ 0x82421150 | size: 0x1E0 */
void binkPlayer::Draw() {
    Update();
    if (m_pBink == nullptr) {
        return;
    }
    const int first = g_binkFrame * BINK_PLANE_COUNT;
    for (int i = 0; i < BINK_PLANE_COUNT; ++i) {
        m_pShader->m_effect.SetVar(m_planeVars[i], m_textures[first + i]);
    }

    enum { PASS_WITH_ALPHA = grmdtDraw, PASS_WITHOUT_ALPHA = grmdtDrawSkinned };
    const bool hasAlpha = m_textures[first + BINK_PLANE_ALPHA] != nullptr;
    g_pGrmOverrideShader = m_pShader;
    m_pShader->BeginDraw(hasAlpha ? PASS_WITH_ALPHA : PASS_WITHOUT_ALPHA, true, 0);
    m_pShader->Bind(0);
    grcBegin(grcdmTriangleStrip, CORNER_COUNT);
    for (int i = 0; i < CORNER_COUNT; ++i) {
        g_grcImmediate.m_u = m_textureCorners[i].m_x;
        g_grcImmediate.m_v = m_textureCorners[i].m_y;
        grcVertex3(&m_corners[i].m_x);
    }
    grcEnd();
    g_pGrmOverrideShader->UnBind();
    g_pGrmOverrideShader->EndDraw();
    g_pGrmOverrideShader = nullptr;
}
