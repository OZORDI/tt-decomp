/**
 * hud.cpp — smaller HUD screens: training, pause, shell, front end, loading
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The base class is in hud_flash_base.cpp; the boot, legals, credits and
 * dialog screens have files of their own.
 */

#include "hud_internal.hpp"

namespace rage {
bool FindSingleton(void* object);                   // @ 0x820F90D0
}
extern "C" int io_Input_poll_9D68(void* inputObj);      // @ 0x821C9D68
extern void* g_input_obj_ptr;                       // @ 0x825EAB28

// Player state read by the training HUD.
struct TrainingPlayerView {
    uint8_t m_unk0000[0x1840];
    struct Unk1840 {
        uint8_t m_unk00[0x20];
        int32_t m_unk20;                            // +0x20
    }* m_pUnk1840;                                  // +0x1840
    uint8_t m_unk1844[0x19C8 - 0x1844];
    float m_spin;                                   // +0x19C8  sent to the movie as "playersSpin"
    float m_unk19CC;                                // +0x19CC
    float m_spinWheelSpeed;                         // +0x19D0  sent to the movie as "SpinWheelSpeed"
};
struct TrainingPlayerManagerView {
    uint8_t m_unk00[0x74];
    TrainingPlayerView* m_pPlayers[4];              // +0x74
    int32_t m_activePlayer;                         // +0x84
};
extern void* g_sceneRenderObj;                      // @ 0x82606430  the player manager, despite the name
extern uint8_t g_bServeMeterLeft;                   // @ 0x8261A4D7  moves the serve meter from x 800 to 700

