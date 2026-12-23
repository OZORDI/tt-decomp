/**
 * rl_gamer.hpp — a person who plays, on this console or on another one
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/core/thread_pool.hpp"
#include "rage/network/rl_gamer_id.hpp"
#include "rage/network/rl_notifier.hpp"
#include "rage/network/rl_schema.hpp"
#include "rage/spin_lock.h"

namespace rage {

/** The end of work that is done on another thread. Part of the workers in the original. */
class rlWorkResult {
public:
    /** False also if the lock is taken. */
    bool IsDone() {
        if (!sysRecursiveLock_TryEnter(&m_lock)) {
            return false;
        }
        const bool isDone = m_isDone;
        sysRecursiveLock_Leave(&m_lock);
        return isDone;
    }
    bool HasSucceeded() {
        sysRecursiveLock_Enter(&m_lock);
        const bool hasSucceeded = m_hasSucceeded;
        sysRecursiveLock_Leave(&m_lock);
        return hasSucceeded;
    }
    void Set(bool hasSucceeded) {
        sysRecursiveLock_Enter(&m_lock);
        m_isDone = 1;
        m_hasSucceeded = hasSucceeded;
        sysRecursiveLock_Leave(&m_lock);
    }
    void Reset() {
        m_isDone = 0;
        m_hasSucceeded = 0;
    }

private:
    sysRecursiveLock m_lock = {0xFFFFFFFFu, 0, 0};   // +0x00
    uint8_t m_isDone : 1 = 0;                        // +0x0C  0x80
    uint8_t m_hasSucceeded : 1 = 0;                  //        0x40
};

/** rage::rlGamer, vtable @ 0x820668C0, 0x1B8 bytes */
class rlGamer {
public:
    enum NotifyCode {
        kSignedIn              = 0,
        kSignedOut             = 1,
        kSignedOnline          = 2,
        kSignedOffline         = 3,
        kFriendPresenceChanged = 4,
        kInvitedToGame         = 5,   // these two with the rlSessionInfo of the other game
        kJoinedFriend          = 6,
        kPresenceSet           = 7,
        kPresenceFailed        = 8,
        kProfileChanged        = 9,
    };
    using Notifier = rlNotifier<rlGamer, NotifyCode, void>;
    static constexpr int kMaxLocalGamers = 4;

    rlGamer();                                                        // inlined in the original
    virtual ~rlGamer();                                               // [0] @ 0x82368EA8
    /** Makes this the gamer that uses a controller. */
    virtual bool InitLocal(int localIndex);                           // [1] @ 0x82368F78
    /** Makes this a gamer on another console. */
    virtual bool InitRemote(const netGamerId& id, const rlPeerAddress& address, const char* name);
                                                                      // [2] @ 0x82369028
    virtual void Shutdown();                                          // [3] @ 0x82369188
    /** Notices what the system has to tell about a local gamer. */
    virtual void Update();                                            // [4] @ 0x82369218

    bool IsLocal() const { return m_localIndex >= 0; }
    bool IsRemote() const { return !IsLocal() && m_name[0] != '\0'; }   // inlined in the original
    bool IsSignedIn() const { return IsRemote() || m_isSignedIn; }    // also 0x823695A8
    bool IsOnline() const { return IsRemote() || m_isOnline; }        // @ 0x82369608
    /**
     * Shows friends what the gamer does: a text (X_CONTEXT_PRESENCE) and the values that it needs.
     * @ 0x82369668
     */
    bool SetPresence(int presence, const rlSchema& values);
    /** The last SetPresence has not been carried out yet. Inlined in the original. */
    bool IsSettingPresence() const { return m_presenceWorker.IsQueued(); }
    bool HasPrivilege(uint32_t privilege) const;                      // @ 0x82369758

    int GetLocalIndex() const { return m_localIndex; }
    const rlPeerAddress& GetAddress() const { return m_address; }
    const char* GetName() const { return m_name; }
    const netGamerId& GetId() const { return m_id; }
    Notifier& GetNotifier() { return m_notifier; }

private:
    /** vtable @ 0x820668DC */
    class PresenceWorker final : public sysThreadWorker {
    public:
        void Run() override;                                          // [1] @ 0x82369CA0
        void Reset();                                                 // inlined in the original

        int32_t m_localIndex = -1;    // +0x18
        int32_t m_presence = -1;      // +0x1C
        rlSchema m_values;            // +0x20
        rlWorkResult m_result;        // +0x120
    };

    void Notify(NotifyCode code, void* argument = nullptr) { m_notifier.Notify(this, code, argument); }
    void UpdateSigninState();                                         // @ 0x823697F8
    void AcceptInvite();                                              // @ 0x82369BA0
    void UpdatePresenceWorker();                                      // inlined in the original

    int32_t m_unk04;                             // +0x04  not used here
    Notifier m_notifier;                         // +0x08
    int32_t m_localIndex = -1;                   // +0x24  controller, below 0 if not on this console
    rlPeerAddress m_address;                     // +0x28
    char m_name[0x14];                           // +0x4C  at most 15 characters
    netGamerId m_id;                             // +0x60
    uint32_t m_signinChangeTime;                 // +0x78  when to look at a changed sign-in state
    uint8_t m_isSigninChanging : 1 = 0;          // +0x7C  0x80; the next ones wait for this
    uint8_t m_hasFriendPresenceChanged : 1 = 0;  //        0x40
    uint8_t m_hasAcceptedInvite : 1 = 0;         //        0x20
    uint8_t m_hasProfileChanged : 1 = 0;         //        0x10
    void* m_notificationListener = nullptr;      // +0x80
    PresenceWorker m_presenceWorker;             // +0x84
    uint8_t m_isSignedIn : 1 = 0;                // +0x1B4  0x80
    uint8_t m_isOnline : 1 = 0;                  //         0x40
    uint8_t m_unk1B4 : 2 = 0;                    //         cleared with the others, not used here
};

} // namespace rage
