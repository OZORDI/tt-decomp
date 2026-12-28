/**
 * console_network.cpp - packets between consoles
 * Rockstar Presents Table Tennis
 *
 * See console_network.h.
 */
#include "xam/live/console_network.h"

#include <algorithm>
#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <ifaddrs.h>
#include <map>
#include <mutex>
#include <net/if.h>
#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace xlive::network {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr size_t kMostData = 1400;              // the relay takes no more
constexpr size_t kMostPacket = kMostData + 64;

/** Of the relay, see tools/tt-server/src/relay.h. */
enum RelayType : uint8_t { kHello = 1, kWelcome, kData, kProbe, kProbeAnswer };
constexpr uint8_t kRelayMagic[4] = {'T', 'T', 'R', '1'};
constexpr size_t kTagOffset = 8, kAddressOffset = 16, kPortsOffset = 20;
constexpr size_t kSentDataOffset = 24, kMachineOffset = 24, kReceivedDataOffset = 32;
constexpr size_t kSessionOffset = 20, kProbeOffset = 28;

/** In the local network. The number of the machine is behind it. */
constexpr uint8_t kLinkMagic[3] = {'T', 'T', 'L'};
constexpr size_t kLinkHeaderSize = sizeof(kLinkMagic) + 1 + sizeof(Machine);

/** The server gives out 240.0.0.0 to 255.255.255.254, which no network uses. */
bool IsRelayed(uint32_t ip) { return ntohl(ip) >> 28 == 0xF && ip != INADDR_BROADCAST; }

struct Packet {
    uint32_t m_ip;
    uint16_t m_port;            // host order
    std::vector<uint8_t> m_data;
};

/** A console that has sent something, or this one. */
struct Known {
    Machine m_machine;
};

struct State {
    std::mutex m_mutex;         // for everything here
    Machine m_machine{};
    std::map<int, uint16_t> m_ports;                    // of the game's sockets
    std::map<uint16_t, std::deque<Packet>> m_arrived;   // through the relay, for each port
    std::map<uint32_t, Known> m_consoles;               // for each address; see FindKnownLocked

    // the relay
    RelayAccess m_access;
    bool m_isOpen = false;
    bool m_isWelcome = false;
    uint32_t m_opening = 0;     // counts the calls of OpenRelay
    int m_socket = -1;
    std::condition_variable m_changed;
    bool m_isThreadRunning = false;

    // the address in the local network
    uint32_t m_localIp = 0;
    Clock::time_point m_localIpTime{};
};

State& GetState() {
    static State& s_state = *new State;     // other threads may still use it at the end of the program
    return s_state;
}

/** Anybody can send packets with made-up addresses, so the list starts anew when it is full. */
Known& FindKnownLocked(uint32_t ip) {
    constexpr size_t kMostConsoles = 1024;

    std::map<uint32_t, Known>& consoles = GetState().m_consoles;
    if (consoles.size() >= kMostConsoles && consoles.count(ip) == 0) {
        consoles.clear();
    }
    return consoles[ip];
}

// ── The relay ───────────────────────────────────────────────────────────────

int ConnectRelay(const RelayAccess& access) {
    addrinfo hints = {};
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* list = nullptr;
    const std::string port = std::to_string(access.m_port);
    if (getaddrinfo(access.m_host.c_str(), port.c_str(), &hints, &list) != 0) {
        return -1;
    }
    int result = -1;
    for (const addrinfo* entry = list; entry != nullptr && result < 0; entry = entry->ai_next) {
        result = socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
        if (result >= 0 && connect(result, entry->ai_addr, entry->ai_addrlen) != 0) {
            close(result);
            result = -1;
        }
    }
    freeaddrinfo(list);
    if (result >= 0) {
        fcntl(result, F_SETFL, fcntl(result, F_GETFL) | O_NONBLOCK);
        fcntl(result, F_SETFD, FD_CLOEXEC);
    }
    return result;
}

size_t StartRelayPacketLocked(uint8_t* pPacket, RelayType type) {
    const State& state = GetState();
    std::memset(pPacket, 0, kTagOffset);
    std::memcpy(pPacket, kRelayMagic, sizeof(kRelayMagic));
    pPacket[sizeof(kRelayMagic)] = type;
    std::memcpy(pPacket + kTagOffset, state.m_access.m_tag.data(), state.m_access.m_tag.size());
    return kAddressOffset;
}

