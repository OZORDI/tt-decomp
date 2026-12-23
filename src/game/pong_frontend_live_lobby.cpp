/**
 * pong_frontend_live_lobby.cpp — online part of the front end: the lobby
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The lobby shows who takes part, with what character and how good the connection is. Every player chooses his
 * character there and the host the level, and he starts the match.
 */

#include "pong_frontend_live_internal.hpp"

#include <cstdio>

#include "data/gd_level_data.hpp"
#include "network/pong_net_connections.hpp"
#include "network/pong_net_events.hpp"
#include "network/pong_net_messages_match.hpp"
#include "network/pong_net_messages_session.hpp"
#include "network/pong_net_session_gamers.hpp"
#include "network/pong_net_singles_client.hpp"
#include "ui/localized_text.hpp"

using namespace frontendLive;

/** Functions of the interface for voices that are used here. The names are conclusions from the use. */
class VoiceEngine {
public:
    virtual void vfn_00() = 0;
    virtual void vfn_01() = 0;
    virtual void vfn_02() = 0;
    virtual void vfn_03() = 0;
    virtual void vfn_04() = 0;
    virtual void vfn_05() = 0;
    virtual void vfn_06() = 0;
    virtual void vfn_07() = 0;
    virtual void vfn_08() = 0;
    virtual void vfn_09() = 0;
    virtual void vfn_10() = 0;
    virtual void vfn_11() = 0;
    virtual void vfn_12() = 0;
    virtual void vfn_13() = 0;
    virtual int IsLocalTalking(uint32_t userIndex) = 0;     // [14]
    virtual int IsRemoteTalking(uint64_t xuid) = 0;         // [15]
};

/** Only what is needed here. The name is not known. */
class VoiceManager {
public:
    /** The gamer is in the list of the local or of the other talkers. @ 0x8236B660 */
    bool IsTalker(const LiveManagerUnlocks::Gamer* gamer);
    /** @ 0x8236B6F0 */
    bool IsMuted(const netGamerId& listener, const netGamerId& talker);

    uint8_t m_unk00[0x48];
    VoiceEngine* m_pEngine;         // +0x48
    uint8_t m_unk4C[8];
    uint8_t m_isRunning : 1;        // +0x54
    uint8_t m_unk54 : 7;
};

extern VoiceManager* g_pVoiceManager;           // @ 0x8271A828

namespace {

constexpr int kNextPage = 0;                    // given to the movie when the match starts

/** Icons beside the players. */
enum VoiceIcon : int { VOICE_NONE = 0, VOICE_SILENT = 1, VOICE_TALKING = 2, VOICE_MUTED = 3 };

/** The gamer who watches with a number in the second session. */
LiveManagerUnlocks::Gamer* GetWatchedGamer(int number) {
    return g_pLiveManager->GetSessionGamer(kSpectatorSession, number);
}

}  // namespace

/** pongFrontendLive::ClearLobby @ 0x822FE240 | size: 0x2C0 */
void pongFrontendLive::ClearLobby() {
    m_pMovie->SetInt("GLOBAL_HOST_START_READY", 0);
    m_pMovie->SetInt("GLOBAL_HOST_START_PRESSED", 0);
    m_pMovie->SetInt("GLOBAL_FORCE_START_GAME", 0);
    m_pMovie->SetInt("GLOBAL_OPPONENT_READY", 0);
    m_pMovie->SetInt("GLOBAL_PLAYERS_ROW", -1);
    for (int i = 0; i < kMaxRows; ++i) {
        m_characterNames[i][0] = '\0';
        m_gamerTags[i][0] = '\0';
        SetLine("tourneyList_4", i, m_gamerTags[i]);
        SetLine("characterList_4", i, m_characterNames[i]);
    }
    m_levelName[0] = '\0';
    m_countdownText[0] = '\0';
    m_pMovie->SetString("onlineLevelName", m_levelName);
    m_pMovie->SetString("GLOBAL_LOBBY_COUNTDOWN", m_countdownText);
    m_pMovie->SetString("onlinePlayerTag", m_gamerTags[0]);
    m_pMovie->SetString("onlinePlayerName", m_characterNames[0]);
    m_pMovie->SetString("onlineOpponentTag", m_gamerTags[1]);
    m_pMovie->SetString("onlineOpponentName", m_characterNames[1]);
    m_pMovie->SetString("t_final", g_liveTexts.m_final);
    SetBool("SHOW_GAMER_TAG", false);
    SetBool("SHOW_FRIENDS_LIST", false);
    SetBool("SHOW_PLAYER_REVIEW", false);
    m_pMovie->SetInt("GLOBAL_POST_LOBBY_ROUND", -1);
}

