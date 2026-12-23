/**
 * pong_live_manager.hpp — sessions, users and Xbox Live
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/network/pong_gamer.hpp"
#include "game/network/pong_net_averager.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_presence.hpp"
#include "rage/network/rl_qos_query.hpp"
#include "rage/network/rl_schema.hpp"
#include "rage/network/rl_session_finder.hpp"
#include "rage/network/rl_stats_reader.hpp"
#include "rage/network/rl_stats_writer.hpp"
#include "rage/network/sn_notify.hpp"
#include "rage/network/sn_session.hpp"
#include "rage/network/sn_session_finder.hpp"
#include "rage/network/sn_session_manager.hpp"
#include "rage/sys_mem_simple_allocator.h"

class SessionMessageRequester;
struct pongMatchProperties;

/**
 * pongLiveManager — vtable @ 0x8206E64C, 0x1F5F0 bytes
 *
 * The sessions of the game (the match, and those who watch), the users of this console and what is read
 * from Xbox Live about them.
 */
class pongLiveManager {
public:
    using Gamer = ::Gamer;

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

    /** pongLiveManager::SessionManager, vtable @ 0x8206E65C, 0x17D4 bytes. The gamers are of the class Gamer. */
    class SessionManager final : public rage::snSessionManager {
    public:
        /** Tells the live manager about a gamer. */
        struct GamerCallback {
            void (*m_pFunction)(pongLiveManager* manager, Gamer* gamer) = nullptr;   // +0x00
            uint32_t m_unk04;                                                        // +0x04
            pongLiveManager* m_pManager = nullptr;                                   // +0x08
            void (*m_pCall)(const GamerCallback* callback, Gamer* gamer);            // +0x0C

            /** Does nothing without a function. */
            void operator()(Gamer* gamer) const {
                if (m_pFunction != nullptr || m_pManager != nullptr) {
                    m_pCall(this, gamer);
                }
            }
        };

        SessionManager();                       // @ 0x823A9C60
        ~SessionManager() override;             // [0] @ 0x823AA048, body @ 0x823A9D48

    private:
        rage::snGamer* NewGamer(const netGamerId& id, const char* name, const rage::rlPeerAddress& address,
                                const rage::netBitBuffer* data) override;   // [1] @ 0x823A9E88
        void DeleteGamer(rage::snGamer* gamer) override;                    // [2] @ 0x823A9F80

        rage::atPoolBase* m_pGamerPool = nullptr;   // +0x02E4
        int32_t m_maxGamers = 0;                // +0x02E8  set by pongLiveManager::Init
        int32_t m_gamerCount = 0;               // +0x02EC  of other consoles
        uint8_t m_memory[0x1400];               // +0x02F0  for the sessions
        sysMemSimpleAllocator m_allocator;      // +0x16F0  for m_memory
        GamerCallback m_onNewGamer;             // +0x17B4
        GamerCallback m_onDeleteGamer;          // +0x17C4
    };
    struct Session {
        uint32_t m_unk00;               // +0x00
        int32_t m_ownPlayer;            // +0x04
        Gamer* m_pGamers[32];           // +0x08  by number
        bool m_isUsed;                  // +0x88
        int32_t m_unk8C;                // +0x8C  2: agreed on, 3: failed; the same for the next one
        int32_t m_unk90;                // +0x90
    };
    /** A session that somebody on another console has opened. */
    using FoundSession = rage::rlSessionDetail;
    /** Result of a measurement. */
    struct PingReport {
        rage::rlQosQuery::Report m_report;  // +0x00
        bool m_hasSucceeded;            // +0x10
        bool m_isDone;                  // +0x11
    };
    /** Achievements that a user has earned and the console has not been told yet. */
    struct PendingAchievements {
        int32_t m_ids[29];              // +0x00
        int32_t m_count;                // +0x74
    };
    /** Which of the users have to be allowed to play online. */
    struct OnlineCheck {
        bool m_needsLive;               // +0x00  they must also be signed in to Xbox Live
        bool m_users[4];                // +0x01
    };
    /** One of the leaderboards that are read. The original has a rage::rlConcreteStatsView here. */
    struct StatsReadView : rage::rlStatsView {
        uint32_t m_unk1C;               // +0x1C  most likely the id of the column
    };
    static constexpr int kStatsReadCount = 12;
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
    static constexpr int kMaxGamers = 4;        // of this console
    static constexpr int kMaxFound = 50;
    static constexpr int kMaxNumbers = 32;      // of a session
    static constexpr int kMaxSpectators = 100;