void SayHelloLocked() {
    const State& state = GetState();
    uint8_t packet[kAddressOffset + sizeof(state.m_access.m_key)];
    const size_t size = StartRelayPacketLocked(packet, kHello);
    std::memcpy(packet + size, state.m_access.m_key.data(), state.m_access.m_key.size());
    send(state.m_socket, packet, sizeof(packet), 0);
}

void SendRelayProbeLocked(RelayType type, uint32_t to, const uint8_t* pSession, const uint8_t* pPayload) {
    uint8_t packet[kProbeOffset + kProbeSize];
    StartRelayPacketLocked(packet, type);
    std::memcpy(packet + kAddressOffset, &to, sizeof(to));
    std::memcpy(packet + kSessionOffset, pSession, sizeof(XNKID));
    std::memcpy(packet + kProbeOffset, pPayload, kProbeSize);
    send(GetState().m_socket, packet, sizeof(packet), 0);
}

void HandleRelayPacket(const uint8_t* pPacket, size_t size) {
    constexpr size_t kMostWaiting = 256;

    State& state = GetState();
    std::unique_lock lock(state.m_mutex);
    if (size < kAddressOffset || std::memcmp(pPacket, kRelayMagic, sizeof(kRelayMagic)) != 0 ||
        std::memcmp(pPacket + kTagOffset, state.m_access.m_tag.data(), state.m_access.m_tag.size()) != 0) {
        return;
    }
    const uint8_t type = pPacket[sizeof(kRelayMagic)];
    uint32_t from = 0;
    if (size >= kPortsOffset) {
        std::memcpy(&from, pPacket + kAddressOffset, sizeof(from));
    }
    if (type == kWelcome) {
        state.m_isWelcome = true;
        state.m_changed.notify_all();
    } else if (type == kData && size >= kReceivedDataOffset) {
        const auto readPort = [pPacket](size_t offset) {
            return static_cast<uint16_t>(pPacket[offset] << 8 | pPacket[offset + 1]);
        };
        const uint16_t fromPort = readPort(kPortsOffset), toPort = readPort(kPortsOffset + 2);
        std::memcpy(FindKnownLocked(from).m_machine.data(), pPacket + kMachineOffset, sizeof(Machine));
        const bool isBound = std::any_of(state.m_ports.begin(), state.m_ports.end(),
                                         [toPort](const auto& item) { return item.second == toPort; });
        if (isBound && state.m_arrived[toPort].size() < kMostWaiting) {
            state.m_arrived[toPort].push_back({from, fromPort, {pPacket + kReceivedDataOffset, pPacket + size}});
        }
    } else if ((type == kProbe || type == kProbeAnswer) && size >= kProbeOffset + kProbeSize) {
        XNKID session;
        std::memcpy(session.ab, pPacket + kSessionOffset, sizeof(session.ab));
        Probe payload;
        std::memcpy(payload.data(), pPacket + kProbeOffset, payload.size());
        lock.unlock();
        if (type == kProbeAnswer) {
            quality::OnAnswer(payload);
        } else if (quality::IsListening(session)) {
            lock.lock();
            SendRelayProbeLocked(kProbeAnswer, from, session.ab, payload.data());
        }
    }
}