/** pongFrontendLive::UpdateLobby @ 0x822FE500 | size: 0x2C8 */
void pongFrontendLive::UpdateLobby() {
    m_pMovie->SetInt("GLOBAL_PLAYERS_ROW", g_pLiveManager->m_sessions[kMatchSession].m_ownPlayer);
    const bool canStart = AreAllPlayersReady() && !m_isCountdownRunning;
    m_pMovie->SetInt("GLOBAL_HOST_START_READY", canStart);

    if (GetModes()->IsHost()) {
        if (AreAllPlayersReady()) {
            int isPressed = 0;
            m_pMovie->ReadInt("GLOBAL_HOST_START_PRESSED", &isPressed);
            if (isPressed > 0) {
                if (!m_isCountdownRunning) {
                    const pongnet::NetTimedMessageSortedQueue* const clock = pongnet::PongNet::Get()->m_pClocks[1];
                    StartCountdown(clock->GetFrameTime());
                    if (GetCoordinator() != nullptr) {
                        const pongnet::PooledMessage<StartLobbyCountdownMessage> message;
                        message->m_time = clock->GetFrameTime();
                        pongnet::SendToMatchMembers(*message);
                    }
                }
            } else if (m_isCountdownRunning) {
                m_countdownStart = 0.0f;
                m_isCountdownRunning = false;
                GetModes()->CancelLobbyCountdown();
            }
        } else if (m_isCountdownRunning) {
            m_pMovie->SetInt("GLOBAL_HOST_START_PRESSED", 0);
            m_countdownStart = 0.0f;
            m_isCountdownRunning = false;
            GetModes()->CancelLobbyCountdown();
        }
    }

    UpdateCharacter();
    UpdateVariation();
    UpdateLevel();
    ShowCountdown();
    if (m_isCountdownRunning && GetCountdown() == 0.0f) {
        EnterSync();
    }
    if (IsExhibition()) {
        ShowExhibitionPlayers();
    } else {
        ShowTournamentPlayers();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Players
// ─────────────────────────────────────────────────────────────────────────────

/** Fills in the names of a player, or a text for a free place. Expanded inline in the original. */
inline void pongFrontendLive::ShowLobbyLine(int line, LiveManagerUnlocks::Gamer* gamer) {
    if (gamer != nullptr && pongnet::GetGamerUnk41(gamer) >= STEP_IN_LOBBY) {
        rage_snprintf(m_gamerTags[line], kTextSize, "%s", gamer->m_name);
        const int character = pongnet::GetGamerCharacter(gamer);
        if (character >= 0) {
            SetCharacterName(line, character);
        } else {
            m_characterNames[line][0] = '\0';
        }
        SetLine("onlineVariants", line, pongnet::GetGamerVariation(gamer));
        ShowConnection(line, gamer);
        ShowVoice(line, gamer);
        return;
    }
    CopyLocalizedText("felive_lobby_waiting_for_player", m_gamerTags[line], kTextSize);
    m_characterNames[line][0] = '\0';
    SetLine("onlineConnections", line, CONNECTION_NONE);
    if (m_pMovie->FindVariable("onlineVoiceIcons") != nullptr) {
        SetLine("onlineVoiceIcons", line, VOICE_NONE);
    }
}

/** The card of the player who is selected in the lobby. Expanded inline in the original. */
inline void pongFrontendLive::ShowSessionCard() {
    const int selection = ReadInt("currentLobbyTourneySelection");
    if (GetMember(selection) != nullptr) {
        if (const void* const gamer = pongnet::GetSessionGamer(kMatchSession, selection)) {
            ShowGamerCard(static_cast<const LiveManagerUnlocks::Gamer*>(gamer)->m_id);
        }
    }
}

/** pongFrontendLive::ShowExhibitionPlayers @ 0x822FE7C8 | size: 0x370 */
void pongFrontendLive::ShowExhibitionPlayers() {
    for (int i = 0; i < kLobbySize; ++i) {
        ShowLobbyLine(i, GetMember(i));
    }
    if (ReadBool("SHOW_GAMER_TAG")) {
        ShowSessionCard();
    } else if (WantsFriends()) {
        ShowFriends();
    }
    ClearCommands();
}

/** pongFrontendLive::ShowTournamentPlayers @ 0x822FEB38 | size: 0x398 */
void pongFrontendLive::ShowTournamentPlayers() {
    for (int i = 0; i < kMaxRows; ++i) {
        ShowLobbyLine(i, GetMember(i));
        SetLine("tourneyList_4", i, m_gamerTags[i]);
    }
    if (ReadBool("SHOW_GAMER_TAG")) {
        ShowSessionCard();
    } else if (WantsFriends()) {
        ShowFriends();
    }
    ClearCommands();
}

/** pongFrontendLive::ShowConnection @ 0x822FFFF0 | size: 0xC8 */
void pongFrontendLive::ShowConnection(int line, LiveManagerUnlocks::Gamer* gamer) {
    int icon = CONNECTION_NONE;
    if (gamer != nullptr && pongnet::IsGamerConnected(gamer)) {
        icon = GetConnectionIcon(LogicNetworkClient::GetPing(pongnet::FindGamerConnection(gamer)));
    }
    SetLine("onlineConnections", line, icon);
}

/** pongFrontendLive::GetVoiceIcon @ 0x823000B8 | size: 0x168 */
int pongFrontendLive::GetVoiceIcon(LiveManagerUnlocks::Gamer* gamer) {
    const LiveManagerUnlocks::Gamer* const user = GetMenuGamer();
    if (gamer == nullptr || (!pongnet::IsGamerConnected(gamer) && gamer != user)) {
        return VOICE_NONE;
    }
    VoiceManager* const voices = g_pVoiceManager;
    if (!voices->IsTalker(gamer)) {
        return VOICE_NONE;
    }
    if (gamer != user && voices->IsMuted(user->m_id, gamer->m_id)) {
        return VOICE_MUTED;
    }
    if (!voices->m_isRunning) {
        return VOICE_SILENT;
    }
    const int isTalking = gamer->m_index >= 0 ? voices->m_pEngine->IsLocalTalking(static_cast<uint32_t>(gamer->m_index))
                                              : voices->m_pEngine->IsRemoteTalking(gamer->m_id.m_id);
    return isTalking != 0 ? VOICE_TALKING : VOICE_SILENT;
}

/** pongFrontendLive::ShowVoice @ 0x82300220 | size: 0x68 */
void pongFrontendLive::ShowVoice(int line, LiveManagerUnlocks::Gamer* gamer) {
    if (m_pMovie->FindVariable("onlineVoiceIcons") != nullptr) {
        SetLine("onlineVoiceIcons", line, GetVoiceIcon(gamer));
    }
}

/** pongFrontendLive::SetCharacterName @ 0x82300288 | size: 0x80 */
void pongFrontendLive::SetCharacterName(int line, int character) {
    char text[0x20];
    rage_snprintf(text, sizeof(text), "name_%s", g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][0]);
    CopyLocalizedText(text, m_characterNames[line], kTextSize);
}

// ─────────────────────────────────────────────────────────────────────────────
// Lobby of those who watch
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendLive::UpdateSpectatorLobby @ 0x822FEED0 | size: 0x180 */
void pongFrontendLive::UpdateSpectatorLobby() {
    if (m_page == PAGE_LOBBY && IsPageComplete()) {
        const pongnet::PongNetGameModeCoordinator* const coordinator = GetCoordinator();
        if (coordinator == nullptr || !coordinator->CanContinue()) {
            rage_debugLog("MatchOver -- Booting spectator from lobby!");
            Fail(FAILURE_MATCH_OVER);
            return;
        }
    }

    const bool canStart = AreAllPlayersReady();
    m_pMovie->SetInt("GLOBAL_HOST_START_READY", canStart);
    if (canStart && IsExhibition()) {
        int isPressed = 0;
        m_pMovie->ReadInt("GLOBAL_HOST_START_PRESSED", &isPressed);
        if (isPressed > 0) {
            LeaveLimbo(kNextPage, LOBBY_MATCH);
        }
    }

    UpdateLevel();
    if (IsExhibition()) {
        ShowWatchedExhibition();
    } else {
        ShowWatchedTournament();
    }
}

/** pongFrontendLive::ShowWatchedExhibition @ 0x822FF050 | size: 0x2F8 */
void pongFrontendLive::ShowWatchedExhibition() {
    ShowExhibitionScore(m_rows);
    for (int i = 0; i < kLobbySize; ++i) {
        LiveManagerUnlocks::Gamer* const gamer = GetWatchedGamer(i);
        const netCachedPlayer* const player = hudTournament::FindGamer(i);
        if (player == nullptr) {
            continue;
        }
        rage_snprintf(m_gamerTags[i], kTextSize, "%s", player->m_name);
        if (player->m_character >= 0) {
            SetCharacterName(i, player->m_character);
        } else {
            m_characterNames[i][0] = '\0';
        }
        SetLine("onlineVariants", i, player->m_variation);
        ShowConnection(i, gamer);
        ShowVoice(i, gamer);
    }

    if (ReadBool("SHOW_GAMER_TAG")) {
        const int selection = ReadInt("currentLobbyTourneySelection");
        if (selection >= 0 && selection < m_rows.m_count) {
            ShowGamerCard(m_rows.m_rows[selection].m_pPlayer->m_gamer);
        }
    } else if (WantsFriends()) {
        ShowFriends();
    }
    ClearCommands();
    SetLine("spectatableMatch", 0, 1);
}

/** pongFrontendLive::ShowWatchedTournament @ 0x822FF348 | size: 0x388 */
void pongFrontendLive::ShowWatchedTournament() {
    const int round = hudTournament::GetRoundRobin()->m_round;
    ShowTournamentScore(round, m_rows);
    ShowSpectatableMatches(round);
    for (int i = 0; i < m_rows.m_count; ++i) {
        const netCachedPlayer* const player = m_rows.m_rows[i].m_pPlayer;
        if (player == nullptr) {
            continue;
        }
        LiveManagerUnlocks::Gamer* const gamer = GetWatchedGamer(player->m_unk28);
        if (player->m_character >= 0) {
            SetCharacterName(i, player->m_character);
        } else {
            m_characterNames[i][0] = '\0';
        }
        SetLine("onlineVariants", i, player->m_variation);
        ShowConnection(i, gamer);
        ShowVoice(i, gamer);
    }

    const int selection = ReadInt("currentLobbyTourneySelection");
    const bool isValid = selection >= 0 && selection < m_rows.m_count;
    if (ReadBool("SHOW_GAMER_TAG")) {
        if (isValid) {
            ShowGamerCard(m_rows.m_rows[selection].m_pPlayer->m_gamer);
        }
    } else if (WantsFriends()) {
        ShowFriends();
    } else if (WantsToWatch() && isValid) {
        int32_t player = m_rows.m_rows[selection].m_pPlayer->m_unk28;
        rage_debugLog("Spectator selected to follow %d", player);
        PostGameMessage(msgNet::kSetSpectatorToFollow, kTargetGame, 1, &player);
        EnterLimbo(LOBBY_STARTING);
        GoToPage(PAGE_CONNECTING);
        g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
    }
    ClearCommands();
}

/** pongFrontendLive::ShowSpectatableMatches @ 0x82304678 | size: 0x1B0 */
void pongFrontendLive::ShowSpectatableMatches(int round) {
    netRoundRobinData* const tournament = hudTournament::GetRoundRobin();
    for (int i = 0; i < tournament->m_matchesPerRound; ++i) {
        const netRoundRobinData::Match& match = tournament->GetRound(round)[i];
        bool canWatch = !match.IsFinished();
        for (int side = 0; side < 2 && canWatch; ++side) {
            LiveManagerUnlocks::Gamer* const gamer = GetWatchedGamer(match.m_players[side]);
            canWatch = gamer != nullptr && pongnet::IsPlaying(gamer) && !gamer->m_sessions[kSpectatorSession].m_hasQuit;
        }
        SetLine("spectatableMatch", i, static_cast<int32_t>(canWatch));
    }
}

/** pongFrontendLive::WantsGamerCard @ 0x82300E68 | size: 0x60 */
bool pongFrontendLive::WantsGamerCard() {
    return ReadBool("SHOW_GAMER_TAG");
}

/** pongFrontendLive::WantsToWatch @ 0x82300EC8 | size: 0xC8 — the match of the selected player has been chosen */
bool pongFrontendLive::WantsToWatch() {
    if (GetModes()->m_mode == pongnet::kProxy) {
        return false;
    }
    int isPressed = 0;
    m_pMovie->ReadInt("GLOBAL_HOST_START_PRESSED", &isPressed);
    if (isPressed == 0) {
        return false;
    }
    int selection = 0;
    m_pMovie->ReadInt("currentLobbyTourneySelection", &selection);
    const auto* const gamer = static_cast<const LiveManagerUnlocks::Gamer*>(pongnet::GetSessionGamer(kSpectatorSession, selection));
    return gamer != nullptr && gamer->m_sessions[kSpectatorSession].m_isMember;
}

// ─────────────────────────────────────────────────────────────────────────────
// Choice of the character and of the level
// ─────────────────────────────────────────────────────────────────────────────

/** Number of the character of the user. @ 0x823023F8 | size: 0x88 */
int pongFrontendLive::GetCharacter() {
    return pongnet::GetGamerValue(GetMenuGamer(), pongnet::kGamerCharacter);
}

/** Number of his outfit. @ 0x82302480 | size: 0x88 */
int pongFrontendLive::GetVariation() {
    return pongnet::GetGamerValue(GetMenuGamer(), pongnet::kGamerVariation);
}

/** Makes a character that of the first player, and tells the others. */
static void SetOwnCharacter(int character, int variation) {
    g_pGameData->m_players[0].m_character = character;
    g_pGameData->m_wishes[0].m_character = character;
    g_pGameData->m_players[0].m_variation = variation;
    g_pGameData->m_wishes[0].m_variation = variation;
    pongnet::SetGamerCharacter(GetMenuGamer(), character, variation);
}

/** pongFrontendLive::PublishCharacter @ 0x823023A0 | size: 0x58 */
void pongFrontendLive::PublishCharacter() {
    SetOwnCharacter(g_pGameData->m_players[0].m_character, g_pGameData->m_players[0].m_variation);
}

/** pongFrontendLive::UpdateCharacter @ 0x822FF6D0 | size: 0x288 */
void pongFrontendLive::UpdateCharacter() {
    if (GetMenuGamer() == nullptr || pongnet::IsLocalGamerWatching()) {
        return;
    }
    int character = GetCharacter();
    const int count = g_pCharDataMgr->m_count;
    const auto isLocked = [](int number) {
        const char* const name = g_pCharDataMgr->m_ppCharacters[number]->m_pCreature->m_modelNames[0][0];
        return g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_CHARACTERS, name);
    };
    if (ReadInt("lobbyNextCharacter") > 0) {
        do {
            character = WrapInclusive(character + 1, 0, count - 1);
        } while (isLocked(character));
    } else if (ReadInt("lobbyNextCharacter") < 0) {
        do {
            character = WrapInclusive(character - 1, 0, count - 1);
        } while (isLocked(character));
    }
    m_pMovie->SetInt("lobbyNextCharacter", 0);
    if (character != GetCharacter()) {
        SetOwnCharacter(character, 0);
    }
}

