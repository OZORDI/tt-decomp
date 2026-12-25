/**
 * rl_gamer.cpp — a person who plays, on this console or on another one
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/network/rl_gamer.hpp"

#include "xam/input.h"
#include "xam/xam_utils.h"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);

namespace rage {
namespace {

constexpr uint32_t kSuccess = 0;
constexpr uint32_t kContextPresence = 0x8001;   // X_CONTEXT_PRESENCE
constexpr uint32_t kSigninDelayMs = 1500;

/** Copies at most 15 characters. Inlined in the original. */
void CopyName(char* target, const char* source) {
    constexpr int kMaxLength = 15;
    int length = 0;
    for (; length < kMaxLength && source[length] != '\0'; ++length) {
        target[length] = source[length];
    }
    target[length] = '\0';
}

} // namespace

// ── rlPeerAddress ───────────────────────────────────────────────────────────

/** rlPeerAddress::InitLocal @ 0x82373650 | size: 0x1C0 */
bool rlPeerAddress::InitLocal() {
    // Flags of the Xbox SDK that tell what kind of address it is
    constexpr uint32_t kEthernet = 0x02, kStatic = 0x04, kDhcp = 0x08, kPppoe = 0x10, kGateway = 0x20;
    constexpr uint32_t kDns = 0x40, kOnline = 0x80, kTroubleshoot = 0x8000;

    rage_DebugLog("Retrieving local peer descriptor...");
    const uint32_t flags = XNetGetTitleXnAddr(&m_address);
    if ((flags & kTroubleshoot) != 0) {
        rage_DebugLog("Failed to retrieve local peer descriptor");
        return false;
    }
    rage_DebugLog("Retrieved local peer descriptor");
    if ((flags & kDhcp) != 0) {
        rage_DebugLog("  XNADDR: Local host has a dynamic IP address via DHCP");
    } else if ((flags & kPppoe) != 0) {
        rage_DebugLog("  XNADDR: Local host has a PPPoE-assigned IP address");
    } else if ((flags & kStatic) != 0) {
        rage_DebugLog("  XNADDR: Local host has a static IP address");
    }
    rage_DebugLog((flags & kDns) != 0 ? "  XNADDR: Local host has one or more DNS servers configured"
                                      : "  XNADDR: *** Local host no DNS servers configured");
    rage_DebugLog((flags & kEthernet) != 0 ? "  XNADDR: Local host has an Ethernet address"
                                           : "  XNADDR: *** Local host has no Ethernet address");
    rage_DebugLog((flags & kGateway) != 0
                      ? "  XNADDR: Local host has one or more Internet gateways configured"
                      : "  XNADDR: *** Local host has no Internet gateways configured");
    if ((flags & XNET_GET_XNADDR_NONE) != 0) {
        rage_DebugLog("  XNADDR: Either the network stack is not initialized or no debugger was found");
    }
    rage_DebugLog((flags & kOnline) != 0 ? "  XNADDR: Local host is currently connected to Xbox Live"
                                         : "  XNADDR: *** Local host is NOT connected to Xbox Live");
    return true;
}

// ── rlGamer::PresenceWorker ─────────────────────────────────────────────────

/** Inlined in the original. */
void rlGamer::PresenceWorker::Reset() {
    m_presence = -1;
    m_localIndex = -1;
    m_result.Reset();
    m_values.SetAllNil();
}

/** rlGamer::PresenceWorker::Run @ 0x82369CA0 | size: 0xC8 */
void rlGamer::PresenceWorker::Run() {
    const bool hasSucceeded = m_values.GetFieldCount() <= 0 || m_values.Commit(m_localIndex);
    if (hasSucceeded) {
        XUserSetContext(m_localIndex, kContextPresence, m_presence);
    }
    m_presence = -1;
    m_localIndex = -1;
    m_values.SetAllNil();
    m_result.Set(hasSucceeded);
}

// ── rlGamer ─────────────────────────────────────────────────────────────────

/** rlGamer::rlGamer @ 0x82368DA0 | size: 0x108 */
rlGamer::rlGamer() { m_name[0] = '\0'; }

/** rlGamer::~rlGamer @ 0x82368EF8 | size: 0x80 */
rlGamer::~rlGamer() { rlGamer::Shutdown(); }

