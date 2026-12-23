/**
 * movie_players.cpp — the two kinds of videos
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The libraries that decode the videos are not decompiled.
 */

#include "movies.hpp"

#include <algorithm>
#include <cstdio>

#include "game/camera/camera_viewport.hpp"
#include "game/match/render_thread.hpp"
#include "game/pong_render.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_tiling.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "rage/sys_param.hpp"

extern sysParam PARAM_xmv;                      // @ 0x825D08CC
extern void* g_pDrawBucketManager;              // @ 0x826064F4  pongDrawBucketManager
extern void* g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
extern void* g_renderContext;                   // @ 0x826063D4  the pongPostEffects
extern struct D3DVertexDeclaration* g_pVertexDeclaration;   // @ 0x825EB98C  the current one
extern float g_movieDarkness;                   // @ 0x82606620
extern uint8_t g_isMovieOpen;                   // @ 0x8260660F
extern "C" const float g_identityMatrixRef[16]; // @ 0x825CB800
extern "C" int32_t fiStreamBuf_Close(fiStreamBuf* stream);      // @ 0x822E3B38
extern void grcViewport_Apply();                // @ 0x82152E30
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

/** Darkens the kept frame by `amount`. Textures are drawn on it first if there are any. @ 0x82140F08 */
extern void hudFlashBase_0F08_g(void* postEffects, int unused, float amount, float textureAlpha,
                                void* unkTexture1, void* unkTexture2);

// ── Libraries ────────────────────────────────────────────────────────────────

struct XMVVideoDescriptor {
    int32_t m_width;                    // +0x00
    int32_t m_height;                   // +0x04
    uint8_t m_unk08[0x18];
};

extern "C" {
int32_t XMVPlayer_CreateFromFile(D3DDevice* device, const char* fileName, XMVPlayer** player)
    __asm__("_pongXMVMovie_28B8_h");                                                        // @ 0x824828B8
int32_t XMVPlayer_GetVideoDescriptor(XMVPlayer* player, XMVVideoDescriptor* descriptor) __asm__("_ph_1E38");    // @ 0x82481E38
void XMVPlayer_Delete(XMVPlayer* player) __asm__("_pongXMVMovie_1D50_h");                   // @ 0x82481D50
void XMVPlayer_Stop(XMVPlayer* player, uint32_t flags) __asm__("_pongXMVMovie_1B20_h");     // @ 0x822C1B20
void XMVPlayer_SetRectangle(XMVPlayer* player, const int32_t (*rectangle)[4]) __asm__("_rage_1D60");   // @ 0x82481D60
int32_t XMVPlayer_DrawNextFrame(XMVPlayer* player, uint32_t unk1, void* unk2) __asm__("_XMVPlayer_1B10");   // @ 0x822C1B10

/** Between these two calls the player cannot listen to his own music. */
uint32_t XamOverrideUserMusic() __asm__("_xam_6710_g");                                     // @ 0x82566710
uint32_t XamRestoreUserMusic() __asm__("_xam_67E8_g");                                      // @ 0x825667E8

void BinkSetVolume(void* bink, uint32_t trackId, int32_t volume);                           // @ 0x8259DEF0
void BinkClose(void* bink);                                                                 // @ 0x8259E930
}

/** Decodes and draws a Bink movie. The class has no RTTI. 0x130 bytes */
struct binkPlayer {
    /** The coordinates of the picture, in vectors of 16 bytes. */
    struct alignas(16) Corner {
        float m_x, m_y, m_z;
        float m_unk0C;
    };
    enum { CORNER_COUNT = 4 };

    void* m_pBink;                      // +0x000
    uint8_t m_unk004[0x14];
    int32_t m_unk018;                   // +0x018
    uint8_t m_unk01C[0x74];
    Corner m_corners[CORNER_COUNT];         // +0x090  on the screen
    Corner m_textureCorners[CORNER_COUNT];  // +0x0D0
    uint8_t m_unk110[5];
    bool m_isPlaying;                   // +0x115
    bool m_isLooping;                   // +0x116
    int32_t m_trackCount;               // +0x118
    uint8_t m_unk11C[0x14];
};

