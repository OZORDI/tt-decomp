/**
 * achievement_queue.hpp — achievements on their way to Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Knows nothing of GameKit: host_achievements.mm gives it a service that does, and
 * tools/achievements/test_achievement_queue.cpp one that pretends.
 */
#pragma once

#include "platform/apple/achievement_list.hpp"

#include <bitset>
#include <cstdint>
#include <mutex>
#include <string>

/** What the queue needs from the outside. It is never called while the queue is locked, so it may answer at once. */
class AchievementService {
public:
    virtual ~AchievementService() = default;

    /** Sends one achievement as complete. AchievementQueue::OnReported has to follow, from any thread. */
    virtual void Report(const Achievement& achievement) = 0;
    /** Calls AchievementQueue::Retry after this time. */
    virtual void RetryAfter(uint32_t seconds) = 0;
};

/** All functions may be called from any thread. */
class AchievementQueue {
public:
    /** Reads what an earlier start could not send. The folder of the file is made when something has to be stored. */
    AchievementQueue(std::string path, AchievementService& service);

    /** Achievements that are waiting, on their way or sent already do not count again; ids of no achievement are skipped. */
    void Add(const uint32_t* pIds, uint32_t count);

    /** Who is signed in to the service, by any name that stays the same for him; empty if nobody is. */
    /** The service has `pKnownIds` of him already, so they are not sent again. */
    void SetPlayer(const std::string& player, const uint32_t* pKnownIds = nullptr, uint32_t knownCount = 0);

    void OnReported(const Achievement& achievement, bool isAccepted);
    void Retry();

    uint32_t GetUnsentCount() const;

private:
    using Set = std::bitset<kAchievementCount>;     // places in g_achievements

    void Load();
    void Save() const;
    void Send();

    const std::string m_path;
    AchievementService& m_service;

    mutable std::mutex m_mutex;                     // for all that follows
    std::string m_player;
    Set m_unsent;                                   // what the file holds
    Set m_onTheWay;                                 // part of m_unsent
    Set m_sent;                                     // that the service has of this player, as far as known
    uint32_t m_failureCount = 0;                    // since the last success
    bool m_isRetryPlanned = false;
};
