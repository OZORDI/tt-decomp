/**
 * sn_session_states.hpp — states of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/network/sn_arb_machine.hpp"
#include "rage/network/sn_create_machine.hpp"
#include "rage/network/sn_join_machine.hpp"
#include "rage/network/sn_leave_machine.hpp"
#include "rage/network/sn_migrate_machine.hpp"
#include "rage/network/sn_state.hpp"

namespace rage {

/**
 * All states of a session. rage::snSession::snRoot,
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
    class snCreating final : public snBusyState<snCreateMachine> {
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
        void Finish(snNotifyCode code);                                      // inlined in the original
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
            class snArbGuestRegistering final : public snMachineState<snArbMachine> {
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
            class snArbHostRegistering final : public snMachineState<snArbMachine> {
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
    class snJoining final : public snBusyState<snJoinMachine> {
    public:
        const char* GetName() const override { return "Joining"; }           // [2] @ 0x823E2650
        void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E26E0
    };

    /** vtable @ 0x82073744, destructor @ 0x823E5788 */
    class snLeaving final : public snBusyState<snLeaveMachine> {
    public:
        const char* GetName() const override { return "Leaving"; }           // [2] @ 0x823E2800
        void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2810
    };

    /** vtable @ 0x8207393C, destructor @ 0x823E5998 */
    class snMigrating final : public snBusyState<snMigrateMachine> {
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

} // namespace rage
