/**
 * live_leaderboard.hpp — rows of the Xbox Live leaderboards
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game copies a row of a leaderboard into a LeaderboardRow, a packed list of
 * the columns that leaderboard has. See rage::rlStatsView.
 */
#pragma once

#include <cstdint>

#include "platform/platform.h"
#include "rage/network/rl_schema.hpp"
#include "rage/network/rl_stats_reader.hpp"

namespace live {

// ── leaderboards of the service ─────────────────────────────────────────────

/** Those with "Unk" are not shown in the game, see hudLeaderboard. The skill has leaderboards of its own. */
enum Leaderboard : uint32_t {
    kExhibitionWeekLosses = 4,
    kExhibitionWeekWins = 5,
    kExhibitionYearWins = 7,
    kExhibitionYearLosses = 8,
    kExhibitionYearDnf = 11,
    kExhibitionWeekDnf = 12,
    kTournamentYearWins4 = 13,     // with four players
    kTournamentWeekWins4 = 14,
    kTournamentYearWins8 = 15,     // with eight players
    kTournamentWeekWins8 = 16,
    kTournamentYearLosses = 17,
    kTournamentWeekLosses = 18,
    kTournamentYearWinPercent = 19,
    kTournamentWeekWinPercent = 20,
    kTournamentYearDnf = 21,
    kTournamentWeekDnf = 22,
    kTournamentSkill = 0xFFFF0000,
    kExhibitionSkill = 0xFFFF0001,
};

// ── rows as the game keeps them ─────────────────────────────────────────────

/** Column numbers. The first three have a fixed meaning in the Xbox SDK. */
enum LeaderboardColumn : uint32_t {
    kColumnSkill       = 61,      // X_STATS_COLUMN_SKILL_SKILL
    kColumnGamesPlayed = 62,      // X_STATS_COLUMN_SKILL_GAMESPLAYED
    kColumnRating      = rage::rlStatsView::kColumnRating,
};

#pragma pack(push, 1)
struct LeaderboardValue {
    uint32_t m_columnId;        // +0x00
    uint8_t  m_type;            // +0x04  XUSER_DATA type, always 2: 64-bit integer
    int64_t  m_value;           // +0x05
};

/** The beginning of a rage::rlSchema, with `Count` values. */
template <int Count>
struct LeaderboardRow {
    int32_t          m_count;             // +0x00
    // +0x04  Bit n of the two together: value n is set. They are the 64-bit number rage::rlSchema::m_setFields.
#if TT_PLATFORM_XBOX360 || defined(__BIG_ENDIAN__)
    uint32_t         m_readMaskHigh;
    uint32_t         m_readMaskLow;
#else
    uint32_t         m_readMaskLow;
    uint32_t         m_readMaskHigh;
#endif
    LeaderboardValue m_values[Count];     // +0x0C
};
#pragma pack(pop)

constexpr uint8_t kTypeInt64 = 2;   // XUSER_DATA_TYPE_INT64

template <int Count>
void InitRow(LeaderboardRow<Count>* row, const uint32_t (&columnIds)[Count]) {
    row->m_count = Count;
    row->m_readMaskHigh = 0;
    row->m_readMaskLow = 0;
    for (int i = 0; i < Count; ++i) {
        // The original copies whatever the stack held into m_value.
        row->m_values[i] = {columnIds[i], kTypeInt64, 0};
    }
}

using SkillRow = LeaderboardRow<2>;       // skill, games played
using ExhibitionRow = LeaderboardRow<4>;
using TournamentRow = LeaderboardRow<5>;
static_assert(sizeof(SkillRow) == 0x26);
static_assert(sizeof(ExhibitionRow) == 0x40);
static_assert(sizeof(TournamentRow) == 0x4D);

// The rating is a different column each time: the values are in the order they are
// given in here.
void InitSkillRow(SkillRow* row);                       // 61, 62             @ 0x823368C0
ExhibitionRow* InitRatingRow4(ExhibitionRow* row);      // rating, 1, 2, 3    @ 0x82336948
ExhibitionRow* InitSecondRatingRow4(ExhibitionRow* row);// 1, rating, 2, 3    @ 0x82336A18
ExhibitionRow* InitFourthRatingRow4(ExhibitionRow* row);// 1, 2, 3, rating    @ 0x82336AE8
TournamentRow* InitSecondRatingRow5(TournamentRow* row);// 1, rating, 2, 3, 4 @ 0x82336BB8
TournamentRow* InitRatingRow5(TournamentRow* row);      // rating, 1, 2, 3, 4 @ 0x82336C98
TournamentRow* InitThirdRatingRow5(TournamentRow* row); // 1, 2, rating, 3, 4 @ 0x82336D78
TournamentRow* InitFifthRatingRow5(TournamentRow* row); // 1, 2, 3, 4, rating @ 0x82336E58

/** The row as the type that the functions of the engine take. */
template <int Count>
rage::rlSchema* AsSchema(LeaderboardRow<Count>* row) {
    return reinterpret_cast<rage::rlSchema*>(row);
}


}  // namespace live
