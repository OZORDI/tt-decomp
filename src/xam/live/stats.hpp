/**
 * stats.hpp - what the console reads of the leaderboards
 * Rockstar Presents Table Tennis
 */
#pragma once

#include "xam/live/requests.hpp"
#include "xam/session.h"

namespace xlive::stats {

/** Of the message that XUserReadStats sends. */
struct ReadArguments {
    uint32_t title, xuidCount;
    const uint64_t* xuids;
    uint32_t specCount;
    const XUSER_STATS_SPEC* specs;
    uint32_t resultSize;
    XUSER_STATS_READ_RESULTS* results;
};

uint32_t Read(const ReadArguments& arguments, XOVERLAPPED* overlapped);

/** Rows that belong together in one leaderboard. */
struct Range {
    bool m_isByRank;
    uint64_t m_start;           // a rank, or the player in the middle
    uint32_t m_rowCount;
    XUSER_STATS_SPEC m_spec;
};

uint32_t GetSize(const Range& range);
requests::Outcome Read(const Range& range, void* results, uint32_t resultSize);

}  // namespace xlive::stats
