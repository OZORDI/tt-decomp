/**
 * sh_shell.cpp — the shell of a program: start, end and the parts of a frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "sh_shell.hpp"

#include <cmath>
#include <cstring>

#include "crt/crt_internal.h"
#include "demo_check.hpp"
#include "game/camera/camera_viewport.hpp"
#include "game/pong_post_effects.hpp"
#include "game/screen_capture.hpp"
#include "graphics/d3d_device.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_font.hpp"
#include "graphics/grc_state.hpp"
#include "physics/ph_material_mgr.hpp"
#include "platform/host_display.hpp"
#include "rage/at_singleton.hpp"
#include "rage/data/at_string_map.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/io_pad.hpp"
#include "rage/par_manager.hpp"
#include "rage/sys_param.hpp"
#include "rage/time_base.h"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, prints in a debug build
extern uint8_t g_bInitComplete;                 // @ 0x825EE296
extern void* g_threadpool_head;                 // @ 0x825EBCBC  first of the listed string maps
extern void* g_pHudOverlay;                     // @ 0x825EBAA0  the current cameraViewport
}
extern sysParam PARAM_nographics;               // @ 0x825CA8B8

static sysParam s_widthOption("width");         // @ 0x825CB6F8
static sysParam s_heightOption("height");       // @ 0x825CB70C
static sysParam s_showStatsOption("showstats"); // @ 0x825CB720

bool g_quitRequested = false;                   // @ 0x825EB9ED

static uint64_t s_renderStart = 0;              // @ 0x82619BB0
static int32_t s_reservedAtStart = 0;           // @ 0x825EB188  only set, by Start; purpose unknown
static float s_renderTime = 0.0f;               // @ 0x8260655C  milliseconds that BeginRender took

struct AspectMode {
    int32_t     m_mode;
    const char* m_pName;
    float       m_ratio;
};
/** @ 0x825CB75C */
static const AspectMode s_modes[] = {
    {0, "1:1", 1.0f},
    {1, "4:3", 1.3333334f},
    {2, "8:7", 1.1428572f},
    {3, "16:9", 1.7777778f},
};

/** The aspect mode for an aspect ratio, or -1. Inlined in shShell::Start. */
static int FindAspectMode(float aspectRatio) {
    for (const AspectMode& mode : s_modes) {
        if (std::fabs(aspectRatio - mode.m_ratio) < 0.001f) {
            return mode.m_mode;
        }
    }
    return -1;
}

/** shShell::GetDisplayAspectRatio @ 0x82228EA0 | size: 0x90 */
float shShell::GetDisplayAspectRatio() const {
    for (const AspectMode& mode : s_modes) {
        if (mode.m_mode == m_aspectMode) {
            return hostDisplay_GetAspectRatio(m_aspectScale * mode.m_ratio);
        }
    }
    // The original divides the int at 0x825C9014 (1 in the image) by itself here.
    return m_aspectScale;
}

static bool IsWideScreen() {
    XVideoMode mode;
    XGetVideoMode(&mode);
    return mode.m_isWideScreen != 0;
}

static float GetRefreshRate() {
    XVideoMode mode;
    XGetVideoMode(&mode);
    return mode.m_refreshRate;
}

shShell::~shShell() = default;

// ─────────────────────────────────────────────────────────────────────────────
// Start and end
// ─────────────────────────────────────────────────────────────────────────────

/** Inlined in Start. */
void shShell::SetFramelock(float framelock) {
    if (framelock < 0.0f || framelock > 255.0f) {
        rage_DebugLog("Attempting to set invalid framelock value (%f), defaulting to 1.", framelock);
        framelock = 1.0f;
    }
    m_fTargetFPS = framelock;
    rage_SetRenderMode(static_cast<int32_t>(framelock), true);
}

/** Inlined in Start. Returns the refresh rate of the display. */
static float ChooseDisplaySize() {
    int width = 1280;
    int height = 720;
    s_widthOption.Get(width);
    s_heightOption.Get(height);
    g_screenWidth = width;
    g_screenHeight = height;
    return static_cast<float>(static_cast<int>(GetRefreshRate() + 0.5f));
}

