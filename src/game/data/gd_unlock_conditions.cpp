/**
 * gd_unlock_conditions.cpp — when something is unlocked
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_unlock_conditions.hpp"

#include <algorithm>
#include <cstring>

#include "../drill/drill_internal.hpp"
#include "../match/match_score.hpp"
#include "gd_game_data.hpp"
#include "gd_options_data.hpp"
#include "gd_stats_mgr.hpp"
#include "gd_unlock_internal.hpp"
#include "gd_unlock_mgr.hpp"
#include "player_slots.hpp"

extern MatchScore* g_pMatchData;            // @ 0x825EAB2C
extern void* g_pPlayerMgr;                  // @ 0x82606430
extern int32_t lbl_825C9A2C;                // @ 0x825C9A2C  2 while the match of others is watched

// Enumerations of the attributes.
extern void* g_difficultyFieldType;         // @ 0x825CB66C
extern void* g_gameTypeFieldType;           // @ 0x825CB670
extern void* g_pointsPerGameFieldType;      // @ 0x825CB674
extern void* g_gamesPerMatchFieldType;      // @ 0x825CB678
extern void* g_spinTypeFieldType;           // @ 0x825CB67C
extern void* g_hitTypeFieldType;            // @ 0x825CB680
extern void* g_unlockSwingTypeFieldType;    // @ 0x825CB684
extern void* g_unlockGroupFieldType;        // @ 0x825CB688

/** The parts of gdCharDataMgr, gdLevelDataManager and the arena used here. */
struct CharacterList {
    uint8_t m_unk00[0x1C];
    int32_t m_count;            // +0x1C
};
struct LevelList {
    uint8_t m_unk00[0x20];
    int32_t m_selectedLevel;    // +0x20
};
struct LevelManagerView {
    uint8_t m_unk00[0x14];
    int32_t m_currentLevel;     // +0x14
};
struct LevelDataView {
    uint8_t m_unk00[0x14];
    const char* m_pName;        // +0x14
};

extern CharacterList* g_pCharDataMgr;       // @ 0x8271A2E4
extern LevelList* g_pLevelDataManager;      // @ 0x8271A310
extern LevelManagerView* g_pLevelMgr;       // @ 0x82606564

extern "C" int32_t FindCharacterByName(void* characters, const char* name);     // @ 0x821D2458, -1 if there is none
extern "C" LevelDataView* xmlNodeStruct_GetChild(void* levels, uint32_t index); // @ 0x821DC2A0

namespace {

// Positions in the groups of statistics.
enum MatchStat {
    MATCH_STAT_ACES = 0,
    MATCH_STAT_LONGEST_RALLY = 0x11,
    MATCH_STAT_POINT_DEFICIT = 0x13,
    MATCH_STAT_SKUNKS = 0x1C,
    MATCH_STAT_GAME_DEFICIT = 0x1D,
};
enum OfflineGeneralStat { OFFLINE_STAT_PLAY_TIME = 0 };
enum OfflineHumanCPUStat { HUMAN_CPU_STAT_WINS = 0 };
enum OfflineCharacterStat { CHARACTER_STAT_MATCHES = 1, CHARACTER_STAT_TOURNAMENT_DIFFICULTY = 3 };
enum OnlineGeneralStat {
    ONLINE_STAT_PLAY_TIME = 0,
    ONLINE_STAT_SKUNKS = 1,
    ONLINE_STAT_WINS = 2,
    ONLINE_STAT_LOSSES = 3,
    ONLINE_STAT_WIN_STREAK = 4,
    ONLINE_STAT_TOURNAMENT_WINS = 6,
};

int GetController(int player) {
    return g_pInputDataMgr->m_playerControllers[player];
}

gdStatsMgr::ControllerStats& GetSavedStats(int player) {
    return g_pStatsMgr->m_controllers[GetController(player)];
}

int GetMatchStat(int player, MatchStat stat) {
    return g_pStatsMgr->m_players[player].m_pMatch->GetValue(stat)->m_int;
}

int GetOnlineStat(int player, OnlineGeneralStat stat) {
    const gdStatsOnlineGeneral& stats = *GetSavedStats(player).m_pOnlineGeneral;
    return stats.GetValue(stat)->m_int;
}

bool HasWonMatch(int player) {
    return player == 0 ? g_pMatchData->m_games[0] > g_pMatchData->m_games[1]
                       : g_pMatchData->m_games[1] > g_pMatchData->m_games[0];
}

int GetCharacter(int player) {
    if (g_pPlayerMgr == nullptr) {
        rage_debugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
        return 0;
    }
    return GetSlotCharacter(player);
}

/** Bounds that are negative are not looked at. */
bool IsTimeBetween(float time, int over, int under) {
    const bool isLongEnough = over < 0 || time > static_cast<float>(over);
    const bool isShortEnough = under < 0 || time < static_cast<float>(under);
    return isLongEnough && isShortEnough;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Result and settings of the match
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockConditionWinTournamentData::IsType @ 0x822194B0 | size: 0x48 */
bool gdUnlockConditionWinTournamentData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_WIN_TOURNAMENT);
}