/** Runs from the first OpenRelay to the end of the program. */
void RunRelay() {
    constexpr auto kHelloTime = 10s;            // keeps the way through a router open
    constexpr auto kFirstHelloTime = 500ms;
    constexpr auto kSilenceTime = 25s;          // then a new socket is made: the network may have changed

    State& state = GetState();
    uint32_t opening = 0;
    Clock::time_point lastHello{}, lastHeard{};
    std::unique_lock lock(state.m_mutex);
    for (;;) {
        state.m_changed.wait(lock, [&state] { return state.m_isOpen || state.m_socket >= 0; });
        if (!state.m_isOpen) {
            close(state.m_socket);
            state.m_socket = -1;
            continue;
        }
        const auto now = Clock::now();
        if (opening != state.m_opening || state.m_socket < 0 || now - lastHeard > kSilenceTime) {
            if (state.m_socket >= 0) {
                close(state.m_socket);
                state.m_socket = -1;
            }
            opening = state.m_opening;
            const RelayAccess access = state.m_access;
            lock.unlock();
            const int socket = ConnectRelay(access);
            if (socket < 0) {
                std::this_thread::sleep_for(1s);
            }
            lock.lock();
            state.m_socket = socket;
            lastHeard = Clock::now();
            lastHello = {};
            continue;
        }
        if (now - lastHello > (state.m_isWelcome ? Clock::duration(kHelloTime) : Clock::duration(kFirstHelloTime))) {
            lastHello = now;
            SayHelloLocked();
        }
        const int socket = state.m_socket;
        lock.unlock();
        pollfd wait = {socket, POLLIN, 0};
        if (poll(&wait, 1, 100) > 0) {
            uint8_t packet[kMostPacket];
            ssize_t size;
            while ((size = recv(socket, packet, sizeof(packet), 0)) > 0) {
                lastHeard = Clock::now();
                HandleRelayPacket(packet, static_cast<size_t>(size));
            }
            if (size < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                std::this_thread::sleep_for(100ms);     // nobody listens at this port at the moment
            }
        }
        lock.lock();
    }
}

// ── The local network ───────────────────────────────────────────────────────

int SendLink(int socket, uint8_t type, const void* pData, size_t size, int flags, const sockaddr_in& to) {
    uint8_t packet[kLinkHeaderSize + kMostPacket];
    if (size > kMostPacket) {
        errno = EMSGSIZE;
        return -1;
    }
    std::memcpy(packet, kLinkMagic, sizeof(kLinkMagic));
    packet[sizeof(kLinkMagic)] = type;
    {
        const std::lock_guard lock(GetState().m_mutex);
        std::memcpy(packet + sizeof(kLinkMagic) + 1, GetState().m_machine.data(), sizeof(Machine));
    }
    std::memcpy(packet + kLinkHeaderSize, pData, size);
    const ssize_t sent = sendto(socket, packet, kLinkHeaderSize + size, flags, reinterpret_cast<const sockaddr*>(&to), sizeof(to));
    return sent < 0 ? -1 : static_cast<int>(size);
}

/** Probes in the local network go through the sockets of the game, so they need no port of their own. */
void HandleLinkProbe(int socket, uint8_t type, const uint8_t* pData, size_t size, const sockaddr_in& from) {
    if (size != sizeof(XNKID) + kProbeSize) {
        return;
    }
    XNKID session;
    std::memcpy(session.ab, pData, sizeof(session.ab));
    if (type == kProbeAnswer) {
        Probe payload;
        std::memcpy(payload.data(), pData + sizeof(session.ab), payload.size());
        quality::OnAnswer(payload);
    } else if (quality::IsListening(session)) {
        SendLink(socket, kProbeAnswer, pData, size, 0, from);
    }
}

/** The address of the first network that is not the computer itself. Asked again every few seconds. */
uint32_t GetLocalIpLocked() {
    constexpr auto kLifetime = 3s;

    State& state = GetState();
    const auto now = Clock::now();
    if (state.m_localIpTime != Clock::time_point{} && now - state.m_localIpTime < kLifetime) {
        return state.m_localIp;
    }
    state.m_localIpTime = now;
    state.m_localIp = 0;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) {
        return 0;
    }
    for (const ifaddrs* entry = list; entry != nullptr && state.m_localIp == 0; entry = entry->ifa_next) {
        constexpr unsigned kWanted = IFF_UP | IFF_RUNNING | IFF_BROADCAST;     // leaves out tunnels
        if (entry->ifa_addr != nullptr && entry->ifa_addr->sa_family == AF_INET &&
            (entry->ifa_flags & (kWanted | IFF_LOOPBACK)) == kWanted) {
            state.m_localIp = reinterpret_cast<const sockaddr_in*>(entry->ifa_addr)->sin_addr.s_addr;
        }
    }
    freeifaddrs(list);
    return state.m_localIp;
}

}  // namespace

// ── For the client of the online service ────────────────────────────────────

void SetMachine(const Machine& machine) {
    const std::lock_guard lock(GetState().m_mutex);
    GetState().m_machine = machine;
}

