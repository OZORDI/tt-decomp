/**
 * gd_unlock_internal.hpp — what the unlock code reads of the rest of the game
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "../network/net_io_bit_buffer.hpp"
#include "../network/pong_gamer_settings.hpp"
#include "../network/pong_net_message_data.hpp"
#include "../network/pong_presence.hpp"
#include "../pong_controls.hpp"
#include "rage/game_loop_types.h"
#include "rage/network/rl_gamer_id.hpp"
#include "rage/network/rl_qos_query.hpp"
#include "rage/network/rl_schema.hpp"

class SessionMessageRequester;

/** The parts of pongLiveManager used here. */
struct LiveManagerUnlocks {
    /** One local gamer. */
    struct Gamer {
        /** What he does in one of the two sessions. */
        struct SessionFlags {
            bool m_unk00;               // +0x00
            bool m_isMember;            // +0x01
            bool m_hasQuit;             // +0x02
        };

        uint8_t m_unk000[0x24];
        int32_t m_index;                // +0x024  below 0 for a gamer on another console
        uint8_t m_unk028[0x24];
        char m_name[0x10];              // +0x04C  the size is that of XUSER_NAME_SIZE
        uint8_t m_unk05C[4];
        netGamerId m_id;                // +0x060
        uint8_t m_unk078[0x1C0 - 0x78];
        SessionFlags m_sessions[2];     // +0x1C0  of the match, and of those who watch
        bool m_isReady;                 // +0x1C6
        bool m_isShared;                // +0x1C7  the others get his data
        uint32_t m_changes;             // +0x1C8  what they have not got yet, see pongnet::netGamerChange
        uint8_t m_unk1CC[8];
        GamerSettings m_settings;           // +0x1D4
        uint8_t m_unk1E0[0x2A8 - 0x1E0];
        XONLINE_FRIEND m_friends[10];   // +0x2A8
        int32_t m_friendCount;          // +0xA50
        uint8_t m_unkA54[8];
        rage::netBitBuffer m_netData;   // +0xA5C
        uint8_t m_unkA84[0xAC4 - 0xA84];
        int32_t m_skills[2];            // +0xAC4  two leaderboards; which is which is not known
        uint8_t m_unkACC[0x14];
    };
    /** XACHIEVEMENT_DETAILS of the Xbox libraries. */
    struct Achievement {
        enum { FLAG_ACHIEVED = 0x20000 };

        uint32_t m_id;                  // +0x00
        uint32_t m_texts[3];            // +0x04  guest pointers to the label and two descriptions
        uint32_t m_imageId;             // +0x10
        uint32_t m_gamerscore;          // +0x14
        uint32_t m_timeAchieved[2];     // +0x18
        uint32_t m_flags;               // +0x20
    };
    /** Achievements of the gamer at one controller, as read from the console. */
    struct AchievementList {
        int32_t m_count;                // +0x00
        uint32_t m_unk04;               // +0x04
        Achievement* m_pAchievements;   // +0x08
        uint8_t m_unk0C[0x4C];          // +0x0C
    };
    /** Things a gamer has earned and the console has not been told yet. */
    struct PendingPictures {
        int32_t m_ids[2];               // +0x00
        int32_t m_count;                // +0x08
    };

    struct Session {
        uint32_t m_unk00;               // +0x00
        int32_t m_ownPlayer;            // +0x04
        Gamer* m_pGamers[32];           // +0x08  by number
        bool m_isUsed;                  // +0x88
        int32_t m_unk8C;                // +0x8C  2: agreed on, 3: failed; the same for the next one
        int32_t m_unk90;                // +0x90
    };
    /** The connection behind a Session. */
    struct NetSession {
        uint8_t m_unk0000[0x7C8];
        void* m_pState;                 // +0x07C8  null while there is no session
        uint8_t m_unk07CC[0xEA0 - 0x7CC];
        uint8_t m_isHost : 1;           // +0x0EA0
        uint8_t m_unk0EA0 : 7;
        uint8_t m_unk0EA1[0x25D0 - 0xEA1];
    };
    /** A session that somebody on another console has opened. */
    struct FoundSession {
        uint8_t m_unk00[0x10];
        char m_hostName[0x10];          // +0x10
        rage::rlSessionInfo m_session;  // +0x20
        rage::rlSchema m_values;        // +0x80
    };
    /** Result of a measurement. */
    struct PingReport {
        rage::rlQosQuery::Report m_report;  // +0x00
        bool m_hasSucceeded;            // +0x10
        bool m_isDone;                  // +0x11
    };
    /** Which of the users have to be allowed to play online. */
    struct OnlineCheck {
        bool m_needsLive;               // +0x00  they must also be signed in to Xbox Live
        bool m_users[4];                // +0x01
    };
    /** An invitation or a friend's session that a user wants to join. */
    struct JoinRequest {
        rage::rlSessionInfo m_session;  // +0x00
        int32_t m_controller;           // +0x60
        bool m_unk64;                   // +0x64

