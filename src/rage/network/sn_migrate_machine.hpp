/**
 * sn_migrate_machine.hpp — part of the state machine of a session that changes its host
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * All consoles have to agree on the new host before. It creates a new session and tells the
 * guests, again and again until each of them has answered; they move to that session.
 */
#pragma once

#include "rage/network/sn_state.hpp"

namespace rage {

/**
 * rage::snMigrateMachine,
 * vtable @ 0x820734AC, destructor @ 0x823E5F28, body @ 0x823E5B50, constructor @ 0x823E59F8, size 0x5A0
 */
class snMigrateMachine final : public snOperationState<snMigrateMachine> {
public:
    using State = hsmState<snSession, snMigrateMachine>;

    bool HasChildren() const override { return true; }                 // [1] @ 0x8210CBD0
    const char* GetName() const override { return "MigrateMachine"; }  // [2] @ 0x823E18E8
    void AddChildren() override;                                       // [5] @ 0x823E2448
    void ResetChildren() override;                                     // [6] @ 0x823E2488
    void OnEvent(const hsmEvent& event, bool& isHandled) override;     // [12] @ 0x823E1A08
    void OnInitialEntry() override;                                    // [13] @ 0x823E18F8
    void OnEnter() override;                                           // [14] @ 0x823F2788
    void OnNotify(rlSession* session, rlSession::NotifyCode code, void* argument);   // @ 0x823F25E8

private:
    /** This console becomes the host. vtable @ 0x820734F4, destructor @ 0x823E6488 */
    class snAcquiringHost final : public State {
    public:
        static constexpr int kMaxGuests = 32;

        bool HasChildren() const override { return true; }                  // [1] @ 0x8210CBD0
        const char* GetName() const override { return "AcquiringHost"; }    // [2] @ 0x823E1BF8
        void AddChildren() override;                                        // [5] @ 0x823E1F40
        void ResetChildren() override;                                      // [6] @ 0x823E1F80
        void OnInitialEntry() override { GoTo(m_migrating); }               // [13] @ 0x823E1C08
        void OnEnter() override;                      // [14] @ 0x823F2828, called by 0x823E1C58
        void OnExit() override;                       // [15] @ 0x823F2A08, called by 0x823E1C60

        /** The last guest takes the place of the removed one. @ 0x823F2930 */
        void RemoveGuest(const rlPeerDescriptor& address);

        /** vtable @ 0x8207353C */
        class snMigrating final : public State {
        public:
            const char* GetName() const override { return "Migrating"; }         // [2] @ 0x823E1C68
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E1CE8
            void OnEnter() override;                                             // [14] @ 0x823E1C78
        };
        /** vtable @ 0x82073584, destructor @ 0x823E6700, body @ 0x823E6558 */
        class snNotifyingGuests final : public snMessageState<snMigrateMachine> {
        public:
            const char* GetName() const override { return "NotifyingGuests"; }   // [2] @ 0x823E1DE8
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E1EA0
            void OnEnter() override;                                             // [14] @ 0x823E1DF8
            uint32_t OnMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);   // @ 0x823F2C98

        private:
            void NotifyGuests();                                                 // @ 0x823F2AF0
        };

        rlPeerDescriptor m_guests[kMaxGuests];               // +0x018  those that have not answered
        int32_t m_guestCount;                             // +0x498
        int32_t m_attempts;                               // +0x49C
        snMigrating m_migrating;                          // +0x4A0
        snNotifyingGuests m_notifyingGuests;              // +0x4B8
    };

    /** Another console becomes the host. vtable @ 0x820735CC, destructor @ 0x823E64F0 */
    class snMigratingAsGuest final : public State {
    public:
        bool HasChildren() const override { return true; }                         // [1] @ 0x8210CBD0
        const char* GetName() const override { return "MigratingAsGuest"; }        // [2] @ 0x823E2000
        void AddChildren() override;                                               // [5] @ 0x823E2388
        void ResetChildren() override;                                             // [6] @ 0x823E23C8
        void OnInitialEntry() override { GoTo(m_waitingForMessage); }              // [13] @ 0x823E2690

        /** vtable @ 0x82073614 */
        class snWaitingForMigrateMsg final : public snMessageState<snMigrateMachine> {
        public:
            const char* GetName() const override { return "snWaitingForMigrateMsg"; }   // [2] @ 0x823E2010
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2078
            void OnEnter() override;                                             // [14] @ 0x823E2020
            uint32_t OnMessage(const rlPeerDescriptor& from, int connection, datBitBuffer& message);   // @ 0x823F2E10

        private:
            uint8_t m_hasMessage : 1;                     // +0x30  bit 7
        };
        /** vtable @ 0x8207365C */
        class snMigrating final : public State {
        public:
            const char* GetName() const override { return "snMigrating"; }       // [2] @ 0x823E2178
            void OnEvent(const hsmEvent& event, bool& isHandled) override;       // [12] @ 0x823E2228
            void OnEnter() override;                                             // [14] @ 0x823E2188

        private:
            void AnswerHost();                                                   // @ 0x823F2FD0
        };

        snWaitingForMigrateMsg m_waitingForMessage;       // +0x18
        snMigrating m_migrating;                          // +0x4C
    };

    /** The session has a new host. @ 0x823F2720 */
    void FinishMigration();

    rlPeerDescriptor m_newHost;                              // +0x030
    snAcquiringHost m_acquiringHost;                      // +0x054
    snMigratingAsGuest m_migratingAsGuest;                // +0x53C
};

} // namespace rage