/** gdUnlockConditionWinTournamentData::GetTypeName @ 0x822137C0 | size: 0xC */
const char* gdUnlockConditionWinTournamentData::GetTypeName() const {
    return "Condition_Win_Tournament";
}

/** gdUnlockConditionWinTournamentData::IsFulfilled @ 0x822194F8 | size: 0x88 */
bool gdUnlockConditionWinTournamentData::IsFulfilled(int event, int player) {
    const bool hasWon = HasWonMatch(player);
    return !g_pGameData->IsOnlineMatch() && hasWon && event == UNLOCK_EVENT_TOURNAMENT;
}

/** gdUnlockConditionWinMatchData::IsType @ 0x82219580 | size: 0x48 */
bool gdUnlockConditionWinMatchData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_WIN_MATCH);
}

/** gdUnlockConditionWinMatchData::GetTypeName @ 0x82213850 | size: 0xC */
const char* gdUnlockConditionWinMatchData::GetTypeName() const {
    return "Condition_Win_Match";
}

/** gdUnlockConditionWinMatchData::IsFulfilled @ 0x822195C8 | size: 0x68 */
bool gdUnlockConditionWinMatchData::IsFulfilled(int event, int player) {
    return HasWonMatch(player) && (event == UNLOCK_EVENT_MATCH || event == UNLOCK_EVENT_TOURNAMENT);
}

/** gdUnlockConditionSettingsData::IsType @ 0x82219630 | size: 0x48 */
bool gdUnlockConditionSettingsData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_SETTINGS);
}

/** gdUnlockConditionSettingsData::RegisterFields @ 0x82219728 | size: 0xC8 */
void gdUnlockConditionSettingsData::RegisterFields() {
    RegisterSerializedField(this, "AllowHigherDifficulty", &m_bAllowHigherDifficulty, &g_boolFieldType, 0);
    RegisterSerializedField(this, "Difficulty", &m_difficulty, &g_difficultyFieldType, 0);
    RegisterSerializedField(this, "Game_Type", &m_gameType, &g_gameTypeFieldType, 0);
    RegisterSerializedField(this, "Points_Per_Game", &m_pointsPerGame, &g_pointsPerGameFieldType, 0);
    RegisterSerializedField(this, "Games_Per_Match", &m_gamesPerMatch, &g_gamesPerMatchFieldType, 0);
}

/** gdUnlockConditionSettingsData::GetTypeName @ 0x822138E0 | size: 0xC */
const char* gdUnlockConditionSettingsData::GetTypeName() const {
    return "Condition_Settings";
}

/** gdUnlockConditionSettingsData::IsFulfilled @ 0x82219678 | size: 0xB0 */
bool gdUnlockConditionSettingsData::IsFulfilled(int, int) {
    const int difficulty = g_pOptionsData->m_values.m_difficulty;
    const bool isDifficultyRight =
        m_bAllowHigherDifficulty ? difficulty >= m_difficulty : difficulty == m_difficulty;
    return (m_difficulty < 0 || isDifficultyRight) &&
           (m_gameType < 0 || m_gameType == g_pGameData->m_gameType) &&
           (m_pointsPerGame < 0 || m_pointsPerGame == g_pGameData->m_pointsSetting) &&
           (m_gamesPerMatch < 0 || m_gamesPerMatch == g_pGameData->m_gamesSetting);
}

/** gdUnlockConditionCPUMatchWinsData::PostLoadProperties @ 0x822198E0 | size: 0x48 */
void gdUnlockConditionCPUMatchWinsData::PostLoadProperties() {
    if (m_count < 0) {
        rage_debugLog("incorrect number of matches specified");
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionCPUMatchWinsData::IsType @ 0x822197F0 | size: 0x48 */
bool gdUnlockConditionCPUMatchWinsData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_CPU_MATCH_WINS);
}

/** gdUnlockConditionCPUMatchWinsData::RegisterFields @ 0x8221ABB8 | size: 0x20 */
void gdUnlockConditionCPUMatchWinsData::RegisterFields() {
    RegisterSerializedField(this, "Count", &m_count, &g_xmlType_Int, 0);
}

/** gdUnlockConditionCPUMatchWinsData::GetTypeName @ 0x82213988 | size: 0xC */
const char* gdUnlockConditionCPUMatchWinsData::GetTypeName() const {
    return "Condition_CPU_Match_Wins";
}

/** gdUnlockConditionCPUMatchWinsData::IsFulfilled @ 0x82219838 | size: 0xA8 */
bool gdUnlockConditionCPUMatchWinsData::IsFulfilled(int, int player) {
    if (g_pGameData->IsOnlineMatch()) {
        return false;
    }
    const gdStatsOfflineHumanCPU& stats = *GetSavedStats(player).m_pOfflineHumanCPU;
    const int wins = stats.GetValue(HUMAN_CPU_STAT_WINS)->m_int;
    return m_count > -1 && wins >= m_count;
}

/** gdUnlockConditionCharMatchCountData::PostLoadProperties @ 0x82219A48 | size: 0x48 */
void gdUnlockConditionCharMatchCountData::PostLoadProperties() {
    if (m_count < 0) {
        rage_debugLog("incorrect number of char matches specified");
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionCharMatchCountData::IsType @ 0x82219928 | size: 0x48 */
bool gdUnlockConditionCharMatchCountData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_CHAR_MATCH_COUNT);
}

