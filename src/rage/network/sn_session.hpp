/**
 * sn_session.hpp — a session of a network game with its members on all consoles
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions that change the session only post an event. The state machine handles them one
 * after the other, tells the other consoles and calls the handlers of the game.
 */
#pragma once

#include "rage/at_pool.hpp"
#include "rage/network/hsm.hpp"
#include "rage/network/rl_notifier.hpp"
#include "rage/network/rl_session.hpp"
#include "rage/network/sn_arb_machine.hpp"
#include "rage/network/sn_connection_manager.hpp"
#include "rage/network/sn_create_machine.hpp"
#include "rage/network/sn_events.hpp"
#include "rage/network/sn_gamer.hpp"
#include "rage/network/sn_join_machine.hpp"
#include "rage/network/sn_leave_machine.hpp"
#include "rage/network/sn_migrate_machine.hpp"
#include "rage/network/sn_notify.hpp"
#include "rage/network/sn_state.hpp"

namespace rage {

class snSessionManager;

/** A gamer that is in a session, size 0x30 */
struct snMember {
    explicit snMember(snGamer* gamer) : m_pGamer(gamer) {}

    snGamer* m_pGamer;                         // +0x00
    MapLink<snMember, netGamerId> m_idLink;    // +0x08  the key at +0x18
};

/** Another console with members of a session, size 0x44 */
struct snPeer {
    static constexpr int kMaxGamers = 4;

    bool HasGamer(const snGamer* gamer) const;       // inlined in the original
    bool AddGamer(snGamer* gamer);                   // inlined in the original
    bool RemoveGamer(const snGamer* gamer);          // @ 0x823E84E8
    const rlPeerDescriptor& GetAddress() const { return m_addressLink.m_key; }

    snGamer* m_gamers[kMaxGamers];                   // +0x00
    int32_t m_gamerCount = 0;                        // +0x10
    MapLink<snPeer, rlPeerDescriptor> m_addressLink;    // +0x14  the key at +0x20
};

/** rage::snSession, vtable @ 0x82072854, size 0x25D0 */
class snSession final : public hsmContext {
public:
    /** What a session tells the game. The names of the codes are ours. */
    enum NotifyCode {
        kCreated                  = 0x00,
        kCreateFailed             = 0x01,
        kChangingPresence         = 0x02,
        kPresenceChanged          = 0x03,
        kChangePresenceFailed     = 0x04,
        kJoinRequested            = 0x05,   // with snNotifyJoinRequest
        kJoined                   = 0x06,   // with snNotifyJoin
        kJoinFailed               = 0x07,   // with snNotifyJoin
        kLeft                     = 0x08,   // with snNotifyLeave
        kLeaveFailed              = 0x09,   // with snNotifyLeave
        kGamerAdded               = 0x0A,   // with snNotifyGamerAdded
        kGamerRemoved             = 0x0B,   // with snNotifyGamerRemoved
        kArbitrationRegistered    = 0x0C,   // with rlArbitrationResults
        kArbitrationFailed        = 0x0D,
        kStarted                  = 0x0E,
        kStartFailed              = 0x0F,
        kEnded                    = 0x10,
        kEndFailed                = 0x11,
        kDestroyed                = 0x12,
        kDestroyFailed            = 0x13,
        kPeerDropped              = 0x14,   // with snNotifyPeerDropped
        kMigrating                = 0x15,
        kMigrated                 = 0x16,
        kMigrateFailed            = 0x17,
    };
    using Notifier = rlNotifier<snSession, snNotifyBase>;
    using MemberMap = atInBinTree<snMember, netGamerId, &snMember::m_idLink>;
    using PeerMap = atInBinTree<snPeer, rlPeerDescriptor, &snPeer::m_addressLink, rlPeerDescriptorLess>;

    snSession();                                     // @ 0x823E4BC0
    ~snSession() override;                           // [0] @ 0x823EC2D8, body @ 0x823E6750
    void Init(sysMemAllocator* allocator, snSessionManager* manager);   // @ 0x823E6800
    void Shutdown();                                 // @ 0x823E6968
    void Update(int time) override;                  // [1] @ 0x823E7210

