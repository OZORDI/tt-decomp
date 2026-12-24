/**
 * rl_session_members.cpp — the members of an rlSession, and the work on other threads
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/network/rl_session.hpp"
#include "rage/network/rl_session_internal.hpp"

namespace rage {
namespace {

// Join and leave could handle several gamers at once, but are only used for one.
constexpr int kGamersPerOperation = 1;

} // namespace

// ── Join and leave ──────────────────────────────────────────────────────────

/** rlSession::Join @ 0x8236EC98 | size: 0x168 */
bool rlSession::Join(const rlGamer* const* gamers, const int32_t* slotTypes) {
    bool hasStarted = false;
    if (IsPending()) {
        rage_DebugLog("Attempt to join while another operation is pending");
    } else if (m_startCount != 0 && (m_isRanked || m_isArbitrated)) {
        rage_DebugLog("Attempt to join an arbitrated/ranked session that has already started");
    } else if (!InitJoinWorker(gamers, slotTypes)) {
        rage_DebugLog("Error initializing join worker");
    } else if (!IsOwnerReady()) {
        rage_DebugLog("Cannot join gamer to session - owner:\"%s\" is not online", m_pOwner->GetName());
    } else {
        AddMember(*gamers[0], slotTypes[0])->m_status = Member::kJoining;
        m_operation = kJoiningGamer;
        g_rlThreadPool.AddWork(&m_joinWorker);
        hasStarted = true;
    }
    if (!hasStarted) {
        FinishJoin(false);
    }
    return hasStarted;
}

/** Prepares the work of Join(). Inlined in the original. */
bool rlSession::InitJoinWorker(const rlGamer* const* gamers, const int32_t* slotTypes) {
    m_joinWorker.Reset();
    m_joinWorker.m_pSession = this;
    return m_memberLists.InitJoin(*this, gamers, slotTypes, kGamersPerOperation);
}

/** rlSession::Leave @ 0x8236EE00 | size: 0x1DC */
bool rlSession::Leave(const rlGamer* const* gamers) {
    if (IsPending()) {
        rage_DebugLog("Attempt to leave while another operation is pending");
        return false;
    }
    for (int i = 0; i < kGamersPerOperation; ++i) {
        const rlGamer& gamer = *gamers[i];
        Member* member = FindMember(gamer.GetId());
        if (member == nullptr) {
            rage_DebugLog("Leaver:\"%s\" is not a member of the session", gamer.GetName());
            return false;
        }
        if (member->m_status != Member::kJoined) {
            rage_DebugLog("Leaver:\"%s\" is not fully joined", gamer.GetName());
            return false;
        }
        member->m_status = Member::kLeaving;
    }
    m_operation = kLeavingGamer;
    if (!IsOwnerReady()) {
        m_hasLeftWithoutWorker = 1;   // the system cannot be reached
        return true;
    }
    m_leaveWorker.Reset();
    m_leaveWorker.m_pSession = this;
    if (!m_memberLists.InitLeave(*this, gamers, kGamersPerOperation)) {
        rage_DebugLog("Error initializing leave worker");
        return false;
    }
    g_rlThreadPool.AddWork(&m_leaveWorker);
    return true;
}

/** rlSession::FinishJoin @ 0x82370330 | size: 0x158 */
void rlSession::FinishJoin(bool hasSucceeded) {
    if (hasSucceeded) {
        for (Member& member : m_members) {
            if (member.m_status == Member::kJoining) {
                member.m_status = Member::kJoined;
                rage_DebugLog("%s gamer:\"%s\" joined session:0x%I64x",
                              GetLocationName(member.m_location == Member::kLocal), member.m_id.m_name,
                              m_info.m_session.sessionID);
            }
        }
        return;
    }
    int count = GetMemberCount();
    for (int i = 0; i < count; ++i) {
        const Member* member = GetMember(i);
        if (member->m_status == Member::kJoining) {
            rage_DebugLog("%s gamer:\"%s\" failed to join session:0x%I64x",
                          GetLocationName(member->m_location == Member::kLocal), member->m_id.m_name,
                          m_info.m_session.sessionID);
            RemoveMember(member->m_id);
            --i;
            --count;
        }
    }
}

