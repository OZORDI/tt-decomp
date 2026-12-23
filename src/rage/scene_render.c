/**
 * rage/scene_render.c — RAGE scene render entry points
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Covers the two functions that form the top of the rendering call chain,
 * from the game loop's Render phase down to the first GPU draw call:
 *
 *   rage_render_default_08D8  @ 0x822C08D8 (576 bytes)
 *     — THE FIRST DRAW CALL.  Builds the per-frame clear-flags word,
 *       updates the render-command ring buffer, updates the movies
 *       and grcDevice::clear, then polls input and invokes the page manager.
 *
 *   rage_render_scene_0B18    @ 0x822C0B18 (304 bytes)
 *     — Scene render controller.  Wraps rage_render_default_08D8 with an
 *       optional pg profiling pass and a post-render stream flush.
 *
 * Ring-buffer layout (per-frame, double-buffered):
 *   g_renderCmdRingBufPtr points to a flat array of uint32_t.
 *   The slot for a given frame is at (frameWriteIdx + 24) * 4 bytes.
 *   g_renderCmdRingCounter wraps at 2 (tracks which of two slots is live).
 *
 * The gameLoop render flags accessed here (m_bClearColor/Depth/Stencil at
 * +0x240-0x242) extend beyond the struct documented in render_loop.c and
 * are populated once per frame by the game-state machine before this
 * function is called.
 */

#include "rage/rage_system.hpp"
#include <stdint.h>
#include "rage/grc_setup_types.h"  /* __mftb() */

/* ── Forward declarations ─────────────────────────────────────────────────── */

/* Movies behind the menus: pongMovieMgr::Update @ 0x82305E78 */
extern void    pongMovieMgr_Update(void* pMovies) __asm__("__ZN12pongMovieMgr6UpdateEv");

/* pongScrnTransitionMgr::ApplyNext @ 0x82379290 */
extern void    grcDevice_clear(void* pDevice);

/* gdGameData::IsOnlineMatch @ 0x821C9D68 */
extern uint8_t io_Input_poll_9D68(const void* pGameData);

/* Page manager — per-frame completion handler @ 0x823CEDE0 */
extern void    pgRenderThread_completeFrame(void* pPageObj, char flag);

/* Assert / debug log — no-op in release @ 0x8240E6D0 */
extern void    rage_DebugLog(const char* msg, ...);

/* pgStreamer — cancel/start profiling bracket @ 0x8242C3B8
 * mode=0: start, mode=-1: cancel */
extern void    pgStreamer_cancelBracket(void* pPgObj, int32_t mode);

/* pgStreamer — signal render event @ 0x82566C40
 * Calls NtSetEvent to wake the streaming thread. */
extern void    pgStreamer_signalEvent(void* pStream);

/* gameLoop struct defined in render_loop.c / rage_system.hpp */
#include "rage/game_loop_types.h"

/* ── Globals ──────────────────────────────────────────────────────────────── */

/*
 * g_pShell — pointer to the current gameLoop singleton.
 * lwz r3, -21712(lis(-32161)) = *(0x825EAB30)
 */
extern gameLoop* g_pShell;                   /* @ 0x825EAB30 */

/*
 * g_phFrameIndex — physics/render frame parity index (0 or 1).
 * SDA+26076 = 0x826065DC.  Shared with physics frame-buffer indexing.
 */
extern uint32_t g_phFrameIndex;              /* @ 0x826065DC */

/*
 * g_phFrameCounter — secondary frame parity counter.
 * lis(-32164)+18584 = 0x825C4898.
 */
extern uint32_t g_phFrameCounter;            /* @ 0x825C4898 */

/*
 * g_renderCmdRingCounter — live render-command ring slot (wraps at 2).
 * SDA+26348 = 0x826066EC.
 */
extern uint32_t g_renderCmdRingCounter;      /* @ 0x826066EC */

/*
 * g_renderCmdRingCounterSaved — snapshot of g_renderCmdRingCounter taken
 * each frame before incrementing.  SDA+26344 = 0x826066E8.
 */
extern uint32_t g_renderCmdRingCounterSaved; /* @ 0x826066E8 */

/*
 * g_renderCmdRingBufPtr — pointer to the render-command ring buffer array.
 * SDA+25844 = 0x826064F4.
 */
