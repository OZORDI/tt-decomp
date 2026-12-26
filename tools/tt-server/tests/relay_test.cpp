// Three consoles behind one relay: who may send what to whom.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <vector>

#include "check.h"
#include "relay.h"

using namespace ttserver;

namespace {

using Bytes = std::vector<std::uint8_t>;

Bytes Join(std::initializer_list<Bytes> parts) {
  Bytes all;
  for (const Bytes& part : parts) all.insert(all.end(), part.begin(), part.end());
  return all;
}

Bytes FromAddress(std::uint32_t value) {
  return {std::uint8_t(value >> 24), std::uint8_t(value >> 16), std::uint8_t(value >> 8), std::uint8_t(value)};
}

class Console {
 public:
  Console(Relay& relay, std::uint32_t address, std::uint8_t machine)
      : address_(address), credentials_(relay.Open(address, {machine, 0, 0, 0, 0, machine})) {
    socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in name{};
    name.sin_family = AF_INET;
    name.sin_port = htons(relay.port());
    name.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    CHECK(::connect(socket_, reinterpret_cast<const sockaddr*>(&name), sizeof(name)) == 0);
    const timeval patience{0, 300000};
    ::setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
  }
  ~Console() { ::close(socket_); }

  Bytes tag() const { return {credentials_.tag.begin(), credentials_.tag.end()}; }
  Bytes key() const { return {credentials_.key.begin(), credentials_.key.end()}; }
  std::uint32_t address() const { return address_; }

  void Send(std::uint8_t type, const Bytes& body) const {
    const Bytes packet = Join({{'T', 'T', 'R', '1', type, 0, 0, 0}, tag(), body});
    CHECK(::send(socket_, packet.data(), packet.size(), 0) == static_cast<ssize_t>(packet.size()));
  }
  Bytes Receive() const {
    Bytes packet(2048);
    const ssize_t size = ::recv(socket_, packet.data(), packet.size(), 0);
    packet.resize(size > 0 ? static_cast<std::size_t>(size) : 0);
    return packet;
  }
  void Greet() const {
    Send(1, key());
    CHECK(Receive() == Join({{'T', 'T', 'R', '1', 2, 0, 0, 0}, tag()}));
  }

 private:
  std::uint32_t address_;
  Relay::Credentials credentials_;
  int socket_ = -1;
};

}  // namespace

int main() {
  Relay relay;
  std::string error;
  CHECK(relay.Start("127.0.0.1", 0, &error));
  CHECK(relay.port() != 0);
  const Console anna(relay, 0xF0000001, 1), ben(relay, 0xF0000002, 2), carl(relay, 0xF0000003, 3);

  anna.Send(1, Bytes(16));            // a wrong key
  CHECK(anna.Receive().empty());
  anna.Greet();
  ben.Greet();
  carl.Greet();
  anna.Greet();                       // again, as every few seconds

  const Bytes ports = {0x03, 0xE8, 0x03, 0xE9};
  const auto data_to = [&](const Console& to) { return Join({FromAddress(to.address()), ports, {'h', 'i'}}); };
  anna.Send(3, data_to(ben));         // not in a session yet
  CHECK(ben.Receive().empty());

  constexpr std::uint64_t kSession = 0xAE00000000000005;
  relay.SetSession(kSession, {anna.address(), ben.address()}, anna.address());
  anna.Send(3, data_to(ben));
  CHECK(ben.Receive() == Join({{'T', 'T', 'R', '1', 3, 0, 0, 0}, ben.tag(), FromAddress(anna.address()), ports,
                               {1, 0, 0, 0, 0, 1, 0, 0}, {'h', 'i'}}));
  carl.Send(3, data_to(ben));         // a stranger
  CHECK(ben.Receive().empty());

  const Bytes session = {0xAE, 0, 0, 0, 0, 0, 0, 5};
  carl.Send(4, Join({FromAddress(anna.address()), session, {9}}));      // but he may ask how far it is
  CHECK(anna.Receive() == Join({{'T', 'T', 'R', '1', 4, 0, 0, 0}, anna.tag(), FromAddress(carl.address()), session, {9}}));
  anna.Send(5, Join({FromAddress(carl.address()), session, {9}}));
  CHECK(carl.Receive().size() == 29);
  carl.Send(4, Join({FromAddress(ben.address()), session, {9}}));       // Ben is not the host
  CHECK(ben.Receive().empty());

  relay.SetSession(kSession, {}, 0);
  anna.Send(3, data_to(ben));
  CHECK(ben.Receive().empty());
  relay.Close(anna.address());
  anna.Send(1, anna.key());
  CHECK(anna.Receive().empty());
  CHECK(relay.statistics().forwarded == 3);
  CHECK(relay.GetSilence(ben.address()) < std::chrono::seconds(10));
  CHECK(relay.GetSilence(anna.address()) == Relay::Clock::duration::max());

  relay.SetSession(kSession, {ben.address(), carl.address()}, ben.address());
  for (int i = 0; i < 3000; ++i) ben.Send(3, data_to(carl));            // far more than a match needs
  CHECK(relay.statistics().forwarded < 1500);
  std::cout << "relay: ok\n";
}
