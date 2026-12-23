/**
 * gd_save_values.cpp — the tournament and the results of the training in the saved game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_save_values.hpp"

#include <cstddef>

#include "gd_char_data.hpp"
#include "gd_game_data.hpp"
#include "gd_level_data.hpp"
#include "gd_options_data.hpp"
#include "player_slots.hpp"
#include "rage/game_loop_types.h"
#include "rage/par_register.hpp"

extern gameLoop* g_pShell;                          // @ 0x825EAB30
extern gdGameData* g_pGameData;                     // @ 0x825EAB28
extern void rage_debugLog(const void* format, ...); // @ 0x8240E6D0, no-op in the shipped game

rage::parStructure* g_pTourneySaveValuesStructure = nullptr;    // @ 0x826064A8
rage::parStructure* g_pTrainingSaveValuesStructure = nullptr;   // @ 0x826064DC

namespace {

enum Message : uint16_t {
    MESSAGE_ENTER_FRONTEND = 0x801,
    MESSAGE_USER_SIGNED_IN = 0x200E,    // i
    MESSAGE_USER_SIGNED_OUT = 0x200F,   // i
};
const uint32_t kSinkSelector = 0x12;

rage::parMemberSimpleData IntMember(const char* name, uintptr_t offset) {
    return rage::parSimpleMember(name, offset, rage::PAR_MEMBER_INT);
}

// gdTourneySaveValues
rage::parMemberSimpleData s_difficulty = IntMember("Difficulty", offsetof(gdTourneySaveValues, m_difficulty));
rage::parMemberSimpleData s_pointsPerGame = IntMember("PointsPerGame", offsetof(gdTourneySaveValues, m_pointsPerGame));
rage::parMemberSimpleData s_gamesPerMatch = IntMember("GamesPerMatch", offsetof(gdTourneySaveValues, m_gamesPerMatch));
rage::parMemberSimpleData s_pointsPerServe =
    IntMember("PointsPerServe", offsetof(gdTourneySaveValues, m_pointsPerServe));
rage::parMemberSimpleData s_character = IntMember("CharacterID", offsetof(gdTourneySaveValues, m_character));
rage::parMemberSimpleData s_variation = IntMember("VariationID", offsetof(gdTourneySaveValues, m_variation));
rage::parMemberSimpleData s_nextMatch = IntMember("LadderNum", offsetof(gdTourneySaveValues, m_nextMatch));
rage::parMemberSimpleData s_opponent = IntMember("Item", 0);
rage::parMemberArrayData s_opponents = rage::parFixedArrayMember<int32_t>(
    "Ladder", offsetof(gdTourneySaveValues, m_opponents), pongLadder::MAX_MATCHES, &s_opponent);
rage::parMemberSimpleData s_level = IntMember("Item", 0);
rage::parMemberArrayData s_levels = rage::parFixedArrayMember<int32_t>(
    "LevelIDs", offsetof(gdTourneySaveValues, m_levels), pongLadder::MAX_MATCHES, &s_level);
rage::parMemberSimpleData s_matchCount = IntMember("NumMatches", offsetof(gdTourneySaveValues, m_matchCount));
rage::parMemberSimpleData s_elapsedTime =
    rage::parSimpleMember("ElapsedRallyTime", offsetof(gdTourneySaveValues, m_elapsedTime), rage::PAR_MEMBER_FLOAT);
rage::parMemberData* const s_tourneyMembers[] = {        // @ 0x825C6184
    &s_difficulty, &s_pointsPerGame, &s_gamesPerMatch, &s_pointsPerServe, &s_character,   &s_variation,
    &s_nextMatch,  &s_opponents,     &s_levels,        &s_matchCount,     &s_elapsedTime, nullptr};

// gdTrainingSaveValues
rage::parMemberSimpleData s_rank = IntMember("Item", 0);
rage::parMemberArrayData s_ranks = rage::parFixedArrayMember<int32_t>(
    "HighestRanks", offsetof(gdTrainingSaveValues, m_highestRanks), gdTrainingSaveValues::kDrillCount, &s_rank);
rage::parMemberData* const s_trainingMembers[] = {&s_ranks, nullptr};       // @ 0x825C5C74

template <typename Values>
void AddValuesTo(rage::parRTStructure* list, const char* name, Values& values) {
    rage::parMember* const member = list->AddStructure(name, values.GetStructure());
    member->GetMemberData().m_offset = reinterpret_cast<uintptr_t>(&values);
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// The tournament
// ─────────────────────────────────────────────────────────────────────────────

/** gdTourneySaveValues::GetStructure @ 0x821E7FF8 | size: 0xC */
rage::parStructure* gdTourneySaveValues::GetStructure() const {
    return g_pTourneySaveValuesStructure;
}

/** gdTourneySaveValues::RegisterStructure @ 0x821E8008 | size: 0x1C8. The parser makes objects with 0x821E8888. */
void gdTourneySaveValues::RegisterStructure() {
    rage::parRegisterStructure<gdTourneySaveValues>(g_pTourneySaveValuesStructure, "gdTourneySaveValues",
                                                    s_tourneyMembers);
}

inline void gdTourneySaveValues::Clear() {
    m_difficulty = -1;
    m_pointsPerGame = -1;
    m_gamesPerMatch = -1;
    m_pointsPerServe = -1;
    m_character = -1;
    m_variation = -1;
    m_nextMatch = -1;
    for (int32_t& opponent : m_opponents) {
        opponent = -1;
    }
    for (int32_t& level : m_levels) {
        level = -1;
    }
    m_elapsedTime = 0.0f;
    m_matchCount = 0;
}