extern uint32_t* g_renderCmdRingBufPtr;      /* @ 0x826064F4 */

/*
 * g_renderClearRingIdx — running modulo index into the clear-command ring.
 * SDA+25416 = 0x82606348.
 */
extern uint32_t g_renderClearRingIdx;        /* @ 0x82606348 */

/*
 * g_renderClearRingSaved — snapshot of g_renderClearRingIdx.
 * SDA+25420 = 0x8260634C.
 */
extern uint32_t g_renderClearRingSaved;      /* @ 0x8260634C */

/*
 * g_renderClearRingDivisor — modulo divisor for g_renderClearRingIdx.
 * @ 0x825C9A6C.
 */
extern uint32_t g_renderClearRingDivisor;    /* @ 0x825C9A6C */

/*
 * g_renderCmdBufBase — base pointer to the GPU command buffer.
 * The clear-flag bytes for this frame are stored at byte offsets
 * 0x189C0 (stencil flag) and 0x189C1 (stencil availability).
 * SDA+25468 = 0x8260637C.
 */
extern uint8_t* g_renderCmdBufBase;          /* @ 0x8260637C */

/*
 * g_pRenderSetupObj — render-state object; vtable slot 32 sets up the
 * clear colour prior to grcDevice::clear.
 * SDA+25648 = 0x82606430.
 */
extern void*    g_pRenderSetupObj;           /* @ 0x82606430 */

/*
 * g_pMovieMgr — the movies behind the menus, see ui/movies.hpp.
 * @ 0x8271A81C.
 */
extern void*    g_pMovieMgr;     /* @ 0x8271A81C */

/*
 * g_pScreenTransitions — starts and ends the full-screen effects between two frames.
 * @ 0x8271A320.
 */
extern void*    g_pScreenTransitions;        /* @ 0x8271A320 */

/*
 * g_pStencilMgrObj — stencil manager; vtable slot 34 returns a bool
 * indicating stencil-buffer availability for the current frame.
 * SDA+25968 = 0x82606570.
 */
extern void*    g_pStencilMgrObj;            /* @ 0x82606570 */

/*
 * g_pSecondaryDevice — secondary device pointer guarding the input-poll
 * and pgRenderThread_completeFrame path.  NULL means skip that path entirely.
 * @ 0x8271A328.
 */
extern void*    g_pSecondaryDevice;          /* @ 0x8271A328 */

/* Input system singleton pointer @ 0x825EAB28 */
extern void*    g_pGameData;                 /* @ 0x825EAB28 */

/*
 * g_frameRenderCounter — monotonically increasing render-frame counter.
 * Incremented at the end of each rage_render_default call.
 * SDA+26080 = 0x826065E0.
 */
extern uint32_t g_frameRenderCounter;        /* @ 0x826065E0 */

/*
 * g_bProfilingActive — per-render-pass profiling gate byte.
 * Set before entering rage_render_scene; cleared after rage_render_default.
 * lis(-32164)+16639 = 0x825C40FF.
 */
extern uint8_t  g_bProfilingActive;          /* @ 0x825C40FF */

/* Debug/profiling log strings (no-op in release) */
extern const char k_sceneRenderErr[];        /* "onsumed!" @ 0x82059530 */
extern const char k_sceneRenderTimingFmt[];  /* "f, z:%f"  @ 0x82059564 */

/* Ticks-to-seconds conversion constants for profiling timing */
extern const float g_renderTicksToSecondsA; /* @ 0x8202D9A4 */
extern const float g_renderTicksToSecondsB; /* @ 0x82030000 */


