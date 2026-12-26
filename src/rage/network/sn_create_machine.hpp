/**
 * sn_create_machine.hpp — part of the state machine of a session that creates the session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A host only creates the session. A guest creates a preliminary one, asks the host for its
 * configuration, applies that and starts the session if the host has done so already.
 */
#pragma once

#include "rage/network/sn_state.hpp"

namespace rage {

/**
 * rage::snCreateMachine,
 * vtable @ 0x82072AB4, destructor @ 0x823E5CC0, body @ 0x823E53A8, constructor @ 0x823E5240, size 0x130
 */
class snCreateMachine final : public snOperationState<snCreateMachine> {
public:
    using State = hsmState<snSession, snCreateMachine>;

    bool HasChildren() const override { return true; }         // [1] @ 0x8210CBD0
    const char* GetName() const override { return "CreateMachine"; }   // [2] @ 0x823DDA60
    void AddChildren() override;                               // [5] @ 0x823DEBC0
    void ResetChildren() override;                             // [6] @ 0x823DEC38
    void OnInitialEntry() override;                            // [13] @ 0x823DDAB0
    void OnEnter() override;                                   // [14] @ 0x823DDA70

private:
    /** A state that waits for an operation of the online session. */
    class Operation : public State {
    public:
        void OnExit() override;                                // [15] @ 0x823DDD58
    };

    /** vtable @ 0x82072AFC */
    class snHsmCreatingHost final : public Operation {
    public:
        const char* GetName() const override { return "CreatingHost"; }   // [2] @ 0x823DDC48
        void OnEnter() override;                               // [14] @ 0x823DDC58
        void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DDD70
    };

    /** vtable @ 0x82072B44 */
    class snHsmCreatingGuest final : public Operation {
    public:
        const char* GetName() const override { return "CreatingGuest"; }   // [2] @ 0x823DDDF8
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DDFF0
        void OnEnter() override;                               // [14] @ 0x823DDE08
        void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DDF08
    };

    /** vtable @ 0x82072B8C */
    class snHsmCreatingOffline final : public Operation {
    public:
        const char* GetName() const override { return "CreatingOffline"; }   // [2] @ 0x823DE098
        void OnEnter() override;                               // [14] @ 0x823DE0A8
        void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DE1A0
    };

    /**
     * Asks the host for the configuration of the session until it answers.
     * vtable @ 0x82072BD4, destructor @ 0x823E6018, body @ 0x823E5D10
     */
    class snHsmRequestingConfig final : public hsmState<snSession, snCreateMachine> {
    public:
        const char* GetName() const override { return "RequestingConfig"; }   // [2] @ 0x823DE228
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DE450
        void OnEnter() override;                               // [14] @ 0x823DE238
        void OnExit() override;                                // [15] @ 0x823DE408
        uint32_t OnMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);   // @ 0x823F23E8

        snConnectionManager::MessageHandler m_messageHandler;   // +0x18
    };

    /** vtable @ 0x82072C1C */
    class snHsmApplyingConfig final : public Operation {
    public:
        const char* GetName() const override { return "ApplyingConfig"; }   // [2] @ 0x823DE5E0
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DE7E8
        void OnEnter() override;                               // [14] @ 0x823DE5F0
        void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DE6C8
    };

    /** Starts the session of a guest because the host's has started. vtable @ 0x82072C64 */
    class snHsmStartingSession final : public Operation {
    public:
        const char* GetName() const override { return "StartingSession"; }   // [2] @ 0x823DE908
        void OnEvent(const hsmEvent& event, bool& isHandled) override;   // [12] @ 0x823DEA18
        void OnEnter() override;                               // [14] @ 0x823DE918
        void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DE990
    };

    /** Destroys the preliminary session of a guest after a failure. vtable @ 0x82072CAC */
    class snHsmDestroyingSession final : public Operation {
    public:
        const char* GetName() const override { return "DestroyingSession"; }   // [2] @ 0x823DEAC0
        void OnEnter() override;                               // [14] @ 0x823DEAD0
        void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823DEB48
    };

    /** The handler of the machine calls the current state. */
    template <class T> void SetOperation(T& state) {
        m_sessionHandler.template Bind<T, &T::OnNotify>(&state);
    }
    rlSession& GetOnlineSession() const;
    // Inlined in the original: what the states do with the event that has led to them.
    bool HostOnline();
    bool GuestOnline();
    bool HostOffline();
    bool ApplyConfig();
    EvtCreateSucceeded CreateSucceededEvent() const { return EvtCreateSucceeded(m_pGamer, m_nonce); }
    bool IsConnectedToHost() const;                            // inlined in the original
    bool HasGivenUp() const;                                   // inlined in the original
    bool SendConfigRequest();                                  // @ 0x823F2178

    rlPeerDescriptor m_hostAddress;                               // +0x030
    snHsmCreatingHost m_creatingHost;                          // +0x054
    snHsmCreatingGuest m_creatingGuest;                        // +0x06C
    snHsmCreatingOffline m_creatingOffline;                    // +0x084
    snHsmRequestingConfig m_requestingConfig;                  // +0x09C
    snHsmApplyingConfig m_applyingConfig;                      // +0x0CC
    snHsmStartingSession m_startingSession;                    // +0x0E4
    snHsmDestroyingSession m_destroyingSession;                // +0x0FC
    snGamer* m_pGamer;                                   // +0x114
    uint64_t m_nonce;                                          // +0x118
    uint64_t m_requestId;                                      // +0x120
    int32_t m_attempts;                                        // +0x128
    uint8_t m_isInProgress : 1;                                // +0x12C  bit 7
};

} // namespace rage