// ── Members ─────────────────────────────────────────────────────────────────

/** rlSession::IsMember @ 0x8236F238 | size: 0xA0 */
bool rlSession::IsMember(const netGamerId& id) const {
    const int count = GetMemberCount();
    for (int i = 0; i < count; ++i) {
        if (GetMember(i)->m_id == id) {
            return true;
        }
    }
    return false;
}

/** Inlined in the original. */
int rlSession::FindIn(const Member* members, int count, const netGamerId& id) {
    for (int i = 0; i < count; ++i) {
        if (members[i].m_id == id) {
            return i;
        }
    }
    return -1;
}

/** rlSession::IsPublicMember @ 0x8236F2D8 | size: 0x80 */
bool rlSession::IsPublicMember(const netGamerId& id) const {
    return FindIn(m_pPublicMembers, m_publicCount, id) >= 0;
}

/** rlSession::IsPrivateMember @ 0x8236F358 | size: 0x80 */
bool rlSession::IsPrivateMember(const netGamerId& id) const {
    return FindIn(m_pPrivateMembers, m_privateCount, id) >= 0;
}

/** rlSession::GetSlotType @ 0x8236F3D8 | size: 0x64 */
int32_t rlSession::GetSlotType(const netGamerId& id) const {
    if (IsPublicMember(id)) {
        return kPublicSlot;
    }
    return IsPrivateMember(id) ? kPrivateSlot : kInvalidSlot;
}

/** rlSession::AddMember @ 0x8236FE48 | size: 0xDC */
rlSession::Member* rlSession::AddMember(const rlGamer& gamer, int32_t slotType) {
    Member* member;
    if (slotType == kPublicSlot && m_publicCount < m_config.m_publicSlots) {
        member = &m_pPublicMembers[m_publicCount++];
    } else if (slotType == kPrivateSlot && m_privateCount < m_config.m_privateSlots) {
        member = &m_pPrivateMembers[m_privateCount++];
    } else {
        return nullptr;
    }
    member->m_id = gamer.GetId();
    if (gamer.IsLocal()) {
        member->m_location = Member::kLocal;
        member->m_localIndex = gamer.GetLocalIndex();
        ++m_localCount;
    } else {
        member->m_location = Member::kRemote;
        ++m_remoteCount;
    }
    return member;
}

/** rlSession::RemoveMember @ 0x8236FF28 | size: 0x174. The last member takes the place. */
void rlSession::RemoveMember(const netGamerId& id) {
    const int index = FindMemberIndex(id);
    const Member* member = FindMember(id);
    if (member->m_location == Member::kLocal) {
        --m_localCount;
    } else if (member->m_location == Member::kRemote) {
        --m_remoteCount;
    }
    if (IsPublicMember(id)) {
        --m_publicCount;
        m_pPublicMembers[index] = m_pPublicMembers[m_publicCount];
        m_pPublicMembers[m_publicCount].Clear();
    } else {
        --m_privateCount;
        m_pPrivateMembers[index] = m_pPrivateMembers[m_privateCount];
        m_pPrivateMembers[m_privateCount].Clear();
    }
}

/** rlSession::FindMemberIndex @ 0x823700A0 | size: 0x108 */
int rlSession::FindMemberIndex(const netGamerId& id) const {
    const int index = FindIn(m_pPublicMembers, m_publicCount, id);
    return index >= 0 ? index : FindIn(m_pPrivateMembers, m_privateCount, id);
}

