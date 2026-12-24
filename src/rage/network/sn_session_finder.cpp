/**
 * sn_session_finder.cpp — finds sessions in the local network or on Xbox Live, and answers to searches
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/sn_session_finder.hpp"

#include <cstring>

#include "rage/network/sn_session.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

// ── life ────────────────────────────────────────────────────────────────────

/** snSessionFinder::snSessionFinder @ 0x823EEB50 | size: 0x1E0 */
snSessionFinder::snSessionFinder() {
    sysMemSimpleAllocator_ConstructorInPlace(&m_allocator, m_heap, sizeof(m_heap), 0);
    m_messageHandler.Bind<snSessionFinder, &snSessionFinder::OnMessage>(this);
    m_finderHandler.Bind<snSessionFinder, &snSessionFinder::OnFinderChanged>(this);
}

/** snSessionFinder::~snSessionFinder [vtable slot 0] body @ 0x823AAE90 | size: 0x108 */
snSessionFinder::~snSessionFinder() { sysMemSimpleAllocator_Destroy(&m_allocator); }

void snSessionFinder::Init(netConnectionManager* connections) {
    rage_DebugLog("Initializing session finder");
    m_pConnections = connections;
    m_root.InitRoot(this, &m_root);
    Start(reinterpret_cast<rageAllocator*>(&m_allocator), &m_root);
    m_isInitialized = 1;
    EnterRoot();
}

/** snSessionFinder::Update [vtable slot 1] @ 0x823EF250 | size: 0x48 */
void snSessionFinder::Update(int time) {
    m_finder.Update();
    hsmContext::Update(time);
}

// ── commands ────────────────────────────────────────────────────────────────

/** snSessionFinder::FindSyslink @ 0x823EF010 | size: 0xF0. The arguments are constants in the original. */
bool snSessionFinder::FindSyslink(int interval, int attempts, const netBitBuffer* data) {
    if (m_isSearching) {
        rage_DebugLog("Attempt to start a syslink query while another query is pending");
        return false;
    }
    DispatchNow(EvtFindSessionSyslink(interval, attempts, data));
    return true;
}

/** snSessionFinder::FindOnline @ 0x823EF100 | size: 0xE0 */
bool snSessionFinder::FindOnline(const rlGamer* gamer, int userCount, int maxResults, const rlSchema& schema,
                                 uint32_t procedure) {
    if (m_isSearching) {
        rage_DebugLog("Attempt to start a syslink query while another query is pending");  // as in the original
        return false;
    }
    DispatchNow(EvtFindSessionOnline(gamer, userCount, maxResults, schema, procedure));
    return true;
}

/** snSessionFinder::Cancel @ 0x823EF1E0 | size: 0x70 */
void snSessionFinder::Cancel() {
    m_finder.Cancel();
    DispatchNow(EvtFindSessionCancel());
}

void snSessionFinder::StartAnswering(snSession* session) {
    if (!m_isAnswering) {
        m_pHostedSession = session;
        m_isAnswering = 1;
        m_pConnections->AddHandler(&m_messageHandler);
    }
}

/** snSessionFinder::StopAnswering @ 0x823EEFB0 | size: 0x60 */
void snSessionFinder::StopAnswering() {
    if (m_isAnswering) {
        m_pConnections->RemoveHandler(&m_messageHandler);
        m_pHostedSession = nullptr;
        m_isAnswering = 0;
    }
}

// ── results ─────────────────────────────────────────────────────────────────

/** snSessionFinder::OnMessage @ 0x823EF298 | size: 0x1A0, called by 0x823EF990 */
uint32_t snSessionFinder::OnMessage(const netAddress&, int connection, netBitBuffer& message) {
    if (connection >= 0 || !message.IsHeaderBroadcast() || !IsMessage(message, g_snNetMsgSyslinkRequestType)) {
        return kMessageIgnored;
    }
    snSyslinkRequest request;
    request.Read(message);

    snNotifySyslinkRequest argument;
    argument.m_requestData = request.m_data;
    m_notifier.Notify(this, kSnFinderSyslinkRequest, &argument);
    if (argument.m_isAccepted) {
        const rlSession& session = m_pHostedSession->GetOnlineSession();
        const rlSession::Config& config = session.GetConfig();
        rlSessionDetail detail;
        detail.Set(config.m_publicSlots, session.GetPublicMemberCount(), config.m_privateSlots,
                   session.GetPrivateMemberCount(), m_pHostedSession->GetFirstGamer()->GetName(),
                   session.GetInfo(), config.m_attributes);
        snSyslinkReply reply;
        reply.m_nonce = request.m_nonce;
        reply.m_detail = detail;
        reply.m_data = argument.m_replyData;
        snNetMsgSyslinkReply replyMessage(reply);
        m_pConnections->Broadcast(replyMessage);
    }
    return kMessageHandled;
}