/** gdTourneySaveData::gdTourneySaveData @ 0x821E8250 | size: 0x104 */
gdTourneySaveData::gdTourneySaveData() {
    RegisterMessageSink(this, kSinkSelector);
}

/** gdTourneySaveData::OnMessage @ 0x821E8358 | size: 0xD4 */
void gdTourneySaveData::OnMessage(const pongMessage* message) {
    switch (message->m_id) {
        case MESSAGE_USER_SIGNED_OUT:
        case MESSAGE_USER_SIGNED_IN: {
            int controller;
            Message_ReadArguments(message, "i", &controller);
            Clear(controller);
            break;
        }
        case MESSAGE_ENTER_FRONTEND:
            for (gdTourneySaveValues& values : m_values) {
                values.m_bCanStore = true;
            }
            break;
    }
}

/** gdTourneySaveData::AddProfileTo @ 0x821E8430 | size: 0x80 */
int gdTourneySaveData::AddProfileTo(rage::parRTStructure* list, int controller) {
    if (static_cast<uint32_t>(controller) < kProfileCount) {
        AddValuesTo(list, "TOURNEY", m_values[controller]);
    }
    return 0;
}

/** gdTourneySaveData::Clear @ 0x821E84B0 | size: 0x8C */
void gdTourneySaveData::Clear(int controller) {
    gdTourneySaveValues& values = m_values[controller];
    values.Clear();
    if (!g_pShell->m_bClearColor) {
        // A match is on the screen, and it is not the new gamer's.
        values.m_bCanStore = false;
    }
}

/** gdTourneySaveData::Store @ 0x821E8540 | size: 0x24C */
void gdTourneySaveData::Store(int controller) {
    gdTourneySaveValues& values = m_values[controller];
    if (!values.m_bCanStore) {
        return;
    }
    const gdOptionsValues& options = g_pOptionsData->m_values;
    values.m_difficulty = options.m_difficulty;
    values.m_pointsPerGame = options.m_pointsPerGame;
    values.m_gamesPerMatch = options.m_gamesPerMatch;
    values.m_pointsPerServe = options.m_pointsPerServe;
    int character = 0;
    if (GetPlayerManager() != nullptr) {
        character = GetSlotCharacter(0);
    } else {
        rage_debugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
    }
    values.m_character = character;
    values.m_variation = g_pGameData->m_players[0].m_variation;
    values.m_matchCount = g_pTournamentData->m_matchCount;
    values.m_elapsedTime = g_pGameData->m_tournamentTime;
    values.m_nextMatch = g_pTournamentData->m_currentMatch + 1;
    for (int i = 0; i < pongLadder::MAX_MATCHES; ++i) {
        values.m_opponents[i] = g_pTournamentData->GetMatch(i).m_opponent;
        values.m_levels[i] = g_pTournamentData->GetMatch(i).m_level;
    }
}

/** gdTourneySaveData::CanContinue @ 0x821E8790 | size: 0xF8 */
bool gdTourneySaveData::CanContinue(int controller) const {
    const gdTourneySaveValues& values = m_values[controller];
    // Negative numbers are too large as well.
    const bool areOptionsValid = static_cast<uint32_t>(values.m_difficulty) <= 3 &&
                                 static_cast<uint32_t>(values.m_pointsPerGame) <= 3 &&
                                 static_cast<uint32_t>(values.m_gamesPerMatch) <= 2 &&
                                 static_cast<uint32_t>(values.m_pointsPerServe) <= 1;
    const int characterCount = g_pCharDataMgr->m_count;
    if (!areOptionsValid || values.m_character < 0 || values.m_character >= characterCount ||
        values.m_matchCount < 1 || values.m_matchCount > pongLadder::MAX_MATCHES) {
        return false;
    }
    for (int i = 0; i < values.m_matchCount; ++i) {
        if (values.m_opponents[i] < 0 || values.m_opponents[i] >= characterCount || values.m_levels[i] < 0 ||
            values.m_levels[i] >= g_pLevelDataManager->m_levelCount) {
            return false;
        }
    }
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// The training
// ─────────────────────────────────────────────────────────────────────────────

/** gdTrainingSaveValues::GetStructure @ 0x82212E78 | size: 0xC */
rage::parStructure* gdTrainingSaveValues::GetStructure() const {
    return g_pTrainingSaveValuesStructure;
}

/** gdTrainingSaveValues::RegisterStructure @ 0x82212E88 | size: 0x168. The parser makes objects with 0x82213120. */
void gdTrainingSaveValues::RegisterStructure() {
    rage::parRegisterStructure<gdTrainingSaveValues>(g_pTrainingSaveValuesStructure, "gdTrainingSaveValues",
                                                     s_trainingMembers);
}

/** gdTrainingSaveData::AddProfileTo @ 0x82212FF0 | size: 0x84 */
int gdTrainingSaveData::AddProfileTo(rage::parRTStructure* list, int controller) {
    if (static_cast<uint32_t>(controller) < kProfileCount) {
        AddValuesTo(list, "TRAINING", m_values[controller]);
    }
    return 0;
}

/** gdTrainingSaveData::OnMessage @ 0x82213078 | size: 0xA8 */
void gdTrainingSaveData::OnMessage(const pongMessage* message) {
    if (message->m_id != MESSAGE_USER_SIGNED_OUT && message->m_id != MESSAGE_USER_SIGNED_IN) {
        return;
    }
    int controller;
    Message_ReadArguments(message, "i", &controller);
    for (int32_t& rank : m_values[controller].m_highestRanks) {
        rank = 0;
    }
}