    // ── commands ──
    void HostCreate(snGamer* gamer, int32_t type, int32_t publicSlots, int32_t privateSlots,
                    const rlSchema& attributes, uint32_t flags);      // @ 0x823E6AC8
    void GuestCreate(snGamer* gamer, int32_t type, const rlSessionInfo& info, uint32_t flags,
                     bool isRanked);                                  // @ 0x823E6B60
    bool Start();                                                     // @ 0x823E6C08
    bool End();                                                       // @ 0x823E6CB8
    bool Destroy();                                                   // @ 0x823E6D68
    /** Flags of the host's session, rlSession::kChangeableFlags. Inlined in the original. */
    bool ChangePresence(uint32_t flags);
    /** `data` can be null. @ 0x823E6E18 */
    bool Join(snGamer* gamer, int32_t slotType, bool includesPrivate, const datBitBuffer* data);
    bool Leave(snGamer* gamer);                                       // @ 0x823E6F48
    /** The host makes a gamer of another console leave. @ 0x823E6FF8 */
    void Kick(const snGamer* gamer);

    /** The same for all gamers of a console. Inlined in the original. */
    void KickAll(const rlPeerDescriptor& address);
    /** Moves the session to a new host after the present one has gone. Inlined in the original. */
    bool Migrate(const rlPeerDescriptor& newHost);

    // ── state ──
    bool Exists() const { return m_session.Exists(); }
    bool IsHost() const { return m_session.IsHost(); }
    rlSession& GetOnlineSession() { return m_session; }
    const rlSession& GetOnlineSession() const { return m_session; }
    const rlSessionInfo& GetInfo() const { return m_session.GetInfo(); }
    snConnectionManager& GetConnections() const { return *m_pConnections; }
    uint64_t GetNonce() const { return m_nonce; }
    snGamer* GetFirstGamer() const { return m_pFirstGamer; }
    const rlPeerDescriptor& GetHostAddress() const {
        return IsHost() ? m_pFirstGamer->GetAddress() : m_hostAddress;
    }
    /** Number of members on a console. @ 0x823E70D0 */
    int GetGamerCount(const rlPeerDescriptor& address) const;
    /** Gets the members on another console; returns their number. @ 0x823E7178 */
    int GetGamers(const rlPeerDescriptor& address, snGamer** gamers, int maxCount) const;
    const MemberMap& GetMembers() const { return m_members; }
    const PeerMap& GetPeers() const { return m_peers; }
    snGamer* FindMember(const netGamerId& id) const {
        const snMember* member = m_members.Find(id);
        return member != nullptr ? member->m_pGamer : nullptr;
    }
    bool HasMember(const netGamerId& id) const { return m_members.Find(id) != nullptr; }
    /** True while a command is executed. @ 0x823E71F0 */
    bool IsBusy() const { return m_busyCount > 0; }

    // ── for the states ──
    Notifier& GetNotifier() { return m_notifier; }
    void AddHandler(Notifier::NotifyHandler* handler) { m_notifier.Add(handler); }   // @ 0x822EDAD8
    void Notify(NotifyCode code, snNotifyBase* argument = nullptr) { m_notifier.Notify(this, code, argument); }
    /** Handles an event at once, or not at all during a transition. Inlined in the original. */
    void DispatchNow(const hsmEvent& event) {
        if (!IsInTransition()) {
            Dispatch(&event);
        }
    }
    void BeginCommand() { ++m_busyCount; }
    void EndCommand() { --m_busyCount; }
    void SetFirstGamer(snGamer* gamer) { m_pFirstGamer = gamer; }
    void OnCreated(snGamer* firstGamer, uint64_t nonce);   // inlined in the original
    /** Gets the address of the host from the online session. @ 0x823E2508 */
    void UpdateHostAddress();
    void SendAddGamer(const snGamer& gamer);         // @ 0x823E7310; to all but that gamer
    void SendRemoveGamer(const snGamer& gamer);      // @ 0x823E7458
    void SendArbRegisterReply(bool hasSucceeded);    // @ 0x823E75E8
    /** Adds a gamer of another console. Null on failure. @ 0x823E7F48 */
    snGamer* AddRemoteGamer(const netGamerId& id, const char* name, const rlPeerDescriptor& address,
                            const datBitBuffer* data);
    bool AddLocalGamer(snGamer* gamer);              // inlined in the original
    bool InsertMember(snGamer* gamer);               // @ 0x823E8108
    /** Closes the connection with a console after its last member. @ 0x823E81C0 */
    bool RemoveMember(const netGamerId& id);
    void RemoveAllMembers();                         // inlined in the original
    snPeer* AddPeer(const rlPeerDescriptor& address);   // @ 0x823E82E8
    bool RemovePeer(const rlPeerDescriptor& address);   // @ 0x823E8410

private:
    /**
     * All states of the session.
     * vtable @ 0x820736B4, destructor @ 0x823E4F70, body @ 0x823E4EB0, constructor @ 0x823E4CF0, size 0x16F8
     */
    class snRoot final : public hsmState<snSession, snRoot> {
    public:
        using State = hsmState<snSession, snRoot>;

