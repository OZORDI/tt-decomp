/**
 * rl_stats_writer.hpp — writes leaderboards and match results to Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_notifier.hpp"

struct netGamerId;

namespace rage {

/** A row for one leaderboard. */
struct rlStatsRow {
    void*    m_pValues;       // +0x00  live::LeaderboardRow of any size
    uint32_t m_leaderboard;   // +0x04
};

/**
 * rage::rlStatsWriter — vtable @ 0x82079220, that of its list of handlers, 0xCD0 bytes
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
    static constexpr int kMaxRows = 12;
    static constexpr int kMaxProperties = 128;

    rlStatsWriter() = default;                  // inlined in the original
    ~rlStatsWriter();                           // @ 0x82423D98

    bool IsPending() const { return m_status == kPending; }

    /**
     * Writes a row to each of `count` leaderboards. False if that is not possible,
     * for example because the session has not started. @ 0x82423E08
     */
    bool Write(void* session, const netGamerId& gamer, rlStatsRow* const* rows, int count);
    /** Writes the result of a match, from which the system computes the skill. @ 0x82424140 */
    bool WriteRelativeScore(void* session, const netGamerId& gamer, int32_t score, int32_t team);
    /** Notices the end of a write. @ 0x82424330 */
    void Update();

private:
    /** XUSER_PROPERTY */
    struct Property {
        uint32_t m_id;               // +0x00
        uint32_t m_unk04;
        uint8_t  m_type;             // +0x08  XUSER_DATA type
        uint8_t  m_unk09[7];
        uint8_t  m_value[8];         // +0x10
    };
    /** XSESSION_VIEW_PROPERTIES */
    struct View {
        uint32_t m_leaderboard;      // +0x00
        int32_t  m_propertyCount;    // +0x04
        uint32_t m_pProperties;      // +0x08  a guest address
    };
    /** XOVERLAPPED */
    struct Overlapped {
        uint32_t m_result;           // +0x00
        uint32_t m_unk04[2];
        uint32_t m_hEvent;           // +0x0C
        uint32_t m_unk10[3];
    };

    void PrepareOverlapped();        // inlined in the original
    /** Starts the write of the views. */
    Status StartWrite(void* session, const netGamerId& gamer, int viewCount);
    void SetStatus(Status status);

    rlNotifier m_handlers = {};      // +0x000
    Status     m_status = kIdle;     // +0x01C
    uint32_t   m_hEvent = 0;         // +0x020
    Overlapped m_overlapped;         // +0x024
    View       m_views[kMaxRows];    // +0x040
    Property   m_properties[kMaxProperties];   // +0x0D0
};

} // namespace rage