void gdUnlockConditionCharMatchCountData::RegisterFields() {
    RegisterSerializedField(this, "Count", &m_count, &g_xmlType_Int, 0);
}

/** gdUnlockConditionCharMatchCountData::GetTypeName @ 0x82213A20 | size: 0xC */
const char* gdUnlockConditionCharMatchCountData::GetTypeName() const {
    return "Condition_Char_Match_Count";
}

/** gdUnlockConditionCharMatchCountData::IsFulfilled @ 0x82219970 | size: 0xD8 */
bool gdUnlockConditionCharMatchCountData::IsFulfilled(int, int player) {
    if (g_pGameData->IsOnlineMatch()) {
        return false;
    }
    const int character = GetCharacter(player);
    const gdStatsOfflineCharacter& stats = *GetSavedStats(player).m_pOfflineCharacter;
    return m_count > -1 && stats.m_pCharacters[character][CHARACTER_STAT_MATCHES].m_int >= m_count;
}

/** gdUnlockConditionMatchTimeData::IsType @ 0x82219A90 | size: 0x48 */
bool gdUnlockConditionMatchTimeData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_MATCH_TIME);
}

/** gdUnlockConditionMatchTimeData::RegisterFields @ 0x82219B70 | size: 0x6C */
void gdUnlockConditionMatchTimeData::RegisterFields() {
    RegisterSerializedField(this, "Over", &m_over, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Under", &m_under, &g_xmlType_Int, 0);
}

/** gdUnlockConditionMatchTimeData::GetTypeName @ 0x82213AB8 | size: 0xC */
const char* gdUnlockConditionMatchTimeData::GetTypeName() const {
    return "Condition_Match_Time";
}

/** gdUnlockConditionMatchTimeData::IsFulfilled @ 0x82219AD8 | size: 0x94 */
bool gdUnlockConditionMatchTimeData::IsFulfilled(int, int) {
    return IsTimeBetween(g_pGameData->m_matchTime, m_over, m_under);
}

/** gdUnlockConditionTourneyTimeData::IsType @ 0x82219BE0 | size: 0x48 */
bool gdUnlockConditionTourneyTimeData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_TOURNAMENT_TIME);
}

void gdUnlockConditionTourneyTimeData::RegisterFields() {
    RegisterSerializedField(this, "Over", &m_over, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Under", &m_under, &g_xmlType_Int, 0);
}

/** gdUnlockConditionTourneyTimeData::GetTypeName @ 0x82213B50 | size: 0xC */
const char* gdUnlockConditionTourneyTimeData::GetTypeName() const {
    return "Condition_Tournament_Time";
}

/** gdUnlockConditionTourneyTimeData::IsFulfilled @ 0x82219C28 | size: 0xC8 */
bool gdUnlockConditionTourneyTimeData::IsFulfilled(int, int) {
    return !g_pGameData->IsOnlineMatch() && IsTimeBetween(g_pGameData->m_tournamentTime, m_over, m_under);
}

/** gdUnlockConditionLevel::~gdUnlockConditionLevel, code shared with other nodes @ 0x821D05D8 */
gdUnlockConditionLevel::~gdUnlockConditionLevel() {
    ::operator delete(m_pName);
}

/** gdUnlockConditionLevel::PostLoadProperties @ 0x8221A650 | size: 0x48 */
void gdUnlockConditionLevel::PostLoadProperties() {
    if (m_pName == nullptr) {
        rage_debugLog("no level name specified");
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionLevel::IsType @ 0x8221A558 | size: 0x48 */
bool gdUnlockConditionLevel::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_LEVEL);
}

void gdUnlockConditionLevel::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
}

/** gdUnlockConditionLevel::GetTypeName @ 0x82213F78 | size: 0xC */
const char* gdUnlockConditionLevel::GetTypeName() const {
    return "Condition_Level";
}

/** gdUnlockConditionLevel::IsFulfilled @ 0x8221A5A0 | size: 0xB0 */
bool gdUnlockConditionLevel::IsFulfilled(int, int) {
    // The flag has the name of the renderer's use of it; it is set in the front end.
    const int level = g_pShell->m_bClearColor ? g_pLevelDataManager->m_selectedLevel : g_pLevelMgr->m_currentLevel;
    if (level < 0) {
        return false;
    }
    const LevelDataView* const data = xmlNodeStruct_GetChild(g_pLevelDataManager, level);
    return data != nullptr && strcmp(m_pName, data->m_pName) == 0;
}

/** gdUnlockConditionChar::~gdUnlockConditionChar, code shared with other nodes @ 0x821D05D8 */
gdUnlockConditionChar::~gdUnlockConditionChar() {
    ::operator delete(m_pName);
}

/** gdUnlockConditionChar::PostLoadProperties @ 0x8221A760 | size: 0x70 */
void gdUnlockConditionChar::PostLoadProperties() {
    if (m_pName == nullptr) {
        rage_debugLog("no character name specified");
    } else if (FindCharacterByName(g_pCharDataMgr, m_pName) < 0) {
        rage_debugLog("character[%s] not found!", m_pName);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionChar::IsType @ 0x8221A698 | size: 0x48 */
bool gdUnlockConditionChar::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_CHAR);
}