        bool HasChildren() const override { return true; }                 // [1] @ 0x8210CBD0
        const char* GetName() const override { return "snRoot"; }          // [2] @ 0x823E2580
        void AddChildren() override;                                       // [5] @ 0x823E49E0
        void ResetChildren() override;                                     // [6] @ 0x823E4A68
        void OnEvent(const hsmEvent& event, bool& isHandled) override;     // [12] @ 0x823E2590
        void OnInitialEntry() override { GoTo(m_dormant); }                // [13] @ 0x823E2690

    private:
        /** Another console is gone: the host removes its gamers. @ 0x823E8BB0 */
        void OnConnectionLost();

        /** There is no session. vtable @ 0x8207378C */
        class snDormant final : public State {
        public:
            const char* GetName() const override { return "Dormant"; }           // [2] @ 0x823E2960
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2980
            void OnEnter() override;                                             // [14] @ 0x823E2970
        };

        /** vtable @ 0x820737D4, destructor @ 0x823E51E0 */
        class snCreating final : public snBusyState<snRoot, snCreateMachine> {
        public:
            const char* GetName() const override { return "Creating"; }          // [2] @ 0x823E2B18
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2B28
        };

        /** A busy state that waits for the online session. */
        class BusyOperation : public snOperationState<snRoot> {
        public:
            void OnExit() override;                                              // [15] @ 0x823E4728
        };

        /**
         * vtable @ 0x8207381C,
         * destructor @ 0x823E61F0 (also of the other states that wait for the online session), body @ 0x823E5E20
         */
        class snDestroying final : public BusyOperation {
        public:
            const char* GetName() const override { return "Destroying"; }        // [2] @ 0x823E2D38
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2EC0
            void OnEnter() override;                                             // [14] @ 0x823E2E30
            void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823E2D48

        private:
            void Finish(NotifyCode code);                                      // inlined in the original
            /** Also removes all members. @ 0x823E8558 */
            bool DestroySession();
        };

        /**
         * The session exists and waits for commands.
         * vtable @ 0x82073984, destructor @ 0x823E5448, body @ 0x823E5118, constructor @ 0x823E4FC0
         */
        class snActive final : public State {
        public:
            bool HasChildren() const override { return true; }                   // [1] @ 0x8210CBD0
            const char* GetName() const override { return "Active"; }            // [2] @ 0x823E3850
            void AddChildren() override;                                         // [5] @ 0x823E48C0
            void ResetChildren() override;                                       // [6] @ 0x823E4918
            bool ReentersChild() const override { return true; }                 // [7] @ 0x8210CBD0
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E3860
            void OnInitialEntry() override { GoTo(m_idle); }                     // [13] @ 0x823E2690

