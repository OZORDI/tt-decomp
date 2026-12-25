/**
 * rl_session.cpp — a session of Xbox Live, of a system link or on this console only
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The members and the work that is done on other threads are in rl_session_members.cpp.
 */

#include "rage/network/rl_session.hpp"

#include <cstring>

#include "rage/network/rl_session_internal.hpp"

namespace rage {
namespace {

constexpr uint32_t kContextGameType = 0x800A;   // X_CONTEXT_GAME_TYPE
constexpr uint32_t kGameTypeRanked = 0;
constexpr uint32_t kGameTypeStandard = 1;
constexpr uint32_t kErrorNoChange = 0x80155202;   // name not known; XSessionModify had nothing to do

/** The original reads address 0 if there is no game type. */
bool IsGameTypeRanked(const rlSchema& attributes) {
    uint32_t gameType;
    return attributes.GetValue(kContextGameType, &gameType) && gameType == kGameTypeRanked;
}

const char* GetResultName(bool hasSucceeded) { return hasSucceeded ? "succeeded" : "failed"; }

} // namespace

/** rlSession::rlSession @ 0x8236D3D0 | size: 0x1EC */
rlSession::rlSession()
    : m_pRegistrationResults(reinterpret_cast<XSESSION_REGISTRATION_RESULTS*>(m_registrationBuffer)) {
    m_ownerHandler.Bind<rlSession, &rlSession::OnGamerNotify>(this);
    Reset();
}

/** rlSession::~rlSession @ 0x8236D610 | size: 0xE0. Includes that of the list of handlers, 0x82371D30 | size: 0x60. */
rlSession::~rlSession() { Shutdown(); }

/** rlSession::Shutdown @ 0x8236D6F0 | size: 0x68 */
void rlSession::Shutdown() {
    if (IsPending()) {
        rage_DebugLog("Shutdown() called while operation is pending");
    }
    Reset();
}

// ── Operations ──────────────────────────────────────────────────────────────

/** Clears the state of the last operation. Inlined in the original. */
XOVERLAPPED* rlSession::PrepareOverlapped() {
    m_overlapped = {};
    m_overlapped.hEvent = m_event;
    return &m_overlapped;
}

/** rlSession::HostOnline @ 0x8236D758 | size: 0x1A8 */
bool rlSession::HostOnline(const rlGamer* owner, int32_t type, int32_t publicSlots, int32_t privateSlots,
                           const rlSchema* attributes, uint32_t flags) {
    rage_DebugLog("Gamer:\"%s\" - creating session as host...", owner->GetName());
    if (IsPending()) {
        rage_DebugLog("Attempt to create a session while another operation is pending");
        return false;
    }
    if (!owner->IsOnline() && type != kSystemLink) {
        rage_DebugLog("Cannot create session - owner:\"%s\" is not online", owner->GetName());
        return false;
    }
    if (!Configure(owner, type, publicSlots, privateSlots, attributes, flags, 0)) {
        rage_DebugLog("Error configuring session");
        return false;
    }
    m_pOwner = owner;
    m_isHost = 1;
    m_createFlags = GetCreateFlags();
    const uint32_t result = CreateSession(m_createFlags, &m_overlapped);
    if (!CheckSessionStarted("XCreateSession()", result, &m_overlapped)) {
        return false;
    }
    m_operation = kCreatingHost;
    return true;
}

/** rlSession::GuestOnline @ 0x8236D900 | size: 0x1B4 */
bool rlSession::GuestOnline(const rlGamer* owner, int32_t type, const rlSessionInfo* info, uint32_t flags,
                            bool isRanked) {
    rage_DebugLog("Gamer:\"%s\" - creating of session as guest...", owner->GetName());
    if (IsPending()) {
        rage_DebugLog("Attempt to create a session while another operation is pending");
        return false;
    }
    if (!owner->IsOnline() && type != kSystemLink) {
        rage_DebugLog("Cannot create session - owner:\"%s\" is not online", owner->GetName());
        return false;
    }
    m_info = *info;
    m_config.m_type = type;
    m_config.m_flags = flags;
    m_pOwner = owner;
    m_createFlags = ToCreateFlags(type, nullptr, flags, isRanked);
    XUserSetContext(m_pOwner->GetLocalIndex(), kContextGameType, isRanked ? kGameTypeRanked : kGameTypeStandard);
    const uint32_t result = CreateSession(m_createFlags, &m_overlapped);
    if (!CheckSessionStarted("XCreateSession()", result, &m_overlapped)) {
        return false;
    }
    m_operation = kCreatingGuest;
    return true;
}

/** rlSession::Resolve @ 0x8236DAB8 | size: 0x2AC */
bool rlSession::Resolve(const Config* config) {
    rage_DebugLog("Resolving session:0x%I64x as guest...", m_info.m_session.sessionID);
    if (!IsIdle()) {
        rage_DebugLog("Attempt to resolve a non-idle session");
        return false;
    }
    if (GetMemberCount() != 0) {
        rage_DebugLog("Cannot resolve a session that already has members");
        return false;
    }
    if (!IsOwnerReady()) {
        rage_DebugLog("Cannot resolve session - owner:\"%s\" is not online", m_pOwner->GetName());
        return false;
    }
    if (config->m_attributes.HasNilFields()) {
        rage_DebugLog("Cannot resolve a session with a schema that contains nil fields");
        return false;
    }
    if (!Configure(m_pOwner, config->m_type, config->m_publicSlots, config->m_privateSlots,
                   &config->m_attributes, config->m_flags, config->m_arbitrationNonce)) {
        rage_DebugLog("Error re-configuring session");
        return false;
    }
    XOVERLAPPED* overlapped = PrepareOverlapped();
    if (m_isArbitrated) {
        m_createFlags |= XSESSION_CREATE_USES_ARBITRATION;
    }
    const uint32_t result = XSessionModify(m_handle, m_createFlags, config->m_publicSlots,
                                           config->m_privateSlots, overlapped);
    if (!CheckSessionStarted("XSessionModify()", result, overlapped)) {
        return false;
    }
    m_operation = kResolving;
    return true;
}

/** rlSession::HostOffline @ 0x8236DD68 | size: 0x194 */
bool rlSession::HostOffline(const rlGamer* owner, const rlSchema* attributes, uint32_t flags) {
    rage_DebugLog("Gamer:\"%s\" - creating offline session...", owner->GetName());
    if (IsPending()) {
        rage_DebugLog("Attempt to create a session while another operation is pending");
        return false;
    }
    if (!owner->IsSignedIn()) {
        rage_DebugLog("Cannot create session - gamer:\"%s\" is not signed in", owner->GetName());
        return false;
    }
    if (!Configure(owner, kOffline, 1, 0, attributes, flags, 0)) {
        rage_DebugLog("Error configuring session");
        return false;
    }
    m_pOwner = owner;
    m_isHost = 1;
    m_createFlags = GetCreateFlags();
    const uint32_t result = CreateSession(m_createFlags, &m_overlapped);
    if (!CheckSessionStarted("XCreateSession()", result, &m_overlapped)) {
        return false;
    }
    m_operation = kCreatingOffline;
    return true;
}

/** Changes flags that the system can change in an existing session. Inlined in the original. */
bool rlSession::ModifyFlags(uint32_t flags) {
    m_config.m_flags = (m_config.m_flags & ~kModifiableFlags) | flags;
    const bool isJoinable = (m_config.m_flags & kNoMatchmaking) == 0;
    m_createFlags |= (GetCreateFlags() & XSESSION_CREATE_USES_ARBITRATION) |
                     XSESSION_CREATE_INVITES_DISABLED | XSESSION_CREATE_JOIN_VIA_PRESENCE_DISABLED |
                     XSESSION_CREATE_JOIN_IN_PROGRESS_DISABLED;
    const uint32_t result = XSessionModify(m_handle, m_createFlags, isJoinable ? m_config.m_publicSlots : 0,
                                           m_config.m_privateSlots, nullptr);
    if (result == 0 || XGetOverlappedExtendedError(nullptr) == kErrorNoChange) {
        return true;
    }
    LogSessionError("XSessionModify()", result, nullptr);
    return false;
}

/** Moves all members to a new session with other flags. Inlined in the original. */
bool rlSession::RecreateWithFlags(uint32_t flags, const rlSessionInfo* info, uint64_t arbitrationNonce) {
    if (info != nullptr) {
        m_info = *info;
    }
    if (m_oldHandle != 0) {
        CheckSessionResult("XSessionDelete()", XSessionDelete(m_oldHandle, nullptr));
        CloseSessionHandle(m_oldHandle);
        m_oldHandle = 0;
    }
    MemberLists members;
    m_oldHandle = m_handle;
    members.InitAll(*this);
    if (!LeaveGamers(m_handle, members.m_localIndices, members.m_remoteIds, members.m_localCount,
                     members.m_remoteCount)) {
        rage_DebugLog("Error leaving gamers from session");
        return false;
    }
    CheckSessionResult("XSessionModify()", XSessionModify(m_handle, m_createFlags, 0, 0, nullptr));

    if (!Configure(m_pOwner, m_config.m_type, m_config.m_publicSlots, m_config.m_privateSlots,
                   &m_config.m_attributes, (m_config.m_flags & ~kChangeableFlags) | flags,
                   arbitrationNonce)) {
        rage_DebugLog("Error configuring session");
        return false;
    }
    const uint32_t createFlags = GetCreateFlags();
    m_handle = 0;
    m_arbitratedHandle = 0;
    if (!CheckSessionResult("XCreateSession()", CreateSession(createFlags, nullptr))) {
        return false;
    }
    if (m_isArbitrated) {
        m_arbitratedHandle = m_handle;
    }
    if (!JoinGamers(m_handle, members.m_localIndices, members.m_remoteIds, members.m_pIsLocalPrivate,
                    members.m_pIsRemotePrivate, members.m_localCount, members.m_remoteCount)) {
        rage_DebugLog("Error joining gamers to session");
        return false;
    }
    m_createFlags = createFlags;
    return true;
}

/** False if the flags cannot be changed now. Inlined in the original. */
bool rlSession::CanChangeFlags(uint32_t flags, const rlSessionInfo* info) const {
    const bool isModifiable = (flags & kModifiableFlags) == flags;
    if (!Exists()) {
        rage_DebugLog("Attempt to change presence on a non-existent session");
        return false;
    }
    if (IsPending()) {
        rage_DebugLog("Attempt to change presence on a session while another operation is pending");
        return false;
    }
    if (!IsIdle() && !isModifiable) {
        rage_DebugLog("Certain flags cannot be changed when the session is in progress");
        return false;
    }
    if (!m_isHost && info == nullptr) {
        rage_DebugLog("Attempt to change presence on a guest session with an invalid session descriptor");
        return false;
    }
    if (!IsOwnerReady()) {
        rage_DebugLog("Cannot change flags - owner:\"%s\" is not online", m_pOwner->GetName());
        return false;
    }
    if (!isModifiable) {
        if (!IsIdle() || (m_isArbitrated && m_startCount != 0)) {
            rage_DebugLog("These flags:0x%08x can only be changed on an idle session", flags);
            return false;
        }
        // Never true: the condition above already has this case.
        if (m_isArbitrated && m_startCount > 0) {
            rage_DebugLog(
                "These flags:0x%08x cannot be changed on an arbitrated session that has already started", flags);
            return false;
        }
    }
    return true;
}

/** rlSession::ChangeFlags @ 0x8236DF00 | size: 0x530 */
bool rlSession::ChangeFlags(uint32_t flags, const rlSessionInfo* info, uint64_t arbitrationNonce) {
    rage_DebugLog("Changing flags for session:0x%I64x...", m_info.m_session.sessionID);
    flags &= kChangeableFlags;
    if (CanChangeFlags(flags, info)) {
        const bool hasSucceeded = (flags & kModifiableFlags) == flags
                                      ? ModifyFlags(flags)
                                      : RecreateWithFlags(flags, info, arbitrationNonce);
        if (hasSucceeded) {
            m_operation = kChangingFlags;
            return true;
        }
    }
    if (m_handle == 0) {
        m_handle = m_oldHandle;
        m_oldHandle = 0;
        if (m_isArbitrated && m_arbitratedHandle == 0) {
            m_arbitratedHandle = m_handle;
        }
    }
    return false;
}

/** rlSession::Migrate @ 0x8236E430 | size: 0x188 */
bool rlSession::Migrate(const rlSessionInfo* info, uint64_t arbitrationNonce) {
    if (!Exists()) {
        rage_DebugLog("Attempt to migrate a non-existent session");
        return false;
    }
    if (IsPending()) {
        rage_DebugLog("Attempt to migrate while another operation is pending");
        return false;
    }
    if (!IsOwnerReady()) {
        rage_DebugLog("Cannot migrate session - owner:\"%s\" is not online", m_pOwner->GetName());
        return false;
    }
    if (info != nullptr) {
        rage_DebugLog("Migrating session from:0x%I64x to:0x%I64x...", m_info.m_session.sessionID,
                      info->m_session.sessionID);
    } else {
        rage_DebugLog("Acquiring host for session:0x%I64x...", m_info.m_session.sessionID);
    }
    m_migrateWorker.Reset();
    m_migrateWorker.m_pSession = this;
    m_migrateWorker.m_pInfo = info;
    m_migrateWorker.m_arbitrationNonce = arbitrationNonce;
    m_operation = kMigrating;
    g_rlThreadPool.AddWork(&m_migrateWorker);
    return true;
}

/** rlSession::CanStart @ 0x8236E5B8 | size: 0x104 */
bool rlSession::CanStart() const {
    if (!Exists() || !IsIdle() || (IsOnline() && !m_pOwner->IsOnline())) {
        return false;
    }
    if (m_isRanked) {
        return m_isRegistered && m_startCount == 0;
    }
    return !m_isArbitrated || m_isRegistered;
}

/** rlSession::Start @ 0x8236E6C0 | size: 0x25C */
bool rlSession::Start() {
    rage_DebugLog("Starting session:0x%I64x...", m_info.m_session.sessionID);
    if (!IsIdle()) {
        rage_DebugLog("Attempt to start a non-idle session");
        return false;
    }
    if (!IsOwnerReady()) {
        rage_DebugLog("Cannot start session - owner:\"%s\" is not online", m_pOwner->GetName());
        return false;
    }
    if (m_isRanked) {
        if (!m_isRegistered) {
            rage_DebugLog("Attempt to start a ranked session before registering for arbitration");
            return false;
        }
        if (m_startCount != 0) {
            rage_DebugLog("Attempt to re-start a ranked session");
            return false;
        }
    } else if (m_isArbitrated && !m_isRegistered) {
        rage_DebugLog("Attempt to start an arbitrated session before registering for arbitration");
        return false;
    }
    if (!CanStart()) {
        rage_DebugLog("Cannot start session");
        return false;
    }
    XOVERLAPPED* overlapped = PrepareOverlapped();
    if (!CheckSessionStarted("XSessionStart()", XSessionStart(m_handle, 0, overlapped), overlapped)) {
        return false;
    }
    m_operation = kStarting;
    return true;
}

/** rlSession::End @ 0x8236E920 | size: 0x198 */
bool rlSession::End() {
    rage_DebugLog("Ending session:0x%I64x...", m_info.m_session.sessionID);
    if (IsPending()) {
        rage_DebugLog("Attempt to end a session while another operation is pending");
        return false;
    }
    if (!IsInProgress()) {
        rage_DebugLog("Cannot end session - not in progress");
        return false;
    }
    if (m_arbitratedHandle != 0 && m_arbitratedHandle != m_handle) {
        CheckSessionResult("XSessionEnd()", XSessionEnd(m_arbitratedHandle, nullptr));
    }
    XOVERLAPPED* overlapped = PrepareOverlapped();
    if (!CheckSessionStarted("XSessionEnd()", XSessionEnd(m_handle, overlapped), overlapped)) {
        return false;
    }
    m_operation = kEnding;
    return true;
}

/** rlSession::Destroy @ 0x8236EAB8 | size: 0x1DC */
bool rlSession::Destroy() {
    rage_DebugLog("Destroying session:0x%I64x...", m_info.m_session.sessionID);
    while (GetMemberCount() > 0) {
        RemoveMember(GetMember(0)->m_id);
    }
    if (m_oldHandle != 0) {
        const uint32_t result = XSessionDelete(m_oldHandle, nullptr);
        CloseSessionHandle(m_oldHandle);
        m_oldHandle = 0;
        CheckSessionResult("XSessionDelete()", result);
    }
    if (m_arbitratedHandle != 0 && m_arbitratedHandle != m_handle) {
        const uint32_t result = XSessionDelete(m_arbitratedHandle, nullptr);
        CloseSessionHandle(m_arbitratedHandle);
        m_arbitratedHandle = 0;
        CheckSessionResult("XSessionDelete()", result);
    } else {
        m_arbitratedHandle = 0;
    }
    XOVERLAPPED* overlapped = PrepareOverlapped();
    if (!CheckSessionStarted("XSessionDelete()", XSessionDelete(m_handle, overlapped), overlapped)) {
        return false;
    }
    m_operation = kDestroying;
    return true;
}

void rlSession::Cancel() {
    if (IsPending()) {
        XCancelOverlapped(&m_overlapped);
        m_operation = m_state;
        m_notifier.Notify(this, kCancelled, nullptr);
    }
}

/** rlSession::RegisterForArbitration @ 0x8236EFE0 | size: 0x254 */
bool rlSession::RegisterForArbitration() {
    rage_DebugLog("Registering session:0x%I64x for arbitration with key:0x%I64x...", m_info.m_session.sessionID,
                  m_config.m_arbitrationNonce);
    if (IsPending()) {
        rage_DebugLog("Attempt to register for arbitration while another operation is pending");
        return false;
    }
    if (!IsIdle()) {
        rage_DebugLog("Cannot register for arbitration - session must be idle.");
        return false;
    }
    if (!IsOwnerReady()) {
        rage_DebugLog("Cannot register for arbitration - owner:\"%s\" is not online", m_pOwner->GetName());
        return false;
    }
    if (!m_isArbitrated) {
        rage_DebugLog("Cannot register for arbitration - session is not arbitrated.");
        return false;
    }
    if (m_startCount != 0) {
        rage_DebugLog("Cannot register for arbitration - session has already started.");
        return false;
    }
    m_isRegistered = 0;
    XOVERLAPPED* overlapped = PrepareOverlapped();
    uint32_t size = sizeof(m_registrationBuffer);
    std::memset(m_registrationBuffer, 0, sizeof(m_registrationBuffer));
    const uint32_t result = XSessionArbitrationRegister(m_handle, 0, m_config.m_arbitrationNonce, &size,
                                                        m_pRegistrationResults, overlapped);
    if (!CheckSessionStarted("XSessionArbitrationRegister()", result, overlapped)) {
        return false;
    }
    m_operation = kRegisteringArbitration;
    return true;
}

// ── End of an operation ─────────────────────────────────────────────────────

/** rlSession::Update @ 0x8236F4E0 | size: 0x230 */
void rlSession::Update() {
    if (!IsPending()) {
        return;
    }
    if (m_operation == kJoiningGamer) {
        if (m_joinWorker.IsDone()) {
            const bool hasSucceeded = m_joinWorker.HasSucceeded();
            m_joinWorker.Reset();
            OnOperationDone(hasSucceeded);
        }
    } else if (m_operation == kLeavingGamer) {
        if (m_leaveWorker.IsDone() || m_hasLeftWithoutWorker) {
            const bool hasSucceeded = m_leaveWorker.HasSucceeded() || m_hasLeftWithoutWorker;
            m_leaveWorker.Reset();
            m_hasLeftWithoutWorker = 0;
            OnOperationDone(hasSucceeded);
        }
    } else if (m_operation == kMigrating) {
        if (m_migrateWorker.IsDone()) {
            const bool hasSucceeded = m_migrateWorker.HasSucceeded();
            m_migrateWorker.Reset();
            OnOperationDone(hasSucceeded);
        }
    } else {
        const uint32_t result = XGetOverlappedResult(&m_overlapped, nullptr, 0);
        if (result == 0) {
            OnOperationDone(true);
        } else if (!CheckSessionStarted("XGetOverlappedResult()", result, &m_overlapped)) {
            OnOperationDone(false);
        }
    }
}

/** Inlined in the original. */
void rlSession::SetState(State state) {
    m_state = state;
    m_operation = state;
}

/** Inlined in the original. */
void rlSession::FinishCreate(bool hasSucceeded) {
    SetState(hasSucceeded ? kIdle : kNone);
    if (!hasSucceeded && m_handle != 0) {
        XSessionDelete(m_handle, nullptr);
        CloseSessionHandle(m_handle);
        m_arbitratedHandle = 0;
        m_handle = 0;
    } else if (m_isArbitrated) {
        m_arbitratedHandle = m_handle;
    }
    if (hasSucceeded) {
        AnswerProbes();
    }
}

/** Lets other consoles measure the quality of the connection to this session. Inlined in the original. */
void rlSession::AnswerProbes() {
    constexpr uint32_t kBitsPerSecond = 0x4000;
    constexpr uint32_t kListen = 0x01 | 0x08;   // XNET_QOS_LISTEN_ENABLE | XNET_QOS_LISTEN_SET_BITSPERSEC
    const XNKID id = m_info.m_session.sessionID;
    XNetQosListen(&id, nullptr, 0, kBitsPerSecond, kListen);
}

/** Replaces what the system has written with a list of gamers. Inlined in the original. */
rlArbitrationResults* rlSession::ReadArbitrationResults() {
    auto* results = reinterpret_cast<rlArbitrationResults*>(m_pRegistrationResults);
    const XSESSION_REGISTRANT* registrants = m_pRegistrationResults->rgRegistrants;
    const int32_t registrantCount = static_cast<int32_t>(m_pRegistrationResults->wNumRegistrants);
    results->m_gamerCount = 0;
    for (int32_t i = 0; i < registrantCount; ++i) {
        const uint64_t* gamers = registrants[i].rgUsers;
        for (int32_t k = static_cast<int32_t>(registrants[i].bNumUsers); k > 0; --k) {
            results->m_gamerIds[results->m_gamerCount] = *gamers++;
            ++results->m_gamerCount;
        }
    }
    return results;
}

/** Inlined in the original. */
void rlSession::FinishLeave() {
    int count = GetMemberCount();
    for (int i = 0; i < count; ++i) {
        const Member* member = GetMember(i);
        if (member->m_status == Member::kLeaving) {
            rage_DebugLog("%s gamer:\"%s\" left session:0x%I64x",
                          GetLocationName(member->m_location == Member::kLocal), member->m_id.m_name,
                          m_info.m_session.sessionID);
            RemoveMember(member->m_id);
            --i;
            --count;
        }
    }
}

/** rlSession::OnOperationDone @ 0x82370B40 | size: 0x774 */
void rlSession::OnOperationDone(bool hasSucceeded) {
    const auto choose = [hasSucceeded](NotifyCode success, NotifyCode failure) {
        return hasSucceeded ? success : failure;
    };
    const XNKID& id = m_info.m_session.sessionID;
    const char* resultName = GetResultName(hasSucceeded);
    void* argument = nullptr;
    NotifyCode code;

    switch (m_operation) {
    case kCreatingHost:
        rage_DebugLog("Host create session:0x%08I64x %s", id, resultName);
        FinishCreate(hasSucceeded);
        code = choose(kHostCreated, kHostCreateFailed);
        break;
    case kCreatingGuest:
        rage_DebugLog("Guest create session:0x%08I64x %s", id, resultName);
        FinishCreate(hasSucceeded);
        code = choose(kGuestCreated, kGuestCreateFailed);
        break;
    case kResolving:
        rage_DebugLog("Resolve of session:0x%08I64x %s", id, resultName);
        m_operation = m_state;
        if (m_isArbitrated && m_arbitratedHandle == 0) {
            m_arbitratedHandle = m_handle;
        }
        code = choose(kResolved, kResolveFailed);
        break;
    case kCreatingOffline:
        rage_DebugLog("Offline create session:0x%08I64x %s", id, resultName);
        SetState(hasSucceeded ? kIdle : kNone);
        if (!hasSucceeded && m_handle != 0) {
            XSessionDelete(m_handle, nullptr);
            CloseSessionHandle(m_handle);
            m_handle = 0;
        }
        code = choose(kOfflineCreated, kOfflineCreateFailed);
        break;
    case kChangingFlags:
        rage_DebugLog("Change flags for session:0x%08I64x %s", id, resultName);
        m_operation = m_state;
        if (hasSucceeded) {
            AnswerProbes();
        }
        code = choose(kFlagsChanged, kChangeFlagsFailed);
        break;
    case kDestroying:
        if (!hasSucceeded) {
            rage_DebugLog("Destroy session:0x%08I64x failed", id);
        }
        CloseSessionHandle(m_handle);
        m_handle = 0;
        SetState(kNone);
        Reset();
        code = choose(kDestroyed, kDestroyFailed);
        break;
    case kJoiningGamer:
        m_operation = m_state;
        FinishJoin(hasSucceeded);
        code = choose(kGamerJoined, kJoinFailed);
        break;
    case kLeavingGamer:
        m_operation = m_state;
        if (hasSucceeded) {
            FinishLeave();
        }
        code = choose(kGamerLeft, kLeaveFailed);
        break;
    case kStarting:
        rage_DebugLog("Start session:0x%08I64x %s", id, resultName);
        SetState(hasSucceeded ? kInProgress : kIdle);
        m_startCount += hasSucceeded ? 1 : 0;
        code = choose(kStarted, kStartFailed);
        break;
    case kEnding:
        rage_DebugLog("End session:0x%08I64x %s", id, resultName);
        SetState(hasSucceeded ? kIdle : kInProgress);
        code = choose(kEnded, kEndFailed);
        break;
    case kRegisteringArbitration:
        rage_DebugLog("Arbitration registration for session:0x%08I64x %s", id, resultName);
        m_isRegistered = hasSucceeded;
        m_operation = m_state;
        argument = ReadArbitrationResults();
        code = choose(kArbitrationRegistered, kArbitrationRegisterFailed);
        break;
    case kMigrating:
        rage_DebugLog("Migrate session %s", resultName);
        m_hasMigrated = m_hasMigrated || hasSucceeded;
        m_operation = m_state;
        if (hasSucceeded) {
            AnswerProbes();
        }
        code = choose(kMigrated, kMigrateFailed);
        break;
    default:
        return;
    }
    m_notifier.Notify(this, code, argument);
}

/** rlSession::OnGamerNotify @ 0x823712B8 | size: 0xE4 — called through the jump @ 0x82371EB8 */
void rlSession::OnGamerNotify(rlGamer* gamer, rlGamer::NotifyCode code, void*) {
    if (!Exists()) {
        return;
    }
    if ((code == rlGamer::kSignedOut || (code == rlGamer::kSignedOffline && IsOnline())) &&
        gamer->GetId() == m_pOwner->GetId()) {
        m_hasOwnerLeft = 1;
    }
}

// ── Configuration ───────────────────────────────────────────────────────────

/** rlSession::Configure @ 0x8236F710 | size: 0x2A8 */
bool rlSession::Configure(const rlGamer* owner, int32_t type, int32_t publicSlots, int32_t privateSlots,
                          const rlSchema* attributes, uint32_t flags, uint64_t arbitrationNonce) {
    if (m_config.m_publicSlots != -1 && m_config.m_publicSlots != publicSlots) {
        rage_DebugLog("Cannot re-configure a session with a different number of public slots");
        return false;
    }
    if (m_config.m_privateSlots != -1 && m_config.m_privateSlots != privateSlots) {
        rage_DebugLog("Cannot re-configure a session with a different number of private slots");
        return false;
    }
    if (m_config.m_type != kInvalidType && m_config.m_type != type) {
        rage_DebugLog("Cannot re-configure a session with a different session type");
        return false;
    }
    if (attributes->HasNilFields()) {
        rage_DebugLog("Cannot re-configure a session with a schema that contains nil fields");
        return false;
    }
    if (static_cast<uint32_t>(owner->GetLocalIndex()) >= rlGamer::kMaxLocalGamers) {
        rage_DebugLog("Invalid gamer index for owner");
        return false;
    }
    if (!attributes->Commit(owner->GetLocalIndex())) {
        rage_DebugLog("Error committing schema");
        return false;
    }
    m_config.m_type = type;
    m_config.m_publicSlots = publicSlots;
    m_config.m_privateSlots = privateSlots;
    std::memmove(&m_config.m_attributes, attributes, sizeof(rlSchema));   // may be the same object
    m_config.m_flags = flags;
    m_config.m_arbitrationNonce = arbitrationNonce;
    if (m_pPublicMembers == nullptr) {
        m_pPublicMembers = m_members;
        m_pPrivateMembers = m_members + publicSlots;
    }
    m_isGameTypeRanked = IsGameTypeRanked(*attributes);
    m_doesConfigArbitrate =
        (ToCreateFlags(type, attributes, flags, m_isGameTypeRanked) & XSESSION_CREATE_USES_ARBITRATION) != 0;
    m_isRanked = m_isRanked || m_isGameTypeRanked;
    m_isArbitrated = m_isArbitrated || m_doesConfigArbitrate;
    return true;
}

/** rlSession::Reset @ 0x8236F9B8 | size: 0x168 */
void rlSession::Reset() {
    constexpr uint32_t kTimeoutMs = 5000;
    while (GetMemberCount() > 0) {
        RemoveMember(GetMember(0)->m_id);
    }
    if (m_event != nullptr) {
        sysThread_WaitTimeout(m_event, kTimeoutMs);
        sysIpcHandle_Close(m_event);
    }
    const uint32_t handles[] = {m_handle, m_arbitratedHandle, m_oldHandle};
    for (const uint32_t handle : handles) {
        if (handle != 0) {
            XSessionDelete(handle, nullptr);
            CloseSessionHandle(handle);
        }
    }
    SetState(kNone);
    m_event = nullptr;
    m_handle = 0;
    m_arbitratedHandle = 0;
    m_oldHandle = 0;
    m_createFlags = 0;
    m_pOwner = nullptr;
    m_pPrivateMembers = nullptr;
    m_pPublicMembers = nullptr;
    m_remoteCount = 0;
    m_localCount = 0;
    m_startCount = 0;
    m_privateCount = 0;
    m_publicCount = 0;
    m_isHost = 0;
    m_isGameTypeRanked = 0;
    m_isRanked = 0;
    m_doesConfigArbitrate = 0;
    m_isArbitrated = 0;
    m_isRegistered = 0;
    m_hasMigrated = 0;
    m_hasOwnerLeft = 0;
    m_hasLeftWithoutWorker = 0;
    m_info = {};
    m_config.m_flags = 0;
    m_config.m_arbitrationNonce = 0;
    m_config.m_type = kInvalidType;
    m_config.m_publicSlots = -1;
    m_config.m_privateSlots = -1;
}

/** rlSession::ToCreateFlags @ 0x8236FB20 | size: 0x134 */
uint32_t rlSession::ToCreateFlags(int32_t type, const rlSchema* attributes, uint32_t flags, bool isRanked) {
    isRanked = isRanked || (attributes != nullptr && IsGameTypeRanked(*attributes));

    uint32_t createFlags;
    if (type == kOnline) {
        createFlags = XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_STATS |
                      XSESSION_CREATE_USES_MATCHMAKING | XSESSION_CREATE_USES_PEER_NETWORK;
        if (isRanked || (flags & kUsesArbitration) != 0) {
            createFlags |= XSESSION_CREATE_USES_ARBITRATION;
        }
        if ((flags & kNoMatchmaking) != 0) {
            createFlags &= ~XSESSION_CREATE_USES_MATCHMAKING;
        }
        if ((flags & kNoPresence) != 0) {
            createFlags &= ~XSESSION_CREATE_USES_PRESENCE;
        } else {
            createFlags |= (flags & kNoInvites) != 0 ? XSESSION_CREATE_INVITES_DISABLED : 0;
            createFlags |= (flags & kNoJoinViaPresence) != 0 ? XSESSION_CREATE_JOIN_VIA_PRESENCE_DISABLED : 0;
        }
        createFlags |= (flags & kNoJoinInProgress) != 0 ? XSESSION_CREATE_JOIN_IN_PROGRESS_DISABLED : 0;
    } else if (type == kSystemLink) {
        createFlags = XSESSION_CREATE_USES_PEER_NETWORK;
    } else {
        createFlags = XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_INVITES_DISABLED |
                      XSESSION_CREATE_JOIN_VIA_PRESENCE_DISABLED | XSESSION_CREATE_JOIN_IN_PROGRESS_DISABLED;
    }
    return (flags & kUsesStats) != 0 ? createFlags | XSESSION_CREATE_USES_STATS
                                     : createFlags & ~XSESSION_CREATE_USES_STATS;
}

/** rlSession::GetCreateFlags @ 0x8236FC58 | size: 0x74 */
uint32_t rlSession::GetCreateFlags() const {
    uint32_t createFlags = ToCreateFlags(m_config.m_type, &m_config.m_attributes, m_config.m_flags, m_isRanked);
    createFlags |= m_isHost ? XSESSION_CREATE_HOST : 0;
    createFlags |= m_isArbitrated ? XSESSION_CREATE_USES_ARBITRATION : 0;
    return createFlags;
}

/** rlSession::CreateSession @ 0x8236FCD0 | size: 0x174 */
uint32_t rlSession::CreateSession(uint32_t createFlags, XOVERLAPPED* overlapped) {
    rage_DebugLog("Gamer:\"%s\" creating session %s%s%s, slots(pub:%d, priv:%d) as %s:...", m_pOwner->GetName(),
                  IsOnline() ? "online" : m_config.m_type == kSystemLink ? "system link" : "offline",
                  m_isGameTypeRanked ? "/ranked" : "/standard",
                  (createFlags & XSESSION_CREATE_USES_STATS) != 0 ? "/stats" : "", m_config.m_publicSlots,
                  m_config.m_privateSlots, m_isHost ? "Host" : "Guest");
    if (overlapped != nullptr) {
        *overlapped = {};
        if (m_event == nullptr) {
            m_event = xam_CreateEvent(nullptr, 0, 0, nullptr);
        }
        overlapped->hEvent = m_event;
    }
    return XSessionCreate(createFlags, m_pOwner->GetLocalIndex(), m_config.m_publicSlots, m_config.m_privateSlots,
                          &m_config.m_arbitrationNonce, &m_info.m_session, overlapped, &m_handle);
}

} // namespace rage