/** rlSession::FindMember @ 0x823701A8 | size: 0x98 */
rlSession::Member* rlSession::FindMember(const netGamerId& id) const {
    if (IsPublicMember(id)) {
        return &m_pPublicMembers[FindMemberIndex(id)];
    }
    if (IsPrivateMember(id)) {
        return &m_pPrivateMembers[FindMemberIndex(id)];
    }
    return nullptr;
}

/** rlSession::GetMember @ 0x82370240 | size: 0xF0 */
const rlSession::Member* rlSession::GetMember(int index) const {
    if (index >= GetMemberCount()) {
        return nullptr;
    }
    if (m_pPublicMembers < m_pPrivateMembers) {
        return index < m_publicCount ? &m_pPublicMembers[index] : &m_pPrivateMembers[index - m_publicCount];
    }
    return index < m_privateCount ? &m_pPrivateMembers[index] : &m_pPublicMembers[index - m_privateCount];
}

// ── MemberLists ─────────────────────────────────────────────────────────────

/** Inlined in the original. */
void rlSession::MemberLists::AddLocal(int32_t localIndex, bool isPrivate) {
    m_pIsLocalPrivate[m_localCount] = isPrivate;
    m_localIndices[m_localCount] = localIndex;
    ++m_localCount;
}

/** Inlined in the original. */
void rlSession::MemberLists::AddRemote(uint64_t id, bool isPrivate) {
    *--m_pIsRemotePrivate = isPrivate;
    m_remoteIds[m_remoteCount] = id;
    ++m_remoteCount;
}

/** rlSession::MemberLists::InitJoin @ 0x823713A0 | size: 0x2B4 */
bool rlSession::MemberLists::InitJoin(const rlSession& session, const rlGamer* const* gamers,
                                      const int32_t* slotTypes, int count) {
    m_remoteCount = 0;
    m_localCount = 0;
    m_pIsLocalPrivate = m_isPrivate;
    m_pIsRemotePrivate = m_isPrivate + kMaxMembers;
    int freePublicSlots = session.m_config.m_publicSlots - session.m_publicCount;
    int freePrivateSlots = session.m_config.m_privateSlots - session.m_privateCount;

    for (int i = 0; i < count; ++i) {
        const rlGamer& gamer = *gamers[i];
        const int32_t slotType = slotTypes[i];
        const char* slotName = slotType == kPublicSlot ? "PUBLIC" : slotType == kPrivateSlot ? "PRIVATE" : "INVALID";
        rage_DebugLog("%s gamer:\"%s\" is joining session:0x%I64x in a %s slot...",
                      GetLocationName(gamer.IsLocal()), gamer.GetName(), session.m_info.m_session.sessionID,
                      slotName);
        if (!gamer.IsSignedIn()) {
            rage_DebugLog("Gamer must be signed in to join a session");
            return false;
        }
        if (!gamer.IsOnline() && session.IsOnline()) {
            rage_DebugLog("Gamer:\"%s\" must be online to join an online session", gamer.GetName());
            return false;
        }
        if (session.IsMember(gamer.GetId())) {
            rage_DebugLog("Gamer:\"%s\" is already a member of the session", gamer.GetName());
            return false;
        }
        if (slotType == kPublicSlot) {
            if (freePublicSlots <= 0) {
                rage_DebugLog("Gamer:\"%s\" - join failed - no more public slots", gamer.GetName());
                return false;
            }
            --freePublicSlots;
        } else {
            if (freePrivateSlots <= 0) {
                rage_DebugLog("Gamer:\"%s\" - join failed - no more private slots", gamer.GetName());
                return false;
            }
            --freePrivateSlots;
        }
        if (gamer.IsLocal()) {
            AddLocal(gamer.GetLocalIndex(), slotType == kPrivateSlot);
        } else {
            AddRemote(gamer.GetId().m_id, slotType == kPrivateSlot);
        }
    }
    return true;
}