extern binkPlayer* binkPlayer_Construct(void* memory, fiStreamBuf* file, uint32_t flags) __asm__("_rage_03D8");     // @ 0x824203D8
extern void binkPlayer_Open(binkPlayer* player, fiStreamBuf* file, uint32_t flags, int32_t bufferSize)
    __asm__("_rage_06E0");                                                                  // @ 0x824206E0
extern void binkPlayer_Destruct(binkPlayer* player) __asm__("_atSingleton_0590_fw");        // @ 0x82420590
extern void binkPlayer_Draw(binkPlayer* player) __asm__("_pongBinkMovie_1150_h");           // @ 0x82421150

/** There is one player for all movies. */
binkPlayer* g_pBinkPlayer = nullptr;            // @ 0x82606624

namespace {

/** What a controller shows, one for each. */
struct PadView {
    uint8_t m_unk00[4];
    uint32_t m_buttons;                 // +0x04
    uint32_t m_previousButtons;         // +0x08
    uint8_t m_unk0C[0x10];
    bool m_bConnected;                  // +0x1C
    uint8_t m_unk1D[7];
};
enum { PAD_COUNT = 4 };
const uint32_t kSkipButtons[] = {0x40, 0x20, 0x800};

struct PostEffectsView {
    uint8_t m_unk00[0x6C];
    grcRenderTarget* m_pPicture;        // +0x6C
};

const float kMostPalFrames = 50.0f;     // pictures per second
const int32_t kEndOfMovie = 0x16660026;     // a result of XMVPlayer_DrawNextFrame
const uint32_t kBinkOpenFlags = 0x8200000;
const int32_t kBinkBufferSize = 0x8000;
const float kBinkVolumeScale = 32768.0f;

float Saturate(float value) {
    return std::min(std::max(value, 0.0f), 1.0f);
}

void SetCorners(binkPlayer::Corner (&corners)[binkPlayer::CORNER_COUNT], float x, float y, float width, float height) {
    corners[0] = {x, y, 0.0f, 0.0f};
    corners[1] = {x + width, y, 0.0f, 0.0f};
    corners[2] = {x, y + height, 0.0f, 0.0f};
    corners[3] = {x + width, y + height, 0.0f, 0.0f};
}

void AddToUiBucket(pongMovie* movie) {
    if (pongDrawBucketManager* const buckets = static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)) {
        pongDrawBucket_AddEntry(buckets, movie, buckets->m_uiBucketMask);
    } else {
        movie->Draw(0);
    }
}

/** The render thread may not use the device while the console's library opens or closes a movie. */
bool PauseRenderThread() {
    if (!IsRenderThreadRunning()) {
        return false;
    }
    StopRenderThread();
    return true;
}

}  // namespace

extern "C" PadView lbl_82619AF0[PAD_COUNT];     // @ 0x82619AF0