        JoinRequest() { Clear(); }
        ~JoinRequest() { Clear(); }
        JoinRequest(const JoinRequest&) = default;
        JoinRequest& operator=(const JoinRequest&) = default;
        void Clear() {
            m_session = rage::rlSessionInfo();
            m_controller = -1;
            m_unk64 = false;
        }
    };
    static constexpr int kMaxFound = 50;
    static constexpr int kMaxSpectators = 100;

    uint8_t m_unk00000[0x38];
    NetSession* m_pNetSessions;                 // +0x00038
    int32_t m_netSessionCount;                  // +0x0003C
    uint8_t m_connections[0x17C8];              // +0x00040  the connection manager, see pongnet::GetConnections
    OnlineCheck* m_pOnlineCheck;                // +0x01808
    uint8_t m_unk0180C[0x12550 - 0x180C];
    FoundSession m_found[kMaxFound];            // +0x12550
    int32_t m_foundCount;                       // +0x17050
    int32_t m_searchState;                      // +0x17054  1: running, 2 and 3: over
    rage::rlQosQuery m_pingQueries[kMaxFound];  // +0x17058  of the sessions in m_found
    PingReport m_pingReports[kMaxFound];        // +0x184A8
    uint8_t m_unk18890[0x18DA0 - 0x18890];
    Gamer m_gamers[4];                          // +0x18DA0
    uint8_t m_unk1B920[0x6C0];
    AchievementList m_achievements[4];          // +0x1BFE0
    uint8_t m_unk1C140[0x540];
    PendingPictures m_pendingPictures[4];       // +0x1C680
    uint8_t m_unk1C6B0[0x18];
    int32_t m_unk1C6C8;                         // +0x1C6C8  1 before the leaderboards are shown
    uint8_t m_unk1C6CC[0x1DBB8 - 0x1C6CC];
    Session m_sessions[2];                      // +0x1DBB8  of the match, and of those who watch
    netPlayerCache m_gamerCache;                // +0x1DCE0
    netCachedPlayer m_spectators[kMaxSpectators];   // +0x1DEA8
    int32_t m_spectatorCount;                   // +0x1F488
    uint8_t m_unk1F48C[4];
    pongPresence m_presence;                    // +0x1F490  what friends see of the users
    int32_t m_opponentPlayer;                   // +0x1F4B4  number in the first session, -1 without one
    JoinRequest m_joinRequest;                  // +0x1F4B8
    uint8_t m_unk1F520[0x1F5E4 - 0x1F520];
    bool m_hasJoinRequest;                      // +0x1F5E4
    bool m_unk1F5E5;                            // +0x1F5E5
    SessionMessageRequester* m_pRequester;      // +0x1F5E8  asks for the state of the tournament

    /** Null when there is no such session. Expanded inline in the original. */
    NetSession* GetNetSession(int index) {
        return index >= 0 && index < m_netSessionCount ? &m_pNetSessions[index] : nullptr;
    }
    /** Null without a controller. Expanded inline in the original. */
    Gamer* GetGamer(int controller) {
        return static_cast<uint32_t>(controller) < 4 ? &m_gamers[controller] : nullptr;
    }
    /** The gamer who has a number in a session. Expanded inline in the original. */
    Gamer* GetSessionGamer(int session, int number) {
        return static_cast<uint32_t>(number) < 32 ? m_sessions[session].m_pGamers[number] : nullptr;
    }
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
static_assert(offsetof(LiveManagerUnlocks, m_gamers) == 0x18DA0, "LiveManagerUnlocks layout");
static_assert(offsetof(LiveManagerUnlocks, m_joinRequest) == 0x1F4B8, "LiveManagerUnlocks layout");
static_assert(offsetof(LiveManagerUnlocks, m_pRequester) == 0x1F5E8, "LiveManagerUnlocks layout");
static_assert(sizeof(LiveManagerUnlocks::Session) == 0x94, "Session layout");
#endif

extern LiveManagerUnlocks* g_pLiveManager;      // @ 0x8271A7B0
extern ControllerRecords* g_pInputDataMgr;      // @ 0x8271A31C
extern gameLoop* g_pShell;                      // @ 0x825EAB30

extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

const int kControllerCount = 4;