void gdUnlockConditionChar::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
}

/** gdUnlockConditionChar::GetTypeName @ 0x82214008 | size: 0xC */
const char* gdUnlockConditionChar::GetTypeName() const {
    return "Condition_Char";
}

/** gdUnlockConditionChar::IsFulfilled @ 0x8221A6E0 | size: 0x80 */
bool gdUnlockConditionChar::IsFulfilled(int, int player) {
    const int character = GetCharacter(player);
    return FindCharacterByName(g_pCharDataMgr, m_pName) == character;
}

/** gdUnlockConditionVersus::~gdUnlockConditionVersus, code shared with other nodes @ 0x8240E948 */
gdUnlockConditionVersus::~gdUnlockConditionVersus() {
    ::operator delete(m_pName);
}

/** gdUnlockConditionVersus::PostLoadProperties @ 0x8221A950 | size: 0x60 */
void gdUnlockConditionVersus::PostLoadProperties() {
    if (m_pName != nullptr && FindCharacterByName(g_pCharDataMgr, m_pName) < 0) {
        rage_debugLog("character[%s] not found!", m_pName);
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionVersus::IsType @ 0x8221A7D0 | size: 0x48 */
bool gdUnlockConditionVersus::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_VERSUS);
}

/** gdUnlockConditionVersus::RegisterFields @ 0x8221A8E8 | size: 0x64 */
void gdUnlockConditionVersus::RegisterFields() {
    RegisterSerializedField(this, "CPU", &m_cpu, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
}

/** gdUnlockConditionVersus::GetTypeName @ 0x82214098 | size: 0xC */
const char* gdUnlockConditionVersus::GetTypeName() const {
    return "Condition_Versus";
}

/** gdUnlockConditionVersus::IsFulfilled @ 0x8221A818 | size: 0xD0 */
bool gdUnlockConditionVersus::IsFulfilled(int, int player) {
    const int opponent = 1 - player;
    bool isCharacterRight = true;
    if (m_pName != nullptr) {
        const int character = GetCharacter(opponent);
        isCharacterRight = character == FindCharacterByName(g_pCharDataMgr, m_pName);
    }
    const bool isControlRight = m_cpu <= 0 || g_pGameData->m_controlModes[opponent] == gdGameData::CONTROL_CPU;
    return isControlRight && isCharacterRight;
}

// ─────────────────────────────────────────────────────────────────────────────
// The last hit
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockConditionFinalHitData::PostLoadProperties @ 0x82219F88 | size: 0x80 */
void gdUnlockConditionFinalHitData::PostLoadProperties() {
    if (m_spinType < 0 && m_hitType < 0 && m_swingType < 0 && m_speedOver < 0.0f && m_speedUnder < 0.0f) {
        rage_debugLog("invalid final hit condition");
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionFinalHitData::IsType @ 0x82219CF0 | size: 0x48 */
bool gdUnlockConditionFinalHitData::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_FINAL_HIT);
}

/** gdUnlockConditionFinalHitData::RegisterFields @ 0x82219EB8 | size: 0xCC */
void gdUnlockConditionFinalHitData::RegisterFields() {
    RegisterSerializedField(this, "Spin_Type", &m_spinType, &g_spinTypeFieldType, 0);
    RegisterSerializedField(this, "Hit_Type", &m_hitType, &g_hitTypeFieldType, 0);
    RegisterSerializedField(this, "Swing_Type", &m_swingType, &g_unlockSwingTypeFieldType, 0);
    RegisterSerializedField(this, "SpeedOver", &m_speedOver, &g_floatFieldType, 0);
    RegisterSerializedField(this, "SpeedUnder", &m_speedUnder, &g_floatFieldType, 0);
}

/** gdUnlockConditionFinalHitData::GetTypeName @ 0x82213BE8 | size: 0xC */
const char* gdUnlockConditionFinalHitData::GetTypeName() const {
    return "Condition_Final_Hit";
}

/**
 * gdUnlockConditionFinalHitData::MatchesHitType @ 0x8221A008 | size: 0x168
 *
 * Hits are numbered 0 for a push, 1..8 for the forehands and 9..16 for the
 * backhands in the same order.
 */
bool gdUnlockConditionFinalHitData::MatchesHitType(int hit) const {
    switch (m_hitType) {
        case HIT_PUSH:
            return hit == 0;
        case HIT_FOREHAND:
            return hit >= 1 && hit <= 8;
        case HIT_BACKHAND:
            return hit >= 9 && hit <= 16;
        case HIT_LUNGE:
            return hit == 2 || hit == 3 || hit == 10 || hit == 11;
        case HIT_SLAM:
            return hit == 4 || hit == 12;
        case HIT_SCOOP:
            return hit == 5 || hit == 13;
        case HIT_OTT:
            return hit == 6 || hit == 14;
        case HIT_SOT:
            return hit == 7 || hit == 15;
        case HIT_JIT:
            return hit == 8 || hit == 16;
        default:
            return false;
    }
}

bool gdUnlockConditionFinalHitData::MatchesSwingType(int swing) const {
    switch (m_swingType) {
        case SWING_SOFT:
            return swing == 3;
        case SWING_ITZ:
            return swing >= 8;
        default:
            return false;
    }
}

/** gdUnlockConditionFinalHitData::IsFulfilled @ 0x82219D38 | size: 0x180 */
bool gdUnlockConditionFinalHitData::IsFulfilled(int, int player) {
    const gdStatsGame& stats = *g_pStatsMgr->m_players[player].m_pGame;
    if (stats.m_hitCount <= 0) {
        return false;
    }
    const bool isSpinRight = m_spinType < 0 || stats.m_hits[0].m_spin == m_spinType;
    const bool isHitRight = m_hitType < 0 || MatchesHitType(stats.m_hits[0].m_type);
    const bool isSwingRight = m_swingType < 0 || MatchesSwingType(stats.m_hits[0].m_swing);
    const bool isFastEnough = m_speedOver < 0.0f || stats.m_hits[0].m_speed > m_speedOver;
    const bool isSlowEnough = m_speedUnder < 0.0f || stats.m_hits[0].m_speed < m_speedUnder;
    return isSpinRight && isHitRight && isSwingRight && isFastEnough && isSlowEnough;
}

/** gdUnlockConditionMultiBounce::IsType @ 0x8221A170 | size: 0x48 */
bool gdUnlockConditionMultiBounce::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_MULTI_BOUNCE);
}

