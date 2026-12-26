/**
 * sn_session_finder.hpp — finds sessions in the local network or on Xbox Live, and answers to searches
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/network/hsm.hpp"
#include "rage/network/net_connection_manager.hpp"
#include "rage/network/rl_session_finder.hpp"
#include "rage/network/sn_events.hpp"
#include "rage/network/sn_notify.hpp"
#include "rage/sys_mem_simple_allocator.h"

namespace rage {

class snSession;

/** What a search tells the game. */
enum snFinderNotifyCode {
    kSnFinderSyslinkRequest = 0,   // with snNotifySyslinkRequest: another console searches
    kSnFinderFoundSyslink   = 1,   // with snNotifyFoundSyslink
    kSnFinderFoundOnline    = 2,   // with snNotifyFoundOnline
    kSnFinderFoundNothing   = 3,
};

/** The game decides whether to answer. vtable @ 0x82074100, destructor @ 0x823EE1F0 */
struct snNotifySyslinkRequest final : snNotifyBase {
    snGamerData m_requestData;      // +0x04
    snGamerData m_replyData;        // +0x6C  set by the game
    bool m_isAccepted = false;      // +0xD4  set by the game
};
/** vtable @ 0x8207410C, destructor @ 0x823EE258 */
struct snNotifyFoundSyslink final : snNotifyBase {
    snGamerData m_data;             // +0x04  from the game of the host
    rlSessionDetail m_detail;       // +0x6C
};
/** vtable @ 0x82074118 */
struct snNotifyFoundOnline final : snNotifyBase {
    rlSessionDetail m_detail;       // +0x04
};

/** rage::snSessionFinder, vtable @ 0x82074124, size 0x10D28 */
class snSessionFinder final : public hsmContext {
public:
    using NotifyCode = snFinderNotifyCode;
    using Notifier = rlNotifier<snSessionFinder, snNotifyBase>;

    snSessionFinder();                               // @ 0x823EEB50
    ~snSessionFinder() override;                     // [0] @ 0x823EED30, body @ 0x823AAE90
    void Init(netConnectionManager* connections);    // inlined in the original
    void Update(int time) override;                  // [1] @ 0x823EF250

    Notifier& GetNotifier() { return m_notifier; }
    bool IsSearching() const { return m_isSearching; }

    /**
     * Asks all consoles in the local network `attempts` times. `data` can be null. False if there is
     * a search already. @ 0x823EF010
     */
    bool FindSyslink(int interval, int attempts, const datBitBuffer* data);
    /** The arguments are those of rlSessionFinder::Find(). @ 0x823EF100 */
    bool FindOnline(const rlGamer* gamer, int userCount, int maxResults, const rlSchema& schema,
                    uint32_t procedure);
    void Cancel();                                   // @ 0x823EF1E0
    /** Tells other consoles that search about a session. Inlined in the original. */
    void StartAnswering(snSession* session);
    /** No longer answers to the searches of others. @ 0x823EEFB0 */
    void StopAnswering();

private:
    /**
     * Root of the states. rage::snSessionFinder::slfRoot,
     * vtable @ 0x82074134, destructor @ 0x823EEE88, constructor @ 0x823EED80, size 0xA8
     */
    class slfRoot final : public hsmState<snSessionFinder, slfRoot> {
    public:
        using State = hsmState<snSessionFinder, slfRoot>;

        bool HasChildren() const override { return true; }                  // [1] @ 0x8210CBD0
        const char* GetName() const override { return "SessionFinderRoot"; } // [2] @ 0x823EE2B8
        void AddChildren() override;                                        // [5] @ 0x823EEA40
        void ResetChildren() override;                                      // [6] @ 0x823EEA80
        void OnEvent(const hsmEvent& event, bool& isHandled) override;      // [12] @ 0x823EE2C8

        /** vtable @ 0x8207417C, destructor @ 0x823EEEF8 */
        class slfSearching final : public State {
        public:
            bool HasChildren() const override { return true; }                  // [1] @ 0x8210CBD0
            const char* GetName() const override { return "Searching"; }        // [2] @ 0x823EE450
            void AddChildren() override;                                        // [5] @ 0x823EE910
            void ResetChildren() override;                                      // [6] @ 0x823EE950
            void OnEnter() override;                                            // [14] @ 0x823EE460
            void OnExit() override { m_pSession->m_isSearching = 0; }           // [15] @ 0x823EE4A8