/** rlGamer::InitLocal @ 0x82368F78 | size: 0xAC */
bool rlGamer::InitLocal(int localIndex) {
    constexpr uint64_t kNotifyAreas = 7;   // XNOTIFY_SYSTEM | XNOTIFY_LIVE | XNOTIFY_FRIENDS

    Shutdown();
    if (localIndex >= 0 && localIndex < kMaxLocalGamers) {
        m_localIndex = localIndex;
        m_notificationListener = XNotifyCreateListener(kNotifyAreas);
        if (m_notificationListener != nullptr && m_notificationListener != INVALID_HANDLE_VALUE) {
            UpdateSigninState();
            return true;
        }
        rage_DebugLog("Failed to create notification listener.");
    } else {
        rage_DebugLog("Invald gamer index:%d", localIndex);
    }
    Shutdown();
    return false;
}

/** rlGamer::InitRemote @ 0x82369028 | size: 0x160 */
bool rlGamer::InitRemote(const netGamerId& id, const rlPeerAddress& address, const char* name) {
    Shutdown();
    m_id = id;
    m_address = address;
    CopyName(m_name, name);
    return true;
}

/** rlGamer::Shutdown @ 0x82369188 | size: 0x8C */
void rlGamer::Shutdown() {
    m_localIndex = -1;
    m_id.m_name[0] = '\0';
    m_id.m_id = 0;
    m_address = {};
    m_isSignedIn = 0;
    m_isOnline = 0;
    m_reservedFlags = 0;
    m_name[0] = '\0';
    if (m_notificationListener != nullptr) {
        sysIpcHandle_Close(m_notificationListener);
        m_notificationListener = nullptr;
    }
    m_isSigninChanging = 0;
    m_hasFriendPresenceChanged = 0;
    m_hasAcceptedInvite = 0;
    m_hasProfileChanged = 0;
}

/** rlGamer::Update @ 0x82369218 | size: 0x390 */
void rlGamer::Update() {
    // Notifications of the Xbox SDK
    constexpr uint32_t kSigninChanged = 0x0A, kProfileSettingChanged = 0x0E;
    constexpr uint32_t kInviteAccepted = 0x02000002, kFriendsPresenceChanged = 0x04000001;

    if (!IsLocal()) {
        return;
    }
    // Several changes in a row count as one. What happens meanwhile is reported afterwards.
    if (m_isSigninChanging && static_cast<int32_t>(GetTickCount() - m_signinChangeTime) >= 0) {
        m_isSigninChanging = 0;
        UpdateSigninState();
        if (m_hasFriendPresenceChanged) {
            m_hasFriendPresenceChanged = 0;
            rage_DebugLog("Gamer:\"%s\"[%d] - friend presence changed", m_name, m_localIndex);
            Notify(kFriendPresenceChanged);
        }
        if (m_hasAcceptedInvite) {
            m_hasAcceptedInvite = 0;
            AcceptInvite();
        }
        if (m_hasProfileChanged) {
            m_hasProfileChanged = 0;
            rage_DebugLog("Gamer:\"%s\"[%d] - profile changed", m_name, m_localIndex);
            Notify(kProfileChanged);
        }
    }

    uint32_t notification;
    uint32_t argument;
    while (XNotifyGetNext(m_notificationListener, 0, &notification, &argument) != 0) {
        switch (notification) {
        case kFriendsPresenceChanged:
            if (static_cast<int32_t>(argument) != m_localIndex) {
                break;
            }
            if (m_isSigninChanging) {
                m_hasFriendPresenceChanged = 1;
            } else {
                rage_DebugLog("Gamer:\"%s\"[%d] - friend presence changed", m_name, m_localIndex);
                Notify(kFriendPresenceChanged);
            }
            break;
        case kSigninChanged:
            m_signinChangeTime = GetTickCount() + kSigninDelayMs;
            m_isSigninChanging = 1;
            break;
        case kInviteAccepted:
            if (static_cast<int32_t>(argument) != m_localIndex) {
                break;
            }
            if (m_isSigninChanging) {
                m_hasAcceptedInvite = 1;
            } else {
                AcceptInvite();
            }
            break;
        case kProfileSettingChanged:
            if ((argument & 1u << m_localIndex) == 0) {   // one bit per controller
                break;
            }
            if (m_isSigninChanging) {
                m_hasProfileChanged = 1;
            } else {
                rage_DebugLog("Gamer:\"%s\"[%d] - profile setting changed", m_name, m_localIndex);
                Notify(kProfileChanged);
            }
            break;
        default:
            break;
        }
    }
    UpdatePresenceWorker();
}

