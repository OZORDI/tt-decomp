/**
 * gd_cheats.cpp — the cheats that are entered in the main menu
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_cheats.hpp"

#include "game/audio/pong_audio_manager.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_events.hpp"
#include "gd_unlock_internal.hpp"
#include "gd_vibration_data.hpp"
#include "game/match/event_targets.hpp"
#include "game/pong_controls.hpp"
#include "rage/audio/aud_control_mgr.hpp"


gdCheatMgr* g_pCheatMgr = nullptr;              // @ 0x8271A368

CheatState g_cheatStates[kCheatCount] = {       // @ 0x825C5EC8
    { false, false, 8 },
    { false, true, 13 },
    { false, true, 9 },
    { false, true, 10 },
    { false, true, 11 },
    { false, true, 14 },
    { false, false, 12 },
    { false, true, 15 },
    { false, true, 16 },
    { false, true, 17 },
    { false, true, 18 },
    { false, false, 19 },
};

/** gdCheatMgr::CheckCheats @ 0x821F2C10 | size: 0x170 */
void gdCheatMgr::CheckCheats(int controller) {

    const ControllerSequences* const sequences = g_pInputDataMgr->m_records[controller].m_pSequences;
    for (int cheat = 0; cheat < kCheatCount; ++cheat) {
        CheatState& state = g_cheatStates[cheat];
        if (sequences == nullptr || !(sequences->m_entries[state.m_sequence].m_flags & ControllerSequences::Entry::ENTERED)) {
            continue;
        }
        rage_DebugLog("Cheat[ %d ] %s by User[ %d ]!", cheat, state.m_bEntered ? "Deactivated" : "Activated", controller);
        state.m_bEntered = !state.m_bEntered;

        pongAudioManager* const sounds = static_cast<pongAudioManager*>(g_pAudioManager);
        sounds->Play2dSound("HUD:CHEAT_ACCEPTED", sounds->m_pUiGroup, 0, 1.0f, 0.0f);
        const gdVibEffect* const effect = g_pVibMgr->FindEffect("ConfirmCheat");
        if (effect != nullptr) {
            g_pVibMgr->Start(controller, effect);
        }
        int32_t argument = cheat;
        PostGameMessage(msgUI::kCheatEntered, kEventToEveryone, 1, &argument);
    }
}