/** gdUnlockConditionMultiBounce::GetTypeName @ 0x82213C98 | size: 0xC */
const char* gdUnlockConditionMultiBounce::GetTypeName() const {
    return "Condition_Multi_Bounce";
}

/** gdUnlockConditionMultiBounce::IsFulfilled @ 0x8221A1B8 | size: 0x38 */
bool gdUnlockConditionMultiBounce::IsFulfilled(int, int player) {
    const gdStatsGame& stats = *g_pStatsMgr->m_players[player].m_pGame;
    return stats.m_hitCount > 0 && stats.m_hits[0].m_bounces > 1;
}

/** gdUnlockConditionNetHit::IsType @ 0x8221A1F0 | size: 0x48 */
bool gdUnlockConditionNetHit::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_NET_HIT);
}

/** gdUnlockConditionNetHit::GetTypeName @ 0x82213D28 | size: 0xC */
const char* gdUnlockConditionNetHit::GetTypeName() const {
    return "Condition_Net_Hit";
}

/** gdUnlockConditionNetHit::IsFulfilled @ 0x8221A238 | size: 0x30 */
bool gdUnlockConditionNetHit::IsFulfilled(int, int player) {
    const gdStatsGame& stats = *g_pStatsMgr->m_players[1 - player].m_pGame;
    return stats.m_hitCount > 0 && stats.m_hits[0].m_bNet;
}

// ─────────────────────────────────────────────────────────────────────────────
// Statistics of the match
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockConditionSkunk::IsType @ 0x8221A268 | size: 0x48 */
bool gdUnlockConditionSkunk::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_SKUNK);
}

/** gdUnlockConditionSkunk::RegisterFields @ 0x8221B188 | size: 0x20 */
void gdUnlockConditionSkunk::RegisterFields() {
    RegisterSerializedField(this, "Times", &m_times, &g_xmlType_Int, 0);
}

/** gdUnlockConditionSkunk::GetTypeName @ 0x82213DB8 | size: 0xC */
const char* gdUnlockConditionSkunk::GetTypeName() const {
    return "Condition_Skunk";
}

/** gdUnlockConditionSkunk::IsFulfilled @ 0x8221A2B0 | size: 0x64 */
bool gdUnlockConditionSkunk::IsFulfilled(int, int player) {
    return GetMatchStat(player, MATCH_STAT_SKUNKS) >= m_times;
}

/** gdUnlockConditionGameDeficit::PostLoadProperties @ 0x8221A3E8 | size: 0x50 */
void gdUnlockConditionGameDeficit::PostLoadProperties() {
    if (m_games < 0) {
        rage_debugLog("incorrect number of games specified");
        m_games = 0;
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionGameDeficit::IsType @ 0x8221A318 | size: 0x48 */
bool gdUnlockConditionGameDeficit::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_GAME_DEFICIT);
}

/** gdUnlockConditionGameDeficit::RegisterFields @ 0x8221A3C8 | size: 0x20 */
void gdUnlockConditionGameDeficit::RegisterFields() {
    RegisterSerializedField(this, "Games", &m_games, &g_xmlType_Int, 0);
}

/** gdUnlockConditionGameDeficit::GetTypeName @ 0x82213E48 | size: 0xC */
const char* gdUnlockConditionGameDeficit::GetTypeName() const {
    return "Condition_Game_Deficit";
}

/** gdUnlockConditionGameDeficit::IsFulfilled @ 0x8221A360 | size: 0x64 */
bool gdUnlockConditionGameDeficit::IsFulfilled(int, int player) {
    return GetMatchStat(player, MATCH_STAT_GAME_DEFICIT) >= m_games;
}