/** Inlined in the original. */
void rlGamer::UpdatePresenceWorker() {
    if (!m_presenceWorker.m_result.IsDone()) {
        return;
    }
    const bool hasSucceeded = m_presenceWorker.m_result.HasSucceeded();
    m_presenceWorker.Reset();
    rage_DebugLog("Gamer:\"%s\"[%d] - setting presence %s", m_name, m_localIndex,
                  hasSucceeded ? "succeeded" : "failed");
    Notify(hasSucceeded ? kPresenceSet : kPresenceFailed);
}

/** rlGamer::SetPresence @ 0x82369668 | size: 0xEC */
bool rlGamer::SetPresence(int presence, const rlSchema& values) {
    if (!IsLocal() || !IsSignedIn() || m_presenceWorker.IsQueued()) {
        return false;
    }
    rage_DebugLog("Gamer:\"%s\"[%d] - setting presence:%d...", m_name, m_localIndex, presence);
    m_presenceWorker.Reset();
    m_presenceWorker.m_localIndex = m_localIndex;
    m_presenceWorker.m_presence = presence;
    m_presenceWorker.m_values = values;
    g_rlThreadPool.AddWork(&m_presenceWorker);
    return true;
}

/** rlGamer::HasPrivilege @ 0x82369758 | size: 0x9C */
bool rlGamer::HasPrivilege(uint32_t privilege) const {
    if (!IsLocal()) {
        return false;
    }
    int32_t isGranted;
    if (XUserCheckPrivilege(m_localIndex, privilege, &isGranted) != kSuccess) {
        rage_DebugLog("Error retrieving privilege:%d", privilege);
        return false;
    }
    return isGranted != 0;
}

/** rlGamer::UpdateSigninState @ 0x823697F8 | size: 0x3A8 */
void rlGamer::UpdateSigninState() {
    const uint32_t state = XamUserGetSigninState(m_localIndex);
    const bool isSignedIn = state != eXUserSigninState_NotSignedIn;
    const bool isOnline = state == eXUserSigninState_SignedInToLive;

    bool isOtherGamer = false;
    bool hasSigninChanged = false;
    if (!isSignedIn) {
        hasSigninChanged = IsSignedIn();
    } else if (!IsSignedIn()) {
        isOtherGamer = true;
        hasSigninChanged = true;
    } else {
        char name[0x80] = {};
        if (XamUserGetName(m_localIndex, name, sizeof(name)) != kSuccess) {
            name[0] = '\0';
        }
        if (std::strcmp(name, m_name) != 0) {
            isOtherGamer = true;
            hasSigninChanged = true;
        }
    }
    const bool hasOnlineChanged = isOnline ? !IsOnline() || isOtherGamer : IsOnline();

    if ((hasOnlineChanged && !isOnline) || (IsOnline() && isOtherGamer)) {
        rage_DebugLog("Gamer:\"%s\"[%d] signed off line", m_name, m_localIndex);
        m_isOnline = 0;
        Notify(kSignedOffline);
    }
    if ((hasSigninChanged && !isSignedIn) || (IsSignedIn() && isOtherGamer)) {
        rage_DebugLog("Gamer:\"%s\"[%d] signed out", m_name, m_localIndex);
        m_isSignedIn = 0;
        Notify(kSignedOut);
    }

    if (isOtherGamer || (hasOnlineChanged && isOnline)) {
        XUserGetXUID(m_localIndex, &m_id.m_id);
        m_address.InitLocal();
        if (XamUserGetName(m_localIndex, m_name, sizeof(m_id.m_name)) != kSuccess) {
            m_name[0] = '\0';
        }
        CopyName(m_id.m_name, m_name);
    }
    m_isSignedIn = isSignedIn;
    if (hasSigninChanged && isSignedIn) {
        rage_DebugLog("Gamer:\"%s\"[%d] signed in", m_name, m_localIndex);
        Notify(kSignedIn);
    }
    m_isOnline = isOnline;
    if (hasOnlineChanged && isOnline) {
        rage_DebugLog("Gamer:\"%s\"[%d] signed online", m_name, m_localIndex);
        Notify(kSignedOnline);
    }
}

/** rlGamer::AcceptInvite @ 0x82369BA0 | size: 0x100 */
void rlGamer::AcceptInvite() {
    XINVITE_INFO invite;
    if (XInviteGetAcceptedInfo(m_localIndex, &invite) != kSuccess || invite.xuidInvitee != m_id.m_id) {
        return;
    }
    rlSessionInfo info;
    info.m_session = invite.hostInfo;
    info.m_hostAddress.m_address = invite.hostInfo.hostAddress;
    Notify(invite.fFromGameInvite ? kInvitedToGame : kJoinedFriend, &info);
}

} // namespace rage