/** pongFrontendLive::UpdateVariation @ 0x822FF958 | size: 0x2D0 */
void pongFrontendLive::UpdateVariation() {
    if (GetMenuGamer() == nullptr || pongnet::IsLocalGamerWatching()) {
        return;
    }
    const int character = GetCharacter();
    const int count = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_variationCount;
    int variation = GetVariation();
    const auto isLocked = [character](int number) {
        const char* const name = g_pCharDataMgr->m_ppCharacters[character]->m_pCreature->m_modelNames[0][number];
        return g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_OUTFITS, name);
    };
    if (ReadInt("lobbyNextVariant") > 0) {
        rage_debugLog("Next outfit requested (current outfit = %d)...", variation);
        do {
            variation = WrapInclusive(variation + 1, 0, count - 1);
        } while (isLocked(variation));
    } else if (ReadInt("lobbyNextVariant") < 0) {
        rage_debugLog("Previous outfit requested (current outfit = %d)...", variation);
        do {
            variation = WrapInclusive(variation - 1, 0, count - 1);
        } while (isLocked(variation));
    }
    m_pMovie->SetInt("lobbyNextVariant", 0);
    if (variation != GetVariation()) {
        rage_debugLog("New outfit = %d", variation);
        SetOwnCharacter(character, variation);
    }
}