/** snSessionFinder::OnFinderChanged @ 0x823EF438 | size: 0xF8, called by 0x823EF998 */
void snSessionFinder::OnFinderChanged(rlSessionFinder* finder, int code, void*) {
    if (code != 0) {
        return;
    }
    if (finder->GetState() == rlSessionFinder::kDone) {
        for (int i = 0; i < finder->GetResultCount(); ++i) {
            snNotifyFoundOnline argument;
            if (finder->GetResult(i, argument.m_detail)) {
                if (!m_hasFound) {
                    m_hasFound = 1;
                    Cancel();
                }
                m_notifier.Notify(this, kSnFinderFoundOnline, &argument);
            }
        }
        if (!m_hasFound) {
            Cancel();
        }
    } else if (finder->GetState() == rlSessionFinder::kFailed) {
        Cancel();
    }
}

bool snSessionFinder::IsKnown(const rlSessionInfo& info) const {
    for (int i = 0; i < m_syslinkSessionCount; ++i) {
        if (std::memcmp(&m_syslinkSessions[i].m_session, &info.m_session, sizeof(info.m_session)) == 0) {
            return true;
        }
    }
    return false;
}

// ── states ──────────────────────────────────────────────────────────────────

/** slfRoot::AddChildren [vtable slot 5] @ 0x823EEA40 | size: 0x40 */
void snSessionFinder::slfRoot::AddChildren() {
    AddChild(m_searching);
    AddChild(m_final);
}

/** slfRoot::ResetChildren [vtable slot 6] @ 0x823EEA80 | size: 0x80 */
void snSessionFinder::slfRoot::ResetChildren() {
    ResetChild(m_searching);
    ResetChild(m_final);
}

/** slfRoot::OnEvent [vtable slot 12] @ 0x823EE2C8 | size: 0x188 */
void snSessionFinder::slfRoot::OnEvent(const hsmEvent& event, bool& isHandled) {
    isHandled = true;
    if (Is<EvtFindSessionSyslink>(event)) {
        GoTo(m_searching.m_findingSyslink);
    } else if (Is<EvtFindSessionOnline>(event)) {
        GoTo(m_searching.m_findingOnline);
    } else if (Is<EvtFindSessionCancel>(event)) {
        GoTo(m_final);
    } else {
        isHandled = false;
    }
}

/** slfSearching::AddChildren [vtable slot 5] @ 0x823EE910 | size: 0x40 */
void snSessionFinder::slfRoot::slfSearching::AddChildren() {
    AddChild(m_findingSyslink);
    AddChild(m_findingOnline);
}

/** slfSearching::ResetChildren [vtable slot 6] @ 0x823EE950 | size: 0x80 */
void snSessionFinder::slfRoot::slfSearching::ResetChildren() {
    ResetChild(m_findingSyslink);
    ResetChild(m_findingOnline);
}

/** slfSearching::OnEnter [vtable slot 14] @ 0x823EE460 | size: 0x48 */
void snSessionFinder::slfRoot::slfSearching::OnEnter() {
    m_pSession->m_isSearching = 1;
    m_pSession->m_hasFound = 0;
    m_pSession->m_syslinkSessionCount = 0;
}