            /** The match has not started. vtable @ 0x820739CC, destructor @ 0x823E5D78 */
            class snIdle final : public State {
            public:
                /** vtable @ 0x82073A14, destructor @ 0x823E6068 */
                class snArbGuestRegistering final : public snMachineState<snRoot, snArbMachine> {
                public:
                    const char* GetName() const override { return "ArbGuestRegistering"; }   // [2] @ 0x823E3DE0
                    void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E3DF0
                };

                bool HasChildren() const override { return true; }               // [1] @ 0x8210CBD0
                const char* GetName() const override { return "Idle"; }          // [2] @ 0x823C9F18
                void AddChildren() override { AddChild(m_arbGuestRegistering); }         // [5] @ 0x823EE740
                void ResetChildren() override { ResetChild(m_arbGuestRegistering); }     // [6] @ 0x823E2930
                void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E3CC8

                snArbGuestRegistering m_arbGuestRegistering;      // +0x18
            };

            /** vtable @ 0x82073A5C */
            class snInProgress final : public State {
            public:
                const char* GetName() const override { return "InProgress"; }    // [2] @ 0x823E3FB0
                void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E3FC0
            };

            /** vtable @ 0x82073AA4, destructor @ 0x823E5DC8 */
            class snStarting final : public State {
            public:
                /** vtable @ 0x82073AEC */
                class snArbHostRegistering final : public snMachineState<snRoot, snArbMachine> {
                public:
                    const char* GetName() const override { return "ArbHostRegistering"; }   // [2] @ 0x823E4100
                };
                /** vtable @ 0x82073B34 */
                class snStartingSession final : public snOperationState<snRoot> {
                public:
                    const char* GetName() const override { return "StartingSession"; }   // [2] @ 0x823DE908
                    void OnEnter() override;                                     // [14] @ 0x823E41F8
                    void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823E4110
                };

                bool HasChildren() const override { return true; }               // [1] @ 0x8210CBD0
                const char* GetName() const override { return "Starting"; }      // [2] @ 0x823E4068
                void AddChildren() override;                                     // [5] @ 0x823E44E0
                void ResetChildren() override;                                   // [6] @ 0x823E4520
                void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E4278
                void OnInitialEntry() override;                                  // [13] @ 0x823E4078
                void OnEnter() override;                                         // [14] @ 0x823E2660
                void OnExit() override;                                          // [15] @ 0x823E2678

            private:
                /** The host tells the guests. @ 0x823E8660 */
                void OnStarted();

                snArbHostRegistering m_arbHostRegistering;        // +0x018
                snStartingSession m_startingSession;              // +0x584
            };

            /** vtable @ 0x82073B7C */
            class snEnding final : public BusyOperation {
            public:
                const char* GetName() const override { return "Ending"; }        // [2] @ 0x823E45A0
                void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E4778
                void OnEnter() override;                                         // [14] @ 0x823E4698
                void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823E45B0
            };

            snIdle m_idle;                                        // +0x018
            snInProgress m_inProgress;                            // +0x59C
            snStarting m_starting;                                // +0x5B4
            snEnding m_ending;                                    // +0xB68
        };

        /** vtable @ 0x820736FC, destructor @ 0x823E5498 */
        class snJoining final : public snBusyState<snRoot, snJoinMachine> {
        public:
            const char* GetName() const override { return "Joining"; }           // [2] @ 0x823E2650
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E26E0
        };

        /** vtable @ 0x82073744, destructor @ 0x823E5788 */
        class snLeaving final : public snBusyState<snRoot, snLeaveMachine> {
        public:
            const char* GetName() const override { return "Leaving"; }           // [2] @ 0x823E2800
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2810
        };

        /** vtable @ 0x8207393C, destructor @ 0x823E5998 */
        class snMigrating final : public snBusyState<snRoot, snMigrateMachine> {
        public:
            const char* GetName() const override { return "Migrating"; }         // [2] @ 0x823E1C68
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E3728

        private:
            /** The new host removes the gamers of the consoles that it has lost. @ 0x823E8A38 */
            void KickLostPeers();
        };

