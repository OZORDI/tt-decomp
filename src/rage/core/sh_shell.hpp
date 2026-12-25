/**
 * sh_shell.hpp — the shell of a program: the graphics setup, the state machine and the parts of a frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Class names come from the RTTI. The methods have no names in the program,
 * except GetName and onIsStateChangeOK.
 */
#pragma once

#include <cstdint>

#include "game/match/pong_context.hpp"
#include "game/network/pong_net_state_machine.hpp"
#include "rage/grmodel/grm_setup.hpp"

/** What a program tells its shell. 0x30 bytes */
struct shShellParams {
    uint32_t m_maxContexts;                // +0x00  screens on the stack at once
    const char* m_iopModuleFolder;         // +0x04  not used on this console
    const char* m_assetFolder;             // +0x08
    const char* m_name;                    // +0x0C  of the program
    float m_framelock;                     // +0x10  see shShell::m_fTargetFPS
    int32_t m_firstState;                  // +0x14  after shInit
    void (*m_callback)();                  // +0x18
    const char* m_demoText;                // +0x1C  what a demo shows when it was not paid for; null in this program
    int32_t m_maxShaderPresets;            // +0x20
    struct sysMemSimpleAllocator* m_heap;  // +0x24  a second heap, for the sounds
    int32_t m_reservedAfterHeap;           // +0x28  purpose unknown
    int32_t m_reservedAtEnd;               // +0x2C  purpose unknown
};

/** [vtable @ 0x8204E9AC] : fsmMachine */
class shShell : public fsmMachine {
public:
    enum StateIndex : int {
        kInit = 0,      // shInit
        kEnd = 1,       // shEnd: leaves the main loop
    };

    shShell() = default;                                // inlined in the original
    ~shShell() override;                                // part of 0x822BC3D8

    void Start(void* params) override;                  // [1]  @ 0x82228F30
    void Stop() override;                               // [2]  @ 0x822294B8
    void Reset() override;                              // [3]  @ 0x82229760
    void Update() override;                             // [4]  @ 0x822297D8
    bool CanEnter(int state) override;                  // [5]  @ 0x82229F40
    void ApplyTransition() override;                    // [7]  @ 0x82229648

    virtual const char* GetName() const;                // [15] @ 0x82229638

    // The parts of a frame, in the order in which they are called. "on" are the hooks for the program.
    virtual void onBeginUpdate() {}                     // [16]
    virtual void onBeforeStandaloneFrame() {}           // [17]
    virtual void BeginUpdate();                         // [18] @ 0x82229768
    virtual void UpdateContexts() { onUpdateContexts(); }   // [19] @ 0x822C1B10
    virtual void onUpdateContexts() {}                  // [20]
    virtual void EndUpdate();                           // [21] @ 0x82229938
    virtual void onBeginRender() {}                     // [22]
    virtual void BeginRender();                         // [23] @ 0x82229950  fills the lists of what to draw
    virtual void onEndRender() {}                       // [24]
    virtual void BeginDraw(bool mayClear);              // [25] @ 0x82229A58
    virtual void onDraw() {}                            // [26]
    virtual void Draw();                                // [27] @ 0x82229AF8
    virtual void onAfterDraw() {}                       // [28]
    virtual void EndDraw();                             // [29] @ 0x82229BA0
    virtual void EndFrame();                            // [30] @ 0x82229F30
    virtual void DrawBlackFrame();                      // [31] @ 0x822BD8A8  before there is anything to show
    virtual void RunReservedHook() { onReservedHook(); }  // [32] @ 0x8248EC78; no caller found, purpose unknown
    virtual void onReservedHook() {}                    // [33] purpose unknown

    /** Frames of the display for each frame of the program, 0 = as fast as possible. */
    void SetFramelock(float framelock);
    void PrintStats();
    /** Width of the picture for a height of 1. */
    float GetDisplayAspectRatio() const;                // @ 0x82228EA0

    grmSetup    m_setup;                    // +0x018
    bool        m_bRunning = false;         // +0x1E8  the program goes on
    bool        m_bUpdateEnabled = false;   // +0x1E9  g_quitRequested is looked at
    bool        m_bWidescreen = false;      // +0x1EA  draws lines instead of triangles
    bool        m_bPostRenderOn = false;    // +0x1EB  "showstats": prints the times of the frame
    bool        m_bFullscreenMode = true;   // +0x1EC  the back buffer is cleared before drawing
    bool        m_bDialogOpen = false;      // +0x1ED
    bool        m_bSystemUIOpen = false;    // +0x1EE  the console shows its own window, see XN_SYS_UI
    bool        m_bSkipRender = false;      // +0x1EF  the game is paused, for the whole frame
    int32_t     m_nPendingUpdates = 0;      // +0x1F0  how many have paused the game
    float       m_fTargetFPS = 1.0f;        // +0x1F4  see SetFramelock
    int32_t     m_firstState = kNoState;    // +0x1F8  the first state after shInit
    uint32_t    m_threadId = 0;             // +0x1FC  of the main thread
    int32_t     m_aspectMode = -1;          // +0x200  0 = 1:1, 1 = 4:3, 2 = 8:7, 3 = 16:9
    float       m_aspectScale = 1.0f;       // +0x204  stretches the picture
    float       m_fRefreshRate = 60.0f;     // +0x208  of the display
    float       m_fLastSceneTime = 0.0f;    // +0x20C  milliseconds that the main thread waited for the cloths
    bool        m_bFramePresented = true;   // +0x210  the frame was drawn by someone else
    const char* m_assetFolder = nullptr;    // +0x214
    const char* m_name = nullptr;           // +0x218
    const char* m_demoText = nullptr;       // +0x21C
    float       m_brightness = 0.0f;        // +0x220
};

/** First state. Goes on with the one that the parameters name. [vtable @ 0x820590C4] */
class shInit final : public shStateBase {
public:
    void onCreate(void* params) override;               // [7]  @ 0x82228E00
    void onDestroy() override {}                        // [8]
    void onEnterState(int previousState) override;      // [11] @ 0x82228E60
    void onExitState(int /*nextState*/) override {}     // [12]
    const char* GetName() const override { return "shInit"; }   // [13] @ 0x82228E70
    void Init() override {}                             // [14]
};

/** Last state. [vtable @ 0x8205910C] */
class shEnd final : public shStateBase {
public:
    void onCreate(void* /*params*/) override {}         // [7]
    void onDestroy() override {}                        // [8]
    void onEnterState(int previousState) override;      // [11] @ 0x82228E80
    void onExitState(int /*nextState*/) override {}     // [12]
    const char* GetName() const override { return "shEnd"; }    // [13] @ 0x82228E90
    void Init() override {}                             // [14]
};

extern bool g_quitRequested;            // @ 0x825EB9ED  the program is to end

extern uint8_t g_bInitComplete;  // @ 0x825EE296