/** rlSession::MemberLists::InitLeave @ 0x82371658 | size: 0x138 */
bool rlSession::MemberLists::InitLeave(const rlSession& session, const rlGamer* const* gamers, int count) {
    m_pIsRemotePrivate = nullptr;
    m_pIsLocalPrivate = nullptr;
    m_remoteCount = 0;
    m_localCount = 0;
    for (int i = 0; i < count; ++i) {
        const rlGamer& gamer = *gamers[i];
        rage_DebugLog("%s gamer:\"%s\" is leaving session:0x%I64x...", GetLocationName(gamer.IsLocal()),
                      gamer.GetName(), session.m_info.m_session.sessionID);
        if (!session.IsMember(gamer.GetId())) {
            rage_DebugLog("Gamer:\"%s\" is not a member of the session", gamer.GetName());
            return false;
        }
        if (gamer.IsLocal()) {
            m_localIndices[m_localCount++] = gamer.GetLocalIndex();
        } else {
            m_remoteIds[m_remoteCount++] = gamer.GetId().m_id;
        }
    }
    return true;
}

/** rlSession::MemberLists::InitAll @ 0x82371790 | size: 0x110 */
void rlSession::MemberLists::InitAll(const rlSession& session) {
    m_remoteCount = 0;
    m_localCount = 0;
    m_pIsLocalPrivate = m_isPrivate;
    m_pIsRemotePrivate = m_isPrivate + kMaxMembers;
    const int count = session.GetMemberCount();
    for (int i = 0; i < count; ++i) {
        const Member* member = session.GetMember(i);
        const bool isPrivate = session.IsPrivateMember(member->m_id);
        if (member->m_location == Member::kLocal) {
            AddLocal(member->m_localIndex, isPrivate);
        } else {
            AddRemote(member->m_id.m_id, isPrivate);
        }
    }
}

// ── Work on other threads ───────────────────────────────────────────────────

/** rlSession::JoinGamers @ 0x82370488 | size: 0x180 */
bool rlSession::JoinGamers(uint32_t handle, const uint32_t* localIndices, const uint64_t* remoteIds,
                           const uint32_t* isLocalPrivate, const uint32_t* isRemotePrivate,
                           uint32_t localCount, uint32_t remoteCount) {
    if (localCount != 0 &&
        !CheckSessionResult("XSessionJoinLocal()",
                            XSessionJoinLocal(handle, localCount, localIndices, isLocalPrivate, nullptr))) {
        return false;
    }
    if (remoteCount != 0 &&
        !CheckSessionResult("XSessionJoinRemote()",
                            XSessionJoinRemote(handle, remoteCount, remoteIds, isRemotePrivate, nullptr))) {
        if (localCount != 0) {
            CheckSessionResult("XSessionLeaveLocal()",
                               XSessionLeaveLocal(handle, localCount, localIndices, nullptr));
        }
        return false;
    }
    return true;
}

/** rlSession::LeaveGamers @ 0x82370608 | size: 0x108 */
bool rlSession::LeaveGamers(uint32_t handle, const uint32_t* localIndices, const uint64_t* remoteIds,
                            uint32_t localCount, uint32_t remoteCount) {
    if (localCount != 0 &&
        !CheckSessionResult("XSessionLeaveLocal()",
                            XSessionLeaveLocal(handle, localCount, localIndices, nullptr))) {
        return false;
    }
    return remoteCount == 0 ||
           CheckSessionResult("XSessionLeaveRemote()",
                              XSessionLeaveRemote(handle, remoteCount, remoteIds, nullptr));
}

/** rlSession::JoinWorker::Run @ 0x82371AB0 | size: 0x58 */
void rlSession::JoinWorker::Run() {
    const MemberLists& gamers = m_pSession->m_memberLists;
    SetDone(JoinGamers(m_pSession->m_handle, gamers.m_localIndices, gamers.m_remoteIds,
                       gamers.m_pIsLocalPrivate, gamers.m_pIsRemotePrivate, gamers.m_localCount,
                       gamers.m_remoteCount));
}