/** slfFindingSyslink::OnEnter [vtable slot 14] @ 0x823EE4D8 | size: 0xB8 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::OnEnter() {
    const EvtFindSessionSyslink& event = rage::GetEvent<EvtFindSessionSyslink>(*this);
    m_pSession->m_interval = event.m_interval;
    m_pSession->m_maxAttempts = event.m_attempts;
    m_pSession->m_attempt = 0;
    m_pSession->m_requestData.Set(&event.m_data);
}

/** slfBroadcasting::OnEnter [vtable slot 14] @ 0x823EE5A0 | size: 0x70 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::OnEnter() {
    ++m_pSession->m_attempt;
    SetTimeout(m_pSession->m_interval);
    m_pSession->m_nonce = CreateNonce();
    SendRequest();
    m_pSession->m_pConnections->AddHandler(&m_messageHandler);
}

/** slfBroadcasting::OnExit [vtable slot 15] @ 0x823EE610 | size: 0x48 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::OnExit() {
    m_pSession->m_pConnections->RemoveHandler(&m_messageHandler);
}

/** slfBroadcasting::OnEvent [vtable slot 12] @ 0x823EE658 | size: 0xE8 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::OnEvent(const hsmEvent& event,
                                                                                         bool& isHandled) {
    isHandled = true;
    if (event.GetType() != hsmEvent::kTimeout) {
        isHandled = false;
    } else if (m_pSession->m_attempt < m_pSession->m_maxAttempts) {
        GoTo(*this);
    } else {
        GoTo(m_pMachine->m_final);
    }
}

/** slfBroadcasting::SendRequest @ 0x823EF530 | size: 0xF0 */
void snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::SendRequest() {
    snSyslinkRequest request;
    request.m_nonce = m_pSession->m_nonce;
    request.m_data = m_pSession->m_requestData;

    snMessage message(g_snNetMsgSyslinkRequestType);
    if (message.AppendU64(request.m_nonce)) {
        AppendGamerData(message, request.m_data);
    }
    m_pSession->m_pConnections->Broadcast(message);
}

/** slfBroadcasting::OnMessage @ 0x823EF620 | size: 0x230, called by 0x823EF988 */
uint32_t snSessionFinder::slfRoot::slfSearching::slfFindingSyslink::slfBroadcasting::OnMessage(
    const netAddress&, int connection, netBitBuffer& message) {
    if (connection >= 0 || !message.IsHeaderBroadcast() || !IsMessage(message, g_snNetMsgSyslinkReplyType)) {
        return kMessageIgnored;
    }
    snSyslinkReply reply;
    reply.Read(message);
    snSessionFinder& finder = *m_pSession;
    if (reply.m_nonce != finder.m_nonce || !finder.m_isSearching ||
        finder.m_syslinkSessionCount >= kMaxSyslinkSessions) {
        return kMessageIgnored;
    }
    if (!finder.IsKnown(reply.m_detail.m_info)) {
        finder.m_syslinkSessions[finder.m_syslinkSessionCount] = reply.m_detail.m_info;
        ++finder.m_syslinkSessionCount;

        snNotifyFoundSyslink argument;
        argument.m_data = reply.m_data;
        argument.m_detail = reply.m_detail;
        finder.m_hasFound = 1;
        finder.m_notifier.Notify(&finder, kSnFinderFoundSyslink, &argument);
    }
    return kMessageHandled;
}

/** slfFindingOnline::OnEnter [vtable slot 14] @ 0x823EE758 | size: 0x178 */
void snSessionFinder::slfRoot::slfSearching::slfFindingOnline::OnEnter() {
    rlSessionFinder& finder = m_pSession->m_finder;
    finder.GetNotifier().Add(&m_pSession->m_finderHandler);
    finder.Reset();
    const EvtFindSessionOnline& event = rage::GetEvent<EvtFindSessionOnline>(*this);
    if (!finder.Find(*event.m_pGamer, event.m_userCount, event.m_schema, event.m_procedure, event.m_maxResults)) {
        Post(EvtFindSessionCancel());
    }
}

/** slfFindingOnline::OnExit [vtable slot 15] @ 0x823EE8D0 | size: 0x40 */
void snSessionFinder::slfRoot::slfSearching::slfFindingOnline::OnExit() {
    m_pSession->m_finder.GetNotifier().Remove(&m_pSession->m_finderHandler);
    m_pSession->m_finderHandler.m_pNotifier = nullptr;
}

/** slfFinal::OnEnter [vtable slot 14] @ 0x823EE9E0 | size: 0x60 */
void snSessionFinder::slfRoot::slfFinal::OnEnter() {
    m_pSession->m_finder.Cancel();
    if (!m_pSession->m_hasFound) {
        m_pSession->m_notifier.Notify(m_pSession, kSnFinderFoundNothing, nullptr);
    }
}

} // namespace rage
