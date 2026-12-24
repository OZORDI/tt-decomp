/**
 * pong_presence.cpp — what friends on Xbox Live see of the users
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_presence.hpp"

#include <cstring>

#include "game/network/pong_live_manager.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_unlock_internal.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "rage/network/rl_gamer.hpp"
#include "rage/network/rl_schema.hpp"

extern "C" void rage_DebugLog(const char* format, ...);         // @ 0x8240E6D0
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);       // @ 0x821C9C00
extern pongLiveManager* g_pLiveManager;                  // @ 0x8271A7B0
extern ControllerRecords* g_pInputDataMgr;                  // @ 0x8271A31C
extern gameLoop* g_pShell;                                  // @ 0x825EAB30
extern void* g_pMatchData;                                  // @ 0x825EAB2C  the MatchScore
extern uint8_t g_gamerTypeDescriptor[];                     // @ 0x825DEECC  type descriptor of Gamer

namespace {

/** Numbers of the texts in the game's configuration for Xbox Live. */
enum Presence : int {
    PRESENCE_DEFAULT = 0,
    PRESENCE_EXHIBITION_ONE_PLAYER = 1,
    PRESENCE_TOURNAMENT = 2,
    PRESENCE_EXHIBITION_TWO_PLAYERS = 3,
    PRESENCE_ONLINE_EXHIBITION = 4,
    PRESENCE_ONLINE_TOURNAMENT = 5,
    PRESENCE_PREPARING_TOURNAMENT = 6,
    PRESENCE_PREPARING_EXHIBITION = 7,
    PRESENCE_PREPARING_ONLINE_MATCH = 8,
    PRESENCE_TRAINING = 9,
    PRESENCE_SPECTATING_EXHIBITION = 10,
    PRESENCE_SPECTATING_TOURNAMENT = 11,
};

/** Values that the texts show. */
enum Value : uint32_t {
    CONTEXT_FIRST_CHARACTER = 2,
    CONTEXT_SECOND_CHARACTER = 6,
    PROPERTY_FIRST_POINTS = 0x1000000B,
    PROPERTY_SECOND_POINTS = 0x1000000C,
};

const MatchScore* GetScore() {
    return static_cast<const MatchScore*>(g_pMatchData);
}

/** Name of the model of the character of a player. */
const char* GetCharacterName(int player) {
    const auto* const character = static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, player));
    return character->m_pCreature->m_modelNames[0][0];
}

}  // namespace

/** GetCharacterContext @ 0x823C7FE0 | size: 0x2C4 — number of a character in the texts, -1 for an unknown one */
int32_t GetCharacterContext(const char* name) {
    static constexpr struct {
        const char* m_name;
        int32_t m_number;
    } kCharacters[] = {
        { "char_england", 9 }, { "char_usa", 3 },     { "char_egypt", 6 },   { "char_japan", 2 },
        { "char_ireland", 10 }, { "char_korea", 8 },  { "char_brazil", 7 },  { "char_china", 4 },
        { "char_austria", 1 }, { "char_france", 5 },  { "char_sweden", 0 },
    };
    for (const auto& character : kCharacters) {
        if (std::strcmp(name, character.m_name) == 0) {
            return character.m_number;
        }
    }
    return -1;
}

inline bool pongPresence::Begin(rage::rlGamer* gamer, Activity activity) {
    m_wanted[gamer->GetLocalIndex()] = activity;
    if (!gamer->IsSignedIn() || gamer->IsSettingPresence()) {
        return false;
    }
    m_shown[gamer->GetLocalIndex()] = activity;
    return true;
}

inline void pongPresence::ShowScore(rage::rlGamer* gamer, int presence, const char* format) {
    rage::rlSchema values;
    const int firstPoints = values.AddField(PROPERTY_FIRST_POINTS, rage::rlSchema::kInt32);
    const int secondPoints = values.AddField(PROPERTY_SECOND_POINTS, rage::rlSchema::kInt32);
    const int firstCharacter = values.AddField(CONTEXT_FIRST_CHARACTER, rage::rlSchema::kContext);
    const int secondCharacter = values.AddField(CONTEXT_SECOND_CHARACTER, rage::rlSchema::kContext);

    const char* const firstName = GetCharacterName(0);
    const char* const secondName = GetCharacterName(1);
    const int32_t first = GetCharacterContext(firstName);
    values.SetValue(firstCharacter, &first, sizeof(first));
    const int32_t second = GetCharacterContext(secondName);
    values.SetValue(secondCharacter, &second, sizeof(second));
    values.SetValue(firstPoints, &GetScore()->m_points[0], sizeof(int32_t));
    values.SetValue(secondPoints, &GetScore()->m_points[1], sizeof(int32_t));
    gamer->SetPresence(presence, values);
    rage_DebugLog(format, gamer->GetLocalIndex(), GetScore()->m_points[0], GetScore()->m_points[1]);
}

