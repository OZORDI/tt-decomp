/**
 * pong_frontend.cpp — front end context: what is updated and drawn while the
 * menus are up
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Not lifted: Load, Restart, OnUpdate, OnMessage (addresses in the header).
 */

#include "game/pong_frontend.hpp"
#include "game/data/gd_shot_data.hpp"

#include "data/player_slots.hpp"
#include "match/pong_states_internal.hpp"


extern void* lbl_8271A314;                          // @ 0x8271A314  camera shots and shot sets
extern pongStatsContext* g_pStatsContext;           // @ 0x8260662C
extern void* g_gameDataMgr;                         // @ 0x8271A2E4  list of characters
extern void* lbl_8271A320;                          // @ 0x8271A320  full-screen fade
extern void* lbl_82606564;                          // @ 0x82606564  see DrawBackground

// Command line option "noplayerdraw": { name, value, ... }.
extern const char* g_optionNoPlayerDraw[4];         // @ 0x825C9F28

namespace {

const uint32_t kFrontendSelector = 0x16;            // see RegisterMessageSink
const int kLoadedStream = 1;                        // stream the front end loads characters through
const int kDefaultCharacterStall = 2;
const int kResetFrames = 30;

struct CharacterListView {
    uint8_t m_unk00[0x1C];
    int32_t m_characterCount;                       // +0x1C
};

struct FadeView {
    uint8_t m_unk00[0x10];
    int32_t m_unk10;                                // +0x10  -1 in both while idle
    int32_t m_unk14;                                // +0x14
};

struct ScreenCaptureView {
    uint8_t m_unk00[0x18];
    uint8_t m_unk18;                                // +0x18
};

bool IsFading() {
    const FadeView* const fade = static_cast<FadeView*>(lbl_8271A320);
    return fade->m_unk10 != -1 || fade->m_unk14 != -1;
}

// Calls slot 29 of one of two objects kept at +0x4C and +0x40. What they are
// has not been worked out.
void DrawBackground() {
    typedef void (*Method)(void* self);
    struct OwnerView {
        uint8_t m_unk00[0x40];
        void** m_pUnk40;                            // +0x40
        uint8_t m_unk44[8];
        void** m_pUnk4C;                            // +0x4C
    };
    OwnerView* const owner = static_cast<OwnerView*>(lbl_82606564);
    void** const object = g_loop_obj_ptr->m_bClearColor ? owner->m_pUnk4C : owner->m_pUnk40;
    reinterpret_cast<Method>(static_cast<void**>(*object)[29])(object);
}

void SetPlayerDrawn(PlayerView* player, bool drawn) {
    player->m_pUnk1C4->m_unkD4 = drawn && g_optionNoPlayerDraw[1] == nullptr ? 1 : 0;
    player->m_pUnk30->m_unk120 = drawn ? 1 : 0;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Child contexts
// ─────────────────────────────────────────────────────────────────────────────

/** pongLeaderboardContext::~pongLeaderboardContext @ 0x82322EC8 | size: 0x68 */
pongLeaderboardContext::~pongLeaderboardContext() {
    m_pHud = nullptr;
}

bool pongLeaderboardContext::OnDeactivate() {
    m_pHud = nullptr;
    return true;
}

/** pongStatsContext::~pongStatsContext @ 0x82322530 | size: 0x68 */
pongStatsContext::~pongStatsContext() {}

// ─────────────────────────────────────────────────────────────────────────────
// pongFrontendContext
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendContext::pongFrontendContext @ 0x8230D020 | size: 0xEC */
pongFrontendContext::pongFrontendContext(pongFrontendState* state)
    : m_pState(state), m_settingsTree() {
    // The original stores the vtable of rage::xmlTree in m_settingsTree here.
    m_unk56[0][0] = '\0';
    m_unk56[1][0] = '\0';
}

/** pongFrontendContext::~pongFrontendContext @ 0x8230D110 | size: 0x84 */
pongFrontendContext::~pongFrontendContext() {
    xmlTree_Destroy(&m_settingsTree);
}

/** pongFrontendContext::OnActivate @ 0x8230D198 | size: 0xDC */
bool pongFrontendContext::OnActivate() {
    RegisterMessageSink(this, kFrontendSelector);
    m_shotSet = FindShotSet(static_cast<gdShotListsView*>(lbl_8271A314), "Frontend");

    m_pLeaderboards->Activate();
    m_pStats->Activate();
    m_pStats->m_pListHud = m_pListHud;
    m_unk17C[0] = -1;
    m_unk17C[1] = -1;
    g_pStatsContext = m_pStats;
    return true;
}

/** pongFrontendContext::OnDeactivate @ 0x8230D958 | size: 0x114 */
bool pongFrontendContext::OnDeactivate() {
    delete m_pHud;
    m_pHud = nullptr;
    delete m_pLive;
    m_pLive = nullptr;
    delete m_pListHud;
    m_pListHud = nullptr;

    m_pLeaderboards->Deactivate();
    delete m_pLeaderboards;
    m_pLeaderboards = nullptr;
    m_pStats->Deactivate();
    delete m_pStats;
    m_pStats = nullptr;
    return true;
}

/** pongFrontendContext::OnReset @ 0x8230DA70 | size: 0xC */
void pongFrontendContext::OnReset() {
    m_unk3C = kResetFrames;
}

/** pongFrontendContext::HasCharacter @ 0x8230DA80 | size: 0xB0 */
bool pongFrontendContext::HasCharacter(int slot) {
    if (!IsPlayerStreamReady(GetPlayerManager(), slot, kLoadedStream)) {
        return false;
    }
    const int character = GetSlotCharacter(slot);
    return character >= 0 && character < static_cast<CharacterListView*>(g_gameDataMgr)->m_characterCount;
}

/** pongFrontendContext::OnPostUpdate @ 0x8230EAE8 | size: 0x118 */
void pongFrontendContext::OnPostUpdate() {
    typedef void (*PlayerMethod)(PlayerView* player, int unk1, int unk2);

    if (g_loop_obj_ptr->m_bSkipRender || static_cast<ScreenCaptureView*>(g_pCamActionSys)->m_unk18) {
        return;
    }

    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        PlayerManagerView* const manager = GetPlayerManager();
        if (IsPlayerStreamReady(manager, slot, kLoadedStream) && m_bShowPlayer[slot]) {
            PlayerView* const player = manager->m_pPlayers[manager->m_slotPlayers[slot]];
            reinterpret_cast<PlayerMethod>(player->m_pVtable[6])(player, 1, 1);
        }
    }
}

/** pongFrontendContext::OnDraw @ 0x8230EC00 | size: 0x200 */
void pongFrontendContext::OnDraw() {
    if (m_unk178 >= 2) {
        return;
    }

    DismissPageGroup(g_ui_context);
    m_pHud->Draw();
    if (IsFading()) {
        return;
    }
    if (m_playersShown != 0) {
        DrawBackground();
    }

    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        PlayerManagerView* const manager = GetPlayerManager();
        PlayerView* const player = manager->m_pPlayers[manager->m_slotPlayers[slot]];
        const int stall = m_pSettings != nullptr ? m_pSettings->m_drawCharacterStall : kDefaultCharacterStall;

        if (m_framesStalled[slot] >= stall && m_playersShown > slot && HasCharacter(slot) && m_bShowPlayer[slot]) {
            SetPlayerDrawn(player, true);
            plrPlayerMgr_DrawPlayerConditional(reinterpret_cast<plrPlayerMgr*>(manager), slot);
        } else if (player != nullptr) {
            SetPlayerDrawn(player, false);
        }
    }
}
