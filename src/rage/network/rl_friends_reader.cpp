/**
 * rl_friends_reader.cpp — reads the list of friends of a gamer
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_friends_reader.hpp"

#include <cstring>

#include "rage/network/rl_gamer.hpp"
#include "rage/network/rl_session_internal.hpp"

namespace rage {

rlFriendsReader::~rlFriendsReader() {
    Reset();
    if (m_hEvent != nullptr) {
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlFriendsReader::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

/** rlFriendsReader::Reset @ 0x82426708 | size: 0xB8 (was pg_6708_g) */
void rlFriendsReader::Reset() {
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
    m_pFriends = nullptr;
    m_pGamer = nullptr;
    SetStatus(kIdle);
}

/** rlFriendsReader::Read @ 0x824267C0 | size: 0x198. In the original the only value of `first` is built in: 0. */
bool rlFriendsReader::Read(const rlGamer* gamer, int first, XONLINE_FRIEND* friends, int maxCount) {
    if (IsPending()) {
        rage_DebugLog("Attempt to read friends list while another read is pending");
    } else {
        Reset();
        const uint32_t friendsSize = static_cast<uint32_t>(maxCount) * sizeof(XONLINE_FRIEND);
        if (maxCount > 0) {
            std::memset(friends, 0, friendsSize);
        }

        uint32_t bufferSize = 0;
        const uint32_t result = XFriendsCreateEnumerator(static_cast<uint32_t>(gamer->GetLocalIndex()),
                                                         static_cast<uint32_t>(first), static_cast<uint32_t>(maxCount),
                                                         &bufferSize, &m_hEnumerator);
        if (result != 0) {
            m_hEnumerator = nullptr;
            rage_DebugLog("Couldn't create friend enumerator - error:%d.", result);
        } else if (bufferSize == 0 || bufferSize > friendsSize) {
            rage_DebugLog("Error:%d computing friends buffer size - expected:%d, got:%d", result, friendsSize,
                          bufferSize);
        } else {
            PrepareOverlapped(m_overlapped, m_hEvent);
            XEnumerate(m_hEnumerator, friends, bufferSize, nullptr, &m_overlapped);
            m_pGamer = gamer;
            m_maxCount = maxCount;
            m_pFriends = friends;
            SetStatus(kPending);
            return true;
        }
    }
    Reset();
    SetStatus(kFailed);
    return false;
}

/** rlFriendsReader::Update @ 0x82426978 | size: 0x114 */
void rlFriendsReader::Update() {
    if (m_hEnumerator == nullptr) {
        return;
    }
    uint32_t count;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &count, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result == 0 && count != 0) {
        rage_DebugLog("Gamer:\"%s\" - read %d friends", m_pGamer->GetName(), count);
        m_count = static_cast<int32_t>(count);
        SetStatus(kSucceeded);
    } else {
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
        m_count = 0;
        SetStatus(kFailed);
    }
    sysIpcHandle_Close(m_hEnumerator);
    m_hEnumerator = nullptr;
    m_pGamer = nullptr;
}

} // namespace rage
