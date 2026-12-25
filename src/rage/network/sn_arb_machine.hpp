/**
 * sn_arb_machine.hpp — part of the state machine of a session that registers it for arbitration
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * All consoles of a ranked match register before it starts. The host asks the guests and registers
 * itself after all of them have done so.
 */
#pragma once

#include "rage/network/sn_state.hpp"

namespace rage {

/**
 * rage::snArbMachine,
 * vtable @ 0x820733FC, destructor @ 0x823E65C0, body @ 0x823E6178, constructor @ 0x823E60C8, size 0x554
 */
class snArbMachine final : public hsmState<snSession, snArbMachine> {
public:
    const char* GetName() const override { return "ArbMachine"; }      // [2] @ 0x823E1838
    void OnEvent(const hsmEvent& event, bool& isHandled) override;     // [12] @ 0x823F3518
    void OnEnter() override;                                           // [14] @ 0x823F32B8
    void OnExit() override;                                            // [15] @ 0x823F34A8
    void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823F3918
    uint32_t OnMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);   // @ 0x823F36D0

private:
    static constexpr int kMaxPeers = 32;

    /** Another console, size 0x28 */
    struct Peer {
        rlPeerDescriptor m_address;                              // +0x00
        uint8_t m_hasReplied : 1 = 0;                         // +0x24  bit 7
        uint8_t m_isRegistered : 1 = 0;                       //        bit 6
    };

    void StartWaiting();                                      // inlined in the original
    /** Asks all guests to register. True. @ 0x823F3600 */
    bool SendRegisterRequest();
    void OnReply(const rlPeerDescriptor& from, bool isRegistered);   // inlined in the original
    bool AreLocalGamersIn(const rlArbitrationResults& results) const;   // inlined in the original

    snConnectionManager::MessageHandler m_messageHandler;     // +0x018
    Peer m_peers[kMaxPeers];                                  // +0x030
    int32_t m_peerCount;                                      // +0x530
    int32_t m_replyCount;                                     // +0x534
    int32_t m_registeredCount;                                // +0x538
    rlSession::Notifier::NotifyHandler m_sessionHandler;      // +0x53C
};

} // namespace rage
