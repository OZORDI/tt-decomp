/**
 * rl_stats_reader.hpp — reads the leaderboards of Xbox Live
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_gamer_id.hpp"
#include "rage/network/rl_notifier.hpp"
#include "xam/content.h"
#include "xam/session.h"

namespace rage {

class rlSchema;

/** Makes the id of a friend. @ 0x82372958 */
void GetFriendId(const XONLINE_FRIEND& person, netGamerId* gamer);

/** A leaderboard to read: which columns, and after the read what was found. vtable @ 0x82068198 */
class rlStatsView {
public:
    static constexpr int kInvalidLeaderboard = -1;
    static constexpr int kInvalidRank = -1;
    static constexpr uint32_t kColumnRating = 0xFFFE;   // the rating of the row, not a real column

    /** `columnIds` is memory for `columnCapacity` numbers. */
    rlStatsView(int32_t maxRows, int32_t columnCapacity, uint32_t* columnIds)
        : m_maxRows(maxRows), m_columnCapacity(columnCapacity), m_pColumnIds(columnIds) {}
    virtual ~rlStatsView() = 0;   // [0] pure in the original as well, that of rlConcreteStatsView is @ 0x82336FB0

    void AddColumn(uint32_t id) { m_pColumnIds[m_columnCount++] = id; }

    /** Memory for the results of this leaderboard, with some to spare. Inlined in the original. */
    uint32_t GetBufferSize() const {
        constexpr uint32_t kSpare = 4;
        const uint32_t columnsSize = static_cast<uint32_t>(m_columnCount) * (sizeof(XUSER_STATS_COLUMN) + kSpare);
        const uint32_t rowsSize = static_cast<uint32_t>(m_maxRows) * (sizeof(XUSER_STATS_ROW) + kSpare + columnsSize);
        return sizeof(XUSER_STATS_READ_RESULTS) + sizeof(XUSER_STATS_VIEW) + rowsSize;
    }

    /** Rows that were found, and rows that the leaderboard has. Inlined in the original. */
    int GetRowCount() const { return m_pResults != nullptr ? m_pResults->dwNumRows : 0; }
    int GetTotalRowCount() const { return m_pResults != nullptr ? m_pResults->dwTotalViewRows : 0; }

    /** False if the player has no entry. Also true for a row that does not exist. @ 0x82372658 */
    bool IsRowSet(int rowIndex) const;
    /** kInvalidRank for a row that does not exist. Inlined in the original. */
    int GetRank(int rowIndex) const {
        const XUSER_STATS_ROW* const row = FindRow(rowIndex);
        return row != nullptr ? static_cast<int>(row->dwRank) : kInvalidRank;
    }
    /** Copies the columns that `values` has a place for. @ 0x823726C0 */
    bool ReadRow(int rowIndex, rlSchema* values) const;
    /** Null for a row that does not exist. @ 0x823727E8 */
    const char* GetGamertag(int rowIndex) const;
    /** @ 0x82372840 */
    bool ReadGamer(int rowIndex, netGamerId* gamer) const;

    int32_t   m_leaderboard = kInvalidLeaderboard;      // +0x04
    int32_t   m_maxRows;                                // +0x08
    int32_t   m_columnCapacity;                         // +0x0C
    int32_t   m_columnCount = 0;                        // +0x10
    uint32_t* m_pColumnIds;                             // +0x14
    const XUSER_STATS_VIEW* m_pResults = nullptr;       // +0x18  null before the read

private:
    const XUSER_STATS_ROW* FindRow(int rowIndex) const {
        return rowIndex >= 0 && rowIndex < GetRowCount() ? &m_pResults->pRows[rowIndex] : nullptr;
    }
};

inline rlStatsView::~rlStatsView() = default;

/** A view with the memory for its column numbers. vtable of rlConcreteStatsView<11, 1> @ 0x82064F50 */
template <int MaxRows, int MaxColumns> class rlConcreteStatsView : public rlStatsView {
public:
    rlConcreteStatsView() : rlStatsView(MaxRows, MaxColumns, m_columnIds) {
        for (uint32_t& id : m_columnIds) {
            id = static_cast<uint32_t>(-1);
        }
    }

private:
    uint32_t m_columnIds[MaxColumns];                   // +0x1C
};

/**
 * rage::rlStatsReader — vtable @ 0x82068310, that of its list of handlers, 0x650 bytes
 * Runs one read at a time and tells its handlers when the status changes.
 */
class rlStatsReader {
public:
    enum Status : int32_t {
        kIdle = 0,
        kPending = 1,
        kSucceeded = 2,
        kFailed = 3,
    };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlStatsReader, void>;
    static constexpr int kMaxViews = 10;
    static constexpr int kMaxGamers = 16;

    rlStatsReader();                                    // @ 0x82372A28
    ~rlStatsReader();                                   // inlined in the original

    Status GetStatus() const { return m_status; }
    bool IsPending() const { return m_status == kPending; }

    /** Forgets the results. Gives a read five seconds to end. @ 0x82372AA0 */
    void Reset();

    /** Reads the rows of these gamers in each of the views. @ 0x82372B78 */
    bool ReadGamers(const netGamerId* gamers, int gamerCount, rlStatsView* const* views, int viewCount,
                    void* buffer, uint32_t bufferSize);
    /** Reads the rows around that of a gamer. Only the first view is read. @ 0x82372DC0 */
    bool ReadAroundGamer(const netGamerId& gamer, rlStatsView* const* views, int viewCount, void* buffer,
                         int32_t bufferSize);
    /** Reads the rows after the first `rankOffset` ones. Only the first view is read. @ 0x82372F88 */
    bool ReadFromRank(int rankOffset, rlStatsView* const* views, int viewCount, void* buffer,
                      int32_t bufferSize);

    /** Notices the end of a read. @ 0x82373150 */
    void Update();

    Notifier m_notifier;                                // +0x000

private:
    /** Tells the system about the columns of the views. @ 0x823732B0 */
    void Configure(rlStatsView* const* views, int viewCount);
    void CloseEnumerator();                             // inlined in the original
    void SetStatus(Status status);                      // inlined in the original
    /** Starts the read of the rows that the enumerator was made for. Inlined in the original. */
    Status StartEnumeration(uint32_t result, uint32_t sizeNeeded, void* buffer);

    Status   m_status = kIdle;                          // +0x01C
    rlStatsView* m_pViews[kMaxViews];                   // +0x020
    int32_t  m_viewCount = 0;                           // +0x048
    void*    m_pBuffer = nullptr;                       // +0x04C
    uint32_t m_bufferSize = 0;                          // +0x050
    void*    m_hEvent = nullptr;                        // +0x054
    void*    m_hEnumerator = nullptr;                   // +0x058
    XOVERLAPPED m_overlapped;                           // +0x05C
    uint64_t m_gamers[kMaxGamers];                      // +0x078
    XUSER_STATS_SPEC m_specs[kMaxViews];                // +0x0F8
    const XUSER_STATS_READ_RESULTS* m_pResults = nullptr;   // +0x648  at the start of the buffer
};

} // namespace rage