            /** vtable @ 0x820741C4, destructor @ 0x823EEF50 */
            class slfFindingSyslink final : public State {
            public:
                bool HasChildren() const override { return true; }                    // [1] @ 0x8210CBD0
                const char* GetName() const override { return "FindingSyslink"; }     // [2] @ 0x823EE4C8
                void AddChildren() override { AddChild(m_broadcasting); }             // [5] @ 0x823EE740
                void ResetChildren() override { ResetChild(m_broadcasting); }         // [6] @ 0x823E2930
                void OnInitialEntry() override { GoTo(m_broadcasting); }              // [13] @ 0x823E2690
                void OnEnter() override;                                              // [14] @ 0x823EE4D8

                /**
                 * Sends a request and waits for answers.
                 * vtable @ 0x8207420C, destructor @ 0x823EEB00, body @ 0x823A9BF8
                 */
                class slfBroadcasting final : public State {
                public:
                    slfBroadcasting() {
                        m_messageHandler.Bind<slfBroadcasting, &slfBroadcasting::OnMessage>(this);
                    }
                    const char* GetName() const override { return "Broadcasting"; }      // [2] @ 0x823EE590
                    void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823EE658
                    void OnEnter() override;                                         // [14] @ 0x823EE5A0
                    void OnExit() override;                                          // [15] @ 0x823EE610

                private:
                    void SendRequest();                                              // @ 0x823EF530
                    uint32_t OnMessage(const netAddress& from, int connection, datBitBuffer& message);   // @ 0x823EF620

                    netConnectionManager::MessageHandler m_messageHandler;           // +0x18
                };

                slfBroadcasting m_broadcasting;                                      // +0x18
            };

            /** vtable @ 0x82074254 */
            class slfFindingOnline final : public State {
            public:
                const char* GetName() const override { return "FindingOnline"; }      // [2] @ 0x823EE748
                void OnEnter() override;                                              // [14] @ 0x823EE758
                void OnExit() override;                                               // [15] @ 0x823EE8D0
            };

            slfFindingSyslink m_findingSyslink;     // +0x18
            slfFindingOnline m_findingOnline;       // +0x60
        };

        /** The search is over. vtable @ 0x8207429C */
        class slfFinal final : public State {
        public:
            const char* GetName() const override { return "Final"; }        // [2] @ 0x823EE9D0
            void OnEnter() override;                                        // [14] @ 0x823EE9E0
        };

        slfSearching m_searching;                   // +0x18
        slfFinal m_final;                           // +0x90
    };

    static constexpr int kMaxSyslinkSessions = 16;

    /** Memory for the events. Constructor and destructor are inlined in the original. */
    struct EventHeap {
        EventHeap() { sysMemSimpleAllocator_ConstructorInPlace(&m_allocator, m_memory, sizeof(m_memory), 0); }
        ~EventHeap() { sysMemSimpleAllocator_Destroy(&m_allocator); }

        sysMemSimpleAllocator m_allocator;   // +0x00
        uint8_t m_memory[0x100];             // +0xC4
    };

    /** Handles an event at once, or not at all during a transition. Inlined in the original. */
    void DispatchNow(const hsmEvent& event) {
        if (!IsInTransition()) {
            Dispatch(&event);
        }
    }
    bool IsKnown(const rlSessionInfo& info) const;   // inlined in the original
    /** Another console searches for sessions. @ 0x823EF298 */
    uint32_t OnMessage(const netAddress& from, int connection, datBitBuffer& message);
    void OnFinderChanged(rlSessionFinder* finder, rlSessionFinder::NotifyCode code, void* argument);   // @ 0x823EF438

    Notifier m_notifier;                                    // +0x0006C
    netConnectionManager::MessageHandler m_messageHandler;  // +0x00088
    slfRoot m_root;                                         // +0x000A0
    netConnectionManager* m_pConnections = nullptr;         // +0x00148
    EventHeap m_eventHeap;                                  // +0x0014C
    rlSessionInfo m_syslinkSessions[kMaxSyslinkSessions];   // +0x00310  all that this search has found
    int32_t m_syslinkSessionCount;                          // +0x00910  not initialised
    int32_t m_interval = 0;                                 // +0x00914  between two requests, in milliseconds
    int32_t m_attempt = 0;                                  // +0x00918
    int32_t m_maxAttempts = 0;                              // +0x0091C
    uint64_t m_nonce = 0;                                   // +0x00920  of the last request
    snGamerData m_requestData;                              // +0x00928
    snSession* m_pHostedSession = nullptr;                  // +0x00990  what searching consoles are told about
    rlSessionFinder::Notifier::NotifyHandler m_finderHandler;   // +0x00994
    rlSessionFinder m_finder;                               // +0x009B0
    uint8_t m_isSearching : 1 = 0;                          // +0x10D20  bit 7
    uint8_t m_isAnswering : 1 = 0;                          //           bit 6
    uint8_t m_hasFound    : 1 = 0;                          //           bit 5
    uint8_t m_isInitialized : 1 = 0;                        //           bit 4
};

} // namespace rage
