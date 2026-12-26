// Carries the UDP packets of the games between the players, on one port. Nobody has to open a port
// at home and nobody learns the address of another player.
//
// All packets start with "TTR1", their type and three zero bytes. Numbers are big-endian. `tag` is
// eight bytes that only the server and this console know; the token request hands it out with `key`.
//
//   type             from the console                                to the console
//   1 hello          tag, key[16]
//   2 welcome                                                        tag
//   3 data           tag, to[4], port from, port to, payload         tag, from[4], port from, port to, machine[6], 0 0, payload
//   4 probe          tag, to[4], session[8], payload                 tag, from[4], session[8], payload
//   5 probe answer   tag, to[4], session[8], payload                 tag, from[4], session[8], payload
//
// `to` and `from` are the made-up addresses of the consoles, from 240.0.0.0 up. A console may send data to those
// that are in a session with it, and probes to the host of any session whose id it knows.
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>

#include "http_runtime.h"

namespace ttserver {

class Relay {
 public:
  using Clock = std::chrono::steady_clock;
  using Machine = std::array<std::uint8_t, 6>;
  static constexpr std::size_t kTagSize = 8;
  static constexpr std::size_t kKeySize = 16;
  static constexpr std::size_t kMaximumPayload = 1400;

  struct Credentials {
    std::array<std::uint8_t, kTagSize> tag{};
    std::array<std::uint8_t, kKeySize> key{};
  };
  struct Statistics {
    std::uint64_t forwarded = 0;
    std::uint64_t refused = 0;
  };

  Relay() = default;
  ~Relay() { Stop(); }
  Relay(const Relay&) = delete;
  Relay& operator=(const Relay&) = delete;

  // `address` is numeric. Port 0 takes a free one, see port().
  bool Start(const std::string& address, std::uint16_t port, std::string* error);
  void Stop();
  std::uint16_t port() const { return port_; }

  // A console with this address may say hello from now on.
  Credentials Open(std::uint32_t address, const Machine& machine);
  void Close(std::uint32_t address);
  // The consoles in a session; an empty set ends it. `host` is 0 if nobody answers probes.
  void SetSession(std::uint64_t session, const std::set<std::uint32_t>& consoles, std::uint32_t host);

  // How long ago the console last sent something. Clock::duration::max() for never.
  Clock::duration GetSilence(std::uint32_t address) const;
  Statistics statistics() const;

 private:
  // A console may send this much: a match needs about 60 small packets per second and voices.
  static constexpr double kPacketsPerSecond = 500.0;
  static constexpr double kBytesPerSecond = 262144.0;

  struct Endpoint {
    std::uint32_t ip = 0;       // in network order, as the next one
    std::uint16_t port = 0;
    bool operator==(const Endpoint&) const = default;
  };
  struct Route {
    Credentials credentials;
    Machine machine{};
    Endpoint endpoint;          // empty until the first hello
    Clock::time_point last_heard{};
    Clock::time_point refilled{};
    double packets = kPacketsPerSecond;
    double bytes = kBytesPerSecond;
    std::set<std::uint64_t> sessions;
  };
  struct Session {
    std::set<std::uint32_t> consoles;
    std::uint32_t host = 0;
  };

  void Main();
  void Handle(const Endpoint& from, std::uint8_t* packet, std::size_t size);
  void Send(const Endpoint& to, const std::uint8_t* packet, std::size_t size) const;
  static std::uint64_t GetKey(const Endpoint& endpoint) {
    return std::uint64_t{endpoint.ip} << 16 | endpoint.port;
  }
  bool TakeAllowanceLocked(Route& route, std::size_t size);

  http::Socket socket_ = http::kInvalidSocket;
  std::uint16_t port_ = 0;
  std::atomic<bool> is_stopping_{false};
  std::thread thread_;
  mutable std::mutex mutex_;    // for everything below
  std::unordered_map<std::uint32_t, Route> routes_;
  std::unordered_map<std::uint64_t, std::uint32_t> by_endpoint_;
  std::map<std::uint64_t, Session> sessions_;
  Statistics statistics_;
};

}  // namespace ttserver