/* ═══════════════════════════════════════════════════════════════════════════
 * rage_render_default  @ 0x822C08D8 | size: 0x240 (576 bytes)
 *
 * THE FIRST DRAW CALL — invoked from gameLoop_Render via the hsmContext
 * state-machine dispatch on every rendered frame.
 *
 * 1. Build clear-flags from the gameLoop singleton's per-frame booleans:
 *      bit 0 = m_bClearStencil (+0x242)
 *      bit 1 = m_bClearColor   (+0x240)
 *      bit 2 = m_bClearDepth   (+0x241)
 *
 * 2. Frame ring-buffer update (double-buffered GPU synchronisation):
 *    a. Snapshot & increment g_renderCmdRingCounter (wraps at 2).
 *    b. Ring slot = (g_phFrameIndex + 24) * 4; write clearFlags there.
 *    c. Toggle g_phFrameIndex and g_phFrameCounter (0 -> 1 -> 0 ...).
 *
 * 3. Clear-ring counter: increment g_renderClearRingIdx modulo divisor.
 *
 * 4. If m_bClearColor: call vtable slot 32 on g_pRenderSetupObj to set
 *    the GPU clear colour.
 *
 * 5. If m_bClearColor || m_bClearStencil: call pongMovieMgr::Update.
 *
 * 6. Always call grcDevice::clear (honours the clearFlags bitmask).
 *
 * 7. Write m_bClearStencil to GPU cmd buf at byte 0x189C0.
 *    If stencil is active: query g_pStencilMgrObj slot 34 for availability;
 *    write result to GPU cmd buf byte 0x189C1.
 *
 * 8. If g_pSecondaryDevice != NULL:
 *    a. Poll input; if no input ready, increment counter and return early.
 *    b. Read device flag; if zero, increment counter and return early.
 *    c. Notify page manager: pgRenderThread_completeFrame(subObj + 96, flag).
 *
 * 9. Increment g_frameRenderCounter.
 * ═══════════════════════════════════════════════════════════════════════════ */
void rage_render_default(void)
{
    /* 1. Load gameLoop singleton and build the clear-flags word. */
    gameLoop* pLoop = g_pShell;

    uint32_t clearFlags = 0;
    if (pLoop->m_bClearStencil) clearFlags |= 1u;
    if (pLoop->m_bClearDepth)   clearFlags |= 4u;
    if (pLoop->m_bClearColor)   clearFlags |= 2u;

    /* 2a. Snapshot the current frame parity indices. */
    uint32_t frameWriteIdx = g_phFrameIndex;
    uint32_t phFrameIdx    = g_phFrameCounter;

    /* Save old ring counter and increment (wrap at 2). */
    g_renderCmdRingCounterSaved = g_renderCmdRingCounter;
    uint32_t newRingCtr = g_renderCmdRingCounter + 1u;
    g_renderCmdRingCounter = newRingCtr;
    if (newRingCtr >= 2u) {
        g_renderCmdRingCounter = 0u;
    }

    /* 2b. Write clearFlags into the ring buffer at the current slot. */
    uint32_t ringSlot = (frameWriteIdx + 24u) * 4u;
    g_renderCmdRingBufPtr[ringSlot >> 2u] = clearFlags;

    /* 2c. Toggle both frame parity counters (0 <-> 1). */
    g_phFrameIndex   = (frameWriteIdx + 1u) % 2u;
    g_phFrameCounter = (phFrameIdx    + 1u) % 2u;

    /* 3. Modulo-increment the clear-ring index. */
    uint32_t clearIdx      = g_renderClearRingIdx;
    g_renderClearRingSaved = clearIdx;
    g_renderClearRingIdx   = (clearIdx + 1u) % g_renderClearRingDivisor;

    /* 4. Set up clear colour if colour buffer will be cleared. */
    if (pLoop->m_bClearColor) {
        void* pSetupObj = g_pRenderSetupObj;
        typedef void (*SetClearColorFn)(void*);
        ((SetClearColorFn)(*(void***)pSetupObj)[32])(pSetupObj);
        pLoop = g_pShell;         /* re-read; VCALL may have side-effects */
    }

    /* 5. Begin GPU scene if any colour or stencil clearing is needed. */
    if (pLoop->m_bClearColor || pLoop->m_bClearStencil) {
        pongMovieMgr_Update(g_pMovieMgr);
    }

    /* 6. Clear the GPU framebuffer (colour, depth, and/or stencil). */
    grcDevice_clear(g_pScreenTransitions);

    /* 7. Store per-frame flags into the GPU command buffer. */
    pLoop = g_pShell;
    g_renderCmdBufBase[0x189C0] = pLoop->m_bClearStencil;

    uint8_t stencilAvail = 0;
    if (pLoop->m_bClearStencil) {
        /* Query stencil manager for per-frame availability. */
        void* pStencil = g_pStencilMgrObj;
        typedef uint8_t (*QueryStencilFn)(void*);
        uint8_t stencilResult = ((QueryStencilFn)(*(void***)pStencil)[34])(pStencil);
        stencilAvail = (stencilResult != 0) ? 1u : 0u;
    }
    g_renderCmdBufBase[0x189C1] = stencilAvail;

    /* 8. Secondary device path: input poll + page manager notification. */
    if (g_pSecondaryDevice != NULL) {
        /* 8a. Poll controller input; skip the pg path if not ready. */
        uint8_t inputReady = io_Input_poll_9D68(g_pGameData);
        if (inputReady == 0) {
            g_frameRenderCounter++;
            return;
        }

        /* 8b. Read sub-device flag; skip the pg path if it is cleared. */
        uint8_t* pSubObj = *(uint8_t**)((uint8_t*)g_pSecondaryDevice + 20);
        uint8_t  subFlag = pSubObj[148];
        if (subFlag == 0) {
            g_frameRenderCounter++;
            return;
        }

        /* 8c. Notify the page manager for this completed frame. */
        pgRenderThread_completeFrame(pSubObj + 96, (char)subFlag);
    }

    /* 9. Increment the frame-render counter. */
    g_frameRenderCounter++;
}


