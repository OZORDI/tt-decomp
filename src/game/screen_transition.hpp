/**
 * screen_transition.hpp — full-screen effects that lead from one screen to the next
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names are from RTTI, except for the manager's, which has none.
 */
#pragma once

#include <cstdint>

#include "rage/net_callback.hpp"

/** Abstract base class. 0x30 bytes in the original. */
class pongScrnTransition {
public:
    virtual void Init() { Reset(); }        // [0] @ 0x82378450
    virtual void Shutdown() { Reset(); }    // [1] @ 0x82378450, the same code
    virtual void Begin() = 0;               // [2]
    virtual void Update(float seconds) = 0; // [3]
    virtual void Draw() = 0;                // [4]
    virtual void End();                     // [5] @ 0x82378460
    virtual void Reset() = 0;               // [6]

    float m_duration = 0.33f;       // +0x04  the default is a writable global @ 0x825C76F4
    float m_time = 0.0f;            // +0x08
    bool m_bFinished = false;       // +0x0C
    bool m_bCaptureFrame;           // +0x0D  set when the picture stops being needed; the camera starts anew then
    netCallback m_onBegin;          // +0x10
    netCallback m_onEnd;            // +0x20

protected:
    /** What every Begin starts with. */
    void Restart() {
        if (m_onBegin.m_kind != netCallback::kNone) {
            m_onBegin.Invoke(nullptr);
        }
        m_time = 0.0f;
        m_bFinished = false;
    }
};

/** Shows the last frame for a while, then lets it go dark.  [vtable @ 0x8206A178], 0x60 bytes */
class pongScrnTransFreezeAndFadeOut : public pongScrnTransition {
public:
    void Begin() override;                  // [2] @ 0x823784F0
    void Update(float seconds) override;    // [3] @ 0x82378578
    void Draw() override;                   // [4] @ 0x82378610
    void End() override;                    // [5] @ 0x823786A8
    void Reset() override;                  // [6] @ 0x823786C8

    float m_fadeDuration = 0.33f;   // +0x30  m_duration is the time before the fade
    alignas(16) float m_unusedColor[3] = {};  // +0x40  a colour that Draw does not use
    alignas(16) float m_brightness = 0.1f;  // +0x50
    bool m_bFading = false;         // +0x54
};

/** Covers the screen with a colour that disappears.  [vtable @ 0x8206A19C], 0x50 bytes */
class pongScrnTransFadeIn : public pongScrnTransition {
public:
    void Begin() override;                  // [2] @ 0x82378718
    void Update(float seconds) override;    // [3] @ 0x82378778
    void Draw() override;                   // [4] @ 0x823787D8
    void Reset() override;                  // [6] @ 0x82378900

    alignas(16) float m_color[3] = {};      // +0x30  red, green, blue
    alignas(16) float m_alpha = 0.66f;      // +0x40
};

/** The last frame disappears and shows the new one.  [vtable @ 0x8206A1C0], 0x38 bytes */
class pongScrnTransFreezeAndCrossFade : public pongScrnTransition {
public:
    void Begin() override;                  // [2] @ 0x82378938
    void Update(float seconds) override;    // [3] @ 0x823789A8
    void Draw() override;                   // [4] @ 0x82378A18
    void End() override;                    // [5] @ 0x82378A78
    void Reset() override;                  // [6] @ 0x82378A80

    float m_reservedBeforeAlpha = 1.0f;  // +0x30  purpose unknown
    float m_alpha = 1.0f;           // +0x34
};

/** The last frame moves or shrinks away in one of 17 ways.  [vtable @ 0x8206A1E4], 0x3C bytes */
class pongScrnTransSwipe : public pongScrnTransition {
public:
    void Begin() override;                  // [2] @ 0x82378AB0
    void Update(float seconds) override;    // [3] @ 0x82378BD0
    void Draw() override;                   // [4] @ 0x82378C20
    void End() override;                    // [5] @ 0x82378D98
    void Reset() override;                  // [6] @ 0x82378DE0

    float m_progress;               // +0x30
    int32_t m_pattern;              // +0x34  index into g_swipePatterns
    bool m_bCyclePatterns = false;  // +0x38  otherwise a random one
};

/** Owns the transitions, at most one of which runs. 0x40 bytes, object at *0x8271A320. */
class pongScrnTransitionMgr {
public:
    enum Transition : int32_t {
        TRANSITION_NONE = -1,
        TRANSITION_FREEZE_AND_FADE_OUT = 0,
        TRANSITION_FADE_IN = 1,
        TRANSITION_FREEZE_AND_CROSS_FADE = 2,
        TRANSITION_SWIPE = 3,
        TRANSITION_COUNT = 4,
    };

    ~pongScrnTransitionMgr();       // expanded inline in the original

    static void Create();           // @ 0x822BF9B0
    void Init();                    // @ 0x82378E18

    /**
     * Orders the next transition. With `capture` the current picture is kept for it, unless the
     * screen of a pause menu goes away or `always` is set. @ 0x823794B8
     */
    void Start(Transition transition, bool capture, netCallback onBegin = netCallback(),
               netCallback onEnd = netCallback(), bool always = false);

    void Update();                  // @ 0x82379108
    void Draw();                    // @ 0x82379420
    /** Makes the ordered transition the current one, between two frames. @ 0x82379290 */
    void ApplyNext() __asm__("_pongScrnTransMgr_StartNext");

    /** Takes the order back. Expanded inline in the original. */
    void CancelNext() { SetNext(TRANSITION_NONE, netCallback(), netCallback()); }

    bool IsRunning() const { return m_current != TRANSITION_NONE || m_next != TRANSITION_NONE; }

    pongScrnTransition* m_pTransitions[TRANSITION_COUNT] = {};  // +0x00
    int32_t m_current = TRANSITION_NONE;    // +0x10
    int32_t m_next = TRANSITION_NONE;       // +0x14
    netCallback m_onBegin;                  // +0x18  of the next one
    netCallback m_onEnd;                    // +0x28
    bool m_bIsPending = false;              // +0x38  m_next is valid, also if it is TRANSITION_NONE
    alignas(4) bool m_bWaitsForCapture[2] = {};    // +0x3C  for each of the frames that are drawn in parallel

private:
    void SetNext(Transition transition, const netCallback& onBegin, const netCallback& onEnd) {
        m_next = transition;
        m_onBegin = onBegin;
        m_onEnd = onEnd;
        m_bIsPending = true;
    }
};

extern pongScrnTransitionMgr* g_pScreenTransitions;     // @ 0x8271A320