/** gdUnlockConditionPointDeficit::PostLoadProperties @ 0x8221A508 | size: 0x50 */
void gdUnlockConditionPointDeficit::PostLoadProperties() {
    if (m_points < 0) {
        rage_debugLog("incorrect number of points specified");
        m_points = 0;
    }
    xmlDataNode::PostLoadProperties();
}

/** gdUnlockConditionPointDeficit::IsType @ 0x8221A438 | size: 0x48 */
bool gdUnlockConditionPointDeficit::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_POINT_DEFICIT);
}

/** gdUnlockConditionPointDeficit::RegisterFields @ 0x8221A4E8 | size: 0x20 */
void gdUnlockConditionPointDeficit::RegisterFields() {
    RegisterSerializedField(this, "Points", &m_points, &g_xmlType_Int, 0);
}

/** gdUnlockConditionPointDeficit::GetTypeName @ 0x82213EE0 | size: 0xC */
const char* gdUnlockConditionPointDeficit::GetTypeName() const {
    return "Condition_Point_Deficit";
}

/** gdUnlockConditionPointDeficit::IsFulfilled @ 0x8221A480 | size: 0x64 */
bool gdUnlockConditionPointDeficit::IsFulfilled(int, int player) {
    return GetMatchStat(player, MATCH_STAT_POINT_DEFICIT) >= m_points;
}

/** gdUnlockConditionAce::IsType @ 0x8221A9B0 | size: 0x48 */
bool gdUnlockConditionAce::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_ACE);
}

/** gdUnlockConditionAce::RegisterFields @ 0x8221AA78 | size: 0x64 */
void gdUnlockConditionAce::RegisterFields() {
    RegisterSerializedField(this, "Count", &m_count, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AtLeastDiff", &m_minDifficulty, &g_difficultyFieldType, 0);
}

/** gdUnlockConditionAce::GetTypeName @ 0x82214130 | size: 0xC */
const char* gdUnlockConditionAce::GetTypeName() const {
    return "Condition_Ace";
}

/** gdUnlockConditionAce::IsFulfilled @ 0x8221A9F8 | size: 0x80 */
bool gdUnlockConditionAce::IsFulfilled(int, int player) {
    const int aces = GetMatchStat(player, MATCH_STAT_ACES);
    return g_pOptionsData->m_values.m_difficulty >= m_minDifficulty && aces >= m_count;
}

/** gdUnlockConditionRallyCount::IsType @ 0x8221AAE0 | size: 0x48 */
bool gdUnlockConditionRallyCount::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_RALLY_COUNT);
}

void gdUnlockConditionRallyCount::RegisterFields() {
    RegisterSerializedField(this, "Count", &m_count, &g_xmlType_Int, 0);
}

/** gdUnlockConditionRallyCount::GetTypeName @ 0x822141C8 | size: 0xC */
const char* gdUnlockConditionRallyCount::GetTypeName() const {
    return "Condition_Rally_Count";
}

/** gdUnlockConditionRallyCount::IsFulfilled @ 0x8221AB28 | size: 0x90 */
bool gdUnlockConditionRallyCount::IsFulfilled(int, int player) {
    const int own = GetMatchStat(player, MATCH_STAT_LONGEST_RALLY);
    const int opponents = GetMatchStat(1 - player, MATCH_STAT_LONGEST_RALLY);
    return std::max(own, opponents) >= m_count;
}

// ─────────────────────────────────────────────────────────────────────────────
// What the profile has collected
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockConditionBeatTraining::IsType @ 0x8221ABD8 | size: 0x48 */
bool gdUnlockConditionBeatTraining::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_BEAT_TRAINING);
}

/** gdUnlockConditionBeatTraining::RegisterFields @ 0x8221ACD0 | size: 0x20 */
void gdUnlockConditionBeatTraining::RegisterFields() {
    RegisterSerializedField(this, "MinStars", &m_minStars, &g_xmlType_Int, 0);
}

/** gdUnlockConditionBeatTraining::GetTypeName @ 0x82214260 | size: 0xC */
const char* gdUnlockConditionBeatTraining::GetTypeName() const {
    return "Condition_Beat_Training";
}

/** gdUnlockConditionBeatTraining::IsFulfilled @ 0x8221AC20 | size: 0xAC */
bool gdUnlockConditionBeatTraining::IsFulfilled(int, int player) {
    if (g_pGameData->IsOnlineMatch()) {
        return false;
    }
    const drillRatingTable* const table = static_cast<const drillRatingTable*>(g_pTrainingSaveData);
    const int (&ratings)[12] = table->m_ratings[GetController(player)];
    for (int drill = 0; drill < 11; ++drill) {
        if (drill != 0 && ratings[drill] < m_minStars) {
            return false;
        }
    }
    return true;
}

/** gdUnlockConditionBeatAllTourneys::IsType @ 0x8221ACF0 | size: 0x48 */
bool gdUnlockConditionBeatAllTourneys::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_BEAT_ALL_TOURNEYS);
}

/** gdUnlockConditionBeatAllTourneys::RegisterFields @ 0x8221AE00 | size: 0x20 */
void gdUnlockConditionBeatAllTourneys::RegisterFields() {
    RegisterSerializedField(this, "MinDifficulty", &m_minDifficulty, &g_difficultyFieldType, 0);
}