/* ═══════════════════════════════════════════════════════════════════════════
 * rage_render_scene  @ 0x822C0B18 | size: 0x130 (304 bytes)
 *
 * Scene render controller — wraps rage_render_default with an optional
 * pgStreamer profiling pass and a post-render stream flush.
 *
 * Object layout (pThis):
 *   +0x00  vtable*
 *   +0x04  uint8_t  m_bInitialized   — must be 1; abort if 0
 *   +0x07  uint8_t  m_bSkipRender    — when 1, skip this frame entirely
 *   +0x14  void*    m_pStream        — stream handle for pgStreamer_signalEvent
 *   +0x18  void*    m_pPgObj         — pgStreamer object for profiling
 * ═══════════════════════════════════════════════════════════════════════════ */
typedef struct {
    void*    vtable;          /* +0x00 */
    uint8_t  m_bInitialized;  /* +0x04 — must be 1 before rendering */
    uint8_t  _pad0[2];
    uint8_t  m_bSkipRender;   /* +0x07 — skip this frame when set */
    uint8_t  _pad1[12];
    void*    m_pStream;       /* +0x14 — stream handle for pgStreamer_signalEvent */
    void*    m_pPgObj;        /* +0x18 — pgStreamer profiling object */
} rageSceneRenderCtx;

void rage_render_scene(rageSceneRenderCtx* pThis)
{
    /* 1. Initialization guard. */
    if (!pThis->m_bInitialized) {
        rage_DebugLog(k_sceneRenderErr);
        return;
    }

    /* 2. Skip-render gate (set externally to pause rendering). */
    if (pThis->m_bSkipRender) {
        return;
    }

    /* 3. Capture render-start timestamp for optional profiling. */
    uint64_t tStart = __mftb();

    /* 4. pgStreamer profiling bracket.
     *    The assembly calls pgStreamer_cancelBracket twice: once with mode=0 (start) and,
     *    if the result indicates failure (cntlzw idiom returns 0), again
     *    with mode=-1 (cancel).  g_bProfilingActive is the shared gate. */
    if (!g_bProfilingActive) {
        pgStreamer_cancelBracket(pThis->m_pPgObj, 0);  /* attempt to start profiling */
        if (!g_bProfilingActive) {
            /* Profiling start failed or gate cleared — cancel the bracket. */
            pgStreamer_cancelBracket(pThis->m_pPgObj, -1);
        }
    }

    /* 5. If profiling is active: compute elapsed time and log it.
     *    Two back-to-back mftb reads capture start and current timebase. */
    if (g_bProfilingActive) {
        uint64_t tNow1 = __mftb();
        uint64_t tNow2 = __mftb();

        float elapsed_a = (float)(tNow1 - tStart) * g_renderTicksToSecondsB;
        float elapsed_b = (float)(tNow2 - tStart) * g_renderTicksToSecondsA;

        /* Log timing (no-op in release builds). */
        rage_DebugLog(k_sceneRenderTimingFmt);
        (void)elapsed_a;
        (void)elapsed_b;
    }

    /* 6. ═══ FIRST DRAW CALL ═══
     *    Performs movie update, clear, and page-manager notification. */
    rage_render_default();

    /* 7. Clear the profiling flag now that the GPU work is submitted. */
    if (g_bProfilingActive) {
        g_bProfilingActive = 0;
    }

    /* 8. Finalise / flush the render stream. */
    pgStreamer_signalEvent(pThis->m_pStream);
}