    pongLiveManager();                          // @ 0x823AA128, TODO: not decompiled
    virtual ~pongLiveManager();                 // [0] @ 0x823AAE40, body @ 0x823AAF98, TODO: not decompiled
    void Init();                                // @ 0x823AB5A0, TODO: not decompiled
    void Shutdown();                            // @ 0x823ABFC0, TODO: not decompiled
    void Update();                              // @ 0x823AC3E8, TODO: not decompiled

    // ── sessions ──
    /** Looks for sessions that fit; the results go to m_found. @ 0x823AD528 */
    void FindSessions(int controller, const rage::rlSchema& query);
    /** Forgets what the last search has found. @ 0x823B2C90 */
    void ClearFoundSessions();
    /** Opens a session for a match. @ 0x823AD608 */
    void HostSession(int controller, const pongMatchProperties& properties);
    /** Asks to play in the session of another console. @ 0x823AD730 */
    void JoinSession(const rage::rlSessionInfo& info, int controller, bool isPrivate, bool isRanked);
    /** Asks to watch. @ 0x823AD910 */
    void JoinSpectatorSession(const rage::rlSessionInfo& info, int controller, bool isPrivate);
    /** Leaves and closes all sessions, and forgets everything about the match. @ 0x823ADEE0 */
    void LeaveSessions();
    /** A session that was left still exists; it takes a while until it is closed. @ 0x823AE218 */
    bool HasOldSession() const;
    void EndSession();                          // @ 0x823ADD68
    /** Puts the players of the match into m_gamerCache. @ 0x823B2968 */
    void CacheGamers();
    /** Gives the users in m_pOnlineCheck the opportunity to sign in. @ 0x823AE468 */
    void ShowSignIn() const;

    // ── gamers of the sessions, see pong_live_gamers.cpp ──
    /** @ 0x823ACBE0 */
    int GetMemberCount(int session) const;
    /** Null when he is not of the class of the game, or there are not that many. @ 0x823ACC18 */
    Gamer* GetMember(int session, int index) const;
    /** Null without one. @ 0x823ACCF8 */
    Gamer* FindGamer(int session, const netGamerId& id) const;
    /** The one that this machine has the connection to. @ 0x823AD498 */
    Gamer* FindGamer(int session, int connection) const;
    /** The same in all sessions, the second one first. Inlined in the original. */
    Gamer* FindGamerWithConnection(int connection) const;
    /** The gamer that a session belongs to, null without one. @ 0x823AD020 */
    Gamer* GetHost(int session);
    /** The other player of the match, null without one. Inlined in the original. */
    Gamer* GetOpponentGamer() const;
    /** Id of the other player, also if he has left. Null without one. @ 0x823ACF68 */
    const netGamerId* GetOpponentId() const;
    /** What the player with a number in the first session has chosen, also if he has left. @ 0x823B26C0, 0x823B2768 */
    int32_t GetPlayerCharacter(int index) const;
    int32_t GetPlayerVariation(int index) const;
    /** Also true for a player who has left but is still in a list of players. @ 0x823B2810 */
    bool IsKnownPlayer(int session, int index) const;
    /** The active user has the role kRoleSpectatorOnly. @ 0x823B2BA8 */
    bool IsLocalGamerWatching();
    /** The active user is a member of the second session. @ 0x823B2C08 */
    bool IsLocalGamerInSpectatorSession();
    /** The first session was made for ranked matches, whose results are written. @ 0x823ACF10 */
    bool IsRankedMatch() const;
    /** The properties of the session that the gamer is in. False if there is none. @ 0x823ACD80 */
    bool GetMatchProperties(pongMatchProperties* properties);
    /** A pongMatchProperties::GameType. False if there is no session. @ 0x823ACE90 */
    bool GetGameType(int32_t* gameType);