/** gdUnlockConditionBeatAllTourneys::GetTypeName @ 0x822142F0 | size: 0xC */
const char* gdUnlockConditionBeatAllTourneys::GetTypeName() const {
    return "Condition_Beat_All_Tourneys";
}

/** gdUnlockConditionBeatAllTourneys::IsFulfilled @ 0x8221AD38 | size: 0xC4 */
bool gdUnlockConditionBeatAllTourneys::IsFulfilled(int, int player) {
    if (g_pGameData->IsOnlineMatch()) {
        return false;
    }
    const gdStatsOfflineCharacter& stats = *GetSavedStats(player).m_pOfflineCharacter;
    for (int i = 0; i < g_pCharDataMgr->m_count; ++i) {
        if (stats.m_pCharacters[i][CHARACTER_STAT_TOURNAMENT_DIFFICULTY].m_int < m_minDifficulty) {
            return false;
        }
    }
    return true;
}

/** gdUnlockConditionPlayTime::IsType @ 0x8221AE20 | size: 0x48 */
bool gdUnlockConditionPlayTime::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_PLAY_TIME);
}

/** gdUnlockConditionPlayTime::RegisterFields @ 0x8221AF58 | size: 0x64 */
void gdUnlockConditionPlayTime::RegisterFields() {
    RegisterSerializedField(this, "Offline", &m_offline, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "AtLeast", &m_atLeast, &g_floatFieldType, 0);
}

/** gdUnlockConditionPlayTime::GetTypeName @ 0x82214380 | size: 0xC */
const char* gdUnlockConditionPlayTime::GetTypeName() const {
    return "Condition_Play_Time";
}

/** gdUnlockConditionPlayTime::IsFulfilled @ 0x8221AE68 | size: 0xEC */
bool gdUnlockConditionPlayTime::IsFulfilled(int, int player) {
    const gdStatsMgr::ControllerStats& stats = GetSavedStats(player);
    const gdStatValue* time;
    if (m_offline > 0) {
        if (g_pGameData->IsOnlineMatch()) {
            return false;
        }
        time = static_cast<const gdStatsOfflineGeneral*>(stats.m_pOfflineGeneral)->GetValue(OFFLINE_STAT_PLAY_TIME);
    } else {
        if (!g_pGameData->IsOnlineMatch()) {
            return false;
        }
        time = static_cast<const gdStatsOnlineGeneral*>(stats.m_pOnlineGeneral)->GetValue(ONLINE_STAT_PLAY_TIME);
    }
    return time->m_float >= m_atLeast;
}

/** gdUnlockConditionUnlockedGroup::IsType @ 0x8221AFC0 | size: 0x48 */
bool gdUnlockConditionUnlockedGroup::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_UNLOCKED_GROUP);
}

/** gdUnlockConditionUnlockedGroup::RegisterFields @ 0x8221B080 | size: 0x20 */
void gdUnlockConditionUnlockedGroup::RegisterFields() {
    RegisterSerializedField(this, "Group", &m_group, &g_unlockGroupFieldType, 0);
}

/** gdUnlockConditionUnlockedGroup::GetTypeName @ 0x82214420 | size: 0xC */
const char* gdUnlockConditionUnlockedGroup::GetTypeName() const {
    return "Condition_Unlocked_Group";
}

/** gdUnlockConditionUnlockedGroup::IsFulfilled @ 0x8221B008 | size: 0x78 */
bool gdUnlockConditionUnlockedGroup::IsFulfilled(int, int player) {
    const int controller = GetController(player);
    const gdUnlockGroupData* const group = g_pUnlockMgr->GetGroup(m_group);
    for (int i = 0; i < group->m_itemCount; ++i) {
        if (group->m_ppItems[i]->m_states[controller].m_bLocked) {
            return false;
        }
    }
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Matches on Xbox Live
// ─────────────────────────────────────────────────────────────────────────────

/** gdUnlockConditionRankedSkunks::IsType @ 0x8221B0A0 | size: 0x48 */
bool gdUnlockConditionRankedSkunks::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_RANKED_SKUNKS);
}

void gdUnlockConditionRankedSkunks::RegisterFields() {
    RegisterSerializedField(this, "Times", &m_times, &g_xmlType_Int, 0);
}

/** gdUnlockConditionRankedSkunks::GetTypeName @ 0x822144B0 | size: 0xC */
const char* gdUnlockConditionRankedSkunks::GetTypeName() const {
    return "Condition_Ranked_Skunks";
}

/** gdUnlockConditionRankedSkunks::IsFulfilled @ 0x8221B0E8 | size: 0xA0 */
bool gdUnlockConditionRankedSkunks::IsFulfilled(int, int player) {
    return g_pGameData->IsOnlineMatch() && GetOnlineStat(player, ONLINE_STAT_SKUNKS) >= m_times;
}

/** gdUnlockConditionRankedTourneyWins::IsType @ 0x8221B1A8 | size: 0x48 */
bool gdUnlockConditionRankedTourneyWins::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_RANKED_TOURNEY_WINS);
}

