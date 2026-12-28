/**
 * rl_voice.cpp — voice chat between the gamers of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/debug_log.h"
#include "platform/platform.h"
#include "rage/network/rl_voice.hpp"

#include <new>

#include "xam/input.h"
#include "xam/session.h"
#include "xam/winsock.h"
#include "xam/xapi.h"

rage::rlVoice* g_pVoice = nullptr;

/** CreateVoice @ 0x822BFBC8 | size: 0x100 */
void CreateVoice() { g_pVoice = new rage::rlVoice; }

namespace rage {

namespace {

constexpr int32_t kInvalidSocket = -1;
constexpr int32_t kAddressFamily = 2;    // AF_INET
constexpr int32_t kDatagrams = 2;        // SOCK_DGRAM
constexpr int32_t kVdpProtocol = 254;    // IPPROTO_VDP: UDP with a part for voices that is not encrypted
constexpr uint32_t kSetNonBlocking = 0x8004667E;   // FIONBIO

constexpr uint64_t kSystemNotifications = 1;       // XNOTIFY_SYSTEM
constexpr uint32_t kMuteListChanged = 0x11;        // XN_SYS_MUTELISTCHANGED
constexpr uint32_t kPrivilegeCommunication = 252;          // XPRIVILEGE_COMMUNICATIONS
constexpr uint32_t kPrivilegeCommunicationFriends = 251;   // XPRIVILEGE_COMMUNICATIONS_FRIENDS_ONLY

constexpr int32_t kErrorOutOfMemory = static_cast<int32_t>(0x8007000E);   // E_OUTOFMEMORY
constexpr int32_t kErrorPending = static_cast<int32_t>(0x8000000A);       // E_PENDING

constexpr int kPriorityNever = -1;       // XHV_PLAYBACK_PRIORITY_NEVER
constexpr int kPriorityMax = 0;          // XHV_PLAYBACK_PRIORITY_MAX

constexpr int kVoiceDataSize = 100;      // what is taken from the engine at once
constexpr int kMaxVoiceSize = 500;       // in a packet

// Where the values of a packet are, in bits
constexpr int kLengthBit = 16;
constexpr int kLengthBits = 16;
constexpr int kSenderBit = 32;

uint8_t s_voiceData[kVoiceDataSize];     // @ 0x82602580, the size of the original is not known

/** GetSocketErrorText @ 0x8236A178 | size: 0x228 */
const char* GetSocketErrorText(int32_t error) {
    switch (error) {
    case WSAEACCES:          return "WSAEACCES";
    case WSAEINVAL:          return "WSAEINVAL";
    case WSAEWOULDBLOCK:     return "WSAEWOULDBLOCK";
    case WSAEINPROGRESS:     return "WSAEINPROGRESS";
    case WSAENOTSOCK:        return "WSAENOTSOCK";
    case WSAEMSGSIZE:        return "WSAEMSGSIZE";
    case WSAEAFNOSUPPORT:    return "WSAEAFNOSUPPORT";
    case WSAEADDRNOTAVAIL:   return "WSAEADDRNOTAVAIL";
    case WSAECONNRESET:      return "WSAECONNRESET";
    case WSAENOBUFS:         return "WSAENOBUFS";
    case WSAENOTCONN:        return "WSAENOTCONN";
    case WSAESHUTDOWN:       return "WSAESHUTDOWN";
    case WSAETIMEDOUT:       return "WSAETIMEDOUT";
    case WSAEHOSTUNREACH:    return "WSAEHOSTUNREACH";
    case WSANOTINITIALISED:  return "WSANOTINITIALISED";
    default:                 return "*** UNKNOWN SOCKET ERROR ***";
    }
}

} // namespace

// ── rlVoice::Talker ─────────────────────────────────────────────────────────

/** rlVoice::Talker::IsMutedBy @ 0x8236A0F8 | size: 0x80 */
bool rlVoice::Talker::IsMutedBy(const netGamerId& listener) const {
    for (int i = 0; i < m_muterCount; ++i) {
        if (listener == m_muters[i]) {
            return true;
        }
    }
    return false;
}

/** rlVoice::Talker::RemoveMuter @ 0x8236A008 | size: 0xF0 */
void rlVoice::Talker::RemoveMuter(const netGamerId& listener) {
    for (int i = 0; i < m_muterCount; ++i) {
        if (listener == m_muters[i]) {
            m_muters[i] = m_muters[m_muterCount - 1];
            m_muters[m_muterCount - 1].m_name[0] = '\0';
            m_muters[m_muterCount - 1].m_id = 0;
            --m_muterCount;
            return;
        }
    }
}

// ── rlVoice::Packet ─────────────────────────────────────────────────────────

/** rlVoice::Packet::Reset @ 0x8236A448 | size: 0x88 */
void rlVoice::Packet::Reset() {
    Clear();
    SetStorage(m_storage, 8 * kMaxSize);
    WriteUnsigned(0, kLengthBit);
    WriteUnsigned(kHeaderSize, kLengthBits);
    WriteU64(0);
}

/** rlVoice::Packet::GetSize @ 0x8236A3A0 | size: 0x50 */
int rlVoice::Packet::GetSize() {
    const int32_t position = m_readBit;
    m_readBit = kLengthBit;
    uint32_t size = 0;   // not set in the original, which does not look whether it can be read
    ReadU32(&size, kLengthBits);
    m_readBit = position;
    return static_cast<int>(size);
}

/** rlVoice::Packet::GetVoiceSize @ 0x8236A3F0 | size: 0x58 */
int rlVoice::Packet::GetVoiceSize() {
    return GetSize() - kHeaderSize;
}

void rlVoice::Packet::Start(uint64_t sender) {
    Reset();
    const int32_t position = m_writeBit;
    m_writeBit = kSenderBit;
    WriteU64(sender);
    m_writeBit = position;
}

uint64_t rlVoice::Packet::GetSender() {
    const int32_t position = m_readBit;
    m_readBit = kSenderBit;
    uint64_t sender = 0;   // not set in the original
    ReadU64(&sender);
    m_readBit = position;
    return sender;
}

bool rlVoice::Packet::HasRoom(int size) const {
    const auto bitCount = static_cast<int32_t>(static_cast<uint32_t>(size) << 3);   // can be negative again
    return size >= 0 && bitCount >= 0 && m_writeBit + bitCount <= m_maxBits;
}

void rlVoice::Packet::AddVoice(const void* data, int size) {
    if (WriteBytes(data, size) != size) {
        return;
    }
    const int32_t position = m_writeBit;
    m_writeBit = kLengthBit;
    WriteUnsigned(static_cast<uint32_t>((m_numBits + 7) >> 3), kLengthBits);
    m_writeBit = position;
}

// ── rlVoice: life ───────────────────────────────────────────────────────────

/** rlVoice::Init @ 0x8236A4D0 | size: 0x250. The original has the numbers of its only caller built in. */
bool rlVoice::Init(int maxTalkers, int port, bool isEnabled) {
    rage_DebugLog("Initializing rlVoice...");
    m_isEnabled = isEnabled;
    if (m_pPool != nullptr) {
        return true;
    }

    m_port = port;
    rage_DebugLog("Creating voice socket on port:%d...", port);
    m_socket = xsocket(kAddressFamily, kDatagrams, kVdpProtocol);
    if (m_socket == kInvalidSocket) {
        rage_DebugLog("socket() failed");
        Shutdown();
        return false;
    }
    SOCKADDR_IN name = {};
    name.sin_family = kAddressFamily;
    name.sin_port = xhtons(static_cast<uint16_t>(port));
    if (xbind(m_socket, &name, sizeof(name)) != 0) {
        rage_DebugLog("Failed to bind on port %d", port);
        Shutdown();
        return false;
    }
    uint32_t isNonBlocking = 1;
    if (xioctlsocket(m_socket, static_cast<int32_t>(kSetNonBlocking), &isNonBlocking) != 0) {
        rage_DebugLog("Failed to set socket to non-blocking");
        Shutdown();
        return false;
    }

    rage_DebugLog("Initializing XHV engine...");
    if (m_isEnabled) {
        const XHV_PROCESSING_MODE mode = XHV_VOICECHAT_MODE;
        XHV_INIT_PARAMS params = {};
        params.dwMaxRemoteTalkers = kMaxTalkers - rlGamer::kMaxLocalGamers;
        params.dwMaxLocalTalkers = rlGamer::kMaxLocalGamers;
        params.localTalkerEnabledModes = &mode;
        params.dwNumLocalTalkerEnabledModes = 1;
        params.remoteTalkerEnabledModes = &mode;
        params.dwNumRemoteTalkerEnabledModes = 1;
        const int32_t result = XHVCreateEngine(&params, &m_pEngineThread, &m_pEngine);
        if (result < 0) {
            rage_DebugLog("Error:0x%08x calling XHVCreateEngine()", result);
            Shutdown();
            return false;
        }
    }

    m_pPool = new (std::nothrow) atHeapPool<Talker>(maxTalkers);
    if (m_pPool == nullptr) {
        rage_DebugLog("Error allocating talker pool");
        Shutdown();
        return false;
    }
    m_updateInterval = 100;
    m_nextUpdateTime = 0;
    m_isTimerRunning = 0;
    return true;
}

/** rlVoice::Shutdown @ 0x8236A720 | size: 0xB8 */
void rlVoice::Shutdown() {
    rage_DebugLog("Shutting down rlVoice...");
    if (m_pPool != nullptr) {
        RemoveAllTalkers();
        delete m_pPool;
        m_pPool = nullptr;
    }
    if (m_socket >= 0) {
        xclosesocket(m_socket);
        m_socket = kInvalidSocket;
    }
    if (m_pEngine != nullptr) {
        m_pEngine->Release();
        m_pEngine = nullptr;
        m_pEngineThread = nullptr;
    }
    if (m_pNotificationListener != nullptr) {
        sysIpcHandle_Close(m_pNotificationListener);
        m_pNotificationListener = nullptr;
    }
    m_socket = kInvalidSocket;
    m_port = 0;
}

// ── rlVoice: talkers ────────────────────────────────────────────────────────

rlVoice::Talker* rlVoice::FindTalker(const netGamerId& id) const {
    Talker* const talker = m_remoteTalkers.Find(id.m_id);
    return talker != nullptr ? talker : m_localTalkers.Find(id);
}

/** rlVoice::AddTalker @ 0x8236AD30 | size: 0x548 */
bool rlVoice::AddTalker(const rlGamer* gamer, uint32_t ip) {
    rage_DebugLog("Adding %s talker:%\"%s\"...", gamer->IsLocal() ? "LOCAL" : "REMOTE", gamer->GetName());
    if (!gamer->IsOnline()) {
        rage_DebugLog("Gamer:\"%s\" is not online", gamer->GetName());
        return false;
    }
#if !TT_PLATFORM_XBOX360
    if (m_pPool == nullptr) {       // the system has refused the socket
        return false;
    }
#endif
    if (m_pPool->IsEmpty()) {
        rage_DebugLog("Talker pool is exhausted");
        return false;
    }
    if (m_pNotificationListener == nullptr) {
        m_pNotificationListener = XNotifyCreateListener(kSystemNotifications);
        if (m_pNotificationListener == nullptr || m_pNotificationListener == reinterpret_cast<void*>(-1)) {
            rage_DebugLog("Failed to create notification listener.");
            return false;
        }
    }

    const netGamerId& id = gamer->GetId();
    if (gamer->IsLocal()) {
        if (m_localTalkers.Find(id) != nullptr) {
            rage_DebugLog("Attempt to redundantly add local talker:\"%s\"", gamer->GetName());
            return false;
        }
        if (m_isEnabled) {
            if (!gamer->HasPrivilege(kPrivilegeCommunication) &&
                !gamer->HasPrivilege(kPrivilegeCommunicationFriends)) {
                rage_DebugLog("Gamer:\"%s\" does not have communication privileges", gamer->GetName());
                return false;
            }
            const auto user = static_cast<uint32_t>(gamer->GetLocalIndex());
            const int32_t result = m_pEngine->RegisterLocalTalker(user);
            if (result < 0) {
                rage_DebugLog("Error:0x%08x calling RegisterLocalTalker() for gamer:\"%s\"", result,
                              gamer->GetName());
                return false;
            }
            const XHV_PROCESSING_MODE mode = XHV_VOICECHAT_MODE;
            m_pEngine->StartLocalProcessingModes(user, &mode, 1);
        }
    } else {
        if (m_remoteTalkers.Find(id.m_id) != nullptr) {
            rage_DebugLog("Attempt to redundantly add remote talker:\"%s\"", gamer->GetName());
            return false;
        }
        if (m_isEnabled) {
            const int32_t result = m_pEngine->RegisterRemoteTalker(id.m_id, nullptr, nullptr, nullptr);
            if (result < 0) {
                rage_DebugLog("Error:0x%08x calling RegisterRemoteTalker() for gamer:\"%s\"", result,
                              gamer->GetName());
                return false;
            }
            const XHV_PROCESSING_MODE mode = XHV_VOICECHAT_MODE;
            m_pEngine->StartRemoteProcessingModes(id.m_id, &mode, 1);
        }
    }

    Talker* const talker = new (m_pPool->Allocate()) Talker;
    talker->m_pGamer = gamer;
    if (gamer->IsLocal()) {
        talker->m_ip = 0;
        m_localTalkers.Insert(id, talker);
    } else {
        talker->m_ip = ip;
        m_remoteTalkers.Insert(id.m_id, talker);
    }

    for (Talker* user = m_localTalkers.First(); user != nullptr; user = LocalTalkers::Next(user)) {
        if (user->m_pGamer == gamer) {
            continue;
        }
        ReadMute(user, talker);
        if (gamer->IsLocal()) {
            ReadMute(talker, user);
        }
    }
    return true;
}

/** rlVoice::RemoveTalker @ 0x8236B278 | size: 0x2D8 */
bool rlVoice::RemoveTalker(const netGamerId& id) {
    rage_DebugLog("Removing %s talker:%\"%s\"...", m_localTalkers.Find(id) != nullptr ? "LOCAL" : "REMOTE",
                  id.m_name);
    Talker* talker = m_localTalkers.Find(id);
    if (talker != nullptr) {
        if (m_isEnabled) {
            const int32_t result =
                m_pEngine->UnregisterLocalTalker(static_cast<uint32_t>(talker->m_pGamer->GetLocalIndex()));
            if (result < 0) {
                rage_DebugLog("Error:0x%08x calling UnregisterLocalTalker() for gamer:\"%s\"", result, id.m_name);
                return false;
            }
        }
        for (Talker* other = m_remoteTalkers.First(); other != nullptr; other = RemoteTalkers::Next(other)) {
            if (other->IsMutedBy(talker->m_pGamer->GetId())) {
                SetMuted(talker, other, false);
            }
        }
        m_localTalkers.Remove(talker);
    } else {
        talker = m_remoteTalkers.Find(id.m_id);
        if (talker == nullptr) {
            rage_DebugLog("Remote talker:\"%s\" is not registered", id.m_name);
            return false;
        }
        if (m_isEnabled) {
            const int32_t result = m_pEngine->UnregisterRemoteTalker(id.m_id);
            if (result < 0) {
                rage_DebugLog("Error:0x%08x calling UnregisterRemoteTalker() for gamer:\"%s\"", result, id.m_name);
                return false;
            }
        }
        for (Talker* user = m_localTalkers.First(); user != nullptr; user = LocalTalkers::Next(user)) {
            if (talker->IsMutedBy(user->m_pGamer->GetId())) {
                SetMuted(user, talker, false);
            }
        }
        m_remoteTalkers.Remove(talker);
    }
    m_pPool->Free(talker);
    return true;
}

/** rlVoice::RemoveAllTalkers @ 0x8236B550 | size: 0x110 */
void rlVoice::RemoveAllTalkers() {
    while (!m_localTalkers.IsEmpty()) {
        RemoveTalker(m_localTalkers.First()->m_pGamer->GetId());
    }
    while (!m_remoteTalkers.IsEmpty()) {
        RemoveTalker(m_remoteTalkers.First()->m_pGamer->GetId());
    }
}

/** rlVoice::IsTalker @ 0x8236B660 | size: 0x90 */
bool rlVoice::IsTalker(const rlGamer* gamer) const {
    const netGamerId& id = gamer->GetId();
    return m_localTalkers.Find(id) != nullptr || m_remoteTalkers.Find(id.m_id) != nullptr;
}

// ── rlVoice: who hears whom ─────────────────────────────────────────────────

/** rlVoice::IsMuted @ 0x8236B6F0 | size: 0x68 */
bool rlVoice::IsMuted(const netGamerId& listener, const netGamerId& talker) const {
    const Talker* const found = FindTalker(talker);
    return found != nullptr && found->IsMutedBy(listener);
}

void rlVoice::ReadMute(Talker* listener, Talker* talker) {
    int32_t isMuted;
    if (XUserMuteListQuery(static_cast<uint32_t>(listener->m_pGamer->GetLocalIndex()),
                           talker->m_pGamer->GetId().m_id, &isMuted) == 0) {
        SetMuted(listener, talker, isMuted != 0);
    }
}

/** rlVoice::UpdateMutes @ 0x8236BA60 | size: 0x208 */
void rlVoice::UpdateMutes() {
    if (m_pNotificationListener == nullptr) {
        return;
    }
    uint32_t notification;
    uint32_t argument;
    while (XNotifyGetNext(m_pNotificationListener, kMuteListChanged, &notification, &argument) != 0) {
        for (Talker* user = m_localTalkers.First(); user != nullptr; user = LocalTalkers::Next(user)) {
            for (Talker* other = m_remoteTalkers.First(); other != nullptr; other = RemoteTalkers::Next(other)) {
                ReadMute(user, other);
            }
            for (Talker* other = m_localTalkers.First(); other != nullptr; other = LocalTalkers::Next(other)) {
                if (other->m_pGamer != user->m_pGamer) {
                    ReadMute(user, other);
                }
            }
        }
    }
}

/** rlVoice::SetMuted @ 0x8236BC68 | size: 0x210 */
bool rlVoice::SetMuted(Talker* listener, Talker* talker, bool isMuted) {
    const rlGamer* const gamer = listener->m_pGamer;
    const netGamerId& id = gamer->GetId();
    if (!gamer->IsLocal()) {
        rage_DebugLog("Muter:\"%s\" is not local - cannot mute", gamer->GetName());
        return false;
    }
    if (isMuted == talker->IsMutedBy(id)) {
        return true;
    }

    if (isMuted) {
        rage_DebugLog("Gamer:\"%s\" is muting gamer:\"%s\"...", gamer->GetName(), talker->m_pGamer->GetName());
        talker->m_muters[talker->m_muterCount] = id;
        ++talker->m_muterCount;
    } else {
        rage_DebugLog("Gamer:\"%s\" is un-muting gamer:\"%s\"...", gamer->GetName(), talker->m_pGamer->GetName());
        talker->RemoveMuter(id);
    }
    if (m_isEnabled && !talker->m_pGamer->IsLocal()) {
        m_pEngine->SetPlaybackPriority(talker->m_pGamer->GetId().m_id, static_cast<uint32_t>(gamer->GetLocalIndex()),
                                       isMuted ? kPriorityNever : kPriorityMax);
    }
    if (isMuted) {
        const Notification notification = {gamer, talker->m_pGamer};
        m_notifier.Notify(this, kMuted, &notification);
    }
    return true;
}

// ── rlVoice: frame ──────────────────────────────────────────────────────────

/** rlVoice::Update @ 0x8236A7D8 | size: 0x558 */
void rlVoice::Update(uint32_t time) {
#if !TT_PLATFORM_XBOX360
    if (m_pPool == nullptr) {
        return;
    }
#endif
    if (m_isTimerRunning && static_cast<int32_t>(time - m_nextUpdateTime) < 0) {
        return;
    }
    m_nextUpdateTime = time + static_cast<uint32_t>(m_updateInterval);
    m_isTimerRunning = 1;

    Packet packet;
    packet.Reset();
    TalkerList heard;
    if (m_isEnabled) {
        SendLocalVoices(packet, heard);
    }
    ReceiveVoices(packet, heard);

    while (Talker* const talker = heard.First()) {
        heard.Remove(talker);
        talker->m_isTalking = 0;
        Notification notification;
        notification.m_pGamer = talker->m_pGamer;
        m_notifier.Notify(this, kTalking, &notification);
    }
}

void rlVoice::AddHeard(TalkerList& heard, Talker* talker) {
    if (!talker->m_isTalking) {
        talker->m_isTalking = 1;
        heard.PushBack(talker);     // @ 0x8236BED8
    }
}

void rlVoice::SendLocalVoices(Packet& packet, TalkerList& heard) {
    UpdateMutes();
    Talker* talker = m_localTalkers.First();
    const uint32_t readyUsers = m_pEngine->GetDataReadyFlags();
    for (; talker != nullptr; talker = LocalTalkers::Next(talker)) {
        const netGamerId& id = talker->m_pGamer->GetId();
        const auto user = static_cast<uint32_t>(talker->m_pGamer->GetLocalIndex());
        if ((1u << user & readyUsers) == 0) {
            continue;
        }
        packet.Start(id.m_id);
        uint32_t size;
        do {
            uint32_t packetCount = 0;
            size = kVoiceDataSize;
            const int32_t result = m_pEngine->GetLocalChatData(user, s_voiceData, &size, &packetCount);
            if (size != 0 && result >= 0) {
                if (!packet.HasRoom(static_cast<int>(size))) {
                    Send(id, packet);
                    packet.Start(id.m_id);
                }
                packet.AddVoice(s_voiceData, static_cast<int>(size));
                AddHeard(heard, talker);
            } else if (result == kErrorOutOfMemory) {
                rage_DebugLog("Not enough buffer space to retrieve voice packets");
            } else if (result != kErrorPending) {
                rage_DebugLog("Error:0x%08x calling GetLocalChatData() for local gamer:\"%s\"", result, id.m_name);
            }
        } while (size != 0);
        if (packet.GetVoiceSize() != 0) {
            Send(id, packet);
        }
    }
}

void rlVoice::ReceiveVoices(Packet& packet, TalkerList& heard) {
    while (Receive(packet)) {
        auto size = static_cast<uint32_t>(packet.GetVoiceSize());
        if (!m_isEnabled) {
            continue;
        }
        const uint8_t* const voice = packet.GetVoice();
        const int32_t result = m_pEngine->SubmitIncomingChatData(packet.GetSender(), voice, &size);
        if (result < 0) {
            rage_DebugLog("Error:0x%08x calling SubmitIncomingChatData()", result);
        }
        Talker* const talker = m_remoteTalkers.Find(packet.GetSender());
        if (talker != nullptr) {
            AddHeard(heard, talker);
        }
    }
}

/** rlVoice::Send @ 0x8236B758 | size: 0x1A0 */
void rlVoice::Send(const netGamerId& sender, Packet& packet) {
    if (packet.GetVoiceSize() <= 0) {
        return;
    }
    for (Talker* talker = m_remoteTalkers.First(); talker != nullptr; talker = RemoteTalkers::Next(talker)) {
        if (IsMuted(sender, talker->m_pGamer->GetId())) {
            continue;
        }
        SOCKADDR_IN address = {};
        address.sin_family = kAddressFamily;
        address.sin_port = xhtons(static_cast<uint16_t>(m_port));
        address.sin_addr = talker->m_ip;
        if (xsendto(m_socket, packet.GetData(), packet.GetSize(), 0, &address, sizeof(address)) < 0) {
            rage_DebugLog("Error sending to address:0x%08x, sendto():\"%s\"", talker->m_ip,
                          GetSocketErrorText(xWSAGetLastError()));
        }
    }
}

/** rlVoice::Receive @ 0x8236B8F8 | size: 0x168 */
bool rlVoice::Receive(Packet& packet) {
    packet.Reset();
    SOCKADDR_IN sender;
    int32_t senderSize = sizeof(sender);
    const int received = xrecvfrom(m_socket, packet.GetData(), Packet::kMaxSize, 0, &sender, &senderSize);
    if (received < 0) {
        if (xWSAGetLastError() != WSAEWOULDBLOCK) {
            rage_DebugLog("Error calling recvfrom() : \"%s\"", GetSocketErrorText(xWSAGetLastError()));
        }
        return false;
    }
    if (received < Packet::kHeaderSize + 1) {
        rage_DebugLog("Packet is too small - dropping");
        return false;
    }
    if (received > Packet::kMaxSize) {
        rage_DebugLog("Packet is too big - dropping");
        return false;
    }
    packet.SetNumBits(8 * received);
    const int size = packet.GetSize();
    const int voiceSize = packet.GetVoiceSize();
    if (size != received) {
        rage_DebugLog("Packet size doesn't match recvfrom size - dropping");
        return false;
    }
    if (voiceSize == 0) {
        rage_DebugLog("Packet has no payload - dropping");
        return false;
    }
    if (voiceSize > kMaxVoiceSize) {
        rage_DebugLog("Packet payload is too big - dropping");
        return false;
    }
    return true;
}

} // namespace rage
