/**
 * player_slots.cpp — the two players of a match and the loading of their
 * characters
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "player_slots.hpp"

extern void* g_sceneRenderObj;                          // @ 0x82606430  the player manager, despite the name
extern const int32_t g_defaultSlotCharacters[2];        // @ 0x825C76EC  { 4, 3 }

extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game
extern void pongPlayer_Draw(void* player, int flags);   // @ 0x8218E1E0
extern "C" void pongPlayer_Deactivate(void* player);    // @ 0x8218BDC0

extern "C" {
uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_pg_C3B8_g");                // @ 0x8242C3B8  0 when signalled
void sysIpcReleaseSema(void* handle, int32_t count, int32_t unused) __asm__("_pg_6DC0_g");      // @ 0x82566DC0
void sysIpcSetEvent(void* event) __asm__("_pg_6C40_g");                                         // @ 0x82566C40
}

PlayerManagerView* GetPlayerManager() {
    return static_cast<PlayerManagerView*>(g_sceneRenderObj);
}

/** IsPlayerStreamReady @ 0x82188280 | size: 0x6C */
bool IsPlayerStreamReady(const PlayerManagerView* manager, int slot, int stream) {
    const int player = manager->m_slotPlayers[slot];
    if (manager->m_pPlayers[player] == nullptr) {
        return false;
    }
    const PlayerManagerView::CharacterStream& character = manager->m_streams[player][stream];
    return character.m_pPlayer == manager->m_pPlayers[player] && character.m_character >= 0 && character.m_bReady;
}

/** GetSlotCharacter @ 0x821C9B70 | size: 0x90 */
int GetSlotCharacter(int slot) {
    const PlayerManagerView* const manager = GetPlayerManager();
    const int player = manager->m_slotPlayers[slot];
    if (manager->m_pPlayers[player] != nullptr) {
        for (const PlayerManagerView::CharacterStream& character : manager->m_streams[player]) {
            if (character.m_pPlayer == manager->m_pPlayers[player]) {
                return character.m_character;
            }
        }
    }
    return g_defaultSlotCharacters[slot];
}

void RequestPlayerDeactivation(PlayerManagerView* manager, int slot) {
    manager->m_bDeactivateRequested[manager->m_slotPlayers[slot]] = 1;
    rage_debugLog("[PLAYERMGR] deactivate player[%d] REQUESTED", slot);
}

bool IsCharacterLoading(PlayerManagerView* manager, int slot) {
    const int player = manager->m_slotPlayers[slot];
    sysThread_WaitTimeout(manager->m_hLoadLocks[player], -1);
    const bool loading = manager->m_bLoading[player] != 0;
    sysIpcReleaseSema(manager->m_hLoadLocks[player], 1, 0);
    return loading;
}

/** DeactivatePlayerIfRequested @ 0x8218A5E0 | size: 0xB8 */
void DeactivatePlayerIfRequested(PlayerManagerView* manager, int slot) {
    const int player = manager->m_slotPlayers[slot];
    if (!manager->m_bDeactivateRequested[player] || IsCharacterLoading(manager, slot)) {
        return;
    }

    if (manager->m_pPlayers[player] != nullptr) {
        rage_debugLog("[PLAYERMGR] Deactivating Player[%d]", slot);
        pongPlayer_Deactivate(manager->m_pPlayers[player]);
        manager->m_pPlayers[player] = nullptr;
    } else {
        rage_debugLog("[PLAYERMGR] no need to deactivate player[%d]", slot);
    }
    manager->m_bDeactivateRequested[player] = 0;
}

/** StopCharacterLoad @ 0x8218A340 | size: 0xA4 */
void StopCharacterLoad(PlayerManagerView* manager, int slot) {
    rage_debugLog("[PLAYERMGR] StopCharacterLoad() called for player[%d]", slot);
    const int player = manager->m_slotPlayers[slot];
    const bool alreadyStopping = sysThread_WaitTimeout(manager->m_hStopLoadEvents[player], 0) == 0;
    if (!alreadyStopping && sysThread_WaitTimeout(manager->m_hLoadingEvents[player], 0) == 0) {
        rage_debugLog("[PLAYERMGR] SET STOP CHARACTER LOAD EVENT player[%d]", slot);
        sysIpcSetEvent(manager->m_hStopLoadEvents[player]);
    }
}

/** StopAllCharacterLoad @ 0x8218A2E8 | size: 0x58 */
void StopAllCharacterLoad(PlayerManagerView* manager) {
    rage_debugLog("[PLAYERMGR] StopAllCharacterLoad() called");
    for (int slot = 0; slot < PlayerManagerView::SLOT_COUNT; ++slot) {
        StopCharacterLoad(manager, slot);
    }
}

/** plrPlayerMgr_DrawPlayerConditional @ 0x8218A288 | size: 0x60 */
void plrPlayerMgr_DrawPlayerConditional(plrPlayerMgr* manager, uint32_t slot) {
    const PlayerManagerView* const view = reinterpret_cast<const PlayerManagerView*>(manager);
    const int player = view->m_slotPlayers[slot];
    if (view->m_pPlayers[player] != nullptr && view->m_unk9C[player].m_unk00 < 0 &&
        !view->m_bDeactivateRequested[player]) {
        pongPlayer_Draw(view->m_pPlayers[player], 1);
    }
}
