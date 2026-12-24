/**
 * net_hardware.cpp — sockets
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/net_hardware.hpp"

#include <new>

#include "xam/winsock.h"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

namespace {

constexpr int kAddressFamily = 2;       // AF_INET
constexpr int kDatagrams = 2;           // SOCK_DGRAM
constexpr int kUdpProtocol = 0x11;      // IPPROTO_UDP
constexpr int kSocketLevel = 0xFFFF;    // SOL_SOCKET
constexpr int kBroadcastOption = 0x20;  // SO_BROADCAST
constexpr int kSetNonBlocking = static_cast<int>(0x8004667E);   // FIONBIO

SOCKADDR_IN ToSocketAddress(const netAddress& address) {
    SOCKADDR_IN result = {};
    result.sin_family = kAddressFamily;
    result.sin_port = xhtons(address.m_port);
    result.sin_addr = address.m_ip;
    return result;
}

} // namespace

// ── netSocket ───────────────────────────────────────────────────────────────

const char* netSocket::GetErrorText(int32_t error) {
    switch (error) {
        case kNoError:         return "No error";
        case kNetworkDown:     return "Network down";
        case kNoBuffers:       return "No buffers";
        case kMessageTooLong:  return "Message too long";
        case kHostUnreachable: return "Host unreachable";
        case kConnectionReset: return "Connection Reset";
        default:               return "Unknown error";
    }
}

int32_t netSocket::GetLastError() {
    switch (xWSAGetLastError()) {
        case 0:               return kNoError;
        case WSAENETDOWN:     return kNetworkDown;
        case WSAENOBUFS:      return kNoBuffers;
        case WSAEMSGSIZE:     return kMessageTooLong;
        case WSAEHOSTUNREACH: return kHostUnreachable;
        case WSAECONNRESET:   return kConnectionReset;
        default:              return kUnknownError;
    }
}

bool netSocket::IsOpen() const {
    return m_handle >= 0;
}

void netSocket::Reset() {
    m_type = kNoType;
    m_handle = kInvalidHandle;
    m_port = 0;
    m_error = kNoError;
    m_isInitialized = false;
    m_shouldOpen = false;
    m_canBroadcast = false;
    m_broadcastAddress = {};
    m_address = {};
}

bool netSocket::Init() {
    Reset();
    // Never true: Reset() has cleared the flag. The original has the same mistake.
    if (m_shouldOpen && !Open()) {
        return m_isInitialized;
    }
    m_isInitialized = true;
    return m_isInitialized;
}

void netSocket::Close() {
    if (m_isInitialized) {
        if (m_handle >= 0) {
            xclosesocket(m_handle);
        }
        m_handle = kInvalidHandle;
    }
    Reset();
}

bool netSocket::Bind(uint16_t port) {
    m_type = kUdp;
    m_port = port;
    m_shouldOpen = true;
    return !m_pHardware->IsStarted() || Open();
}

bool netSocket::OpenHandle() {
    if (m_type != kUdp) {
        return false;
    }
    m_handle = xsocket(kAddressFamily, kDatagrams, kUdpProtocol);
    if (m_handle == kInvalidHandle) {
        return false;
    }
    const auto port = static_cast<uint16_t>(m_port);
    const SOCKADDR_IN name = ToSocketAddress({0, port});
    if (xbind(m_handle, &name, sizeof(name)) != 0) {
        return false;
    }
    const int32_t broadcast = 1;   // a bool with the size of an int in the original
    if (xsetsockopt(m_handle, kSocketLevel, kBroadcastOption, &broadcast, sizeof(broadcast)) != 0) {
        return false;
    }
    m_canBroadcast = true;
    m_broadcastAddress = {netAddress::kBroadcast, port};
    uint32_t isNonBlocking = 1;
    if (xioctlsocket(m_handle, kSetNonBlocking, &isNonBlocking) != 0) {
        return false;
    }

    XNADDR address;
    uint32_t status = XNetGetTitleXnAddr(&address);
    if (status == XNET_GET_XNADDR_PENDING) {
        do {
            status = XNetGetTitleXnAddr(&address);
            Sleep(1);
        } while (status == XNET_GET_XNADDR_PENDING);
    }
    if (status == XNET_GET_XNADDR_TROUBLESHOOT) {
        return false;
    }
    m_address = {address.ina, static_cast<uint16_t>(m_port)};
    return true;
}

bool netSocket::Open() {
    m_error = kNoError;
    if (!OpenHandle()) {
        if (m_handle >= 0) {
            xclosesocket(m_handle);
        }
        m_handle = kInvalidHandle;
    }
    return m_handle >= 0;
}

bool netSocket::SendTo(const netAddress& address, const void* data, int size) {
    m_error = kNoError;
    if (!IsOpen()) {
        // The result is true in the original as well.
        rage_DebugLog("Attempt to send on an invalid socket");
    } else {
        if (address == m_address) {
            rage_DebugLog("Why am I sending a message to myself???");
        }
        const SOCKADDR_IN to = ToSocketAddress(address);
        if (xsendto(m_handle, data, size, 0, &to, sizeof(to)) < 0) {
            m_error = GetLastError();
        }
    }
    return m_error == kNoError;
}

int netSocket::ReceiveFrom(netAddress& from, void* buffer) {
    m_error = kNoError;
    if (!IsOpen()) {
        rage_DebugLog("Attempt to receive on an invalid socket");
        return 0;
    }
    SOCKADDR_IN sender = {};
    int32_t senderSize = sizeof(sender);
    const int size = xrecvfrom(m_handle, buffer, kReceiveBufferSize, 0, &sender, &senderSize);
    if (size == 0) {
        return 0;
    }
    if (size == -1) {
        if (xWSAGetLastError() == WSAEWOULDBLOCK) {
            return 0;
        }
        m_error = GetLastError();
    }
    from.m_ip = sender.sin_addr;
    from.m_port = xhtons(sender.sin_port);
    return size;
}

// ── netHardware ─────────────────────────────────────────────────────────────

netHardware::~netHardware() {
    StopNetwork();
    while (m_sockets.First() != nullptr) {
        DestroySocket(m_sockets.First());
    }
}

bool netHardware::StartNetwork() {
    constexpr int kWinsockMajor = 2;
    constexpr int kWinsockMinor = 0;

    XNetStartupParams params = {};
    params.cfgSizeOfStruct = sizeof(params);
    if (XNetStartup(&params) != 0) {
        return false;
    }
    WSADATA data;
    if (xWSAStartup(kWinsockMinor << 8 | kWinsockMajor, &data) != 0) {
        rage_DebugLog("Couldn't find a usable WinSock DLL");
        return false;
    }
    if ((data.wVersion & 0xFF) != kWinsockMajor || data.wVersion >> 8 != kWinsockMinor) {
        xWSACleanup();
        rage_DebugLog("Couldn't find a usable WinSock DLL (version=%x)", data.wVersion);
        return false;
    }
    m_state = kStarted;
    for (netSocket* socket = m_sockets.First(); socket != nullptr; socket = socket->m_links.m_pNext) {
        socket->Init();
    }
    return true;
}

bool netHardware::StopNetwork() {
    for (netSocket* socket = m_sockets.First(); socket != nullptr; socket = socket->m_links.m_pNext) {
        socket->Close();
    }
    xWSACleanup();
    XNetCleanup();
    m_state = kStopped;
    return true;
}

netSocket* netHardware::CreateSocket() {
    void* const memory = m_pool.Allocate();
    if (memory == nullptr) {
        return nullptr;
    }
    netSocket* const socket = new (memory) netSocket(this);
    m_sockets.PushBack(socket);
    if (IsStarted()) {
        socket->Init();
    }
    return socket;
}

void netHardware::DestroySocket(netSocket* socket) {
    socket->Close();
    m_sockets.Remove(socket);
    m_pool.Free(socket);
}

} // namespace rage