bool OpenRelay(const RelayAccess& access) {
    constexpr auto kWaitTime = 4s;

    State& state = GetState();
    std::unique_lock lock(state.m_mutex);
    state.m_access = access;
    state.m_isOpen = true;
    state.m_isWelcome = false;
    ++state.m_opening;
    state.m_arrived.clear();
    if (!state.m_isThreadRunning) {
        state.m_isThreadRunning = true;
        std::thread(RunRelay).detach();
    }
    state.m_changed.notify_all();
    return state.m_changed.wait_for(lock, kWaitTime, [&state] { return state.m_isWelcome; });
}

void CloseRelay() {
    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    state.m_isOpen = false;
    state.m_isWelcome = false;
    state.m_access = {};
    state.m_arrived.clear();
    state.m_changed.notify_all();
}

bool SendProbe(const XNADDR& console, const XNKID& session, const Probe& payload) {
    uint32_t ip;
    if (!ConsoleNetwork_FindIp(&console, &session, &ip)) {
        return false;
    }
    State& state = GetState();
    std::unique_lock lock(state.m_mutex);
    if (IsRelayed(ip)) {
        if (state.m_socket >= 0) {
            SendRelayProbeLocked(kProbe, ip, session.ab, payload.data());
        }
        return state.m_socket >= 0;
    }
    if (state.m_ports.empty()) {
        return false;
    }
    const auto [socket, port] = *state.m_ports.begin();
    lock.unlock();
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    to.sin_addr.s_addr = ip;
    uint8_t data[sizeof(XNKID) + kProbeSize];
    std::memcpy(data, session.ab, sizeof(session.ab));
    std::memcpy(data + sizeof(session.ab), payload.data(), payload.size());
    return SendLink(socket, kProbe, data, sizeof(data), 0, to) >= 0;
}

}  // namespace xlive::network

// ── For the sockets of the game ─────────────────────────────────────────────

using namespace xlive::network;

void ConsoleNetwork_OnBind(int socket, uint16_t port) {
    int type = 0;
    socklen_t size = sizeof(type);
    if (getsockopt(socket, SOL_SOCKET, SO_TYPE, &type, &size) == 0 && type == SOCK_DGRAM) {
        const std::lock_guard lock(GetState().m_mutex);
        GetState().m_ports[socket] = port;
    }
}

void ConsoleNetwork_OnClose(int socket) {
    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    if (const auto port = state.m_ports.find(socket); port != state.m_ports.end()) {
        state.m_arrived.erase(port->second);
        state.m_ports.erase(port);
    }
}

int ConsoleNetwork_Send(int socket, const void* data, int32_t size, int32_t flags, const sockaddr_in* to) {
    State& state = GetState();
    const uint32_t ip = to->sin_addr.s_addr;
    if (!IsRelayed(ip)) {
        return SendLink(socket, kData, data, static_cast<size_t>(size), flags, *to);
    }
    if (static_cast<size_t>(size) > kMostData) {
        errno = EMSGSIZE;
        return -1;
    }
    const std::lock_guard lock(state.m_mutex);
    const auto port = state.m_ports.find(socket);
    if (state.m_socket < 0 || port == state.m_ports.end()) {
        errno = ENETUNREACH;
        return -1;
    }
    uint8_t packet[kMostPacket];
    StartRelayPacketLocked(packet, kData);
    const uint16_t fromPort = htons(port->second);
    std::memcpy(packet + kAddressOffset, &ip, sizeof(ip));
    std::memcpy(packet + kPortsOffset, &fromPort, sizeof(fromPort));
    std::memcpy(packet + kPortsOffset + sizeof(fromPort), &to->sin_port, sizeof(to->sin_port));
    std::memcpy(packet + kSentDataOffset, data, static_cast<size_t>(size));
    send(state.m_socket, packet, kSentDataOffset + static_cast<size_t>(size), 0);
    return size;        // a packet may always get lost
}

