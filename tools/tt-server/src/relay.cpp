#include "relay.h"

#include <algorithm>
#include <cstring>
#include <optional>
#include <vector>

#if defined(_WIN32)
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include "encoding.h"

namespace ttserver {
namespace {

enum PacketType : std::uint8_t { kHello = 1, kWelcome = 2, kData = 3, kProbe = 4, kProbeAnswer = 5 };

constexpr char kMagic[4] = {'T', 'T', 'R', '1'};
constexpr std::size_t kHeaderSize = 8;
constexpr std::size_t kTagEnd = kHeaderSize + Relay::kTagSize;
constexpr std::size_t kAddressEnd = kTagEnd + 4;
constexpr std::size_t kPortsEnd = kAddressEnd + 4;              // of data
constexpr std::size_t kMachineEnd = kPortsEnd + 8;              // of data to a console
constexpr std::size_t kSessionEnd = kAddressEnd + 8;            // of probes

std::uint32_t ReadU32(const std::uint8_t* p) {
  return std::uint32_t{p[0]} << 24 | std::uint32_t{p[1]} << 16 | std::uint32_t{p[2]} << 8 | p[3];
}

void WriteU32(std::uint8_t* p, std::uint32_t value) {
  for (int i = 3; i >= 0; --i, value >>= 8) p[i] = static_cast<std::uint8_t>(value);
}

std::uint64_t ReadU64(const std::uint8_t* p) {
  return std::uint64_t{ReadU32(p)} << 32 | ReadU32(p + 4);
}

}  // namespace

bool Relay::Start(const std::string& address, std::uint16_t port, std::string* error) {
  sockaddr_in name{};
  name.sin_family = AF_INET;
  name.sin_port = htons(port);
  if (inet_pton(AF_INET, address.c_str(), &name.sin_addr) != 1) {
    *error = "not an IPv4 address: " + address;
    return false;
  }
  socket_ = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (socket_ == http::kInvalidSocket ||
      ::bind(socket_, reinterpret_cast<const sockaddr*>(&name), sizeof(name)) != 0) {
    *error = "UDP port " + std::to_string(port) + " cannot be used";
    Stop();
    return false;
  }
#if defined(_WIN32)
  int size = sizeof(name);
#else
  socklen_t size = sizeof(name);
#endif
  ::getsockname(socket_, reinterpret_cast<sockaddr*>(&name), &size);
  port_ = ntohs(name.sin_port);
  const int buffer_size = 1 << 20;
  ::setsockopt(socket_, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buffer_size),
               sizeof(buffer_size));
  is_stopping_ = false;
  thread_ = std::thread(&Relay::Main, this);
  return true;
}

void Relay::Stop() {
  is_stopping_ = true;
  if (thread_.joinable()) thread_.join();
  if (socket_ != http::kInvalidSocket) http::CloseSocket(socket_);
  socket_ = http::kInvalidSocket;
}

Relay::Credentials Relay::Open(std::uint32_t address, const Machine& machine) {
  Credentials credentials;
  FillRandom(credentials.tag.data(), credentials.tag.size());
  FillRandom(credentials.key.data(), credentials.key.size());
  const std::lock_guard lock(mutex_);
  Route& route = routes_[address];
  if (route.endpoint.port != 0) by_endpoint_.erase(GetKey(route.endpoint));
  route.credentials = credentials;
  route.machine = machine;
  route.endpoint = {};
  route.last_heard = {};
  route.refilled = Clock::now();
  return credentials;
}

void Relay::Close(std::uint32_t address) {
  const std::lock_guard lock(mutex_);
  const auto route = routes_.find(address);
  if (route == routes_.end()) return;
  if (route->second.endpoint.port != 0) by_endpoint_.erase(GetKey(route->second.endpoint));
  routes_.erase(route);
}

void Relay::SetSession(std::uint64_t session, const std::set<std::uint32_t>& consoles,
                       std::uint32_t host) {
  const std::lock_guard lock(mutex_);
  Session& stored = sessions_[session];
  for (const std::uint32_t address : stored.consoles) {
    if (const auto route = routes_.find(address); route != routes_.end()) {
      route->second.sessions.erase(session);
    }
  }
  for (const std::uint32_t address : consoles) {
    if (const auto route = routes_.find(address); route != routes_.end()) {
      route->second.sessions.insert(session);
    }
  }
  stored = {consoles, host};
  if (consoles.empty()) sessions_.erase(session);
}

Relay::Clock::duration Relay::GetSilence(std::uint32_t address) const {
  const std::lock_guard lock(mutex_);
  const auto route = routes_.find(address);
  if (route == routes_.end() || route->second.last_heard == Clock::time_point{}) {
    return Clock::duration::max();
  }
  return Clock::now() - route->second.last_heard;
}

Relay::Statistics Relay::statistics() const {
  const std::lock_guard lock(mutex_);
  return statistics_;
}

void Relay::Main() {
  std::vector<std::uint8_t> packet(2048);
  while (!is_stopping_) {
    if (http::WaitReadable(socket_, std::chrono::milliseconds(200)) != http::WaitResult::kReady) {
      continue;
    }
    sockaddr_in name{};
#if defined(_WIN32)
    int name_size = sizeof(name);
#else
    socklen_t name_size = sizeof(name);
#endif
    const auto size =
        ::recvfrom(socket_, reinterpret_cast<char*>(packet.data()), packet.size(), 0,
                   reinterpret_cast<sockaddr*>(&name), &name_size);
    if (size > 0) {
      Handle({static_cast<std::uint32_t>(name.sin_addr.s_addr), name.sin_port}, packet.data(),
             static_cast<std::size_t>(size));
    }
  }
}

