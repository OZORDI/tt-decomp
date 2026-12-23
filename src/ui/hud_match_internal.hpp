/**
 * hud_match_internal.hpp — what the sources of hudHUD share
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <algorithm>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_game_context.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_spectator_client.hpp"
#include "game/network/pong_network_helpers.hpp"
#include "hud_internal.hpp"
#include "hud_match.hpp"
#include "hud_tournament.hpp"

extern "C" uint8_t g_logicNetworkClientTypeDescriptor[];  // type descriptor of LogicNetworkClient
extern "C" uint8_t g_spectatorNetworkClientTypeDescriptor[];  // type descriptor of SpectatorNetworkClient
extern void* g_pMatchData;                  // @ 0x825EAB2C  the MatchScore
extern "C" int32_t g_gameLogicType;         // @ 0x825C9A2C  a gameLogicType
extern "C" float g_cm_unwarpedFrameTime;    // @ 0x825CAF0C
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);    // @ 0x820C0B40
extern bool CheckButtonPressed(void* record);       // @ 0x821DFFF8  only on the frame a button goes down
extern int32_t g_unk8271A834;               // @ 0x8271A834

namespace hudMatch {

/** Targets of messages, see pongnet::EventTarget. */
constexpr int kTargetGame = 0x40;
constexpr int kTargetMenus = 0x80;

/** A cheat's place in the table: the gamertags are also shown without a network match, and nothing is measured. */
constexpr int kCheatGamertags = 7;
constexpr int kCheatNoMeters = 10;

/**
 * The Flash lock of the display. The original also counts how many of these there are and never reads the number.
 * The constructor @ 0x822F9838 is also expanded inline.
 */
class MatchFlashLock {
public:
    explicit MatchFlashLock(hudHUD* hud) : m_pHud(hud), m_bLocked(hud->LockFlash()) { ++g_unk8271A834; }
    ~MatchFlashLock() {
        if (m_bLocked) {
            m_pHud->UnlockFlash();
        }
        --g_unk8271A834;
    }
    MatchFlashLock(const MatchFlashLock&) = delete;
    MatchFlashLock& operator=(const MatchFlashLock&) = delete;

private:
    hudHUD* m_pHud;
    bool m_bLocked;
};

inline MatchScore* GetScore() {
    return static_cast<MatchScore*>(g_pMatchData);
}

inline bool IsHuman(int player) {
    return g_pGameData->m_controlModes[player] == gdGameData::CONTROL_HUMAN;
}
inline int GetHumanCount() {
    return (IsHuman(0) ? 1 : 0) + (IsHuman(1) ? 1 : 0);
}

inline float ClampPercent(float value) {
    return std::min(std::max(value, 0.0f), 100.0f);
}

/** GetSlotCharacter for the screens, which may be there before the players are. */
inline int GetCharacter(int player) {
    if (g_pPlayerMgr == nullptr) {
        rage_debugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
        return 0;
    }
    return GetSlotCharacter(player);
}

/** What the files of a character are called. */
inline const char* GetModelName(int character) {
    return g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0];
}

/** Copies the name of a character in the current language. */
template <uint32_t kSize> void CopyCharacterName(int character, char (&name)[kSize]) {
    char stringId[0x20];
    rage_snprintf(stringId, sizeof(stringId), "name_%s", GetModelName(character));
    CopyLocalizedText(stringId, name, kSize);
}

/** The client of somebody who watches. Null when he plays. */
inline SpectatorNetworkClient* GetSpectatorClient() {
    return static_cast<SpectatorNetworkClient*>(
        rage_DynamicCast(pongnet::PongNet::Get()->GetClient(), 0, g_logicNetworkClientTypeDescriptor, g_spectatorNetworkClientTypeDescriptor, 0));
}

/** Name of somebody in the list of players, also if he has left. Null for others. */
inline const char* FindGamerName(const char* gamerId) {
    const auto* const gamer = reinterpret_cast<const netCachedPlayer*>(
        reinterpret_cast<pongnet_misc::NamedEntryTable*>(&g_pLiveManager->m_gamerCache)->Find(gamerId));
    return gamer != nullptr ? gamer->m_name : nullptr;
}

/** Copies a text that may be too long. */
inline void CopyText(char* target, const char* source, int size) {
    for (int left = size - 1; left > 0 && *source != '\0'; --left) {
        *target++ = *source++;
    }
    *target = '\0';
}

}  // namespace hudMatch

// ─────────────────────────────────────────────────────────────────────────────
// Parts of hudHUD that the original has expanded inline
// ─────────────────────────────────────────────────────────────────────────────

/** The original takes an uninitialised number when the movie has no such variable. */
inline int hudHUD::ReadVariable(const char* name) {
    const rage::swfVALUE* const variable = GetFlashContext()->FindVariable(name);
    return variable != nullptr ? variable->ToInt() : 0;
}

inline void hudHUD::SetVariable(const char* name, int value) {
    hudMatch::MatchFlashLock lock(this);
    GetFlashContext()->SetInt(name, value);
}

inline void hudHUD::ShowText(const char* flag, const char* variable, char (&buffer)[kLongTextSize], const char* text) {
    hudMatch::MatchFlashLock lock(this);
    GetFlashContext()->SetInt(flag, 1);
    hudMatch::CopyText(buffer, text, sizeof(buffer));
    GetFlashContext()->SetString(variable, buffer);
}

/** Ends the page that is shown. */
inline void hudHUD::Leave(int message, int argumentCount, void* arguments) {
    m_mode = MODE_NONE;
    PostGameMessage(message, hudMatch::kTargetMenus, argumentCount, arguments);
}

inline int hudHUD::GetPage() const {
    return m_pages.m_depth != 0 ? m_pages.m_pStack[m_pages.m_depth - 1]->m_id : -1;
}

inline void hudHUD::PopPage() {
    if (m_pages.m_depth != 0) {
        --m_pages.m_depth;
        m_pages.Apply();
    }
}

inline void hudHUD::ReplacePage(int page) {
    if (m_pages.m_depth == 0) {
        m_pages.Push(page);
    } else if (GetPage() != page) {
        m_pages.m_pStack[m_pages.m_depth - 1] = m_pages.m_pPages[page];
        m_pages.Apply();
    }
}
