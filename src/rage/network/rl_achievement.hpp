/**
 * rl_achievement.hpp — reads and awards achievements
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
 * rage::rlAchievementReader, 0x58 bytes. The vtable 0x82079604 is that of its list of handlers, whose destructor
 * is 0x82426658 with the body 0x824265F8,
 * that of the base class of the list 0x824266B8.
 */
class rlAchievementReader {
public:
    enum Status : int32_t { kIdle = 0, kPending = 1, kSucceeded = 2, kFailed = 3 };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlAchievementReader, NotifyCode, void>;

    rlAchievementReader() = default;                    // inlined in the original
    ~rlAchievementReader();                             // inlined in the original

    Notifier& GetNotifier() { return m_notifier; }
    Status GetStatus() const { return m_status; }
    bool IsPending() const { return m_status == kPending; }   // @ 0x82426498
    int GetCount() const { return m_count; }
    const XACHIEVEMENT_DETAILS* GetAchievements() const { return m_pAchievements; }

    /** Waits for a read that goes on, and forgets the achievements. @ 0x82426218 */
    void Reset();
    /**
     * Starts to read the achievements of `gamer` for `requestor`, a gamer of this console. The buffer has to have
     * room for `maxCount` achievements and their texts. @ 0x824262D8
     */
    bool Read(const rlGamer* requestor, const rlGamer* gamer, XACHIEVEMENT_DETAILS* buffer, int maxCount);
    /** Notices the end of a read. @ 0x824264B8 */
    void Update();

private:
    void SetStatus(Status status);

    Notifier m_notifier;                                // +0x00
    const rlGamer* m_pRequestor = nullptr;              // +0x1C
    const rlGamer* m_pGamer = nullptr;                  // +0x20
    int32_t m_count = 0;                                // +0x24
    int32_t m_maxCount = 0;                             // +0x28
    const XACHIEVEMENT_DETAILS* m_pAchievements = nullptr;   // +0x2C
    Status m_status = kIdle;                            // +0x30
    void* m_hEvent = nullptr;                           // +0x34
    void* m_hEnumerator = nullptr;                      // +0x38
    XOVERLAPPED m_overlapped;                           // +0x3C  only set when a read starts
};

/**
 * rage::rlAchievementWriter, 0x50 bytes. The vtable 0x820793A0 is that of its list of handlers, whose destructor
 * is 0x82424DD8 with the body 0x82424D78,
 * that of the base class of the list 0x82424E38.
 */
class rlAchievementWriter {
public:
    enum Status : int32_t { kIdle = 0, kPending = 1, kSucceeded = 2, kFailed = 3 };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlAchievementWriter, NotifyCode, void>;

    rlAchievementWriter() = default;                    // inlined in the original
    ~rlAchievementWriter();                             // inlined in the original

    Notifier& GetNotifier() { return m_notifier; }
    Status GetStatus() const { return m_status; }
    bool IsPending() const { return m_status == kPending; }   // @ 0x82425FF8

    /** Starts to give a gamer of this console an achievement. @ 0x82424B30 */
    bool Write(const rlGamer* gamer, uint32_t achievementId);
    /** Notices the end of a write. @ 0x82424C88 */
    void Update();

private:
    void SetStatus(Status status);

    Notifier m_notifier;                                // +0x00
    const rlGamer* m_pGamer = nullptr;                  // +0x1C
    uint32_t m_achievementId = ~0u;                     // +0x20
    Status m_status = kIdle;                            // +0x24
    XOVERLAPPED m_overlapped;                           // +0x28  only set when a write starts
    void* m_hEvent = nullptr;                           // +0x44
    XUSER_ACHIEVEMENT m_achievement;                    // +0x48  the same
};

} // namespace rage
