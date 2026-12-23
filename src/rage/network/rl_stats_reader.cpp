/**
 * rl_stats_reader.cpp — rage::rlStatsView and rage::rlStatsReader
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_stats_reader.hpp"

#include "rage/network/rl_schema.hpp"
#include "rage/network/rl_session_internal.hpp"
#include "xam/xapi.h"

namespace rage {

namespace {

constexpr uint32_t kSuccess = 0;            // ERROR_SUCCESS
constexpr uint32_t kThisTitle = 0;

bool IsPendingResult(uint32_t result) {
    return result == kErrorIoPending || result == kErrorIoIncomplete;
}

/** Copies a gamertag, which ends at its first zero, or after the 15th character. */
void CopyGamertag(char* target, const char* source) {
    constexpr int kMaxLength = 15;
    int length = 0;
    while (length < kMaxLength && source[length] != '\0') {
        target[length] = source[length];
        ++length;
    }
    target[length] = '\0';
}

} // namespace

// ── rlStatsView ─────────────────────────────────────────────────────────────

/** rlStatsView::IsRowSet @ 0x82372658 | size: 0x68 */
bool rlStatsView::IsRowSet(int rowIndex) const {
    const XUSER_STATS_ROW* const row = FindRow(rowIndex);
    return row == nullptr || row->dwRank != 0 || row->i64Rating != 0;
}

/**
 * rlStatsView::ReadRow @ 0x823726C0 | size: 0x128
 * Values that the row has no column for do not count as set.
 */
bool rlStatsView::ReadRow(int rowIndex, rlSchema* values) const {
    if (values != nullptr) {
        values->SetAllNil();
    }
    const XUSER_STATS_ROW* const row = FindRow(rowIndex);
    if (row == nullptr) {
        return false;
    }

    for (int i = 0; i < row->dwNumColumns; ++i) {
        const XUSER_STATS_COLUMN& column = row->pColumns[i];
        bool isWanted = false;
        for (int k = 0; k < m_columnCount && !isWanted; ++k) {
            isWanted = m_pColumnIds[k] == column.wColumnId;
        }
        if (!isWanted) {
            continue;
        }
        const int index = values->FindField(column.wColumnId);
        if (index < 0) {
            continue;
        }
        if (column.wColumnId == kColumnRating) {
            values->SetValue(index, &row->i64Rating, sizeof(row->i64Rating));
        } else {
            values->SetValue(index, &column.value.data, rlSchema::GetTypeSize(column.value.type));
        }
    }
    return true;
}

/** rlStatsView::GetGamertag @ 0x823727E8 | size: 0x58 */
const char* rlStatsView::GetGamertag(int rowIndex) const {
    const XUSER_STATS_ROW* const row = FindRow(rowIndex);
    return row != nullptr ? row->szGamertag : nullptr;
}

/** rlStatsView::ReadGamer @ 0x82372840 | size: 0x118 */
bool rlStatsView::ReadGamer(int rowIndex, netGamerId* gamer) const {
    gamer->m_name[0] = '\0';
    gamer->m_id = 0;
    const XUSER_STATS_ROW* const row = FindRow(rowIndex);
    if (row == nullptr) {
        return false;
    }
    CopyGamertag(gamer->m_name, row->szGamertag);
    gamer->m_id = row->xuid;
    return true;
}

/** GetFriendId @ 0x82372958 | size: 0xD0 */
void GetFriendId(const XONLINE_FRIEND& person, netGamerId* gamer) {
    gamer->m_id = 0;
    gamer->m_name[0] = '\0';
    gamer->m_id = person.xuid;
    CopyGamertag(gamer->m_name, person.szGamertag);
}

// ── rlStatsReader ───────────────────────────────────────────────────────────

/** rlStatsReader::rlStatsReader @ 0x82372A28 | size: 0x78 */
rlStatsReader::rlStatsReader() {
    Reset();
}

