/**
 * rl_achievement.cpp — reads and awards achievements
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_achievement.hpp"

#include "rage/network/rl_gamer.hpp"
#include "rage/network/rl_session_internal.hpp"

namespace rage {

// ── rlAchievementReader ─────────────────────────────────────────────────────

rlAchievementReader::~rlAchievementReader() {
    Reset();
    if (m_hEvent != nullptr) {
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlAchievementReader::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

/** rlAchievementReader::Reset @ 0x82426218 | size: 0xBC */
void rlAchievementReader::Reset() {
    if (IsPending()) {
        rage_DebugLog("Reset() called while read is pending");
        WaitForPendingCall(m_hEvent);
    }
    if (m_hEnumerator != nullptr) {
        sysIpcHandle_Close(m_hEnumerator);
        m_hEnumerator = nullptr;
    }
    m_maxCount = 0;
    m_count = 0;
    m_pAchievements = nullptr;
    m_pRequestor = nullptr;
    m_pGamer = nullptr;
    SetStatus(kIdle);
}

/** rlAchievementReader::Read @ 0x824262D8 | size: 0x1BC. In the original the only value of maxCount is built in: 29. */
bool rlAchievementReader::Read(const rlGamer* requestor, const rlGamer* gamer, XACHIEVEMENT_DETAILS* buffer,
                               int maxCount) {
    constexpr uint32_t kAllDetails = 0xFFFFFFFF;   // XACHIEVEMENT_DETAILS_ALL

    rage_DebugLog("Reading achievements...");
    if (IsPending()) {
        rage_DebugLog("Attempt to read achievements while another read is pending");
        Reset();
        SetStatus(kFailed);
        return false;
    }
    Reset();

    const bool isLocal = gamer->IsLocal();
    const uint32_t user = static_cast<uint32_t>(isLocal ? gamer->GetLocalIndex() : requestor->GetLocalIndex());
    const uint64_t xuid = isLocal ? 0 : gamer->GetId().m_id;
    if (m_hEnumerator != nullptr) {   // Reset() has already closed it
        sysIpcHandle_Close(m_hEnumerator);
        m_hEnumerator = nullptr;
    }
    uint32_t bufferSize = 0;
    const uint32_t result = XUserCreateAchievementEnumerator(0, user, xuid, kAllDetails, 0,
                                                             static_cast<uint32_t>(maxCount), &bufferSize,
                                                             &m_hEnumerator);
    if (result != 0) {
        m_hEnumerator = nullptr;
        rage_DebugLog("Couldn't create achievement enumerator - error:%d.\n", result);
        Reset();
        SetStatus(kFailed);
        return false;
    }

    PrepareOverlapped(m_overlapped, m_hEvent);
    XEnumerate(m_hEnumerator, buffer, bufferSize, nullptr, &m_overlapped);
    m_pRequestor = requestor;
    m_pGamer = gamer;
    m_pAchievements = buffer;
    m_maxCount = maxCount;
    SetStatus(kPending);
    return true;
}

/** rlAchievementReader::Update @ 0x824264B8 | size: 0x13C. After an error the status ends as kIdle, not kFailed. */
void rlAchievementReader::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t count;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &count, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result == 0) {
        rage_DebugLog("Requestor:\"%s\" - read %d achievements", m_pRequestor->GetName(), count);
        m_count = static_cast<int32_t>(count);
        SetStatus(kSucceeded);
    } else {
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
        SetStatus(kFailed);
        Reset();
    }
    sysIpcHandle_Close(m_hEnumerator);
    m_hEnumerator = nullptr;
    m_pRequestor = nullptr;
    m_pGamer = nullptr;
}

// ── rlAchievementWriter ─────────────────────────────────────────────────────

/** An event that is not in use stays open. */
rlAchievementWriter::~rlAchievementWriter() {
    if (IsPending()) {
        rage_DebugLog("Destructor called while write is pending");
        WaitForPendingCall(m_hEvent);
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlAchievementWriter::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

/** rlAchievementWriter::Write @ 0x82424B30 | size: 0x154. The status becomes kIdle if this fails. */
bool rlAchievementWriter::Write(const rlGamer* gamer, uint32_t achievementId) {
    Status status = kIdle;
    if (IsPending()) {
        rage_DebugLog("Attempt to write achievement while another write is pending");
    } else {
        m_achievement = {static_cast<uint32_t>(gamer->GetLocalIndex()), achievementId};
        PrepareOverlapped(m_overlapped, m_hEvent);
        const uint32_t result = XUserWriteAchievements(1, &m_achievement, &m_overlapped);
        if (result == 0 || IsPendingResult(result)) {
            status = result == 0 ? kSucceeded : kPending;
            m_pGamer = gamer;
            m_achievementId = achievementId;
        } else {
            LogSessionError("XUserWriteAchievements()", result, &m_overlapped);
        }
    }
    SetStatus(status);
    return status != kIdle;
}

/** rlAchievementWriter::Update @ 0x82424C88 | size: 0xEC */
void rlAchievementWriter::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t unused;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &unused, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result != 0) {
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
    }
    SetStatus(result == 0 ? kSucceeded : kFailed);
    m_pGamer = nullptr;
}

} // namespace rage
