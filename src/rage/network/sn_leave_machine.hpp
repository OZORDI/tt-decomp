/**
 * sn_leave_machine.hpp — part of the state machine of a session that removes a gamer
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The host removes gamers at once and tells the guests. A guest has to ask the host to let its own
 * gamer go.
 */
#pragma once

#include "rage/network/sn_state.hpp"

namespace rage {

/**
 * rage::snLeaveMachine,
 * vtable @ 0x820731EC, destructor @ 0x823E5ED8, body @ 0x823E5900, constructor @ 0x823E57E8, size 0xDC
 */
class snLeaveMachine final : public snOperationState<snLeaveMachine> {
public:
    using State = hsmState<snSession, snLeaveMachine>;

    bool HasChildren() const override { return true; }                 // [1] @ 0x8210CBD0
    const char* GetName() const override { return "LeaveMachine"; }    // [2] @ 0x823E0890
    void AddChildren() override;                                       // [5] @ 0x823E16F8
    void ResetChildren() override;                                     // [6] @ 0x823E1750
    void OnEvent(const hsmEvent& event, bool& isHandled) override;     // [12] @ 0x823E08C8
    void OnInitialEntry() override;                                    // [13] @ 0x823F1BA8
    void OnEnter() override;                                           // [14] @ 0x823E08A0
    void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823E0758

private:
    /** The host removes a gamer of its own. vtable @ 0x82073234 */
    class snHsmLocalLeavePending final : public State {
    public:
        const char* GetName() const override { return "LocalLeavePending"; }   // [2] @ 0x823E0D40
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E0E40
        void OnEnter() override;                                         // [14] @ 0x823E0D50
    };

    /** A guest removes a gamer of its own. vtable @ 0x8207327C, destructor @ 0x823E63B8 */
    class snHsmRequestingLeave final : public State {
    public:
        bool HasChildren() const override { return true; }                    // [1] @ 0x8210CBD0
        const char* GetName() const override { return "RequestingLeave"; }    // [2] @ 0x823E0F98
        void AddChildren() override;                                          // [5] @ 0x823E3668
        void ResetChildren() override;                                        // [6] @ 0x823E36A8
        void OnInitialEntry() override { GoTo(m_waitingForReply); }           // [13] @ 0x823DF810

        /** vtable @ 0x820732C4, destructor @ 0x823E6660, body @ 0x823E6420 */
        class snHsmWaitingForReply final : public snMessageState<snLeaveMachine> {
        public:
            const char* GetName() const override { return "WaitingForReply"; }   // [2] @ 0x823DF860
            void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E1028
            void OnEnter() override;                                         // [14] @ 0x823E0FA8
            uint32_t OnMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);   // @ 0x823F1EA0
        };
        /** vtable @ 0x8207330C */
        class snHsmLeavePending final : public State {
        public:
            const char* GetName() const override { return "LeavePending"; }   // [2] @ 0x823E1180
            void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E11F0
            void OnEnter() override;                                         // [14] @ 0x823E1190
        };

        snHsmWaitingForReply m_waitingForReply;                   // +0x18
        snHsmLeavePending m_leavePending;                         // +0x48
    };

    /** The host has told this guest that a gamer has left. vtable @ 0x82073354 */
    class snHsmRemoteLeavePending final : public State {
    public:
        const char* GetName() const override { return "RemoteLeavePending"; }   // [2] @ 0x823E1348
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E13C8
        void OnEnter() override;                                         // [14] @ 0x823E1358
    };

    /** The host has got a request of a guest. vtable @ 0x8207339C */
    class snHsmAcceptingLeaveRequest final : public State {
    public:
        const char* GetName() const override { return "AcceptingLeaveRequest"; }   // [2] @ 0x823E1520
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E15A0
        void OnEnter() override;                                         // [14] @ 0x823E1530
    };

    /** Removes the gamer from the online session. @ 0x823F1550 */
    bool LeaveSession();
    bool PrepareLocalLeave();                                            // inlined in the original
    void FinishLocalLeave();                                             // @ 0x823F15C8
    bool PrepareRemoteLeave();                                           // @ 0x823F1660
    void FinishRemoteLeave();                                            // @ 0x823F1728
    bool SendLeaveRequest();                                             // @ 0x823F17C0
    void FinishRequestedLeave();                                         // inlined in the original
    bool PrepareAccept();                                                // @ 0x823F19E0
    void AcceptLeave();                                                  // @ 0x823F1AB8
    void SendReply(bool isAccepted);                                     // inlined in the original
    bool FindGamer(const netGamerId& id);                                // inlined in the original
    /** Tells the game after the gamer has been removed. Inlined in the original. */
    void RemoveAndNotify();
    void NotifyLeave(bool hasSucceeded, snGamer* gamer) const;           // inlined in the original
    void NotifyGamerRemoved(snGamer* gamer) const;                       // inlined in the original

    snHsmLocalLeavePending m_localLeavePending;                          // +0x030
    snHsmRequestingLeave m_requestingLeave;                              // +0x048
    snHsmRemoteLeavePending m_remoteLeavePending;                        // +0x0A8
    snHsmAcceptingLeaveRequest m_acceptingLeaveRequest;                  // +0x0C0
    snGamer* m_pGamer;                                                   // +0x0D8
};

} // namespace rage
