/**
 * screen_transition.cpp — full-screen effects that lead from one screen to the next
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * CMakeLists.txt turns contraction off for this file: the original has
 * separate multiplications and additions except where std::fma is used.
 */

#include "screen_transition.hpp"

#include <cmath>

#include "../rage/swf_internal.hpp"
#include "game/pong_scrn_trans_swipe_data.hpp"
#include "graphics/color.hpp"
#include "graphics/grc_device.hpp"
#include "graphics/grc_state.hpp"
#include "graphics/grc_texture.hpp"
#include "graphics/host_window.hpp"
#include "game/pong_post_effects.hpp"
#include "pong_render.hpp"
#include "rage/game_loop_types.h"
#include "random_order.hpp"
#include "screen_capture.hpp"

extern gameLoop* g_pShell;                  // @ 0x825EAB30
extern void* g_pDrawBucketManager;          // @ 0x826064F4  pongDrawBucketManager
extern "C" uint8_t g_pauseFlag;             // @ 0x82606670
extern uint32_t g_phFrameIndex;             // @ 0x826065DC  the frame that is being filled
extern "C" uint32_t g_phFrameCounter;       // @ 0x825C4898  the frame that is being drawn
extern int32_t g_screenWidth;               // @ 0x825C9014
extern int32_t g_screenHeight;              // @ 0x825C9018

namespace {

const float kFrameSeconds = 1.0f / 60.0f;   // @ 0x825CAF0C, a writable global in the original
const float kFreezeSeconds = 0.25f;         // @ 0x825C8080, a writable global in the original
const float kCrossFadeSeconds = 0.7f;       // @ 0x825C755C, a writable global in the original
const float kTwoPi = 6.28318548f;

/** The screen shows only the kept frame while this is off, so the scene does not have to be drawn. */
void SetSceneDrawn(bool drawn) {
    static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)->m_bEnabled = drawn;
    g_pShell->m_bFullscreenMode = drawn;
}

/** The low byte of the truncated value, as the original does it. */
uint32_t ToColorByte(float value) {
    return static_cast<uint32_t>(static_cast<int32_t>(value * 255.0f)) & 0xFF;
}