        /**
         * The host changes the flags of the session, then the guests do.
         * vtable @ 0x82073864, destructor @ 0x823E5BF0
         */
        class snChangingPresence final : public State {
        public:
            /** vtable @ 0x820738AC */
            class snChanging final : public snOperationState<snRoot> {
            public:
                const char* GetName() const override { return "Changing"; }      // [2] @ 0x823E3258
                void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E3470
                void OnEnter() override;                                         // [14] @ 0x823E3390
                void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823E3268

            private:
                /** Sends the new flags to the guests. @ 0x823E87F8 */
                void TellGuests();
            };
            /** vtable @ 0x820738F4, destructor @ 0x823E5F78, body @ 0x823E5C58 */
            class snWaitingForReplies final : public snMessageState<snRoot> {
            public:
                const char* GetName() const override { return "WaitingForReplies"; }   // [2] @ 0x823E3520
                void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E35D0
                void OnEnter() override;                                         // [14] @ 0x823E3530
                uint32_t OnMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);   // @ 0x823E88F8

            private:
                int32_t m_replyCount;                             // +0x30
            };

            bool HasChildren() const override { return true; }                   // [1] @ 0x8210CBD0
            const char* GetName() const override { return "ChangingPresence"; }  // [2] @ 0x823E3030
            void AddChildren() override;                                         // [5] @ 0x823E3668
            void ResetChildren() override;                                       // [6] @ 0x823E36A8
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E3090
            void OnInitialEntry() override;                                      // [13] @ 0x823E3040
            void OnEnter() override;                                             // [14] @ 0x823E2660
            void OnExit() override;                                              // [15] @ 0x823E2678

        private:
            friend class snChanging;

            void AnswerHost(bool hasSucceeded);                                  // inlined in the original
            void OnSucceeded();                                                  // @ 0x823E8730
            void OnFailed();                                                     // inlined in the original

            snChanging m_changing;                                // +0x18
            snWaitingForReplies m_waitingForReplies;              // +0x48
        };

        snDormant m_dormant;                                      // +0x0018
        snCreating m_creating;                                    // +0x0030
        snDestroying m_destroying;                                // +0x0178
        snActive m_active;                                        // +0x01A8
        snJoining m_joining;                                      // +0x0D40
        snLeaving m_leaving;                                      // +0x0FD0
        snMigrating m_migrating;                                  // +0x10C4
        snChangingPresence m_changingPresence;                    // +0x167C
    };

    /** Messages of the other consoles. @ 0x823E76E0, called by 0x823EB130 */
    uint32_t HandleMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);
    // These are inlined in the original.
    uint32_t HandleGuestMessage(uint32_t id, const rlPeerDescriptor& from, datBitBuffer& message);
    uint32_t HandleConfigRequest(const rlPeerDescriptor& from, datBitBuffer& message);
    uint32_t HandleHostMessage(uint32_t id, datBitBuffer& message);
    bool HasNonce(datBitBuffer& message) const;
    void BroadcastAbout(const snGamer& gamer, datBitBuffer& message);

    Notifier m_notifier;                             // +0x006C
    snConnectionManager::MessageHandler m_messageHandler;   // +0x0088
    snSessionManager* m_pManager = nullptr;          // +0x00A0
    snConnectionManager* m_pConnections = nullptr;   // +0x00A4
    uint64_t m_nonce = 0;                            // +0x00A8  same on all consoles
    rlPeerDescriptor m_hostAddress;                     // +0x00B0  only set for guests
    hsmEventQueue m_commands;                        // +0x00D4
    rlSession m_session;                             // +0x00E8
    atPoolBase* m_pMemberPool = nullptr;             // +0x0EA8
    MemberMap m_members;                             // +0x0EAC
    atPoolBase* m_pPeerPool = nullptr;               // +0x0EB8
    PeerMap m_peers;                                 // +0x0EBC
    snGamer* m_pFirstGamer = nullptr;                // +0x0EC8  the one that has created the session
    int32_t m_localGamerCount = 0;                   // +0x0ECC
    snRoot m_root;                                   // +0x0ED0
    int32_t m_busyCount = 0;                         // +0x25C8
    uint8_t m_isInitialized : 1 = 0;                 // +0x25CC  bit 7
};

} // namespace rage