/** Inlined in Start. */
static void SetUpDisplay(grmSetup& setup) {
    setup.BeginGfx(true);
    setup.CreateDefaultFactories();
    if (!IsWideScreen()) {
        grcDevice_SetNotWidescreen();
    }
}

/** What grcDevice_BeginFrame does. The original has it expanded three times in DrawDemoText. */
static void BeginTextFrame() {
    g_pVertexDeclaration = nullptr;
    D3DDevice_SetRenderTarget(g_pD3DDevice, 0, g_pBackBufferSurface);
    D3DDevice_SetDepthStencilSurface(g_pD3DDevice, g_pDepthBufferSurface);
    grcState_Reset();
}

/** DrawDemoText @ 0x82228C68 | size: 0x198 — what is on the screen of a demo without its memory card. */
static void DrawDemoText(const char* text) {
    const uint32_t black = 0xFF000000;
    rage_DebugLog(text);
    for (int i = 0; i < 2; ++i) {
        grcDevice_BeginFrame();
        grcClear(true, black, true, 1.0f, 0);
        grcDevice_EndFrame(nullptr);
    }
    for (int i = 0; i < 2; ++i) {
        BeginTextFrame();
        grcClear(true, black, true, 1.0f, 0);
        char copy[0x100];
        rage_snprintf(copy, sizeof(copy), "%s", text);
        g_pGrcFont->Draw(60.0f, 300.0f, 0.0f, g_pGrcFont->m_color, 1.0f, 1.0f, copy);
        grcDevice_EndFrame(nullptr);
    }
    BeginTextFrame();
}

/** shShell::Start @ 0x82228F30 | size: 0x588 */
void shShell::Start(void* argument) {
    const shShellParams& params = *static_cast<const shShellParams*>(argument);
    m_threadId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetCurrentThreadId()));
    m_name = params.m_name;
    m_assetFolder = params.m_assetFolder;
    m_setup.Init(m_assetFolder, m_name);
    SetFramelock(params.m_framelock);

    g_parManager = new rage::parManager;
    g_parManager->RegisterFileTypes();

    m_fRefreshRate = ChooseDisplaySize();
    SetUpDisplay(m_setup);
    s_reservedAtStart = 0;
    grmShaderPreset::Allocate(static_cast<uint32_t>(params.m_maxShaderPresets));
    g_renderContext = new pongPostEffects;
    if (s_showStatsOption.IsSet()) {
        m_bPostRenderOn = true;
    }

    if (fiStream* const stream = fiStream_OpenAll(&g_assetManager, "scenegraph", "xml", 1, true)) {
        fiStream_Close(stream);
    } else {
        rage_DebugLog("is SysTrayRfs running?  (can't find scenegraph.xml)");
    }

    m_aspectMode = FindAspectMode(IsWideScreen() ? 16.0f / 9.0f : 4.0f / 3.0f);
    DrawBlackFrame();
    g_bInitComplete = 1;
    rage::phMaterialMgrImpl::Create();
    if (params.m_demoText != nullptr) {
        m_demoText = params.m_demoText;
        g_onUnauthorizedDemo = DrawDemoText;
        CheckDemoAuthorization(m_demoText, "root.sys");
    }
    g_pCtxManager = new atSingleton<ctxManager>(static_cast<int32_t>(params.m_maxContexts));

    fsmMachine::Start(argument);
    if (IsValidState(params.m_firstState)) {
        m_firstState = params.m_firstState;
    }
}

/** shShell::Stop @ 0x822294B8 | size: 0x180 */
void shShell::Stop() {
    g_pMaterialMgr->Destroy();
    grmShaderPreset::Release();
    fsmMachine::Stop();
    delete GetContextManager();
    g_pCtxManager = nullptr;
    m_setup.DestroyDefaultFactories();
    if (PARAM_nographics.IsSet()) {
        grcDevice_shutdownAlt();
    } else {
        grcDevice_shutdown();
    }
    delete g_parManager;
    g_parManager = nullptr;
    for (auto* map = static_cast<atListedStringMap*>(g_threadpool_head); map != nullptr; map = map->m_pNext) {
        map->Clear();
    }
}