int ConsoleNetwork_Receive(int socket, void* data, int32_t size, int32_t flags, sockaddr_in* from) {
    constexpr int kMostStrangers = 64;      // packets that are thrown away in one call

    State& state = GetState();
    {
        const std::lock_guard lock(state.m_mutex);
        const auto port = state.m_ports.find(socket);
        const auto arrived = port != state.m_ports.end() ? state.m_arrived.find(port->second) : state.m_arrived.end();
        if (arrived != state.m_arrived.end() && !arrived->second.empty()) {
            const Packet packet = std::move(arrived->second.front());
            arrived->second.pop_front();
            *from = {};
            from->sin_family = AF_INET;
            from->sin_port = htons(packet.m_port);
            from->sin_addr.s_addr = packet.m_ip;
            const size_t count = std::min(packet.m_data.size(), static_cast<size_t>(size));
            std::memcpy(data, packet.m_data.data(), count);
            return static_cast<int>(count);
        }
    }
    for (int i = 0; i < kMostStrangers; ++i) {
        uint8_t packet[kLinkHeaderSize + kMostPacket];
        socklen_t length = sizeof(*from);
        const ssize_t received = recvfrom(socket, packet, sizeof(packet), flags, reinterpret_cast<sockaddr*>(from), &length);
        if (received < 0) {
            return -1;
        }
        if (static_cast<size_t>(received) < kLinkHeaderSize || std::memcmp(packet, kLinkMagic, sizeof(kLinkMagic)) != 0 ||
            IsRelayed(from->sin_addr.s_addr)) {     // nobody but the relay may speak for these
            continue;
        }
        Machine machine;
        std::memcpy(machine.data(), packet + sizeof(kLinkMagic) + 1, machine.size());
        {
            const std::lock_guard lock(state.m_mutex);
            if (machine == state.m_machine) {
                continue;       // what this console has sent to everybody
            }
            FindKnownLocked(from->sin_addr.s_addr).m_machine = machine;
        }
        const uint8_t type = packet[sizeof(kLinkMagic)];
        const size_t count = static_cast<size_t>(received) - kLinkHeaderSize;
        if (type != kData) {
            HandleLinkProbe(socket, type, packet + kLinkHeaderSize, count, *from);
            continue;
        }
        std::memcpy(data, packet + kLinkHeaderSize, std::min(count, static_cast<size_t>(size)));
        return static_cast<int>(std::min(count, static_cast<size_t>(size)));
    }
    errno = EWOULDBLOCK;
    return -1;
}

uint32_t ConsoleNetwork_GetOwnAddress(XNADDR* address) {
    enum : uint32_t { kEthernet = 0x02, kDhcp = 0x08, kGateway = 0x20, kDns = 0x40, kOnline = 0x80 };
    constexpr uint16_t kOnlinePort = 3074;

    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    std::memset(address, 0, sizeof(*address));
    address->ina = GetLocalIpLocked();
    if (address->ina == 0 && !state.m_isOpen) {
        return XNET_GET_XNADDR_NONE;
    }
    std::memcpy(address->abEnet, state.m_machine.data(), state.m_machine.size());
    if (!state.m_isOpen) {
        return kEthernet | kDhcp | kGateway | kDns;
    }
    address->inaOnline = state.m_access.m_address;
    address->wPortOnline = htons(kOnlinePort);
    return kEthernet | kDhcp | kGateway | kDns | kOnline;
}

bool ConsoleNetwork_FindIp(const XNADDR* console, const XNKID* session, uint32_t* ip) {
    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    const bool isLive = session != nullptr && session->ab[0] == kLiveSessionKind;
    // The server says where another console is. It must not lead the game to a computer of the local network.
    *ip = isLive ? (state.m_isOpen && IsRelayed(console->inaOnline) ? console->inaOnline : 0) : console->ina;
    if (*ip == 0) {
        return false;
    }
    Known& known = FindKnownLocked(*ip);
    std::memcpy(known.m_machine.data(), console->abEnet, known.m_machine.size());
    return true;
}

bool ConsoleNetwork_FindConsole(uint32_t ip, XNADDR* console) {
    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    std::memset(console, 0, sizeof(*console));
    const auto known = state.m_consoles.find(ip);
    if (known == state.m_consoles.end()) {
        return false;
    }
    (IsRelayed(ip) ? console->inaOnline : console->ina) = ip;
    std::memcpy(console->abEnet, known->second.m_machine.data(), sizeof(console->abEnet));
    return true;
}
