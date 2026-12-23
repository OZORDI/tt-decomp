/**
 * gd_char_emotion.cpp — how the players feel, and how much they sweat
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_char_emotion.hpp"

#include <algorithm>

#include "gd_char_data.hpp"
#include "gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_message_ids.hpp"

extern MatchScore* g_pMatchData;                // @ 0x825EAB2C

extern "C" int Message_GetPlayerID(void* message, uint32_t reportError);                    // @ 0x8225E408 (was SinglesNetworkClient_GetPlayerID_E408)
int RoundToInt(float value);                    // @ 0x8210CB88

int32_t g_rallyCount = 0;                       // @ 0x82606490  hits of the rally so far
int32_t g_tieCount = 0;                         // @ 0x82606494  how often the players had the same number of points
int32_t g_lastPointWinner = -1;                 // @ 0x825C76B8

namespace {

const int kLongRally = 5;

float ClampToOne(float value) {
    const double positive = value >= 0.0f ? value : 0.0;
    return static_cast<float>(positive >= 1.0 ? 1.0 : positive);
}

/** Expanded inline in the original. */
const gdCharData* GetPlayerCharacterData(int player) {
    int character = 0;
    if (GetPlayerManager() == nullptr) {
        rage_debugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
    } else {
        character = GetSlotCharacter(player);
    }
    return g_pCharDataMgr->m_ppCharacters[character];
}

const gdCharSweatFactors* GetSweatFactors(int player) {
    const gdCharData* const data = GetPlayerCharacterData(player);
    return data != nullptr ? data->m_pSweat : nullptr;
}

void AddEmotion(int32_t& emotion, float amount) {
    const int32_t limit = gdCharEmotionManager::MAX_EMOTION;
    emotion = std::min(std::max(emotion + RoundToInt(amount), -limit), limit);
}

}  // namespace

/** gdCharEmotionManager::Reset @ 0x8240A570 | size: 0x8C — the original writes every field twice. */
void gdCharEmotionManager::Reset() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        m_players[i] = Player();
        m_restTime[i] = 0.0f;
        m_fadeTime[i] = 0.0f;
    }
    g_rallyCount = 0;
    g_tieCount = 0;
    g_lastPointWinner = -1;
}

/** gdCharEmotionManager::Update @ 0x8240A600 | size: 0x11C */
void gdCharEmotionManager::Update(float seconds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const gdCharSweatFactors* const factors = GetSweatFactors(i);
        if (factors == nullptr) {
            continue;
        }
        m_restTime[i] += seconds;
        if (!(m_restTime[i] >= factors->m_fadeStartTime)) {
            continue;
        }
        m_fadeTime[i] += seconds;
        if (m_fadeTime[i] >= factors->m_fadePeriod) {
            // The amount is the same as what a swing adds.
            m_players[i].m_sweat = ClampToOne(m_players[i].m_sweat - factors->m_swingVal);
            m_fadeTime[i] = 0.0f;
        }
    }
}

void gdCharEmotionManager::OnSwing(int player) {
    m_fadeTime[player] = 0.0f;
    m_restTime[player] = 0.0f;
    const gdCharSweatFactors* const factors = GetSweatFactors(player);
    if (factors == nullptr) {
        return;
    }
    float multiplier = g_rallyCount >= kLongRally ? factors->m_hiRallyMultiplier : 1.0f;
    const int32_t ownPoints = g_pMatchData->m_points[player == 0 ? 0 : 1];
    const int32_t otherPoints = g_pMatchData->m_points[player == 0 ? 1 : 0];
    if (otherPoints >= ownPoints && otherPoints + 2 >= g_pGameData->m_pointsToWin) {
        multiplier *= factors->m_losingMultiplier;
    }
    m_players[player].m_sweat = ClampToOne(factors->m_swingVal * multiplier + m_players[player].m_sweat);
}

void gdCharEmotionManager::OnPointScored(int winner) {
    const int32_t points[PLAYER_COUNT] = {g_pMatchData->m_points[0], g_pMatchData->m_points[1]};
    if (points[0] != 0 && points[0] == points[1]) {
        ++g_tieCount;
    }
    if (winner == g_lastPointWinner) {
        ++m_players[winner].m_pointsInARow;
    } else {
        g_lastPointWinner = winner;
        m_players[winner].m_pointsInARow = 0;
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const int sign = i == winner ? 1 : -1;
        const gdCharData* const data = GetPlayerCharacterData(i);
        const gdCharEmoFactors* const factors = data != nullptr ? data->m_pEmotion : nullptr;
        if (factors == nullptr) {
            continue;
        }
        int32_t& emotion = m_players[i].m_emotion;
        emotion = 0;
        AddEmotion(emotion, factors->m_scoreVal * static_cast<float>(sign));
        AddEmotion(emotion, factors->m_rallyCount * static_cast<float>(g_rallyCount * sign));
        AddEmotion(emotion, factors->m_scoreDiff * static_cast<float>(points[winner] - points[1 - winner]));
        AddEmotion(emotion, factors->m_consScore * static_cast<float>(sign * m_players[winner].m_pointsInARow));
        AddEmotion(emotion, factors->m_numTies * static_cast<float>(g_tieCount * sign));
        // Nobody is angry about a point he won, or happy about one he lost.
        if (i == winner ? emotion < 0 : emotion > 0) {
            emotion = 0;
        }
    }
}

/** gdCharEmotionManager::OnMessage @ 0x8240A720 | size: 0x748 */
void gdCharEmotionManager::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
    case msgGame::kEnterFrontend:
        Reset();
        break;

    case msgGame::kEnterPreMatch:
        for (Player& player : m_players) {
            player = Player();
        }
        g_rallyCount = 0;
        break;

    case msgGame::kEnterPreGame:
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            m_restTime[i] = 0.0f;
            m_fadeTime[i] = 0.0f;
        }
        g_lastPointWinner = -1;
        g_tieCount = 0;
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            const gdCharSweatFactors* const factors = GetSweatFactors(i);
            if (factors != nullptr) {
                m_players[i].m_sweat = ClampToOne(m_players[i].m_sweat - factors->m_endGameVal);
            }
        }
        break;

    case msgGame::kRallyCount: {
        int32_t count = 0;
        Message_ReadArguments(message, "i", &count);
        g_rallyCount = count;
        break;
    }

    case msgGame::kPointScoredA:
        OnPointScored(0);
        break;
    case msgGame::kPointScoredB:
        OnPointScored(1);
        break;

    case msgGame::kMatchWinnerA:
        g_lastPointWinner = 0;
        break;
    case msgGame::kMatchWinnerB:
        g_lastPointWinner = 1;
        break;

    case msgPlyr::kSwingAnimSwing:
    case msgPlyr::kJunkSwingAnimSwing:
        OnSwing(Message_GetPlayerID(const_cast<pongMessage*>(message), 1));
        break;

    case msgGame::kServeToss: {
        const int player = Message_GetPlayerID(const_cast<pongMessage*>(message), 1);
        m_fadeTime[player] = 0.0f;
        m_restTime[player] = 0.0f;
        break;
    }

    default:
        break;
    }
}