// ─────────────────────────────────────────────────────────────────────────────
// rage_scene_cleanup @ 0x822C07E0 | size: 0xF8 (248 bytes)
//
// Post-frame scene cleanup. Flushes streaming buffers, resets profiling
// brackets, copies a 16-byte matrix from a global, manages the fiber
// context for the Bink video thread, and clears the "scene active" flag.
//
// Called at the end of each frame after rendering completes.
// ─────────────────────────────────────────────────────────────────────────────
void rage_scene_cleanup(void* sceneState) {
    extern void sysIpcSetEvent(void* streamer);      // @ 0x82566C40 (was pg_6C40_g) — flush streaming buffer
    extern void pgBase_AcquireRef(void* obj, int param);     // @ 0x8242C3B8 — reset profiling bracket
    extern void* _crt_tls_fiber_setup();             // @ 0x82566B78 — get/create fiber context
    extern void game_FrameSyncSignal(void* obj, int param);     // @ 0x82227868 — frame sync
    extern void rage_DebugLog(const char* msg, ...);

    // Check if scene is active (byte at +4)
    uint8_t isActive = *(uint8_t*)((char*)sceneState + 4);
    if (!isActive) {
        // Scene not active — log warning and return
        rage_DebugLog("rage_scene_cleanup: scene not active");  // @ 0x820594F8
        return;
    }

    // Flush primary streaming buffer (field +32)
    void* primaryStreamer = *(void**)((char*)sceneState + 32);
    sysIpcSetEvent(primaryStreamer);

    // Flush global streaming buffer @ 0x82606600
    extern void* g_globalStreamer;  // @ 0x82606600
    sysIpcSetEvent(g_globalStreamer);

    // Conditionally flush secondary streamer (field +20) if flag +7 is clear
    uint8_t secondaryFlag = *(uint8_t*)((char*)sceneState + 7);
    if (!secondaryFlag) {
        void* secondaryStreamer = *(void**)((char*)sceneState + 20);
        sysIpcSetEvent(secondaryStreamer);
    }

    // Reset profiling brackets
    void* profBracket1 = *(void**)((char*)sceneState + 40);
    pgBase_AcquireRef(profBracket1, -1);

    void* profBracket2 = *(void**)((char*)sceneState + 24);
    pgBase_AcquireRef(profBracket2, 0);

    // Copy 16-byte identity/reset matrix from global @ 0x8261A0C0 to +60
    extern uint32_t g_sceneResetMatrix[4];  // @ 0x8261A0C0
    uint32_t* destMatrix = (uint32_t*)((char*)sceneState + 60);
    destMatrix[0] = g_sceneResetMatrix[0];
    destMatrix[1] = g_sceneResetMatrix[1];
    destMatrix[2] = g_sceneResetMatrix[2];
    destMatrix[3] = g_sceneResetMatrix[3];

    // Manage Bink video fiber context
    extern void* g_binkVideoPlayer;  // @ 0x825EB988
    void* binkPlayer = g_binkVideoPlayer;
    void* existingFiber = *(void**)((char*)binkPlayer + 10376);
    if (existingFiber) {
        _crt_tls_fiber_setup();  // Release existing
    }
    void* newFiber = _crt_tls_fiber_setup();
    *(void**)((char*)binkPlayer + 10376) = newFiber;

    // Frame sync notification
    extern void* g_frameSyncObj;  // @ 0x825F64F4 (SDA)
    game_FrameSyncSignal(g_frameSyncObj, 1);

    // Clear scene state flags
    *(uint8_t*)((char*)sceneState + 4) = 0;  // scene no longer active
    *(uint8_t*)((char*)sceneState + 7) = 0;  // secondary flag cleared
}
