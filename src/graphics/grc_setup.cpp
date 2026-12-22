/**
 * grc_setup.cpp — What a program needs to draw: device, factories, and the times of each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "graphics/grc_setup.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "graphics/grc_device.hpp"
#include "graphics/grc_font.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/grc_texture_xenon.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_base.h"

extern "C" void     nop_8240E6D0(const char* format, ...);    // @ 0x8240E6D0  debug log, empty in this build
extern "C" void*    _crt_tls_fiber_setup(void);               // @ 0x82566B78  in fact GetCurrentThreadId
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40
void hudFlashBase_B060(int state, int32_t value);             // @ 0x8215B060  grcSetState as a function

struct fiAssetManager;
extern fiAssetManager g_assetManager;                         // @ 0x825D0080
/** Takes a list of folders, separated by ';'. */
void fiAssetManager_SetRoots(fiAssetManager* manager, const char* roots);    // @ 0x822E26E8

sysParam PARAM_frametime("frametime");          // @ 0x825CA8A4
sysParam PARAM_nographics("nographics");        // @ 0x825CA8B8
sysParam PARAM_nullhardware("nullhardware");    // @ 0x825CA8CC
sysParam PARAM_fullscreen("fullscreen");        // @ 0x825CA8E0  no effect
sysParam PARAM_windowed("windowed");            // @ 0x825CA8F4  no effect

grcTexture* g_pNonresidentTexture = nullptr;
int32_t g_usesNullHardware = 0;                 // @ 0x8260663C  written only
static char s_programName[0x40];                // @ 0x825EBC60
static int32_t s_nullHardwareFrame = 0;         // @ 0x8271A37C  0 to 99, not read by anything else

/** grcSetup::grcSetup @ 0x8215CB60 | size: 0xB8 */
grcSetup::grcSetup()
    : m_updateStart(ReadTimeBase()), m_drawStart(ReadTimeBase()), m_frameStart(ReadTimeBase()),
      m_bShowsTimes(PARAM_frametime.IsSet()) {
    // The original leaves the rest of the three texts as it was.
    memcpy(m_screenshotName, "c:/Screenshot", 14);
    memcpy(m_unk14C, "Unknown", 8);
    memcpy(m_unk18C, "Unknown", 8);
}

/** grcSetup::Init @ 0x8215CE30 | size: 0xC0 */
void grcSetup::Init(const char* pAssetPath, const char* pName) {
    fiAssetManager_SetRoots(&g_assetManager, pAssetPath);
    size_t length = 0;
    while (length < sizeof(s_programName) - 1 && pName[length] != '\0') {
        s_programName[length] = pName[length];
        ++length;
    }
    s_programName[length] = '\0';
    m_clearColor = 0xFF000000;
    m_clearMode = kClearBeforeDraw;
}

/** grcSetup::BeginGfx @ 0x8215CEF0 | size: 0xE0 */
void grcSetup::BeginGfx(bool /*useWindow*/) {
    // The original passes useWindow, or what "fullscreen" and "windowed" say, to grcDevice_Init, which ignores it.
    if (PARAM_nographics.IsSet()) {
        grcDevice_InitViewport();
    } else {
        grcDevice_Init();
        hudFlashBase_B060(grcsDepthFunc, grccfLess);
    }
    m_gpuTime = 0.0f;
    m_frameTime = 0.0f;
    m_updateTime = 0.0f;
    m_drawTime = 0.0f;
}

/** grcSetup::CreateDefaultFactories @ 0x8215CC18 | size: 0x148 */
void grcSetup::CreateDefaultFactories() {
    if (PARAM_nullhardware.IsSet()) {
        g_usesNullHardware = 1;
    }
    if (PARAM_nographics.IsSet()) {
        g_pGrcTextureFactory = new grcTextureFactoryString;
    } else {
        g_pGrcTextureFactory = new grcTextureFactoryXenon;
    }
    grcTextureFactory_CreateStandIns();
    g_pGrcBuiltInFont = grcFont::CreateBuiltIn();
    g_pGrcFont = g_pGrcBuiltInFont;
}

/** grcTextureFactory_CreateStandIns @ 0x821513A0 | size: 0x148 */
void grcTextureFactory_CreateStandIns() {
    g_pNoneTexture = g_pGrcTextureFactory->Create("none");
    g_pNonresidentTexture = g_pGrcTextureFactory->Create("nonresident");

    grcImage* const pImage = grcImage::MakeChecker(8, 0xFFFFE535, 0xFF35FDFF);
    g_pStringTexture = g_pGrcTextureFactory->Create(pImage);
    pImage->Release();

    for (int stage = 0; stage < kGrcTextureStageCount; ++stage) {
        g_grcDefaultTextureStages[stage].m_pTexture = g_pNoneTexture;
        g_grcTextureStages[stage].m_pTexture = g_pNoneTexture;
        const uint32_t bit = 1u << stage * 4;
        if (g_grcDeviceTextureStages[stage].m_pTexture == g_pNoneTexture) {
            g_grmShaderFx_forceResetFlag &= ~bit;
        } else {
            g_grmShaderFx_forceResetFlag |= bit;
        }
    }
}

