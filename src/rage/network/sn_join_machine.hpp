/**
 * sn_join_machine.hpp — part of the state machine of a session that adds a gamer
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The host adds its own gamers at once and tells the guests. A guest first adds its gamer to its
 * own copy of the session, then asks the host. If the host agrees it sends the new gamer to all
 * guests and all gamers to the new guest.
 */
#pragma once

#include "rage/network/sn_state.hpp"

namespace rage {

/**
 * rage::snJoinMachine,
 * vtable @ 0x82072E34, destructor @ 0x823E5E88, body @ 0x823E56C0, constructor @ 0x823E54F8, size 0x278
 */
class snJoinMachine final : public snOperationState<snJoinMachine> {
public:
    using State = hsmState<snSession, snJoinMachine>;

    bool HasChildren() const override { return true; }                 // [1] @ 0x8210CBD0
    const char* GetName() const override { return "JoinMachine"; }     // [2] @ 0x823DF050
    void AddChildren() override;                                       // [5] @ 0x823E0358
    void ResetChildren() override;                                     // [6] @ 0x823E03B8
    void OnEvent(const hsmEvent& event, bool& isHandled) override;     // [12] @ 0x823DF138
    void OnInitialEntry() override;                                    // [13] @ 0x823F0A70
    void OnEnter() override;                                           // [14] @ 0x823DF060
    void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DEF68

private:
    /** The host adds a gamer of its own. vtable @ 0x82072E7C */
    class snHsmLocalJoinPending final : public State {
    public:
        const char* GetName() const override { return "LocalJoinPending"; }   // [2] @ 0x823DF628
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DF6A8
        void OnEnter() override;                                         // [14] @ 0x823DF638
    };

    /** A guest adds a gamer of its own. vtable @ 0x82072EC4, destructor @ 0x823E6290 */
    class snHsmRequestingJoin final : public State {
    public:
        bool HasChildren() const override { return true; }                    // [1] @ 0x8210CBD0
        const char* GetName() const override { return "RequestingJoin"; }     // [2] @ 0x823DF800
        void AddChildren() override;                                          // [5] @ 0x823DFD78
        void ResetChildren() override;                                        // [6] @ 0x823DFDC0
        void OnInitialEntry() override { GoTo(m_waitingForReply); }           // [13] @ 0x823DF810

        /** vtable @ 0x82072F0C, destructor @ 0x823E6610, body @ 0x823E6300 */
        class snHsmWaitingForReply final : public snMessageState<snJoinMachine> {
        public:
            const char* GetName() const override { return "WaitingForReply"; }   // [2] @ 0x823DF860
            void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DF928
            void OnEnter() override;                                         // [14] @ 0x823DF870
            uint32_t OnMessage(const rlPeerDescriptor& from, int connection, netBitBuffer& message);   // @ 0x823F0D68
        };
        /** vtable @ 0x82072F54 */
        class snHsmJoinPending final : public State {
        public:
            const char* GetName() const override { return "JoinPending"; }   // [2] @ 0x823DFAE0
            void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DFBB8
            void OnEnter() override;                                         // [14] @ 0x823DFAF0
        };
        /** vtable @ 0x82072F9C */
        class snHsmUndoingJoinRequest final : public State {
        public:
            const char* GetName() const override { return "UndoingJoinRequest"; }   // [2] @ 0x823DFD20
            void OnEnter() override { Post(EvtRequestJoinFailed()); }        // [14] @ 0x823DFD30
        };

        snHsmWaitingForReply m_waitingForReply;                   // +0x18
        snHsmJoinPending m_joinPending;                           // +0x48
        snHsmUndoingJoinRequest m_undoing;                        // +0x60
    };

    /** The host has told this guest about a gamer of another console. vtable @ 0x82072FE4 */
    class snHsmRemoteJoinPending final : public State {
    public:
        const char* GetName() const override { return "RemoteJoinPending"; }   // [2] @ 0x823DFE60
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DFEE0
        void OnEnter() override;                                         // [14] @ 0x823DFE70
    };

    /** The host has got a request of a guest. vtable @ 0x8207302C */
    class snHsmAcceptingJoinRequest final : public State {
    public:
        const char* GetName() const override { return "AcceptingJoinRequest"; }   // [2] @ 0x823E0038
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823E00B8
        void OnEnter() override;                                         // [14] @ 0x823E0048
    };

    /** The host sends the new gamer to the guests and the others to the new guest. vtable @ 0x82073074 */
    class snSendingGamerData final : public State {
    public:
        const char* GetName() const override { return "SendingGamerData"; }   // [2] @ 0x823E01B8
        hsmActiveLink* GetActiveLink() override {                        // [8] @ 0x823E01D0
            m_activeLink.m_pState = this;
            return &m_activeLink;
        }
        void Update(int time) override;                                  // [9] @ 0x823E01F8, called by 0x823E01C8
        void OnEnter() override;                                         // [14] @ 0x823E01E0

    private:
        enum Phase : int32_t { kSendGamer = 0, kSendMembers = 1, kDone = 2 };

        void SendGamerToPeer();                                          // @ 0x823F0F80
        /** False if there is no connection to the new guest. @ 0x823F1178 */
        bool SendMemberToPeer();
        void SendJoinInfo(const snGamer& gamer, const rlPeerDescriptor& address);   // inlined in the original
        void FinishPhase();                                              // inlined in the original

        hsmActiveLink m_activeLink;                                      // +0x18
        int32_t m_index;                                                 // +0x28  next peer or member
        int32_t m_nextTime;                                              // +0x2C
        int32_t m_phase;                                                 // +0x30  Phase
    };

    /** Adds the gamer to the online session. @ 0x823EFEB8 */
    bool JoinSession();
    bool AddLocalGamer(snGamer* gamer);                                  // inlined in the original
    bool PrepareLocalJoin();                                             // @ 0x823EFF38
    bool PrepareRemoteJoin();                                            // @ 0x823F0040
    bool SendJoinRequest();                                              // @ 0x823F0140
    void UndoJoinRequest();                                              // @ 0x823F0438
    bool PrepareAccept();                                                // @ 0x823F0528
    bool AcceptGamer(const snJoinRequest& request);                      // inlined in the original
    void SendAcceptance();                                               // @ 0x823F0778
    void SendDenial();                                                   // @ 0x823F0880
    void InitReply(snJoinReply& reply, bool isAccepted) const;           // inlined in the original
    void RemoveGamer();                                                  // inlined in the original
    /** The wanted kind if a slot is free, else another one, else kInvalidSlot. @ 0x823F09E8 */
    int32_t ChooseSlotType(int32_t wanted) const;
    void NotifyJoin(snNotifyCode code, const netBitBuffer* data) const;  // inlined in the original
    void NotifyGamerAdded() const;                                       // inlined in the original

    snHsmLocalJoinPending m_localJoinPending;                            // +0x030
    snHsmRequestingJoin m_requestingJoin;                                // +0x048
    snHsmRemoteJoinPending m_remoteJoinPending;                          // +0x0C0
    snHsmAcceptingJoinRequest m_acceptingJoinRequest;                    // +0x0D8
    snSendingGamerData m_sendingGamerData;                               // +0x0F0
    snGamer* m_pGamer;                                                   // +0x124
    netGamerId m_gamerId;                                                // +0x128
    int32_t m_slotType;                                                  // +0x140
    rlPeerDescriptor m_address;                                             // +0x144
    snGamerData m_data;                                                  // +0x168  for the reply
    EvtJoinReply m_reply;                                                // +0x1D0  of the host
    uint8_t m_hasOpenedConnection : 1;                                   // +0x270  bit 7
};

} // namespace rage
