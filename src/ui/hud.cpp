/**
 * hud.cpp — smaller HUD screens: training, front end, loading
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The base class is in hud_flash_base.cpp; the other screens have files of their
 * own.
 */

#include "hud_internal.hpp"
#include "rage/resource_memory.hpp"
#include "rage/time_manager.hpp"

extern "C" int io_Input_poll_9D68(void* inputObj);      // @ 0x821C9D68
extern void* g_pGameData;                           // @ 0x825EAB28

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
extern void* g_pPlayerMgr;                          // @ 0x82606430  the player manager
extern uint8_t g_bServeMeterLeft;                   // @ 0x8261A4D7  moves the serve meter from x 800 to 700

namespace {

enum TrainingHudMessage : uint16_t {
    MESSAGE_SERVE_TOSS = 0x820,     // hides the serve meter after one second
    MESSAGE_SHOW_SERVE_METER = 0x862,
    MESSAGE_HIDE_SERVE_METER = 0x863,
};

TrainingPlayerView* GetActivePlayer() {
    TrainingPlayerManagerView* manager = static_cast<TrainingPlayerManagerView*>(g_pPlayerMgr);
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
        ShowServeMeter(true, 0.0f);
        break;
    case MESSAGE_HIDE_SERVE_METER:
        ShowServeMeter(false, 0.0f);
        break;
    case MESSAGE_SERVE_TOSS:
        ShowServeMeter(false, 1.0f);
        break;
    }
}

/** hudTrainingHUD::ShowServeMeter @ 0x822FA950 | size: 0x22C */
void hudTrainingHUD::ShowServeMeter(bool show, float hideDelay) {
    FlashLock lock(this);
    rage::swfCONTEXT* movie = GetFlashContext();

    if (show) {
        const float x = g_bServeMeterLeft ? 700.0f : 800.0f;
        movie->SetInt("ServeMeterX", static_cast<int>(x + 0.5f));
        movie->SetInt("ServeMeterY", 500);
        movie->SetInt("toggleServeMeter", 1);
        movie->SetInt("spinalpha", 1);

        const TrainingPlayerView* player = GetActivePlayer();
        movie->SetInt("ServeMeterscale", 90);
        movie->SetInt("playersSpin", static_cast<int>(player->m_spin));
        movie->SetInt("SpinWheelSpeed", static_cast<int>(player->m_spinWheelSpeed));
    } else if (hideDelay > 0.0f) {
        m_serveMeterTimer = hideDelay;
    } else {
        m_serveMeterTimer = 0.0f;
        movie->SetInt("toggleServeMeter", 0);
    }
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