    /** The console is told in Update(). Only for users who have signed in. @ 0x823ACB68 */
    void AwardAchievement(int controller, int achievementId);

    /** How much of the match is sent to the members of both sessions. @ 0x823B2FD8 */
    void SetMemberPolicies();
    void SetMatchPolicies();                    // @ 0x823B3180
    void SetSpectatedPolicies();                // @ 0x823B3068
    void SetSpectatorPolicies();                // @ 0x823B3320

    /** For the clock that runs in the lobby. Inlined in the original. */
    void ResetLobbyClock();
    /** Asks the host for the time when that is due. @ 0x823B0418 */
    void UpdateSessionClock();
    /** Those who are at the same place as the active user are heard. @ 0x823B0118 */
    void UpdateTalkers();

    // ── what happens in the sessions, see pong_live_session_events.cpp ──
    /** The handler of both sessions. @ 0x823AE760 */
    void OnSessionEvent(rage::snSession* session, rage::snNotifyCode code, rage::snNotifyBase* notification);
    /** The handler of the four users. @ 0x823AE4C8 */
    void OnGamerEvent(rage::rlGamer* gamer, rage::rlGamer::NotifyCode code, void* argument);
    /** Decides whether a gamer can join, and gives him a number. @ 0x823AF228 */
    void OnJoinRequest(rage::snSession* session, rage::snNotifyJoinRequest* request);
    void OnJoined(rage::snSession* session, const rage::snNotifyJoin* notification);             // @ 0x823AF580
    void OnGamerAdded(rage::snSession* session, const rage::snNotifyGamerAdded* notification);   // @ 0x823AF718
    void OnGamerRemoved(rage::snSession* session, const rage::snNotifyGamerRemoved* notification);
    void OnPeerDropped(rage::snSession* session, const rage::snNotifyPeerDropped* notification);
    void OnHostMigrated();
    /** Moves a session to another console after the host has gone. @ 0x823AFE00 */
    void ElectNewHost(rage::snSession* session);
    /** Opens the session for those who watch the match. @ 0x823AE2A8 */
    void HostSpectatorSession();
    static void OnNewGamer(pongLiveManager* manager, Gamer* gamer);       // @ 0x823AFC68
    static void OnDeleteGamer(pongLiveManager* manager, Gamer* gamer);    // @ 0x823AFC78
    static void OnPlayerCache(void* manager, bool isReceived, int connection, rage::netBitBuffer* buffer);   // @ 0x823B0560

    /** Gives a gamer a number, which can be -1. @ 0x823ADAC0 */
    void SetGamerNumber(int session, int number, Gamer* gamer);
    void AddSpectator(Gamer* gamer);
    /** Whether a player can join while the active user waits in the lobby. @ 0x823ADB48 */
    bool HasPlayerSlot(bool includesPrivate);
    bool HasSpectatorSlot(const Gamer* gamer) const;                      // @ 0x823ADC50

    /** A number for a new gamer of a session, -1 if there is none. @ 0x823AD240 */
    int GetAvailablePeerIndex(int session) const;
    int GetAvailableSpectatorIndex(Gamer* gamer) const;   // @ 0x823AD300
    /** Nobody has the number, or he has left. Inlined in the original. */
    bool IsNumberFree(int session, int number) const {
        const Gamer* const gamer = m_sessions[session].m_pGamers[number];
        return gamer == nullptr || !gamer->m_sessions[session].m_isMember;
    }

