/**
 * live_leaderboard.cpp — rows of the Xbox Live leaderboards
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/network/live_leaderboard.hpp"

#include <cstring>

extern "C" {
int32_t xam_2030_g(const void* row, uint32_t columnId);   // @ 0x82372030  index of a value, or -1
const void* xam_2560_g(const void* row, int32_t index);   // @ 0x82372560  a value, or null
}

namespace live {

namespace {

constexpr uint8_t kTypeInt64 = 2;

template <typename T>
const T* FromGuest(uint32_t address) {
    return reinterpret_cast<const T*>(static_cast<uintptr_t>(address));
}

/** The function 0x823724B0, which is private to xam_utils.c. -1 for a type a row cannot hold. */
int GetTypeSize(uint8_t type) {
    switch (type) {
    case 0: case 1: case 5:
        return 4;
    case 2: case 7:
        return 8;
    default:
        return -1;
    }
}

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

}  // namespace

/** InitSkillRow @ 0x823368C0 | size: 0x88 */
void InitSkillRow(SkillRow* row) {
    InitRow(row, {kColumnSkill, kColumnGamesPlayed});
}

/** InitRatingRow4 @ 0x82336948 | size: 0xD0 */
ExhibitionRow* InitRatingRow4(ExhibitionRow* row) {
    InitRow(row, {kColumnRating, 1, 2, 3});
    return row;
}

/** InitSecondRatingRow4 @ 0x82336A18 | size: 0xD0 */
ExhibitionRow* InitSecondRatingRow4(ExhibitionRow* row) {
    InitRow(row, {1, kColumnRating, 2, 3});
    return row;
}

/** InitSecondRatingRow5 @ 0x82336BB8 | size: 0xDC */
TournamentRow* InitSecondRatingRow5(TournamentRow* row) {
    InitRow(row, {1, kColumnRating, 2, 3, 4});
    return row;
}

/** InitRatingRow5 @ 0x82336C98 | size: 0xDC */
TournamentRow* InitRatingRow5(TournamentRow* row) {
    InitRow(row, {kColumnRating, 1, 2, 3, 4});
    return row;
}

/**
 * SetRowValue @ 0x823720E0 | size: 0x7C
 */
bool SetRowValue(void* row, int index, const void* value, int size) {
    auto* target = static_cast<LeaderboardValue*>(const_cast<void*>(xam_2560_g(row, index)));
    if (target == nullptr || GetTypeSize(target->m_type) != size) {
        return false;
    }
    std::memcpy(&target->m_value, value, static_cast<size_t>(size));
    auto* header = static_cast<LeaderboardRow<1>*>(row);
    if (index < 32) {
        header->m_readMaskLow |= 1u << index;
    } else if (index < 64) {
        header->m_readMaskHigh |= 1u << (index - 32);
    }
    return true;
}

int LeaderboardReader::GetRowCount() const {
    return m_pView != 0 ? FromGuest<StatsView>(m_pView)->m_rowCount : 0;
}

const StatsRow* LeaderboardReader::FindRow(int rowIndex) const {
    if (rowIndex < 0 || rowIndex >= GetRowCount()) {
        return nullptr;
    }
    return FromGuest<StatsRow>(FromGuest<StatsView>(m_pView)->m_pRows) + rowIndex;
}

/** LeaderboardReader::IsRowSet @ 0x82372658 | size: 0x68 */
bool LeaderboardReader::IsRowSet(int rowIndex) const {
    const StatsRow* source = FindRow(rowIndex);
    return source == nullptr || source->m_rank != 0 || source->m_rating != 0;
}

/**
 * LeaderboardReader::ReadRow @ 0x823726C0 | size: 0x128
 *
 * Values the row has no column for keep what they held.
 */
bool LeaderboardReader::ReadRow(int rowIndex, void* row) const {
    if (row != nullptr) {
        auto* header = static_cast<LeaderboardRow<1>*>(row);
        header->m_readMaskHigh = 0;
        header->m_readMaskLow = 0;
    }
    const StatsRow* source = FindRow(rowIndex);
    if (source == nullptr) {
        return false;
    }

    const StatsColumn* columns = FromGuest<StatsColumn>(source->m_pColumns);
    const uint32_t* wantedIds = FromGuest<uint32_t>(m_pColumnIds);
    for (int i = 0; i < source->m_columnCount; ++i) {
        const StatsColumn& column = columns[i];
        bool isWanted = false;
        for (int k = 0; k < m_columnCount && !isWanted; ++k) {
            isWanted = wantedIds[k] == column.m_columnId;
        }
        if (!isWanted) {
            continue;
        }
        const int index = xam_2030_g(row, column.m_columnId);
        if (index < 0) {
            continue;
        }
        if (column.m_columnId == kColumnRating) {
            SetRowValue(row, index, &source->m_rating, sizeof(source->m_rating));
        } else {
            SetRowValue(row, index, column.m_value, GetTypeSize(column.m_type));
        }
    }
    return true;
}

/** LeaderboardReader::ReadRowGamer @ 0x82372840 | size: 0x118 */
bool LeaderboardReader::ReadRowGamer(int rowIndex, RowGamer* gamer) const {
    gamer->m_gamertag[0] = '\0';
    gamer->m_xuid = 0;
    const StatsRow* source = FindRow(rowIndex);
    if (source == nullptr) {
        return false;
    }
    size_t length = 0;
    while (length < sizeof(gamer->m_gamertag) - 1 && source->m_gamertag[length] != '\0') {
        gamer->m_gamertag[length] = source->m_gamertag[length];
        ++length;
    }
    gamer->m_gamertag[length] = '\0';
    gamer->m_xuid = source->m_xuid;
    return true;
}

}  // namespace live
