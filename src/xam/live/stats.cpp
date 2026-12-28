/**
 * stats.cpp - what the console reads of the leaderboards
 * Rockstar Presents Table Tennis
 */
#include "xam/live/stats.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

#include "xam/live/buffer.hpp"
#include "xam/live/service.hpp"

namespace xlive::stats {
namespace {

using requests::Outcome;

constexpr uint32_t kErrorFunctionFailed = 1627;
constexpr uint32_t kErrorInsufficientBuffer = 122;

/** As XUserReadStats and rlStatsView::GetBufferSize count it. */
uint32_t GetSize(const std::vector<XUSER_STATS_SPEC>& specs, uint32_t rowCount) {
    constexpr uint32_t kSpare = 4;
    size_t size = sizeof(XUSER_STATS_READ_RESULTS) + specs.size() * sizeof(XUSER_STATS_VIEW);
    for (const XUSER_STATS_SPEC& spec : specs) {
        size += rowCount * (sizeof(XUSER_STATS_ROW) + kSpare + spec.dwNumColumnIds * (sizeof(XUSER_STATS_COLUMN) + kSpare));
    }
    return static_cast<uint32_t>(size);
}

void WriteRow(const json& source, const XUSER_STATS_SPEC& spec, Buffer& buffer, XUSER_STATS_ROW& row) {
    constexpr uint16_t kRating = 0xFFFE;        // the rating of the row, not a real column
    constexpr uint8_t kInt64 = 2;

    row.xuid = FromHex(Get(source, "xuid", ""));
    row.dwRank = Get(source, "rank", 0u);
    row.i64Rating = Get(source, "rating", int64_t{0});
    std::snprintf(row.szGamertag, sizeof(row.szGamertag), "%s", Get(source, "gamertag", "").c_str());
    const json columns = Get(source, "columns", json::object());
    row.dwNumColumns = static_cast<int32_t>(spec.dwNumColumnIds);
    row.pColumns = buffer.Add<XUSER_STATS_COLUMN>(spec.dwNumColumnIds);
    for (uint32_t i = 0; i < spec.dwNumColumnIds; ++i) {
        const uint16_t id = spec.rgwColumnIds[i];
        row.pColumns[i].wColumnId = id;
        row.pColumns[i].value.type = kInt64;
        row.pColumns[i].value.data.i64Data = id == kRating ? row.i64Rating : Get(columns, std::to_string(id), int64_t{0});
    }
}

/** `boards` has one entry for each spec. */
void Write(const json& boards, const std::vector<XUSER_STATS_SPEC>& specs, uint32_t rowCount, void* results, uint32_t size) {
    Buffer buffer(results, size);
    auto* const header = buffer.Add<XUSER_STATS_READ_RESULTS>(1);
    header->dwNumViews = static_cast<uint32_t>(specs.size());
    header->pViews = buffer.Add<XUSER_STATS_VIEW>(specs.size());
    for (size_t i = 0; i < specs.size(); ++i) {
        const json rows = Get(boards[i], "rows", json::array());
        const size_t count = std::min<size_t>(rows.size(), rowCount);
        XUSER_STATS_VIEW& view = header->pViews[i];
        view.dwViewId = specs[i].dwViewId;
        view.dwTotalViewRows = Get(boards[i], "total", 0);
        view.dwNumRows = static_cast<int32_t>(count);
        view.pRows = buffer.Add<XUSER_STATS_ROW>(count);
        for (size_t k = 0; k < count; ++k) {
            WriteRow(rows[k], specs[i], buffer, view.pRows[k]);
        }
    }
}

/** The game asks again at once, so the same message is written only once. */
Outcome Fail(const Reply& reply) {
    static std::string s_message;       // only the thread of the reads comes here
    if (const std::string message = reply.GetMessage(); message != s_message) {
        s_message = message;
        std::fprintf(stderr, "[live] leaderboards: %s\n", message.c_str());
    }
    return {kErrorFunctionFailed, 0, nullptr};
}

}  // namespace

uint32_t Read(const ReadArguments& arguments, XOVERLAPPED* overlapped) {
    const std::vector<XUSER_STATS_SPEC> specs(arguments.specs, arguments.specs + arguments.specCount);
    json boards = json::array(), players = json::array();
    for (const XUSER_STATS_SPEC& spec : specs) {
        boards.push_back(spec.dwViewId);
    }
    for (uint32_t i = 0; i < arguments.xuidCount; ++i) {
        players.push_back(ToHex(arguments.xuids[i]));
    }
    const uint32_t rowCount = arguments.xuidCount;
    return requests::Start(requests::Queue::kReads, overlapped,
                           [=, results = arguments.results, size = arguments.resultSize]() -> Outcome {
        const Reply reply = Call("POST", "leaderboards/read", {{"boards", boards}, {"players", players}});
        const json read = Get(reply.m_body, "boards", json::array());
        if (!reply.IsOk() || read.size() != specs.size()) {
            return Fail(reply);
        }
        if (GetSize(specs, rowCount) > size) {
            return {kErrorInsufficientBuffer, 0, nullptr};
        }
        return {0, 0, [=] { Write(read, specs, rowCount, results, size); }};
    });
}

uint32_t GetSize(const Range& range) { return GetSize({range.m_spec}, range.m_rowCount); }

Outcome Read(const Range& range, void* results, uint32_t resultSize) {
    const std::string start = range.m_isByRank ? "rank=" + std::to_string(range.m_start) : "around=" + ToHex(range.m_start);
    const Reply reply = Call("GET", "leaderboards/" + std::to_string(range.m_spec.dwViewId) + "?" + start +
                                        "&count=" + std::to_string(range.m_rowCount));
    if (!reply.IsOk()) {
        return Fail(reply);
    }
    if (GetSize(range) > resultSize) {
        return {kErrorInsufficientBuffer, 0, nullptr};
    }
    const size_t rowCount = Get(reply.m_body, "rows", json::array()).size();
    const auto count = static_cast<uint32_t>(std::min<size_t>(rowCount, range.m_rowCount));     // that Write() has room for
    return {0, count, [=, board = reply.m_body] { Write(json::array({board}), {range.m_spec}, range.m_rowCount, results, resultSize); }};
}

}  // namespace xlive::stats