rlStatsReader::~rlStatsReader() {
    Reset();
    if (m_hEvent != nullptr) {
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlStatsReader::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

void rlStatsReader::CloseEnumerator() {
    if (m_hEnumerator != nullptr) {
        sysIpcHandle_Close(m_hEnumerator);
        m_hEnumerator = nullptr;
    }
}

void rlStatsReader::PrepareOverlapped() {
    m_overlapped = {};
    if (m_hEvent == nullptr) {
        m_hEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    }
    m_overlapped.hEvent = m_hEvent;
}

/** rlStatsReader::Reset @ 0x82372AA0 | size: 0xD8 */
void rlStatsReader::Reset() {
    constexpr uint32_t kTimeoutMs = 5000;
    if (IsPending()) {
        nop_8240E6D0("Reset() called while read is pending");
        sysThread_WaitTimeout(m_hEvent, kTimeoutMs);
    }
    CloseEnumerator();
    m_pResults = nullptr;
    m_viewCount = 0;
    m_pBuffer = nullptr;
    m_bufferSize = 0;
    for (rlStatsView*& view : m_pViews) {
        view = nullptr;
    }
    SetStatus(kIdle);
}

/** rlStatsReader::Configure @ 0x823732B0 | size: 0xB8 */
void rlStatsReader::Configure(rlStatsView* const* views, int viewCount) {
    for (int i = 0; i < viewCount; ++i) {
        rlStatsView* const view = views[i];
        const int32_t columnCount = view->m_columnCount;
        nop_8240E6D0("Configuring leaderboard:0x%08x, columns:%d...", view->m_leaderboard, columnCount);
        m_pViews[i] = view;
        m_specs[i].dwViewId = static_cast<uint32_t>(view->m_leaderboard);
        m_specs[i].dwNumColumnIds = static_cast<uint32_t>(columnCount);
        for (int k = 0; k < columnCount; ++k) {
            m_specs[i].rgwColumnIds[k] = static_cast<uint16_t>(view->m_pColumnIds[k]);
        }
    }
    m_viewCount = viewCount;
}

/** rlStatsReader::ReadGamers @ 0x82372B78 | size: 0x248 */
bool rlStatsReader::ReadGamers(const netGamerId* gamers, int gamerCount, rlStatsView* const* views, int viewCount,
                               void* buffer, uint32_t bufferSize) {
    if (IsPending()) {
        nop_8240E6D0("Attempt to read leaderboard while another read is pending");
        Reset();
        SetStatus(kFailed);
        return false;
    }

    Reset();
    Configure(views, viewCount);
    m_pBuffer = buffer;
    m_bufferSize = bufferSize;
    PrepareOverlapped();
    for (int i = 0; i < gamerCount; ++i) {
        m_gamers[i] = gamers[i].m_id;
    }

    // Without a buffer the call only tells how large it must be.
    uint32_t sizeNeeded = 0;
    uint32_t result = XUserReadStats(kThisTitle, static_cast<uint32_t>(gamerCount), m_gamers,
                                     static_cast<uint32_t>(m_viewCount), m_specs, &sizeNeeded, nullptr, nullptr);
    if (sizeNeeded > m_bufferSize) {
        nop_8240E6D0("Error:%d computing stats buffer size - expected:%d, got:%d\n", result, m_bufferSize, sizeNeeded);
        Reset();
        SetStatus(kFailed);
        return false;
    }
    nop_8240E6D0("Buffer size - expected:%d, got:%d", m_bufferSize, sizeNeeded);

    m_pResults = static_cast<const XUSER_STATS_READ_RESULTS*>(m_pBuffer);
    result = XUserReadStats(kThisTitle, static_cast<uint32_t>(gamerCount), m_gamers,
                            static_cast<uint32_t>(m_viewCount), m_specs, &sizeNeeded, m_pBuffer, &m_overlapped);
    if (result != kSuccess && !IsPendingResult(result)) {
        LogSessionError("XUserReadStats()", result, &m_overlapped);
        Reset();
        SetStatus(kFailed);
        return false;
    }
    SetStatus(result == kSuccess ? kSucceeded : kPending);
    return true;
}

rlStatsReader::Status rlStatsReader::StartEnumeration(uint32_t result, uint32_t sizeNeeded, void* buffer) {
    const auto bufferSize = static_cast<int32_t>(m_bufferSize);
    if (static_cast<int32_t>(sizeNeeded) > bufferSize) {
        nop_8240E6D0("Error:%d computing stats buffer size - expected:%d, got:%d\n", result, bufferSize, sizeNeeded);
        Reset();
        return kFailed;
    }
    nop_8240E6D0("Buffer size - expected:%d, got:%d", m_bufferSize, sizeNeeded);
    if (result != kSuccess) {
        m_hEnumerator = nullptr;
        nop_8240E6D0("Couldn't create stats enumerator - error:%d.", result);
        Reset();
        return kFailed;
    }

    PrepareOverlapped();
    m_pResults = static_cast<const XUSER_STATS_READ_RESULTS*>(m_pBuffer);
    xam_7948_g(m_hEnumerator, buffer, sizeNeeded, nullptr, &m_overlapped);
    return kPending;
}

/** rlStatsReader::ReadAroundGamer @ 0x82372DC0 | size: 0x1C8 */
bool rlStatsReader::ReadAroundGamer(const netGamerId& gamer, rlStatsView* const* views, int /*viewCount*/,
                                    void* buffer, int32_t bufferSize) {
    Status status = kFailed;
    if (IsPending()) {
        nop_8240E6D0("Attempt to read leaderboard while another read is pending");
        Reset();
    } else {
        Reset();
        Configure(views, 1);
        m_pBuffer = buffer;
        m_bufferSize = static_cast<uint32_t>(bufferSize);
        uint32_t sizeNeeded = 0;
        const uint32_t result = XUserCreateStatsEnumeratorByXuid(
            kThisTitle, gamer.m_id, static_cast<uint32_t>(views[0]->m_maxRows), 1, m_specs, &sizeNeeded, &m_hEnumerator);
        status = StartEnumeration(result, sizeNeeded, buffer);
    }
    SetStatus(status);
    return status == kPending;
}

/** rlStatsReader::ReadFromRank @ 0x82372F88 | size: 0x1C8 */
bool rlStatsReader::ReadFromRank(int rankOffset, rlStatsView* const* views, int /*viewCount*/, void* buffer,
                                 int32_t bufferSize) {
    Status status = kFailed;
    if (IsPending()) {
        nop_8240E6D0("Attempt to read leaderboard while another read is pending");
        Reset();
    } else {
        Reset();
        Configure(views, 1);
        m_pBuffer = buffer;
        m_bufferSize = static_cast<uint32_t>(bufferSize);
        uint32_t sizeNeeded = 0;
        const uint32_t result = XUserCreateStatsEnumeratorByRank(
            kThisTitle, static_cast<uint32_t>(rankOffset + 1), static_cast<uint32_t>(views[0]->m_maxRows), 1, m_specs,
            &sizeNeeded, &m_hEnumerator);
        status = StartEnumeration(result, sizeNeeded, buffer);
    }
    SetStatus(status);
    return status == kPending;
}

/** rlStatsReader::Update @ 0x82373150 | size: 0x160 */
void rlStatsReader::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t itemCount;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &itemCount, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result == kSuccess) {
        for (int i = 0; i < m_viewCount; ++i) {
            m_pViews[i]->m_pResults = &m_pResults->pViews[i];
            nop_8240E6D0("Retrieved %d rows of stats for leaderboard:0x%08x", m_pViews[i]->m_pResults->dwNumRows,
                         m_pViews[i]->m_leaderboard);
        }
    } else {
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
    }
    SetStatus(result == kSuccess ? kSucceeded : kFailed);
    CloseEnumerator();
}

} // namespace rage