namespace {

const float kFrameSeconds = 1.0f / 60.0f;           // @ 0x825CAF0C, a writable global in the original
const float g_hudPauseUnk08 = 4.0f;                 // @ 0x825C90BC, a writable global in the original

enum TrainingHudMessage : uint16_t {
    MESSAGE_334 = 820,              // starts the serve meter's one second hide delay
    MESSAGE_SHOW_SERVE_METER = 0x862,
    MESSAGE_HIDE_SERVE_METER = 0x863,
};

TrainingPlayerView* GetActivePlayer() {
    TrainingPlayerManagerView* manager = static_cast<TrainingPlayerManagerView*>(g_sceneRenderObj);
    return manager->m_pPlayers[manager->m_activePlayer];
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// hudTrainingHUD
// ─────────────────────────────────────────────────────────────────────────────

/** hudTrainingHUD::OnEvent @ 0x822FA518 | size: 0xE0 */
void hudTrainingHUD::OnEvent(const uint16_t* message) {
    switch (*message) {
    case MESSAGE_SHOW_SERVE_METER:
        if (GetActivePlayer()->m_pUnk1840 != nullptr) {
            GetActivePlayer()->m_pUnk1840->m_unk20 = 0;
        }
        ShowServeMeter(0.0f, true);
        break;
    case MESSAGE_HIDE_SERVE_METER:
        ShowServeMeter(0.0f, false);
        break;
    case MESSAGE_334:
        ShowServeMeter(1.0f, false);
        break;
    }
}

/** hudTrainingHUD::ShowServeMeter @ 0x822FA950 | size: 0x22C */
void hudTrainingHUD::ShowServeMeter(float hideDelay, bool show) {
    FlashLock lock(this);
    FlashContext* movie = GetFlashContext();

    if (show) {
        const float x = g_bServeMeterLeft ? 700.0f : 800.0f;
        FlashContext_SetInt(movie, "ServeMeterX", static_cast<int>(x + 0.5f));
        FlashContext_SetInt(movie, "ServeMeterY", 500);
        FlashContext_SetInt(movie, "toggleServeMeter", 1);
        FlashContext_SetInt(movie, "spinalpha", 1);

        const TrainingPlayerView* player = GetActivePlayer();
        FlashContext_SetInt(movie, "ServeMeterscale", 90);
        FlashContext_SetInt(movie, "playersSpin", static_cast<int>(player->m_spin));
        FlashContext_SetInt(movie, "SpinWheelSpeed", static_cast<int>(player->m_spinWheelSpeed));
    } else if (hideDelay > 0.0f) {
        m_serveMeterTimer = hideDelay;
    } else {
        m_serveMeterTimer = 0.0f;
        FlashContext_SetInt(movie, "toggleServeMeter", 0);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// hudPause
// ─────────────────────────────────────────────────────────────────────────────

/** hudPause::~hudPause @ 0x82312CB8 (scalar deleting wrapper at 0x82312C68) */
hudPause::~hudPause() {
    delete m_pMovieInfo;
}

/** hudPause::Draw @ 0x82314018 | size: 0x20 */
void hudPause::Draw() {
    if (m_bVisible) {
        m_unk08 = g_hudPauseUnk08;
        hudFlashBase::Draw();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// hudShell
// ─────────────────────────────────────────────────────────────────────────────

/** hudShell::~hudShell @ 0x823168D0 (scalar deleting wrapper at 0x82316880) */
hudShell::~hudShell() {
    delete m_pMovieInfo;
}

/** hudShell::Update @ 0x82316A20 | size: 0xA8 */
void hudShell::Update() {
    Advance(kFrameSeconds);

    FlashLock lock(this);
    // The original tests an uninitialised stack word when the movie has no such
    // variable; -1 ("no animation") is used here instead.
    int currentAnimation = -1;
    if (const FlashVariable* variable = FlashContext_FindVariable(GetFlashContext(), "ANIM_CURRENT")) {
        currentAnimation = FlashVariable_ToInt(variable);
    }
    m_bAnimating = currentAnimation != -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// hudFrontEnd
// ─────────────────────────────────────────────────────────────────────────────

/** hudFrontEnd::~hudFrontEnd @ 0x823233C8 | size: 0x7C. Does not free the movie info. */
hudFrontEnd::~hudFrontEnd() {
    if (m_array12CCapacity != 0) {
        ::operator delete(m_pArray12C);
    }
    if (m_array124Capacity != 0) {
        ::operator delete(m_pArray124);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// hudLoadingScreen
// ─────────────────────────────────────────────────────────────────────────────

/** hudLoadingScreen::~hudLoadingScreen @ 0x8231B438 (scalar deleting wrapper at 0x8231E6E0) */
hudLoadingScreen::~hudLoadingScreen() {
    delete m_pMovieInfo;
    for (Panel*& panel : m_pPanels) {
        delete panel;
        panel = nullptr;
    }
    if (m_unk1006 != 0 && m_pUnk1000 != nullptr && !rage::FindSingleton(m_pUnk1000)) {
        ::operator delete(m_pUnk1000);
    }
}

/** hudLoadingScreen::OnLoadComplete @ 0x8231CC58 | size: 0xC4 */
void hudLoadingScreen::OnLoadComplete() {
    {
        FlashLock lock(this);
        FlashContext* movie = GetFlashContext();
        FlashContext_SetInt(movie, "loadDone", 1);

        if (static_cast<uint8_t>(io_Input_poll_9D68(g_input_obj_ptr)) == 0) {
            CopyLocalizedText("stxt_load_complete", m_loadingText, sizeof(m_loadingText));
            FlashContext_SetString(movie, "t_loading", m_loadingText);
        }
    }
    sysIpcHandle_Close(m_hHandle1);
    sysIpcHandle_Close(m_hHandle2);
}

/** hudLoadingScreen::IsFinished @ 0x8231CD20 | size: 0x1C */
bool hudLoadingScreen::IsFinished() {
    return m_phase == 3;
}

/** hudLoadingScreen::vfn_13 @ 0x8231CD40 | size: 0x1C */
void hudLoadingScreen::vfn_13() {
    if (m_activePanel == 0) {
        m_pPanels[0]->m_unk14 = 1;
    }
}

/** hudLoadingScreen::vfn_14 @ 0x8231B2B8 | size: 0x8 */
uint8_t hudLoadingScreen::vfn_14() {
    return m_unk1009;
}

// ─────────────────────────────────────────────────────────────────────────────
// Two functions that are not HUD code. They were filed here and are kept until
// they are moved: the first belongs with the graphics device, the second with
// rage::mfAnimationController in src/anim.
// ─────────────────────────────────────────────────────────────────────────────

struct RenderStateCacheEntry {
    uint32_t m_deviceOffset;
    uint32_t m_value;
};
extern const uint32_t g_renderStateOffsets[31];         // @ 0x825C8ED8  device offset of each state
extern void* g_renderStateDevice;                       // @ 0x825EB988
extern RenderStateCacheEntry g_renderStateCache[87];    // @ 0x825B1F90

/**
 * SetRenderState @ 0x8215B060 | size: 0x84
 *
 * Calls the device's setter for a render state and remembers the value.
 */
void SetRenderState(int state, uint32_t value) {
    typedef void (*Setter)(uint8_t* device, uint32_t value);
    const uint32_t deviceOffset = g_renderStateOffsets[state];
    // The setter table starts at +0x60 of the device.
    const Setter setter = *reinterpret_cast<Setter*>(static_cast<uint8_t*>(g_renderStateDevice) + deviceOffset + 0x60);
    setter(static_cast<uint8_t*>(g_renderStateDevice), value);

    for (RenderStateCacheEntry& entry : g_renderStateCache) {
        if (entry.m_deviceOffset == deviceOffset) {
            entry.m_value = value;
            return;
        }
    }
}

/* ── External dependencies for network cleanup ────────────────────────────── */

/* RAGE cleanup function @ 0x8214C788 */
extern void mfResource_Release(void* pObject);

/* Network cleanup function @ 0x82115B40 */
extern void mfResource_Free(void* pObject, int mode);

/* Vtable for rage::mfAnimationController @ 0x8205A054 */
extern void* g_vtable_mfAnimationController;  /* @ 0x8205A054 */


/* ═══════════════════════════════════════════════════════════════════════════
 * mfAnimationController_DestroyBody @ 0x822DF5D8 | size: 0x5c (92 bytes)
 *
 * Network object cleanup/destructor function.
 *
 * This function performs cleanup operations on a network object, setting its
 * vtable and calling cleanup functions on embedded objects.
 *
 * Network object layout (partial):
 *   +0x00 (0)    m_vtable      - Vtable pointer
 *   +0x04 (4)    m_embedded    - Embedded object requiring cleanup
 *   +0x1C (28)   m_pResource   - Resource pointer (at embedded+24)
 *   +0x22 (34)   m_flags       - Status flags (at embedded+30)
 *
 * Algorithm:
 *   1. Set vtable to mfAnimationController
 *   2. Call mfResource_Release on embedded object at offset +4
 *   3. If flags at embedded+30 are non-zero:
 *      a. Check if resource pointer at embedded+24 is non-null
 *      b. If so, call mfResource_Free with mode 3 to clean up resource
 * ═══════════════════════════════════════════════════════════════════════════ */
void mfAnimationController_DestroyBody(void* pThis)
{
    uint8_t* netObj = (uint8_t*)pThis;

    /* Set vtable pointer */
    *(void**)netObj = &g_vtable_mfAnimationController;

    /* Get pointer to embedded object at offset +4 */
    void* pEmbedded = netObj + 4;

    /* Call RAGE cleanup on embedded object */
    mfResource_Release(pEmbedded);

    /* Check flags at embedded+30 */
    uint16_t flags = *(uint16_t*)((uint8_t*)pEmbedded + 30);

    if (flags != 0) {
        /* Load resource pointer from embedded+24 */
        void* pResource = *(void**)((uint8_t*)pEmbedded + 24);

        if (pResource != nullptr) {
            /* Clean up resource with mode 3 */
            mfResource_Free(pResource, 3);
        }
    }
}