/** shShell::Reset @ 0x82229760 | size: 0x8 */
void shShell::Reset() {
    fsmMachine::Reset();
}

/** shShell::GetName @ 0x82229638 | size: 0xC */
const char* shShell::GetName() const {
    return "shShell";
}

// ─────────────────────────────────────────────────────────────────────────────
// States
// ─────────────────────────────────────────────────────────────────────────────

/** shShell::CanEnter @ 0x82229F40 | size: 0x80 */
bool shShell::CanEnter(int state) {
    return state > kNoState && state < m_stateCount &&
           (state == kEnd || m_currentState == kInit || onIsStateChangeOK(state));
}

/** shShell::ApplyTransition @ 0x82229648 | size: 0x118 — a state may ask for the next one when it is entered. */
void shShell::ApplyTransition() {
    constexpr int kMaxTransitions = 20;
    for (int i = 0; i < kMaxTransitions && m_requestedState != kNoState; ++i) {
        OnTransition();
        const int previousState = m_currentState;
        m_pStates[previousState]->Exit(m_requestedState);
        m_currentState = m_requestedState;
        m_requestedState = kNoState;
        m_pStates[m_currentState]->Enter(previousState);
        rage_DebugLog("__shShell__ entered state: %s", GetStateName(m_currentState));
    }
}

/** shInit::onCreate @ 0x82228E00 | size: 0x60 */
void shInit::onCreate(void* params) {
    shShell* const shell = static_cast<shShell*>(m_pMachine);
    const int firstState = static_cast<const shShellParams*>(params)->m_firstState;
    if (shell->IsValidState(firstState)) {
        shell->m_firstState = firstState;
    }
}

/** shInit::onEnterState @ 0x82228E60 | size: 0x10 */
void shInit::onEnterState(int /*previousState*/) {
    shShell* const shell = static_cast<shShell*>(m_pMachine);
    shell->SetNextState(shell->m_firstState);
}

/** shEnd::onEnterState @ 0x82228E80 | size: 0x10 */
void shEnd::onEnterState(int /*previousState*/) {
    static_cast<shShell*>(m_pMachine)->m_bRunning = false;
}

// ─────────────────────────────────────────────────────────────────────────────
// Parts of a frame
// ─────────────────────────────────────────────────────────────────────────────

/** shShell::BeginUpdate @ 0x82229768 | size: 0x70 */
void shShell::BeginUpdate() {
    m_bSkipRender = m_nPendingUpdates > 0;
    m_setup.BeginUpdate();
    rage::ioPad::UpdateAll();
    onBeginUpdate();
}

/** shShell::Update @ 0x822297D8 | size: 0x160 */
void shShell::Update() {
    ApplyTransition();
    OnBeforeUpdate();
    UpdateContexts();
    GetContextManager()->UpdateAll();
    m_pStates[m_currentState]->Update();
    OnAfterUpdate();
    if (m_bUpdateEnabled) {
        const bool quits = g_quitRequested;
        g_quitRequested = false;
        if (quits) {
            SetNextState(kEnd);
        }
    }
}

/** shShell::EndUpdate @ 0x82229938 | size: 0x14 */
void shShell::EndUpdate() {
    m_setup.EndUpdate();
}

/** shShell::BeginRender @ 0x82229950 | size: 0x104 */
void shShell::BeginRender() {
    s_renderStart = ReadTimeBase();
    onBeginRender();
    GetContextManager()->DrawContexts();
    onEndRender();
    s_renderTime = static_cast<float>(ReadTimeBase() - s_renderStart) * TIME_BASE_MILLISECONDS;
}