bool Relay::TakeAllowanceLocked(Route& route, std::size_t size) {
  const auto now = Clock::now();
  const double seconds = std::chrono::duration<double>(now - route.refilled).count();
  route.refilled = now;
  route.packets = std::min(kPacketsPerSecond, route.packets + seconds * kPacketsPerSecond);
  route.bytes = std::min(kBytesPerSecond, route.bytes + seconds * kBytesPerSecond);
  if (route.packets < 1.0 || route.bytes < static_cast<double>(size)) return false;
  route.packets -= 1.0;
  route.bytes -= static_cast<double>(size);
  return true;
}

void Relay::Handle(const Endpoint& from, std::uint8_t* packet, std::size_t size) {
  if (size < kTagEnd || std::memcmp(packet, kMagic, sizeof(kMagic)) != 0) return;
  const std::uint8_t type = packet[4];
  const std::string_view tag(reinterpret_cast<const char*>(packet) + kHeaderSize, kTagSize);
  const auto is_tag_of = [tag](const Route& route) {
    return IsEqualInConstantTime(
        tag, {reinterpret_cast<const char*>(route.credentials.tag.data()), kTagSize});
  };

  if (type == kHello) {
    if (size != kTagEnd + kKeySize) return;
    const std::string_view key(reinterpret_cast<const char*>(packet) + kTagEnd, kKeySize);
    {
      const std::lock_guard lock(mutex_);
      const auto found = std::find_if(routes_.begin(), routes_.end(), [&](const auto& item) {
        return is_tag_of(item.second) &&
               IsEqualInConstantTime(
                   key, {reinterpret_cast<const char*>(item.second.credentials.key.data()), kKeySize});
      });
      if (found == routes_.end()) {
        ++statistics_.refused;
        return;
      }
      Route& route = found->second;
      if (!(route.endpoint == from)) {      // the first one, or the router at home has chosen another port
        if (route.endpoint.port != 0) by_endpoint_.erase(GetKey(route.endpoint));
        if (const auto old = by_endpoint_.find(GetKey(from)); old != by_endpoint_.end()) {
          if (const auto owner = routes_.find(old->second); owner != routes_.end()) {
            owner->second.endpoint = {};
          }
        }
        route.endpoint = from;
        by_endpoint_[GetKey(from)] = found->first;
      }
      route.last_heard = Clock::now();
    }
    packet[4] = kWelcome;
    Send(from, packet, kTagEnd);
    return;
  }

  std::optional<Endpoint> target;
  std::vector<std::uint8_t> forwarded;
  {
    const std::lock_guard lock(mutex_);
    const auto sender = by_endpoint_.find(GetKey(from));
    const auto source = sender != by_endpoint_.end() ? routes_.find(sender->second) : routes_.end();
    if (source == routes_.end() || !is_tag_of(source->second) || size < kPortsEnd ||
        !TakeAllowanceLocked(source->second, size)) {
      ++statistics_.refused;
      return;
    }
    source->second.last_heard = Clock::now();
    const std::uint32_t to = ReadU32(packet + kTagEnd);
    const auto destination = routes_.find(to);
    if (destination == routes_.end() || destination->second.endpoint.port == 0) return;

    const auto share_session = [&] {
      return std::any_of(source->second.sessions.begin(), source->second.sessions.end(),
                         [&](std::uint64_t id) { return destination->second.sessions.contains(id); });
    };
    if (type == kData) {
      if (size > kPortsEnd + kMaximumPayload || !share_session()) {
        ++statistics_.refused;
        return;
      }
      forwarded.resize(size - kPortsEnd + kMachineEnd);
      std::memcpy(forwarded.data() + kAddressEnd, packet + kAddressEnd, kPortsEnd - kAddressEnd);
      std::memcpy(forwarded.data() + kPortsEnd, source->second.machine.data(),
                  source->second.machine.size());
      std::memcpy(forwarded.data() + kMachineEnd, packet + kPortsEnd, size - kPortsEnd);
    } else if ((type == kProbe || type == kProbeAnswer) && size >= kSessionEnd &&
               size <= kSessionEnd + kMaximumPayload) {
      const auto session = sessions_.find(ReadU64(packet + kAddressEnd));
      const std::uint32_t host = type == kProbe ? to : source->first;
      if (session == sessions_.end() || session->second.host != host) {
        ++statistics_.refused;
        return;
      }
      forwarded.assign(packet, packet + size);
    } else {
      ++statistics_.refused;
      return;
    }
    std::memcpy(forwarded.data(), packet, kHeaderSize);
    std::memcpy(forwarded.data() + kHeaderSize, destination->second.credentials.tag.data(), kTagSize);
    WriteU32(forwarded.data() + kTagEnd, source->first);
    target = destination->second.endpoint;
    ++statistics_.forwarded;
  }
  Send(*target, forwarded.data(), forwarded.size());
}

void Relay::Send(const Endpoint& to, const std::uint8_t* packet, std::size_t size) const {
  sockaddr_in name{};
  name.sin_family = AF_INET;
  name.sin_addr.s_addr = to.ip;
  name.sin_port = to.port;
  (void)::sendto(socket_, reinterpret_cast<const char*>(packet), size, 0,
                 reinterpret_cast<const sockaddr*>(&name), sizeof(name));
}

}  // namespace ttserver