/** pongFrontendLive::UpdateLevel @ 0x822FFC28 | size: 0x3C8 — only the host may choose the level */
void pongFrontendLive::UpdateLevel() {
    const LiveManagerUnlocks::NetSession* const session = g_pLiveManager->GetNetSession(0);
    const bool isHost = session->m_isHost;
    m_pMovie->SetInt("canPickLevel", isHost && !pongnet::IsLocalGamerWatching());

    int level = g_pGameData->m_level;
    const int count = g_pLevelDataManager->m_levelCount;
    const auto isLocked = [](const char* name) { return g_pUnlockMgr->IsLockedForAll(UNLOCK_GROUP_LEVELS, name); };
    const auto canBeChosen = [&isLocked](int number) {
        const char* const name = g_pLevelDataManager->GetLevel(number)->m_pName;
        const bool isSelectable = g_pLevelDataManager->GetLevel(number)->m_bIsSelectable;
        return !isLocked(name) && isSelectable;
    };
    if (ReadInt("lobbyNextLevel") > 0) {
        do {
            level = WrapInclusive(level + 1, 0, count - 1);
        } while (!canBeChosen(level));
    } else if (ReadInt("lobbyNextLevel") < 0) {
        do {
            level = WrapInclusive(level - 1, 0, count - 1);
        } while (!canBeChosen(level));
    }
    m_pMovie->SetInt("lobbyNextLevel", 0);

    if (isHost && isLocked(g_pLevelDataManager->GetLevel(level)->m_pName)) {
        level = kDefaultLevel;
    }
    if (level != g_pGameData->m_level) {
        g_pGameData->m_level = level;
        if (isHost && GetCoordinator() != nullptr) {
            const pongnet::PooledMessage<LevelConfigMessage> message;
            message->m_level = level;
            pongnet::SendToAllMembers(*message);
        }
    }

    char text[0x40];
    std::sprintf(text, "stxt_%s", g_pLevelDataManager->GetLevel(level)->m_pName);
    CopyLocalizedText(text, m_levelName, kTextSize);
    m_pMovie->SetString("onlineLevelName", m_levelName);
    m_pMovie->SetInt("GLOBAL_ONLINE_LEVEL_ID", level);
}