/** pongPresence::SetDefault @ 0x823C8310 | size: 0xD8 */
void pongPresence::SetDefault(rage::rlGamer* gamer) {
    if (Begin(gamer, DEFAULT)) {
        gamer->SetPresence(PRESENCE_DEFAULT, rage::rlSchema());
        rage_DebugLog("Gamer %d presence set to: Default", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetOnlineExhibition @ 0x823C83E8 | size: 0x20C */
void pongPresence::SetOnlineExhibition(rage::rlGamer* gamer) {
    if (Begin(gamer, ONLINE_EXHIBITION)) {
        ShowScore(gamer, PRESENCE_ONLINE_EXHIBITION, "Gamer %d presence set to: Online Exhibition: %d to %d");
    }
}

/** pongPresence::SetSpectatingExhibition @ 0x823C85F8 | size: 0xE4 */
void pongPresence::SetSpectatingExhibition(rage::rlGamer* gamer) {
    if (Begin(gamer, SPECTATING_EXHIBITION)) {
        gamer->SetPresence(PRESENCE_SPECTATING_EXHIBITION, rage::rlSchema());
        rage_DebugLog("Gamer %d presence set to: Spectating Exhibition", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetExhibitionTwoPlayers @ 0x823C86E0 | size: 0x20C */
void pongPresence::SetExhibitionTwoPlayers(rage::rlGamer* gamer) {
    if (Begin(gamer, EXHIBITION_TWO_PLAYERS)) {
        ShowScore(gamer, PRESENCE_EXHIBITION_TWO_PLAYERS,
                  "Gamer %d presence set to: Offline Exhibition 2P: %d to %d");
    }
}

/** pongPresence::SetExhibitionOnePlayer @ 0x823C88F0 | size: 0x210 */
void pongPresence::SetExhibitionOnePlayer(rage::rlGamer* gamer) {
    if (Begin(gamer, EXHIBITION_ONE_PLAYER)) {
        ShowScore(gamer, PRESENCE_EXHIBITION_ONE_PLAYER, "Gamer %d presence set to: Offline Exhibition 1P: %d to %d");
    }
}

/** pongPresence::SetOnlineTournament @ 0x823C8B00 | size: 0x210 */
void pongPresence::SetOnlineTournament(rage::rlGamer* gamer) {
    if (Begin(gamer, ONLINE_TOURNAMENT)) {
        ShowScore(gamer, PRESENCE_ONLINE_TOURNAMENT, "Gamer %d presence set to: Online Tournament: %d to %d");
    }
}

/** pongPresence::SetSpectatingTournament @ 0x823C8D10 | size: 0xE4 */
void pongPresence::SetSpectatingTournament(rage::rlGamer* gamer) {
    if (Begin(gamer, SPECTATING_TOURNAMENT)) {
        gamer->SetPresence(PRESENCE_SPECTATING_TOURNAMENT, rage::rlSchema());
        rage_DebugLog("Gamer %d presence set to: Spectating Tournament", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetTournament @ 0x823C8DF8 | size: 0x210 */
void pongPresence::SetTournament(rage::rlGamer* gamer) {
    if (Begin(gamer, TOURNAMENT)) {
        ShowScore(gamer, PRESENCE_TOURNAMENT, "Gamer %d presence set to: Offline Tournament: %d to %d");
    }
}

/** pongPresence::SetPreparingExhibition @ 0x823C9008 | size: 0xE4 */
void pongPresence::SetPreparingExhibition(rage::rlGamer* gamer) {
    if (Begin(gamer, PREPARING_EXHIBITION)) {
        gamer->SetPresence(PRESENCE_PREPARING_EXHIBITION, rage::rlSchema());
        rage_DebugLog("Gamer %d presence set to: Prep. Offline Exhibition", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetPreparingTournament @ 0x823C90F0 | size: 0xE4 */
void pongPresence::SetPreparingTournament(rage::rlGamer* gamer) {
    if (Begin(gamer, PREPARING_TOURNAMENT)) {
        gamer->SetPresence(PRESENCE_PREPARING_TOURNAMENT, rage::rlSchema());
        rage_DebugLog("Gamer %d presence set to: Prep. Offline Tournament", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetPreparingOnlineMatch @ 0x823C91D8 | size: 0xE4 */
void pongPresence::SetPreparingOnlineMatch(rage::rlGamer* gamer) {
    if (Begin(gamer, PREPARING_ONLINE_MATCH)) {
        gamer->SetPresence(PRESENCE_PREPARING_ONLINE_MATCH, rage::rlSchema());
        rage_DebugLog("Gamer %d presence set to: Prep. Online Match", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetTraining @ 0x823C92C0 | size: 0x144 */
void pongPresence::SetTraining(rage::rlGamer* gamer) {
    if (Begin(gamer, TRAINING)) {
        rage::rlSchema values;
        const int character = values.AddField(CONTEXT_FIRST_CHARACTER, rage::rlSchema::kContext);
        const int32_t number = GetCharacterContext(GetCharacterName(0));
        values.SetValue(character, &number, sizeof(number));
        gamer->SetPresence(PRESENCE_TRAINING, values);
        rage_DebugLog("Gamer %d presence set to: Training Mode", gamer->GetLocalIndex());
    }
}

/** pongPresence::SetInGamePresence @ 0x823C9408 | size: 0x154 */
void pongPresence::SetInGamePresence(rage::rlGamer* gamer) {
    Gamer* const pongGamer = dynamic_cast<Gamer*>(gamer);
    if (g_pGameData->IsTraining()) {
        SetTraining(gamer);
        return;
    }
    switch (g_pGameData->m_gameType) {
    case gdGameData::GAME_EXHIBITION_ONE_PLAYER:
        SetExhibitionOnePlayer(gamer);
        break;
    case gdGameData::GAME_EXHIBITION_TWO_PLAYERS:
        SetExhibitionTwoPlayers(gamer);
        break;
    case gdGameData::GAME_TOURNAMENT:
        SetTournament(gamer);
        break;
    case gdGameData::GAME_ONLINE_EXHIBITION:
        if (pongnet::IsWatching(pongGamer)) {
            SetSpectatingExhibition(gamer);
        } else {
            SetOnlineExhibition(gamer);
        }
        break;
    case gdGameData::GAME_ONLINE_TOURNAMENT:
        if (pongnet::IsWatching(pongGamer)) {
            SetSpectatingTournament(gamer);
        } else {
            SetOnlineTournament(gamer);
        }
        break;
    default:
        rage_DebugLog("pongPresence::SetInGamePresence called in a non-in-game state??");
        break;
    }
}

/** @ 0x820CB680 | size: 0x20 */
static bool HasId(const pongMessage* message, uint16_t id) {
    return message->m_id == id;
}

/** pongPresence::OnMessage @ 0x823C9560 | size: 0x1E0 */
void pongPresence::OnMessage(const pongMessage* message) {
    for (int i = 0; i < gdGameData::kMaxPlayers; ++i) {
        pongLiveManager::Gamer* const user = g_pLiveManager->GetGamer(g_pInputDataMgr->m_playerControllers[i]);
        if (user == nullptr) {
            continue;
        }
        if (pongnet::GetGamerValue(user, pongnet::kGamerRole) != pongnet::kRoleSpectatorOnly
            && g_pGameData->m_controlModes[i] != gdGameData::CONTROL_HUMAN) {
            continue;
        }
        auto* const gamer = reinterpret_cast<rage::rlGamer*>(user);
        if (HasId(message, msgGame::kEnterFrontend)) {
            // The front end goes on where the match was started, see gdGameData::m_quitReason.
            switch (g_pGameData->m_quitReason) {
            case 2:
                SetPreparingExhibition(gamer);
                break;
            case 3:
            case 4:
            case 6:
                SetPreparingOnlineMatch(gamer);
                break;
            default:
                SetDefault(gamer);
                break;
            }
        } else if (HasId(message, msgGame::kEnterGameState) || HasId(message, msgGame::kSetScores)
                   || HasId(message, msgGame::kSetGames) || HasId(message, msgGame::kScoreUpdated)) {
            if (g_pShell->m_bClearStencil) {        // in a match
                SetInGamePresence(gamer);
            }
        }
    }
}

/** pongPresence::Update @ 0x823C9740 | size: 0x1C0 */
void pongPresence::Update() {
    for (int i = 0; i < kUserCount; ++i) {
        if (m_shown[i] == m_wanted[i]) {
            continue;
        }
        rage::rlGamer* const gamer = g_pLiveManager->GetGamer(i);
        if (!gamer->IsSignedIn() || gamer->IsSettingPresence()) {
            continue;
        }
        switch (m_wanted[i]) {
        case ONLINE_EXHIBITION: SetOnlineExhibition(gamer); break;
        case SPECTATING_EXHIBITION: SetSpectatingExhibition(gamer); break;
        case EXHIBITION_ONE_PLAYER: SetExhibitionOnePlayer(gamer); break;
        case EXHIBITION_TWO_PLAYERS: SetExhibitionTwoPlayers(gamer); break;
        case ONLINE_TOURNAMENT: SetOnlineTournament(gamer); break;
        case SPECTATING_TOURNAMENT: SetSpectatingTournament(gamer); break;
        case TOURNAMENT: SetTournament(gamer); break;
        case PREPARING_EXHIBITION: SetPreparingExhibition(gamer); break;
        case PREPARING_TOURNAMENT: SetPreparingTournament(gamer); break;
        case PREPARING_ONLINE_MATCH: SetPreparingOnlineMatch(gamer); break;
        case TRAINING: SetTraining(gamer); break;
        default: SetDefault(gamer); break;
        }
    }
}
