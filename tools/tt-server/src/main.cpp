// tt-server: the online services of the game, for anybody to run at home or on a server.
#include <charconv>
#include <csignal>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>

#if defined(_WIN32)
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#include <openssl/err.h>
#include <openssl/ssl.h>

#include "deferred_responses.h"
#include "embedded_files.h"
#include "encoding.h"
#include "http_runtime.h"
#include "persistent_state.h"
#include "relay.h"
#include "service.h"
#include "title.h"

namespace {

using namespace ttserver;
using json = nlohmann::json;

constexpr std::int64_t kLongestWait = 30000;      // of a request for events, in ms

volatile std::sig_atomic_t g_is_stopping = 0;

struct Options {
  std::string listen_address = "0.0.0.0";
  std::uint16_t port = 3074;                      // that of Xbox Live
  std::optional<std::uint16_t> relay_port;        // the same number if there is none
  std::filesystem::path data_directory = "tt-server-data";
  std::string certificate;
  std::string private_key;
  std::string title_file;
  std::string reset_password;
  bool is_behind_proxy = false;
  ServiceOptions service;
};

constexpr const char* kHelp =
    "tt-server [options]\n"
    "  --listen ADDRESS         IPv4 address to listen on (0.0.0.0: all)\n"
    "  --port NUMBER            TCP port of the service and UDP port of the relay (3074)\n"
    "  --relay-port NUMBER      another UDP port for the relay\n"
    "  --data-dir DIRECTORY     where accounts and results are kept (tt-server-data)\n"
    "  --name TEXT              what players see as the name of the server\n"
    "  --closed                 nobody can make a new account\n"
    "  --signup-code TEXT       new players need this code\n"
    "  --tls-cert FILE          certificate chain (PEM), together with --tls-key: HTTPS\n"
    "  --tls-key FILE           its private key\n"
    "  --behind-proxy           another server on this computer does HTTPS; use its X-Forwarded-For\n"
    "  --title FILE             data of another title than Table Tennis\n"
    "  --reset-password PLAYER  give a player a new password, print it and end\n"
    "  --help\n";

const char* GetStatusText(int status) {
  switch (status) {
    case 200: return "OK";
    case 201: return "Created";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 408: return "Request Timeout";
    case 409: return "Conflict";
    case 410: return "Gone";
    case 413: return "Content Too Large";
    case 429: return "Too Many Requests";
    case 500: return "Internal Server Error";
    default: return status < 400 ? "OK" : "Error";
  }
}

std::string EncodeResponse(const Response& response) {
  const bool is_file = !response.content_type.empty();
  const std::string body =
      is_file ? response.text : response.body.dump(-1, ' ', false, json::error_handler_t::replace);
  std::ostringstream stream;
  stream << "HTTP/1.1 " << response.status << ' ' << GetStatusText(response.status) << "\r\n"
         << "Content-Type: " << (is_file ? response.content_type : "application/json") << "\r\n"
         << "Content-Length: " << body.size() << "\r\n"
         << "Cache-Control: " << (is_file ? "no-cache" : "no-store") << "\r\n"
         << "X-Content-Type-Options: nosniff\r\n"
         << "Referrer-Policy: no-referrer\r\n"
         << "Content-Security-Policy: default-src 'self'; img-src 'self' data:; "
            "frame-ancestors 'none'; base-uri 'none'; form-action 'none'\r\n"
         << "Connection: close\r\n\r\n"
         << body;
  return stream.str();
}

std::optional<Response> GetFile(const http::Request& request) {
  if (request.method != "GET") return std::nullopt;
  const std::string name = request.path == "/" ? "/index.html" : request.path;
  for (const EmbeddedFile& file : kWebFiles) {
    if (name.substr(1) == file.name) {
      return Response{.text = std::string(file.text), .content_type = std::string(file.type)};
    }
  }
  return std::nullopt;
}

std::string GetPeerAddress(http::Socket socket) {
  sockaddr_in peer{};
#if defined(_WIN32)
  int length = sizeof(peer);
#else
  socklen_t length = sizeof(peer);
#endif
  char text[INET_ADDRSTRLEN]{};
  if (::getpeername(socket, reinterpret_cast<sockaddr*>(&peer), &length) != 0 ||
      peer.sin_family != AF_INET || inet_ntop(AF_INET, &peer.sin_addr, text, sizeof(text)) == nullptr) {
    return {};
  }
  return text;
}

// The proxy adds the address it sees at the end; what is before it comes from the client.
std::string GetForwardedAddress(const http::Request& request) {
  const auto header = request.headers.find("x-forwarded-for");
  if (header == request.headers.end()) return request.remote_address;
  const std::string& list = header->second;
  const std::size_t comma = list.rfind(',');
  const std::size_t start = list.find_first_not_of(' ', comma == std::string::npos ? 0 : comma + 1);
  return start == std::string::npos ? request.remote_address : list.substr(start);
}

bool HasNoEvents(const Response& response) {
  return response.status == 200 && response.body.contains("events") && response.body.at("events").empty();
}

void HandleClient(http::Connection& connection, Service& service, http::DeferredResponses& waiting,
                  bool is_behind_proxy) {
  if (!connection.Handshake()) return;
  const http::ReadResult result = http::ReadRequest(connection);
  if (!result) {
    if (result.error_status != 0) {
      http::SendAll(connection, EncodeResponse(Fail(result.error_status, result.error_code,
                                                    result.error_message)));
    }
    connection.Shutdown(std::chrono::milliseconds::zero());
    return;
  }
  http::Request request = *result.request;
  request.remote_address = GetPeerAddress(connection.socket());
  if (is_behind_proxy) request.remote_address = GetForwardedAddress(request);

  auto file = GetFile(request);
  Response response = file ? std::move(*file) : service.Handle(request);
  if (request.path == "/api/v1/events" && HasNoEvents(response) && request.query.contains("wait_ms")) {
    const std::int64_t wait = std::clamp<std::int64_t>(
        ParseDecimal(request.query.at("wait_ms")).value_or(0), 0, kLongestWait);
    const std::string owner = service.GetOwner(request);
    if (wait > 0 && !owner.empty()) {
      const auto admission = waiting.Submit(
          connection, owner, RandomHex(8), std::chrono::milliseconds(wait),
          [request, &service, seen = std::uint64_t{0},
           is_first = true](bool is_expired) mutable -> std::optional<std::string> {
            const std::uint64_t generation = service.event_generation();
            if (!is_expired && !is_first && generation == seen) return std::nullopt;
            is_first = false;
            seen = generation;
            const Response polled = service.Handle(request);
            if (!is_expired && HasNoEvents(polled)) return std::nullopt;
            return EncodeResponse(polled);
          });
      if (admission == http::DeferredResponses::Admission::kAccepted) return;
      response = Fail(429, "too_many_requests", "too many requests wait for events");
    }
  }
  http::SendAll(connection, EncodeResponse(response));
  connection.Shutdown(std::chrono::milliseconds::zero());
}

std::optional<std::uint16_t> ParsePort(std::string_view text) {
  std::uint16_t port = 0;
  const auto end = text.data() + text.size();
  const auto parsed = std::from_chars(text.data(), end, port);
  if (parsed.ec != std::errc{} || parsed.ptr != end || port == 0) return std::nullopt;
  return port;
}

int Complain(std::string_view text) {
  std::cerr << "tt-server: " << text << '\n';
  return 2;
}

// Nothing: go on. Else the exit code.
std::optional<int> ReadOptions(int argc, char** argv, Options& options) {
  for (int i = 1; i < argc; ++i) {
    const std::string_view name = argv[i];
    if (name == "--help") {
      std::cout << kHelp;
      return 0;
    }
    if (name == "--closed") {
      options.service.is_signup_open = false;
      continue;
    }
    if (name == "--behind-proxy") {
      options.is_behind_proxy = true;
      continue;
    }
    if (i + 1 >= argc) return Complain("unknown or incomplete option: " + std::string(name));
    const std::string value = argv[++i];
    if (name == "--listen") {
      options.listen_address = value;
    } else if (name == "--port" || name == "--relay-port") {
      const auto port = ParsePort(value);
      if (!port) return Complain("a port is a number from 1 to 65535");
      if (name == "--port") options.port = *port;
      else options.relay_port = *port;
    } else if (name == "--data-dir") {
      options.data_directory = value;
    } else if (name == "--name") {
      options.service.server_name = value;
    } else if (name == "--signup-code") {
      options.service.signup_code = value;
    } else if (name == "--tls-cert") {
      options.certificate = value;
    } else if (name == "--tls-key") {
      options.private_key = value;
    } else if (name == "--title") {
      options.title_file = value;
    } else if (name == "--reset-password") {
      options.reset_password = value;
    } else {
      return Complain("unknown option: " + std::string(name));
    }
  }
  if (options.certificate.empty() != options.private_key.empty()) {
    return Complain("--tls-cert and --tls-key belong together");
  }
  return std::nullopt;
}

using TlsContext = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;

TlsContext MakeTlsContext(const Options& options) {
  TlsContext context(SSL_CTX_new(TLS_server_method()), &SSL_CTX_free);
  if (!context || SSL_CTX_set_min_proto_version(context.get(), TLS1_2_VERSION) != 1 ||
      SSL_CTX_use_certificate_chain_file(context.get(), options.certificate.c_str()) != 1 ||
      SSL_CTX_use_PrivateKey_file(context.get(), options.private_key.c_str(), SSL_FILETYPE_PEM) != 1 ||
      SSL_CTX_check_private_key(context.get()) != 1) {
    ERR_clear_error();
    context.reset();
    return context;
  }
  SSL_CTX_set_options(context.get(), SSL_OP_NO_COMPRESSION | SSL_OP_NO_RENEGOTIATION);
  SSL_CTX_set_mode(context.get(), SSL_MODE_RELEASE_BUFFERS);
  return context;
}

http::Socket Listen(const std::string& address, std::uint16_t port) {
  const http::Socket server = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (server == http::kInvalidSocket) return server;
  const int reuse = 1;
  ::setsockopt(server, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
  sockaddr_in name{};
  name.sin_family = AF_INET;
  name.sin_port = htons(port);
  if (inet_pton(AF_INET, address.c_str(), &name.sin_addr) != 1 ||
      ::bind(server, reinterpret_cast<const sockaddr*>(&name), sizeof(name)) != 0 ||
      ::listen(server, http::kDefaultListenBacklog) != 0) {
    http::CloseSocket(server);
    return http::kInvalidSocket;
  }
  return server;
}

int Run(const Options& options) {
  std::string title_text(kDefaultTitle);
  if (!options.title_file.empty()) {
    std::ifstream file(options.title_file);
    std::ostringstream text;
    if (!(text << file.rdbuf())) return Complain("cannot read " + options.title_file);
    title_text = text.str();
  }
  const Title title = Title::Parse(json::parse(title_text));

  TlsContext tls(nullptr, &SSL_CTX_free);
  if (!options.certificate.empty() && !(tls = MakeTlsContext(options))) {
    return Complain("the certificate or its private key cannot be used");
  }
  PersistentState state({.data_directory = options.data_directory});
  if (!state.Open()) return Complain("cannot use the data directory: " + state.error_detail());

  Relay relay;
  Service service(title, relay, &state, options.service);
  std::string error;
  if (!service.Load(&error)) return Complain("cannot understand the stored state: " + error);
  if (!options.reset_password.empty()) {
    const std::string password = service.ResetPassword(options.reset_password);
    if (password.empty()) return Complain("there is no such player");
    std::cout << "New password: " << password << '\n';
    return 0;
  }

  const http::Socket server = Listen(options.listen_address, options.port);
  if (server == http::kInvalidSocket) {
    return Complain("cannot listen on " + options.listen_address + ':' + std::to_string(options.port));
  }
  if (!relay.Start(options.listen_address, options.relay_port.value_or(options.port), &error)) {
    http::CloseSocket(server);
    return Complain(error);
  }
  service.Start();
  http::DeferredResponses waiting;
  http::WorkerPool workers(
      http::kDefaultWorkerThreads, http::kDefaultQueuedConnections,
      [&](http::Connection& connection) {
        HandleClient(connection, service, waiting, options.is_behind_proxy);
      },
      tls.get());
  if (!waiting.Start() || !workers.Start()) {
    http::CloseSocket(server);
    return Complain("cannot start its threads");
  }
  std::cout << "tt-server: " << title.name << " is online at " << (tls ? "https" : "http") << "://"
            << options.listen_address << ':' << options.port << ", relay at UDP port " << relay.port()
            << std::endl;
  const bool is_local = options.listen_address.starts_with("127.");
  if (!tls && !options.is_behind_proxy && !is_local) {
    std::cout << "tt-server: without a certificate, passwords cross the network unencrypted. That is for "
                 "a network at home; see README.md for one on the internet."
              << std::endl;
  }

  while (!g_is_stopping) {
    const auto readiness = http::WaitReadable(server, http::kAcceptPollInterval);
    if (readiness == http::WaitResult::kError) break;
    if (readiness != http::WaitResult::kReady) continue;
    const http::Socket client = ::accept(server, nullptr, nullptr);
    if (client != http::kInvalidSocket && !workers.Enqueue(client)) http::CloseSocket(client);
  }
  http::CloseSocket(server);
  workers.Shutdown();
  waiting.Shutdown();
  relay.Stop();
  service.Stop();
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  Options options;
  if (const auto exit_code = ReadOptions(argc, argv, options)) return *exit_code;
  const auto stop = [](int) { g_is_stopping = 1; };
  std::signal(SIGINT, stop);
  std::signal(SIGTERM, stop);
#if defined(_WIN32)
  WSADATA data{};
  if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return Complain("there is no network");
#else
  std::signal(SIGPIPE, SIG_IGN);
#endif
  int exit_code = 1;
  try {
    exit_code = Run(options);
  } catch (const std::exception& exception) {
    Complain(exception.what());
  }
#if defined(_WIN32)
  WSACleanup();
#endif
  return exit_code;
}
