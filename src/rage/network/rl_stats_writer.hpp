/**
 * rl_stats_writer.hpp — writes leaderboards and match results to Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_notifier.hpp"
#include "xam/content.h"
#include "xam/session.h"

struct netGamerId;

namespace rage {

class rlSession;

/** A row for one leaderboard. */
struct rlStatsRow {
    void*    m_pValues;       // +0x00  rlSchema or a shorter live::LeaderboardRow
    uint32_t m_leaderboard;   // +0x04
};

/**
 * rage::rlStatsWriter — vtable @ 0x82079220, that of its list of handlers (its destructor is 0x82424550 with
 * the body 0x824244F0, that of its base class 0x824245B0), 0xCD0 bytes
 * Runs one write at a time and tells its handlers when the status changes.
 */
class rlStatsWriter {
public:
    enum Status : int32_t {
        kIdle = 0,
        kPending = 1,
        kSucceeded = 2,
        kFailed = 3,
    };
    enum NotifyCode : int32_t { kStatusChanged = 0 };
    using Notifier = rlNotifier<rlStatsWriter, void>;
    static constexpr int kMaxRows = 12;
    static constexpr int kMaxProperties = 128;

    rlStatsWriter() = default;                  // inlined in the original
    ~rlStatsWriter();                           // @ 0x82423D98

    bool IsPending() const { return m_status == kPending; }

    /**
     * Writes a row to each of `count` leaderboards. False if that is not possible,
     * for example because the session has not started. @ 0x82423E08
     */
    bool Write(const rlSession* session, const netGamerId& gamer, rlStatsRow* const* rows, int count);
    /** Writes the result of a match, from which the system computes the skill. @ 0x82424140 */
    bool WriteRelativeScore(const rlSession* session, const netGamerId& gamer, int32_t score, int32_t team);
    /** Notices the end of a write. @ 0x82424330 */
    void Update();

private:
    /** XUSER_PROPERTY */
    struct Property {
        uint32_t m_id;               // +0x00
        uint32_t m_paddingAfterId;
        uint8_t  m_type;             // +0x08  XUSER_DATA type
        uint8_t  m_paddingAfterType[7];
        uint8_t  m_value[sizeof(XUSER_PROPERTY) - 0x10];   // +0x10  8 bytes, more where a pointer has 8
    };
    static_assert(sizeof(Property) == sizeof(XUSER_PROPERTY), "the system reads a list of these");
    /** XSESSION_VIEW_PROPERTIES */
    struct View {
        uint32_t m_leaderboard;      // +0x00
        int32_t  m_propertyCount;    // +0x04
        const Property* m_pProperties;   // +0x08
    };

    /** Tells the system the type and the mode of the game of the session. @ 0x82424418 */
    void SetGameContexts(const rlSession& session);
    /** Starts the write of the views. */
    Status StartWrite(const rlSession& session, const netGamerId& gamer, int viewCount);
    void SetStatus(Status status);

    Notifier   m_notifier;           // +0x000
    Status     m_status = kIdle;     // +0x01C
    void*      m_hEvent = nullptr;   // +0x020
    // The other members are only set when a write starts.
    XOVERLAPPED m_overlapped;        // +0x024
    View        m_views[kMaxRows];   // +0x040
    Property    m_properties[kMaxProperties];   // +0x0D0
};

} // namespace rage