/** gdUnlockConditionRankedTourneyWins::RegisterFields @ 0x8221B4C0 | size: 0x20 */
void gdUnlockConditionRankedTourneyWins::RegisterFields() {
    RegisterSerializedField(this, "AtLeast", &m_atLeast, &g_xmlType_Int, 0);
}

/** gdUnlockConditionRankedTourneyWins::GetTypeName @ 0x82214540 | size: 0xC */
const char* gdUnlockConditionRankedTourneyWins::GetTypeName() const {
    return "Condition_Ranked_Tourney_Wins";
}

/** gdUnlockConditionRankedTourneyWins::IsFulfilled @ 0x8221B1F0 | size: 0xA0 */
bool gdUnlockConditionRankedTourneyWins::IsFulfilled(int, int player) {
    return g_pGameData->IsOnlineMatch() && GetOnlineStat(player, ONLINE_STAT_TOURNAMENT_WINS) >= m_atLeast;
}

/** gdUnlockConditionRankedWinStreak::IsType @ 0x8221B290 | size: 0x48 */
bool gdUnlockConditionRankedWinStreak::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_RANKED_WIN_STREAK);
}

void gdUnlockConditionRankedWinStreak::RegisterFields() {
    RegisterSerializedField(this, "AtLeast", &m_atLeast, &g_xmlType_Int, 0);
}

/** gdUnlockConditionRankedWinStreak::GetTypeName @ 0x82214620 | size: 0xC */
const char* gdUnlockConditionRankedWinStreak::GetTypeName() const {
    return "Condition_Ranked_Win_Streak";
}

/** gdUnlockConditionRankedWinStreak::IsFulfilled @ 0x8221B2D8 | size: 0xA0 */
bool gdUnlockConditionRankedWinStreak::IsFulfilled(int, int player) {
    return g_pGameData->IsOnlineMatch() && GetOnlineStat(player, ONLINE_STAT_WIN_STREAK) >= m_atLeast;
}

/** gdUnlockConditionOnlineMatches::IsType @ 0x8221B4E0 | size: 0x48 */
bool gdUnlockConditionOnlineMatches::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_ONLINE_MATCHES);
}

/** gdUnlockConditionOnlineMatches::RegisterFields @ 0x8221B610 | size: 0x88 */
void gdUnlockConditionOnlineMatches::RegisterFields() {
    RegisterSerializedField(this, "Total", &m_total, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Wins", &m_wins, &g_xmlType_Int, 0);
    RegisterSerializedField(this, "Losses", &m_losses, &g_xmlType_Int, 0);
}

/** gdUnlockConditionOnlineMatches::GetTypeName @ 0x822146B0 | size: 0xC */
const char* gdUnlockConditionOnlineMatches::GetTypeName() const {
    return "Condition_Online_Matches";
}

/** gdUnlockConditionOnlineMatches::IsFulfilled @ 0x8221B528 | size: 0xE8 */
bool gdUnlockConditionOnlineMatches::IsFulfilled(int, int player) {
    if (!g_pGameData->IsOnlineMatch()) {
        return false;
    }
    const uint32_t wins = GetOnlineStat(player, ONLINE_STAT_WINS);
    const uint32_t losses = GetOnlineStat(player, ONLINE_STAT_LOSSES);
    return wins + losses >= m_total && wins >= m_wins && losses >= m_losses;
}

/** gdUnlockConditionSpectatedMatch::IsType @ 0x8221B378 | size: 0x48 */
bool gdUnlockConditionSpectatedMatch::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_SPECTATED_MATCH);
}

/** gdUnlockConditionSpectatedMatch::GetTypeName @ 0x82214748 | size: 0xC */
const char* gdUnlockConditionSpectatedMatch::GetTypeName() const {
    return "Condition_Spectated_Match";
}

/** gdUnlockConditionSpectatedMatch::IsFulfilled @ 0x8221B3C0 | size: 0x50 */
bool gdUnlockConditionSpectatedMatch::IsFulfilled(int event, int) {
    const bool isSpectating = lbl_825C9A2C == 2;
    return isSpectating && event == UNLOCK_EVENT_MATCH;
}

/** gdUnlockConditionHighestSkill::IsType @ 0x8221B410 | size: 0x48 */
bool gdUnlockConditionHighestSkill::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_CONDITION_HIGHEST_SKILL);
}

void gdUnlockConditionHighestSkill::RegisterFields() {
    RegisterSerializedField(this, "AtLeast", &m_atLeast, &g_xmlType_Int, 0);
}

/** gdUnlockConditionHighestSkill::GetTypeName @ 0x822147D8 | size: 0xC */
const char* gdUnlockConditionHighestSkill::GetTypeName() const {
    return "Condition_Highest_Skill";
}

/**
 * gdUnlockConditionHighestSkill::IsFulfilled @ 0x8221B458 | size: 0x68
 *
 * The original reads from a null gamer when the player has no controller.
 */
bool gdUnlockConditionHighestSkill::IsFulfilled(int, int player) {
    const uint32_t controller = GetController(player);
    if (controller >= kControllerCount) {
        return false;
    }
    const LiveManagerUnlocks::Gamer& gamer = g_pLiveManager->m_gamers[controller];
    return gamer.m_skills[1] >= m_atLeast || gamer.m_skills[0] >= m_atLeast;
}