/** grcSetup::DestroyDefaultFactories @ 0x8215CD60 | size: 0xD0 */
void grcSetup::DestroyDefaultFactories() {
    if (g_pGrcBuiltInFont != nullptr) {
        if (g_pGrcBuiltInFont->m_pTexture != nullptr) {
            g_pGrcBuiltInFont->m_pTexture->Release();
        }
        delete[] g_pGrcBuiltInFont->m_pCharWidths;
        delete g_pGrcBuiltInFont;
    }
    g_pGrcBuiltInFont = nullptr;

    if (g_pNoneTexture->Release() != 0) {
        nop_8240E6D0("Probable leak: %d outstanding references to None texture.", g_pNoneTexture->m_refCount);
    }
    g_pNoneTexture = nullptr;
    g_pNonresidentTexture->Release();
    g_pNonresidentTexture = nullptr;
    g_textureRegistry.Clear();
    g_pStringTexture->Release();
    delete g_pGrcTextureFactory;
}

/** The time since start, averaged with the old value unless the difference is more than a millisecond. */
static float AverageTime(float average, uint64_t start) {
    const float time = static_cast<float>(static_cast<int64_t>(ReadTimeBase() - start)) * TIME_BASE_MILLISECONDS;
    return fabsf(average - time) > 1.0f ? time : average * 0.9f + time * 0.1f;
}

/** grcSetup::BeginUpdate @ 0x8215CFD0 | size: 0x90 */
void grcSetup::BeginUpdate() {
    m_frameTime = AverageTime(m_frameTime, m_frameStart);
    m_updateStart = ReadTimeBase();
    m_frameStart = ReadTimeBase();
}

/** grcSetup::EndUpdate @ 0x8215D060 | size: 0x70 */
void grcSetup::EndUpdate() {
    m_updateTime = AverageTime(m_updateTime, m_updateStart);
}

/** grcSetup::BeginDraw @ 0x8215D0D0 | size: 0x88 */
void grcSetup::BeginDraw(bool clear) {
    grcDevice_BeginFrame();
    if (clear && m_clearMode != kClearAfterDraw) {
        grcClear(true, m_clearColor, true, 1.0f, 0);
        if (m_clearMode == kStartClearingAfterDraw) {
            m_clearMode = kClearAfterDraw;
        }
    }
    m_drawStart = ReadTimeBase();
}

/** grcSetup::EndDraw @ 0x8215D158 | size: 0x300 */
void grcSetup::EndDraw() {
    m_drawTime = AverageTime(m_drawTime, m_drawStart);

    const bool wereTexturesEnabled = g_bTexturesEnabled;
    g_bTexturesEnabled = true;
    if (m_bShowsTimes) {
        char text[0x40];
        rage_snprintf(text, sizeof(text), "Up:%6.3f+Dr:%6.3f=%6.3f GPU:%6.3f", m_updateTime, m_drawTime, m_frameTime,
                  m_gpuTime);
        grcSetTexture(g_pNoneTexture);

        // Dark rectangle in the top right corner behind the text
        const float left = static_cast<float>(g_screenWidth) - 350.0f;
        const float top = 40.0f;
        const float border = 4.0f;    // @ 0x825C90BC
        const int charWidth = static_cast<int>(static_cast<float>(g_pGrcFont->m_charWidth) * g_pGrcFont->m_scale);
        const int charHeight = static_cast<int>(static_cast<float>(g_pGrcFont->m_charHeight) * g_pGrcFont->m_scale);
        const int textWidth = charWidth * static_cast<int>(strlen(text));
        grcDrawSingleQuadf(left - border, top - border, static_cast<float>(textWidth) + left + border,
                           static_cast<float>(charHeight) + top + border, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                           grcColor32{0xA0000000});

        const uint32_t color = m_frameTime > 16.8f ? 0xFFC8C81E : 0xFFFFFFFF;
        g_pGrcFont->Draw(left, top, 0.0f, color, 1.0f, 1.0f, text);
        if (PARAM_nullhardware.IsSet() && ++s_nullHardwareFrame == 100) {
            s_nullHardwareFrame = 0;
        }
    }
    g_bTexturesEnabled = wereTexturesEnabled;

    const grcResolveFlags clearFlags = {true, true, m_clearColor, 1.0f, 0};
    grcDevice_EndFrame(m_clearMode == kClearAfterDraw ? &clearFlags : nullptr);
}

/** grcDirtyDisc::Begin @ 0x82151168 | size: 0x90 */
void grcDirtyDisc::Begin() {
    if (g_pD3DDevice == nullptr) {
        m_setup.Init(m_pAssetPath, "appName");
        m_setup.BeginGfx(false);
        m_setup.CreateDefaultFactories();
    }
    // The calling thread takes the device over from the one that uses it.
    if (g_pD3DDevice->m_ownerThreadId != 0) {
        _crt_tls_fiber_setup();
    }
    g_pD3DDevice->m_ownerThreadId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(_crt_tls_fiber_setup()));
}

/** grcDirtyDisc::Draw @ 0x821511F8 | size: 0x54 */
void grcDirtyDisc::Draw() {
    grcDevice_BeginFrame();
    grcClear(true, 0xFF000000, true, 1.0f, 0);
    grcDevice_EndFrame(nullptr);
}