/** rlSession::LeaveWorker::Run @ 0x82371B08 | size: 0x50 */
void rlSession::LeaveWorker::Run() {
    const MemberLists& gamers = m_pSession->m_memberLists;
    SetDone(LeaveGamers(m_pSession->m_handle, gamers.m_localIndices, gamers.m_remoteIds,
                        gamers.m_localCount, gamers.m_remoteCount));
}

/** rlSession::MigrateWorker::Run @ 0x82371B58 | size: 0x44 */
void rlSession::MigrateWorker::Run() { SetDone(m_pSession->DoMigrate(m_pInfo, m_arbitrationNonce)); }

/** rlSession::DoMigrate @ 0x82370710 | size: 0x430 */
bool rlSession::DoMigrate(const rlSessionInfo* info, uint64_t arbitrationNonce) {
    constexpr uint32_t kContextGameType = 0x800A;   // X_CONTEXT_GAME_TYPE
    constexpr uint32_t kGameTypeStandard = 1;

    if (!Exists()) {
        rage_DebugLog("Attempt to migrate a non-existent session");
        return false;
    }
    if (info != nullptr) {
        m_info = *info;
    }
    Config config = m_config;
    if (m_oldHandle != 0) {
        const uint32_t result = XSessionDelete(m_oldHandle, nullptr);
        CloseSessionHandle(m_oldHandle);
        m_oldHandle = 0;
        CheckSessionResult("XSessionDelete()", result);
    }

    // The arbitrated match goes on in the old session. The new one is for what follows.
    const bool isMatchArbitrated = m_isArbitrated && m_startCount > 0;
    MemberLists members;
    if (!isMatchArbitrated) {
        members.InitAll(*this);
        if (!LeaveGamers(m_handle, members.m_localIndices, members.m_remoteIds, members.m_localCount,
                         members.m_remoteCount)) {
            rage_DebugLog("Error leaving gamers from old session");
            return false;
        }
    } else {
        const uint32_t gameType = kGameTypeStandard;
        config.m_attributes.SetValue(config.m_attributes.FindField(kContextGameType), &gameType, sizeof(gameType));
        config.m_flags &= ~kUsesArbitration;
    }
    if (!Configure(m_pOwner, config.m_type, config.m_publicSlots, config.m_privateSlots, &config.m_attributes,
                   config.m_flags, arbitrationNonce)) {
        rage_DebugLog("Error configuring session");
        return false;
    }
    m_isHost = info == nullptr;
    uint32_t createFlags = GetCreateFlags();
    if (isMatchArbitrated) {
        createFlags &= ~(XSESSION_CREATE_USES_ARBITRATION | XSESSION_CREATE_USES_MATCHMAKING);
    }

    const uint32_t oldHandle = m_handle;
    m_handle = 0;
    const uint32_t result = CreateSession(createFlags, nullptr);
    if (result != 0) {
        m_handle = oldHandle;
        LogSessionError("XCreateSession()", result, nullptr);
        return false;
    }
    if (!isMatchArbitrated || m_hasMigrated) {
        m_oldHandle = oldHandle;   // otherwise m_arbitratedHandle keeps it
    }
    if (m_isArbitrated && m_startCount == 0) {
        m_arbitratedHandle = m_handle;
    }
    CheckSessionResult("XSessionModify()", XSessionModify(oldHandle, m_createFlags, 0, 0, nullptr));
    m_createFlags = createFlags;

    if (!isMatchArbitrated &&
        !JoinGamers(m_handle, members.m_localIndices, members.m_remoteIds, members.m_pIsLocalPrivate,
                    members.m_pIsRemotePrivate, members.m_localCount, members.m_remoteCount)) {
        rage_DebugLog("Error joining gamers to new session");
        return false;
    }
    return !IsInProgress() || CheckSessionResult("XSessionStart()", XSessionStart(m_handle, 0, nullptr));
}

} // namespace rage