/** Nothing moves while rendering is skipped or the pause picture is up. */
bool IsHeld() {
    const pongScreenCapture* const captures = g_pScreenCaptureMgr->m_captures;
    return g_pShell->m_bSkipRender != 0 || captures[0].m_bActive || captures[1].m_bActive;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransition
// ─────────────────────────────────────────────────────────────────────────────

/** pongScrnTransition::End @ 0x82378460 | size: 0x90 */
void pongScrnTransition::End() {
    if (m_onEnd.m_kind != netCallback::kNone) {
        m_onEnd.Invoke(nullptr);
    }
    m_onEnd = netCallback();
    m_onBegin = netCallback();
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransFreezeAndFadeOut
// ─────────────────────────────────────────────────────────────────────────────

/** pongScrnTransFreezeAndFadeOut::Begin @ 0x823784F0 | size: 0x88 */
void pongScrnTransFreezeAndFadeOut::Begin() {
    Restart();
    m_duration = kFreezeSeconds;
    m_bFading = false;
    m_brightness = 1.0f;
    SetSceneDrawn(false);
}

/** pongScrnTransFreezeAndFadeOut::Update @ 0x82378578 | size: 0x98 */
void pongScrnTransFreezeAndFadeOut::Update(float seconds) {
    m_time = seconds + m_time;
    if (!m_bFading) {
        if (m_time >= m_duration) {
            m_bFading = true;
            m_time = 0.0f;
        }
        return;
    }
    m_brightness = m_fadeDuration > 0.0f ? 1.0f - m_time / m_fadeDuration : 0.0f;
    if (m_time >= m_fadeDuration) {
        m_time = 0.0f;
        m_bFinished = true;
        m_bCaptureFrame = true;
    }
}

/** pongScrnTransFreezeAndFadeOut::Draw @ 0x82378610 | size: 0x98 */
void pongScrnTransFreezeAndFadeOut::Draw() {
    const uint32_t gray = ToColorByte(m_brightness);
    uint32_t color = 0xFF000000 | gray << 16 | gray << 8 | gray;
    GetPostEffects()->DrawKeptFrame(color);
}

/** pongScrnTransFreezeAndFadeOut::End @ 0x823786A8 | size: 0x20 */
void pongScrnTransFreezeAndFadeOut::End() {
    SetSceneDrawn(true);
    pongScrnTransition::End();
}

/** pongScrnTransFreezeAndFadeOut::Reset @ 0x823786C8 | size: 0x50 */
void pongScrnTransFreezeAndFadeOut::Reset() {
    m_bFinished = false;
    m_duration = 0.5f;
    m_time = 0.0f;
    m_fadeDuration = kFreezeSeconds;
    m_unk40[0] = 0.0f;
    m_unk40[1] = 0.0f;
    m_unk40[2] = 0.0f;
    m_bFading = false;
    m_bCaptureFrame = false;
    m_brightness = 0.1f;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransFadeIn
// ─────────────────────────────────────────────────────────────────────────────

/** pongScrnTransFadeIn::Begin @ 0x82378718 | size: 0x60 */
void pongScrnTransFadeIn::Begin() {
    Restart();
    m_alpha = 1.0f;
}

/** pongScrnTransFadeIn::Update @ 0x82378778 | size: 0x60 */
void pongScrnTransFadeIn::Update(float seconds) {
    m_time = seconds + m_time;
    if (m_time >= m_duration) {
        m_time = m_duration;
        m_bFinished = true;
    }
    m_alpha = m_duration > 0.0f ? 1.0f - m_time / m_duration : 0.0f;
}

/** pongScrnTransFadeIn::Draw @ 0x823787D8 | size: 0x128 */
void pongScrnTransFadeIn::Draw() {
    hudFlashBase_76F8_g(0, 0, g_pNoneTexture);
    grcState_FlushIfNeeded();
    const grcColor32 color = {ToColorByte(m_alpha) << 24 | ToColorByte(m_color[0]) << 16 | ToColorByte(m_color[1]) << 8 |
                              ToColorByte(m_color[2])};
    grcBlit(0, 0, g_screenWidth, g_screenHeight, 0.0f, 0, 0, 0, 0, color);
}

/** pongScrnTransFadeIn::Reset @ 0x82378900 | size: 0x38 */
void pongScrnTransFadeIn::Reset() {
    m_bFinished = false;
    m_duration = 0.5f;
    m_time = 0.0f;
    m_color[0] = 0.0f;
    m_color[1] = 0.0f;
    m_color[2] = 0.0f;
    m_alpha = 1.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransFreezeAndCrossFade
// ─────────────────────────────────────────────────────────────────────────────

/** pongScrnTransFreezeAndCrossFade::Begin @ 0x82378938 | size: 0x70 */
void pongScrnTransFreezeAndCrossFade::Begin() {
    Restart();
    m_duration = kCrossFadeSeconds;
    m_alpha = 1.0f;
}

/** pongScrnTransFreezeAndCrossFade::Update @ 0x823789A8 | size: 0x70 */
void pongScrnTransFreezeAndCrossFade::Update(float seconds) {
    if (g_pauseFlag == 0) {
        m_time += seconds;
    }
    if (m_time >= m_duration) {
        m_time = m_duration;
        m_bFinished = true;
    }
    m_alpha = m_duration > 0.0f ? 1.0f - m_time / m_duration : 0.0f;
}

/** pongScrnTransFreezeAndCrossFade::Draw @ 0x82378A18 | size: 0x60 */
void pongScrnTransFreezeAndCrossFade::Draw() {
    uint32_t color = ToColorByte(m_alpha) << 24 | 0x00FFFFFF;
    GetPostEffects()->DrawKeptFrame(color);
}

/** pongScrnTransFreezeAndCrossFade::End @ 0x82378A78 | size: 0x8 */
void pongScrnTransFreezeAndCrossFade::End() {
    pongScrnTransition::End();
}

/** pongScrnTransFreezeAndCrossFade::Reset @ 0x82378A80 | size: 0x30 */
void pongScrnTransFreezeAndCrossFade::Reset() {
    m_bFinished = false;
    m_duration = 0.5f;
    m_time = 0.0f;
    m_unk30 = 1.0f;
    m_alpha = 0.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransSwipe
// ─────────────────────────────────────────────────────────────────────────────

/** pongScrnTransSwipe::Begin @ 0x82378AB0 | size: 0x120 */
void pongScrnTransSwipe::Begin() {
    const int patternCount = static_cast<int>(SWIPE_PATTERN_COUNT);
    Restart();
    if (m_bCyclePatterns) {
        ++m_pattern;
        if (m_pattern >= patternCount) {
            m_pattern = 0;
        }
    } else {
        const int kRandomRange = 0x800000;
        const float random = static_cast<float>(NextRandom() & (kRandomRange - 1));
        m_pattern = static_cast<int32_t>(random * (static_cast<float>(patternCount) / kRandomRange));
    }
    const SwipePattern& pattern = g_swipePatterns[m_pattern];
    m_duration = pattern.m_duration;
    if (pattern.m_pause) {
        SetSceneDrawn(false);
    }
}

/** pongScrnTransSwipe::Update @ 0x82378BD0 | size: 0x50 */
void pongScrnTransSwipe::Update(float seconds) {
    m_time = seconds + m_time;
    if (m_time >= m_duration) {
        m_time = m_duration;
        m_bFinished = true;
    }
    m_progress = m_duration > 0.0f ? m_time / m_duration : 0.0f;
}

/** pongScrnTransSwipe::Draw @ 0x82378C20 | size: 0x178 */
void pongScrnTransSwipe::Draw() {
    const SwipePattern& pattern = g_swipePatterns[m_pattern];
    const float progress = pattern.m_reverse ? 1.0f - m_progress : m_progress;

    float offset[2];
    float size[2];
    for (int i = 0; i < 2; ++i) {
        offset[i] = pattern.m_offsetDelta[i] * progress;
        const float endSize = pattern.m_sizeDelta[i] + 1.0f;
        size[i] = (endSize - 1.0f) * progress + 1.0f;
    }

    float color[4];
    for (int i = 0; i < 4; ++i) {
        color[i] = std::fma(pattern.m_endColor[i] - pattern.m_startColor[i], progress, pattern.m_startColor[i]);
    }
    uint32_t packedColor;
    GetPostEffects()->DrawMovingFrame(offset, size, pattern.m_rotationScale * kTwoPi * progress, pattern.m_reverse,
                                      *util_PackColorRGBA(&packedColor, color));
}

/** pongScrnTransSwipe::End @ 0x82378D98 | size: 0x48 */
void pongScrnTransSwipe::End() {
    if (g_swipePatterns[m_pattern].m_pause) {
        SetSceneDrawn(true);
    }
    pongScrnTransition::End();
}

/** pongScrnTransSwipe::Reset @ 0x82378DE0 | size: 0x38 */
void pongScrnTransSwipe::Reset() {
    m_bFinished = false;
    m_pattern = 0;
    m_duration = 0.5f;
    m_time = 0.0f;
    m_progress = 0.0f;
    m_bCyclePatterns = true;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransitionMgr
// ─────────────────────────────────────────────────────────────────────────────

/** pongScrnTransitionMgr::Create @ 0x822BF9B0 | size: 0x114 */
void pongScrnTransitionMgr::Create() {
    g_pScreenTransitions = new pongScrnTransitionMgr;
}

/** pongScrnTransitionMgr::Init @ 0x82378E18 | size: 0x2F0 */
void pongScrnTransitionMgr::Init() {
    m_pTransitions[TRANSITION_FREEZE_AND_FADE_OUT] = new pongScrnTransFreezeAndFadeOut;
    m_pTransitions[TRANSITION_FADE_IN] = new pongScrnTransFadeIn;
    m_pTransitions[TRANSITION_FREEZE_AND_CROSS_FADE] = new pongScrnTransFreezeAndCrossFade;
    m_pTransitions[TRANSITION_SWIPE] = new pongScrnTransSwipe;
    for (pongScrnTransition* transition : m_pTransitions) {
        transition->Init();
    }
    m_current = TRANSITION_NONE;
    SetNext(TRANSITION_NONE, netCallback(), netCallback());
    m_bIsPending = false;
    m_bWaitsForCapture[0] = false;
    m_bWaitsForCapture[1] = false;
}

/** pongScrnTransitionMgr::Update @ 0x82379108 | size: 0x188 */
void pongScrnTransitionMgr::Update() {
    if (m_current == TRANSITION_NONE || IsHeld() || m_bWaitsForCapture[g_phFrameIndex]) {
        return;
    }
    m_pTransitions[m_current]->m_bCaptureFrame = false;
    if (m_pTransitions[m_current]->m_bFinished) {
        SetNext(TRANSITION_NONE, netCallback(), netCallback());
    } else {
        m_pTransitions[m_current]->Update(kFrameSeconds);
    }
}

/** pongScrnTransitionMgr::ApplyNext @ 0x82379290 | size: 0x190 */
void pongScrnTransitionMgr::ApplyNext() {
    hostWindow_Clear();
    if (!m_bIsPending) {
        return;
    }
    if (m_current != TRANSITION_NONE) {
        m_pTransitions[m_current]->End();
    }
    m_current = m_next;
    if (m_current != TRANSITION_NONE) {
        pongScrnTransition* const transition = m_pTransitions[m_current];
        transition->m_onBegin = m_onBegin;
        transition->m_onEnd = m_onEnd;
        transition->Begin();
    }
    SetNext(TRANSITION_NONE, netCallback(), netCallback());
    m_bIsPending = false;
}

/** pongScrnTransitionMgr::Draw @ 0x82379420 | size: 0x98 */
void pongScrnTransitionMgr::Draw() {
    if (m_bWaitsForCapture[g_phFrameCounter]) {
        m_bWaitsForCapture[g_phFrameCounter] = false;
    }
    if (m_current != TRANSITION_NONE && !IsHeld()) {
        m_pTransitions[m_current]->Draw();
    }
}

/** pongScrnTransitionMgr::Start @ 0x823794B8 | size: 0xD8 */
void pongScrnTransitionMgr::Start(Transition transition, bool capture, netCallback onBegin, netCallback onEnd,
                                  bool always) {
    SetNext(transition, onBegin, onEnd);
    if (!capture || transition == TRANSITION_NONE) {
        return;
    }
    if (always || !g_pScreenCaptureMgr->m_captures[1].m_bActive) {
        RequestFrameCapture();
        m_bWaitsForCapture[g_phFrameIndex] = true;
    }
}