    rage::snSession::Notifier::NotifyHandler m_sessionHandlers[2];   // +0x00004
    SessionManager m_sessionManager;            // +0x00034
    OnlineCheck* m_pOnlineCheck;                // +0x01808
    uint8_t m_unk0180C[4];
    rage::snSessionFinder m_finder;             // +0x01810
    uint8_t m_unk12538[0x18];
    FoundSession m_found[kMaxFound];            // +0x12550
    int32_t m_foundCount;                       // +0x17050
    int32_t m_searchState;                      // +0x17054  1: running, 2 and 3: over
    rage::rlQosQuery m_pingQueries[kMaxFound];  // +0x17058  of the sessions in m_found
    PingReport m_pingReports[kMaxFound];        // +0x184A8
    uint8_t m_unk18890[0x18DA0 - 0x18890];
    Gamer m_gamers[kMaxGamers];                 // +0x18DA0
    bool m_needsProfile[kMaxGamers];            // +0x1B920  these are set by OnGamerEvent
    uint8_t m_unk1B924[0x1BFB8 - 0x1B924];
    bool m_needsAchievements[kMaxGamers];       // +0x1BFB8
    uint8_t m_unk1BFBC[0x24];
    AchievementList m_achievements[4];          // +0x1BFE0
    uint8_t m_unk1C140[0x12C];
    PendingAchievements m_pendingAchievements[kMaxGamers];   // +0x1C26C
    uint8_t m_unk1C44C[0x60];
    bool m_needsFriends[kMaxGamers];            // +0x1C4AC
    uint8_t m_unk1C4B0[0x1D0];
    PendingPictures m_pendingPictures[4];       // +0x1C680
    uint8_t m_unk1C6B0[0x18];
    int32_t m_unk1C6C8;                         // +0x1C6C8  1 before the leaderboards are shown
    uint8_t m_unk1C6CC[0x1CD20 - 0x1C6CC];
    rage::rlStatsWriter m_statsWriter;          // +0x1CD20
    StatsReadView m_statsViews[kStatsReadCount];   // +0x1D9F0  see StatsRead in pongLiveManager.cpp
    uint8_t m_unk1DB70[0x48];
    Session m_sessions[2];                      // +0x1DBB8  of the match, and of those who watch
    netPlayerCache m_gamerCache;                // +0x1DCE0
    netCachedPlayer m_spectators[kMaxSpectators];   // +0x1DEA8
    int32_t m_spectatorCount;                   // +0x1F488
    uint8_t m_unk1F48C[4];
    pongPresence m_presence;                    // +0x1F490  what friends see of the users
    int32_t m_opponentPlayer;                   // +0x1F4B4  number in the first session, -1 without one
    JoinRequest m_joinRequest;                  // +0x1F4B8
    TimeDifferenceHistory m_roundTrips;         // +0x1F520  of the messages that set the lobby clock
    bool m_hasJoinRequest;                      // +0x1F5E4
    bool m_hasSessionTime;                      // +0x1F5E5  the lobby clock is that of the host
    SessionMessageRequester* m_pRequester;      // +0x1F5E8  asks for the state of the tournament

    /** Null when there is no such session. Expanded inline in the original. */
    rage::snSession* GetNetSession(int index) const {
        return m_sessionManager.FindSession(index);
    }
    /** Null without a controller. Expanded inline in the original. */
    Gamer* GetGamer(int controller) {
        return static_cast<uint32_t>(controller) < 4 ? &m_gamers[controller] : nullptr;
    }
    /** The gamer who has a number in a session, null without one. @ 0x823AD430, mostly inlined */
    Gamer* GetSessionGamer(int session, int number) const {
        return static_cast<uint32_t>(number) < 32 ? m_sessions[session].m_pGamers[number] : nullptr;
    }
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
static_assert(offsetof(pongLiveManager, m_pOnlineCheck) == 0x1808, "pongLiveManager layout");
static_assert(offsetof(pongLiveManager, m_statsViews) == 0x1D9F0, "pongLiveManager layout");
static_assert(offsetof(pongLiveManager, m_gamers) == 0x18DA0, "pongLiveManager layout");
static_assert(offsetof(pongLiveManager, m_joinRequest) == 0x1F4B8, "pongLiveManager layout");
static_assert(offsetof(pongLiveManager, m_pRequester) == 0x1F5E8, "pongLiveManager layout");
static_assert(sizeof(pongLiveManager::Session) == 0x94, "Session layout");
#endif

extern pongLiveManager* g_pLiveManager;         // @ 0x8271A7B0
