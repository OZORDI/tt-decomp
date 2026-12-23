/**
 * live_leaderboard.hpp — rows of the Xbox Live leaderboards
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The result of a leaderboard read is an XUSER_STATS_VIEW of the Xbox SDK. The
 * game copies a row of it into a LeaderboardRow, a packed list of the columns
 * that leaderboard has.
 */
#pragma once

#include <cstdint>

namespace live {

// ── results as the system returns them ──────────────────────────────────────
// Pointers inside these structures are 32-bit guest addresses.

/** XUSER_STATS_COLUMN */
struct StatsColumn {
    uint16_t m_columnId;        // +0x00
    uint8_t  m_unk02[6];
    uint8_t  m_type;            // +0x08  XUSER_DATA type
    uint8_t  m_unk09[7];
    uint8_t  m_value[8];        // +0x10
};
static_assert(sizeof(StatsColumn) == 0x18);

/** XUSER_STATS_ROW */
struct StatsRow {
    uint64_t m_xuid;            // +0x00
    uint32_t m_rank;            // +0x08
    uint32_t m_unk0C;
    int64_t  m_rating;          // +0x10
    char     m_gamertag[16];    // +0x18
    int32_t  m_columnCount;     // +0x28
    uint32_t m_pColumns;        // +0x2C  StatsColumn[]
};
static_assert(sizeof(StatsRow) == 0x30);

/** XUSER_STATS_VIEW */
struct StatsView {
    uint32_t m_viewId;          // +0x00
    uint32_t m_totalRowCount;   // +0x04
    int32_t  m_rowCount;        // +0x08
    uint32_t m_pRows;           // +0x0C  StatsRow[]
};

// ── rows as the game keeps them ─────────────────────────────────────────────

/** Column numbers. The first three have a fixed meaning in the Xbox SDK. */
enum LeaderboardColumn : uint32_t {
    kColumnSkill       = 61,      // X_STATS_COLUMN_SKILL_SKILL
    kColumnGamesPlayed = 62,      // X_STATS_COLUMN_SKILL_GAMESPLAYED
    kColumnRating      = 0xFFFE,  // the rating of the row, not a real column
};

#pragma pack(push, 1)
struct LeaderboardValue {
    uint32_t m_columnId;        // +0x00
    uint8_t  m_type;            // +0x04  XUSER_DATA type, always 2: 64-bit integer
    int64_t  m_value;           // +0x05
};

/**
 * `Count` values. xam_utils.c, whose functions search the list, calls this
 * structure PropertyList.
 */
template <int Count>
struct LeaderboardRow {
    int32_t          m_count;             // +0x00
    uint32_t         m_readMaskHigh;      // +0x04  bit n of the two together: value n was found
    uint32_t         m_readMaskLow;       // +0x08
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

// Six rows exist because the rating is a different column each time: the values
// are in the order they are given in here.
void InitSkillRow(SkillRow* row);                       // 61, 62             @ 0x823368C0
ExhibitionRow* InitRatingRow4(ExhibitionRow* row);      // rating, 1, 2, 3    @ 0x82336948
ExhibitionRow* InitSecondRatingRow4(ExhibitionRow* row);// 1, rating, 2, 3    @ 0x82336A18
TournamentRow* InitSecondRatingRow5(TournamentRow* row);// 1, rating, 2, 3, 4 @ 0x82336BB8
TournamentRow* InitRatingRow5(TournamentRow* row);      // rating, 1, 2, 3, 4 @ 0x82336C98

/** Stores a value if `size` is that of its type. @ 0x823720E0 */
bool SetRowValue(void* row, int index, const void* value, int size);

// ── reader ──────────────────────────────────────────────────────────────────

struct RowGamer {
    char     m_gamertag[16];    // +0x00
    uint64_t m_xuid;            // +0x10
};

/** One leaderboard read. Only the fields used here are known. */
struct LeaderboardReader {
    uint8_t  m_unk00[0x10];
    int32_t  m_columnCount;     // +0x10  columns that were asked for
    uint32_t m_pColumnIds;      // +0x14  uint32_t[]
    uint32_t m_pView;           // +0x18  StatsView, null before the read
    uint8_t  m_unk1C[4];

    int GetRowCount() const;    // inlined everywhere in the original
    /** False if the player has no entry. Also true for a row that does not exist. @ 0x82372658 */
    bool IsRowSet(int rowIndex) const;
    /** Copies the columns `row` has a place for. @ 0x823726C0 */
    bool ReadRow(int rowIndex, void* row) const;
    /** @ 0x82372840 */
    bool ReadRowGamer(int rowIndex, RowGamer* gamer) const;

private:
    const StatsRow* FindRow(int rowIndex) const;
};
static_assert(sizeof(LeaderboardReader) == 0x20);

}  // namespace live
