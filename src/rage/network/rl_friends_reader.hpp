/**
 * rl_friends_reader.hpp — reads the list of friends of a gamer
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_notifier.hpp"
#include "xam/content.h"
#include "xam/session.h"

namespace rage {

class rlGamer;

/**
 * rage::rlFriendsReader, 0x54 bytes. The vtable 0x820796E8 is that of its list of handlers, whose destructor
 * is 0x82426AF0 with the body 0x82426A90,
 * that of the base class of the list 0x82426B50.
 */
class rlFriendsReader {
public:
    enum Status : int32_t { kIdle = 0, kPending = 1, kSucceeded = 2, kFailed = 3 };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlFriendsReader, NotifyCode, void>;

    rlFriendsReader() = default;                        // inlined in the original
    ~rlFriendsReader();                                 // inlined in the original

    Notifier& GetNotifier() { return m_notifier; }
    Status GetStatus() const { return m_status; }
    bool IsPending() const { return m_status == kPending; }   // @ 0x82426958
    int GetCount() const { return m_count; }

    /** Waits for a read that goes on, and forgets the friends. @ 0x82426708 */
    void Reset();
    /** Starts to read up to `maxCount` friends of a gamer of this console. @ 0x824267C0 */
    bool Read(const rlGamer* gamer, int first, XONLINE_FRIEND* friends, int maxCount);
    /** Notices the end of a read. That there are no friends counts as a failure. @ 0x82426978 */
    void Update();

private:
    void SetStatus(Status status);

    Notifier m_notifier;                                // +0x00
    const rlGamer* m_pGamer = nullptr;                  // +0x1C
    int32_t m_count = 0;                                // +0x20
    int32_t m_maxCount = 0;                             // +0x24
    XONLINE_FRIEND* m_pFriends = nullptr;               // +0x28
    Status m_status = kIdle;                            // +0x2C
    void* m_hEvent = nullptr;                           // +0x30
    void* m_hEnumerator = nullptr;                      // +0x34
    XOVERLAPPED m_overlapped;                           // +0x38  only set when a read starts
};

} // namespace rage