/** True if a player has just let go of one of the buttons that skip a movie. */
static bool IsSkipRequested(const PadView& pad) {
    if (!pad.m_bConnected) {
        return false;
    }
    const uint32_t released = (pad.m_buttons ^ pad.m_previousButtons) & pad.m_previousButtons;
    for (uint32_t button : kSkipButtons) {
        if ((released & button) != 0) {
            return true;
        }
    }
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongMovie
// ─────────────────────────────────────────────────────────────────────────────

/** pongMovie::SetFile @ 0x82316CD8 | size: 0x1A8 */
void pongMovie::SetFile(const char* name, bool hasWideScreen, bool hasPal, bool allowCrop) {
    const char* const extension = PARAM_xmv.IsSet() ? ".wmv" : ".bik";
    const bool isPal = g_pShell->m_fRefreshRate <= kMostPalFrames;
    const bool isWideScreen = g_pShell->m_nDisplayModeIdx != 1;

    if (isPal && hasPal) {
        snprintf(m_fileName, sizeof(m_fileName), "game:\\movies\\%s_p%s", name, extension);
        if (isWideScreen) {
            return;
        }
        // The file is for wide screens.
        if (allowCrop) {
            SetTextureSize(0.75f, 1.0f);
            SetTexturePosition(0.125f, 0.0f);
        } else {
            SetSize(1.0f, 0.75f);
            SetPosition(0.0f, 0.125f);
        }
    } else {
        const char* const format = isWideScreen && hasWideScreen ? "game:\\movies\\%s_w%s" : "game:\\movies\\%s%s";
        snprintf(m_fileName, sizeof(m_fileName), format, name, extension);
    }
}

/** pongMovie::Draw @ 0x82316E80 | size: 0x120 */
void pongMovie::Draw(int pass) {
    (void)pass;
    const bool isLocked = IsRenderThreadRunning();
    if (isLocked) {
        LockMovies();
    }
    DrawFrame();
    if (isLocked) {
        UnlockMovies();
    }

    // Up to three passes make the picture darker and darker.
    for (float darkness = g_movieDarkness; darkness > 0.0f; darkness -= 1.0f) {
        grcDevice_CopySurfaces(static_cast<PostEffectsView*>(g_renderContext)->m_pPicture, nullptr);
        hudFlashBase_0F08_g(g_renderContext, 0, Saturate(darkness), 0.0f, nullptr, nullptr);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongXMVMovie
// ─────────────────────────────────────────────────────────────────────────────

/** pongXMVMovie::Load @ 0x82316FE8 | size: 0x180 */
void pongXMVMovie::Load() {
    if (m_pPlayer != nullptr) {
        return;
    }
    m_isPlaying = false;
    D3DDevice* const device = g_pD3DDevice;
    const bool wasRenderThreadRunning = PauseRenderThread();
    rage_debugLog("Loading Movie: %s", m_fileName);
    const int32_t result = XMVPlayer_CreateFromFile(device, m_fileName, &m_pPlayer);
    if (wasRenderThreadRunning) {
        StartRenderThread();
    }
    if (result < 0) {
        rage_debugLog("[%x] Could not create xmv player from file: %s", result, m_fileName);
        m_pPlayer = nullptr;
        return;
    }

    if (m_isOverridingUserMusic) {
        XamOverrideUserMusic();
    }
    XMVVideoDescriptor descriptor;
    if (XMVPlayer_GetVideoDescriptor(m_pPlayer, &descriptor) >= 0) {
        m_videoWidth = descriptor.m_width;
        m_videoHeight = descriptor.m_height;
        m_width = static_cast<float>(static_cast<uint32_t>(descriptor.m_width));
        m_height = static_cast<float>(static_cast<uint32_t>(descriptor.m_height));
        m_aspect = m_width / m_height;
    }
    m_sortKey = 0.0f;
    m_x = 0.0f;
    m_y = 0.0f;
    m_isPlaying = true;
}

/** pongXMVMovie::Unload @ 0x82317168 | size: 0xF0 */
void pongXMVMovie::Unload() {
    if (m_pPlayer == nullptr) {
        return;
    }
    if (IsPlaying()) {
        Stop();
    }
    if (m_isOverridingUserMusic) {
        XamRestoreUserMusic();
    }
    const bool wasRenderThreadRunning = PauseRenderThread();
    XMVPlayer_Delete(m_pPlayer);
    m_pPlayer = nullptr;
    if (wasRenderThreadRunning) {
        StartRenderThread();
    }
    rage_debugLog("Unloaded Movie: %s", m_fileName);
}

/** pongXMVMovie::Play @ 0x82317258 | size: 0x50 */
void pongXMVMovie::Play() {
    if (m_pPlayer != nullptr) {
        Stop();
        m_isPlaying = true;
    }
}

/** pongXMVMovie::Stop @ 0x823172A8 | size: 0x50 */
void pongXMVMovie::Stop() {
    if (m_pPlayer != nullptr && m_isPlaying) {
        XMVPlayer_Stop(m_pPlayer, 0);
        m_isPlaying = false;
    }
}

/** pongXMVMovie::Update @ 0x823172F8 | size: 0xB8 */
void pongXMVMovie::Update() {
    if (m_pPlayer == nullptr || !m_isPlaying || !m_isSkippable) {
        return;
    }
    for (const PadView& pad : lbl_82619AF0) {
        if (!m_isPlaying) {
            break;
        }
        if (IsSkipRequested(pad)) {
            Stop();
        }
    }
}

/** pongXMVMovie::IsLoaded @ 0x823173B0 | size: 0x20 */
bool pongXMVMovie::IsLoaded() const {
    return m_pPlayer != nullptr;
}

/** pongXMVMovie::IsPlaying @ 0x823173D0 | size: 0x8 */
bool pongXMVMovie::IsPlaying() const {
    return m_isPlaying;
}

/** pongXMVMovie::SetLooping @ 0x823173D8 | size: 0x8 */
void pongXMVMovie::SetLooping(bool isLooping) {
    m_isLooping = isLooping;
}

/** pongXMVMovie::SetSkippable @ 0x823173E0 | size: 0x8 */
void pongXMVMovie::SetSkippable(bool isSkippable) {
    m_isSkippable = isSkippable;
}

/** pongXMVMovie::SetPosition @ 0x823173E8 | size: 0x10 */
void pongXMVMovie::SetPosition(float x, float y) {
    m_x = x;
    m_y = y;
    UpdateRectangle();
}

/** pongXMVMovie::SetWidth @ 0x823173F8 | size: 0x18 */
void pongXMVMovie::SetWidth(float width) {
    m_width = width;
    m_height = width / m_aspect;
    UpdateRectangle();
}

/** pongXMVMovie::SetHeight @ 0x82317410 | size: 0x18 */
void pongXMVMovie::SetHeight(float height) {
    m_height = height;
    m_width = m_aspect * height;
    UpdateRectangle();
}

/** pongXMVMovie::SetSize @ 0x82317428 | size: 0x10 */
void pongXMVMovie::SetSize(float width, float height) {
    m_width = width;
    m_height = height;
    UpdateRectangle();
}

/** pongXMVMovie::SetOverrideUserMusic @ 0x82317438 | size: 0x8 */
void pongXMVMovie::SetOverrideUserMusic(bool isOverriding) {
    m_isOverridingUserMusic = isOverriding;
}

/** pongXMVMovie::SetVolume @ 0x82317440 | size: 0x8 */
void pongXMVMovie::SetVolume(float volume) {
    m_volume = volume;
}

/** pongXMVMovie::UpdateRectangle @ 0x82317448 | size: 0x80 */
void pongXMVMovie::UpdateRectangle() {
    if (m_pPlayer != nullptr) {
        const int32_t rectangle[4] = {
            static_cast<int32_t>(m_x), static_cast<int32_t>(m_y),
            static_cast<int32_t>(m_width + m_x), static_cast<int32_t>(m_height + m_y),
        };
        XMVPlayer_SetRectangle(m_pPlayer, &rectangle);
    }
}

/** pongXMVMovie::QueueDraw @ 0x823174C8 | size: 0x68 */
void pongXMVMovie::QueueDraw() {
    if (m_pPlayer != nullptr && m_isPlaying) {
        AddToUiBucket(this);
    }
}

/** pongXMVMovie::DrawFrame @ 0x82317530 | size: 0x110 */
void pongXMVMovie::DrawFrame() {
    if (m_pPlayer != nullptr && m_isPlaying) {
        grcState_Reset();
        int32_t result;
        do {
            result = XMVPlayer_DrawNextFrame(m_pPlayer, 0, nullptr);
        } while (result < 0);
        if (result == kEndOfMovie) {
            if (m_isLooping) {
                Play();
                Draw(0);
            } else {
                Stop();
            }
        }
    }
    // The library has changed the device.
    D3DDevice* const device = g_pD3DDevice;
    device->SetRenderState(D3DRS_VIEWPORTENABLE, 1);
    device->SetRenderState(D3DRS_ZENABLE, 1);
    g_pVertexDeclaration = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongBinkMovie
// ─────────────────────────────────────────────────────────────────────────────

/** pongBinkMovie::pongBinkMovie @ 0x82317640 | size: 0x110 */
pongBinkMovie::pongBinkMovie() {
    m_pViewport = new cameraViewport;
    m_pViewport->SetOrtho(0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1000.0f);
    const rage::cmMatrix34& identity = *reinterpret_cast<const rage::cmMatrix34*>(g_identityMatrixRef);
    m_pViewport->SetCameraMatrix(&identity);
    m_pViewport->SetWorldMatrix(identity, identity);
}

/** pongBinkMovie::~pongBinkMovie @ 0x823177A0 | size: 0x98 */
pongBinkMovie::~pongBinkMovie() {
    g_isMovieOpen = false;
    pongBinkMovie::Unload();
    if (g_pBinkPlayer != nullptr) {
        binkPlayer_Destruct(g_pBinkPlayer);
        ::operator delete(g_pBinkPlayer);
        g_pBinkPlayer = nullptr;
    }
    delete m_pViewport;
}

/** pongBinkMovie::Load @ 0x82317838 | size: 0x168 */
void pongBinkMovie::Load() {
    rage_debugLog("Loading BINK Movie: %s", m_fileName);
    m_pFile = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, m_fileName, "bik", 0, 1));
    if (m_pFile == nullptr) {
        return;
    }
    if (g_pBinkPlayer != nullptr) {
        binkPlayer_Open(g_pBinkPlayer, m_pFile, kBinkOpenFlags, kBinkBufferSize);
    } else {
        g_pBinkPlayer = binkPlayer_Construct(::operator new(sizeof(binkPlayer)), m_pFile, kBinkOpenFlags);
    }

    const int32_t volume = static_cast<int32_t>(m_volume * kBinkVolumeScale);
    if (g_pBinkPlayer->m_pBink != nullptr) {
        for (int i = 0; i < g_pBinkPlayer->m_trackCount; ++i) {
            BinkSetVolume(g_pBinkPlayer->m_pBink, i, volume);
        }
    }
    if (m_isOverridingUserMusic) {
        XamOverrideUserMusic();
    }
    UpdateCorners();
    UpdateTextureCorners();
    g_pBinkPlayer->m_isLooping = m_isLooping;
    g_pBinkPlayer->m_isPlaying = true;
}

/** pongBinkMovie::Unload @ 0x823179A0 | size: 0x70 */
void pongBinkMovie::Unload() {
    rage_debugLog("Unloading BINK Movie: %s", m_fileName);
    Stop();
    if (m_pFile != nullptr) {
        if (m_isOverridingUserMusic) {
            XamRestoreUserMusic();
        }
        fiStreamBuf_Close(m_pFile);
    }
}

/** pongBinkMovie::Stop @ 0x82317A10 | size: 0x60 */
void pongBinkMovie::Stop() {
    if (binkPlayer* const player = g_pBinkPlayer) {
        player->m_isPlaying = false;
        player->m_unk018 = 0;
        if (player->m_pBink != nullptr) {
            BinkClose(player->m_pBink);
            player->m_pBink = nullptr;
        }
    }
}

/** pongBinkMovie::Update @ 0x82317A70 | size: 0xB8 */
void pongBinkMovie::Update() {
    if (!m_isSkippable) {
        return;
    }
    for (const PadView& pad : lbl_82619AF0) {
        if (!IsPlaying()) {
            break;
        }
        if (IsSkipRequested(pad)) {
            Stop();
        }
    }
}

/** pongBinkMovie::IsPlaying @ 0x82317B28 | size: 0x20 */
bool pongBinkMovie::IsPlaying() const {
    return g_pBinkPlayer != nullptr && g_pBinkPlayer->m_isPlaying;
}

/** pongBinkMovie::SetLooping @ 0x82317B48 | size: 0x20 */
void pongBinkMovie::SetLooping(bool isLooping) {
    m_isLooping = isLooping;
    if (g_pBinkPlayer != nullptr) {
        g_pBinkPlayer->m_isLooping = isLooping;
    }
}

/** pongBinkMovie::SetSkippable @ 0x82317B68 | size: 0x8 */
void pongBinkMovie::SetSkippable(bool isSkippable) {
    m_isSkippable = isSkippable;
}

/** pongBinkMovie::SetPosition @ 0x82317B70 | size: 0x10 */
void pongBinkMovie::SetPosition(float x, float y) {
    m_x = x;
    m_y = y;
    UpdateCorners();
}

/** pongBinkMovie::SetWidth @ 0x82317B80 | size: 0x8 */
void pongBinkMovie::SetWidth(float width) {
    m_width = width;
    UpdateCorners();
}

/** pongBinkMovie::SetHeight @ 0x82317B88 | size: 0x8 */
void pongBinkMovie::SetHeight(float height) {
    m_height = height;
    UpdateCorners();
}

/** pongBinkMovie::SetSize @ 0x82317B90 | size: 0x10 */
void pongBinkMovie::SetSize(float width, float height) {
    m_width = width;
    m_height = height;
    UpdateCorners();
}

/** pongBinkMovie::SetTextureSize @ 0x82317BA0 | size: 0x10 */
void pongBinkMovie::SetTextureSize(float width, float height) {
    m_textureWidth = width;
    m_textureHeight = height;
    UpdateTextureCorners();
}

/** pongBinkMovie::SetTexturePosition @ 0x82317BB0 | size: 0x10 */
void pongBinkMovie::SetTexturePosition(float u, float v) {
    m_u = u;
    m_v = v;
    UpdateTextureCorners();
}

/** pongBinkMovie::SetOverrideUserMusic @ 0x82317BC0 | size: 0x8 */
void pongBinkMovie::SetOverrideUserMusic(bool isOverriding) {
    m_isOverridingUserMusic = isOverriding;
}

/** pongBinkMovie::SetVolume @ 0x82317BC8 | size: 0x8 */
void pongBinkMovie::SetVolume(float volume) {
    m_volume = volume;
}

/** pongBinkMovie::UpdateCorners @ 0x82317BD0 | size: 0xA8 */
void pongBinkMovie::UpdateCorners() {
    if (g_pBinkPlayer != nullptr) {
        SetCorners(g_pBinkPlayer->m_corners, m_x, m_y, m_width, m_height);
    }
}

/** pongBinkMovie::UpdateTextureCorners @ 0x82317C78 | size: 0xA8 */
void pongBinkMovie::UpdateTextureCorners() {
    if (g_pBinkPlayer != nullptr) {
        SetCorners(g_pBinkPlayer->m_textureCorners, m_u, m_v, m_textureWidth, m_textureHeight);
    }
}

/** pongBinkMovie::QueueDraw @ 0x82317D20 | size: 0xB0 */
void pongBinkMovie::QueueDraw() {
    if (g_pBinkPlayer != nullptr && IsPlaying()) {
        AddToUiBucket(this);
    }
}

/** pongBinkMovie::DrawFrame @ 0x82317DD0 | size: 0x80 */
void pongBinkMovie::DrawFrame() {
    if (g_pBinkPlayer == nullptr || !IsPlaying()) {
        return;
    }
    void* const previousViewport = g_pHudOverlay;
    g_pHudOverlay = m_pViewport;
    if (m_pViewport != nullptr) {
        grcViewport_Apply();
    }
    binkPlayer_Draw(g_pBinkPlayer);
    g_pHudOverlay = previousViewport;
    if (previousViewport != nullptr) {
        grcViewport_Apply();
    }
}