/** shShell::BeginDraw @ 0x82229A58 | size: 0xA0 */
void shShell::BeginDraw(bool mayClear) {
    m_setup.BeginDraw(mayClear && m_bFullscreenMode);
    const float guardBand = 1.5f;       // @ 0x825C9C8C
    uint32_t value;
    std::memcpy(&value, &guardBand, sizeof(value));
    g_pD3DDevice->SetRenderState(D3DRS_GUARDBAND_X, value);
    g_pD3DDevice->SetRenderState(D3DRS_GUARDBAND_Y, value);
}

/** shShell::Draw @ 0x82229AF8 | size: 0xA8 */
void shShell::Draw() {
    const int32_t fillMode = m_bWidescreen ? 1 : 2;
    g_grcDefaultState[grcsFillMode] = fillMode;
    grcSetState(grcsFillMode, fillMode);
    onDraw();
    onAfterDraw();
}

/** Inlined in EndDraw. */
void shShell::PrintStats() {
    const float drawTime = m_setup.m_drawTime;
    const float frameTime = m_setup.m_frameTime;
    const float gpuTime = m_setup.m_gpuTime;
    const float updateTime = m_setup.m_updateTime + s_renderTime - m_fLastSceneTime;
    char text[0x80];
    rage_snprintf(text, sizeof(text), "CPU UP=%6.2f CTH=%6.2f DRAW=%6.2f TOT=%6.2f GPU=%6.2f FPS=%6.2f", updateTime,
                  m_fLastSceneTime, drawTime, frameTime, gpuTime, 1000.0f / frameTime);
    const auto* const viewport = static_cast<const cameraViewport*>(g_pHudOverlay);
    if (viewport == nullptr) {
        return;
    }
    const int right = static_cast<int>(static_cast<float>(viewport->m_width) * viewport->m_window.m_width);
    const int bottom = static_cast<int>(static_cast<float>(viewport->m_height) * viewport->m_window.m_height);

    const bool depthTest = g_grcState[grcsDepthTest] != 0;
    grcSetState(grcsDepthTest, 0);
    grcFont* const font = g_pGrcFont;
    const float scale = font->m_scale;
    float linesFromBottom = 10.0f;      // @ 0x825C8A50
    if (!IsWideScreen()) {
        font->m_scale = scale * 2.0f;
        linesFromBottom = 5.0f;
    }

    // Red, green or purple for the part that makes the frame too long.
    const float limit = 1000.0f / GetRefreshRate();
    const float totalUpdateTime = updateTime + m_fLastSceneTime;
    if (frameTime - 0.01f > limit) {
        if (gpuTime > limit && gpuTime > totalUpdateTime) {
            font->m_color = 0xFFE04040;
        } else if (totalUpdateTime > drawTime && totalUpdateTime > limit) {
            font->m_color = 0xFF64E040;
        } else if (drawTime > limit) {
            font->m_color = 0xFFC85AC8;
        }
    }
    const int charWidth = static_cast<int>(static_cast<float>(font->m_charWidth) * font->m_scale);
    const int charHeight = static_cast<int>(static_cast<float>(font->m_charHeight) * font->m_scale);
    const uint32_t space = static_cast<uint32_t>(right - static_cast<int>(std::strlen(text)) * charWidth);
    font->Draw(static_cast<float>(space) * 0.5f,
               static_cast<float>(bottom) - static_cast<float>(charHeight) * linesFromBottom, 0.0f, font->m_color,
               1.0f, 1.0f, text);
    grcSetState(grcsDepthTest, depthTest);
    font->m_scale = scale;
    font->m_color = 0xFFD2D2D2;
}

/** shShell::EndDraw @ 0x82229BA0 | size: 0x38C */
void shShell::EndDraw() {
    if (m_bPostRenderOn) {
        PrintStats();
    }
    m_setup.EndDraw();
}

/** shShell::EndFrame @ 0x82229F30 | size: 0xC */
void shShell::EndFrame() {
    m_bFramePresented = false;
}

/** shShell::DrawBlackFrame @ 0x822BD8A8 | size: 0xA0 */
void shShell::DrawBlackFrame() {
    onBeforeStandaloneFrame();
    BeginDraw(true);
    grcClear(true, 0xFF000000, true, 1.0f, 0);
    EndDraw();
    EndFrame();
}
