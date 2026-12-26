#include "service.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iostream>
#include <stdexcept>

#include "encoding.h"

namespace ttserver {
namespace {

using json = nlohmann::json;

constexpr std::int64_t kRefreshLifetime = 90 * 86400;       // seconds since it was last used
constexpr std::chrono::seconds kAccessLifetime{3600};
constexpr std::chrono::seconds kPageCodeLifetime{120};
constexpr std::chrono::seconds kSweepInterval{1};
constexpr std::size_t kLongestRun = 32;
constexpr std::chrono::seconds kSleepGap{10};               // the computer has slept
constexpr std::int64_t kInviteLifetime = 86400;
constexpr double kSecondsPerSignIn = 6.0;
constexpr std::size_t kLongestGamertag = 15;
constexpr std::size_t kShortestPassword = 8;
constexpr std::size_t kLongestPassword = 256;
constexpr std::uint64_t kAccountKind = 0x0009000000000000;  // the ids of Xbox Live accounts start so
constexpr std::uint32_t kFirstAddress = 0xF0000000;         // 240.0.0.0, which nobody uses

std::string GetText(const json& body, const char* name) {
  const auto value = body.find(name);
  return value != body.end() && value->is_string() ? value->get<std::string>() : std::string();
}

// Letters, digits and single spaces, and a letter first: what the fonts of the game have.
bool IsGamertag(std::string_view text) {
  if (text.empty() || text.size() > kLongestGamertag || text.back() == ' ') return false;
  const auto is_letter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); };
  if (!is_letter(text.front())) return false;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const bool is_digit = text[i] >= '0' && text[i] <= '9';
    const bool is_space = text[i] == ' ' && text[i - 1] != ' ';
    if (!is_letter(text[i]) && !is_digit && !is_space) return false;
  }
  return true;
}

std::vector<std::string> SplitPath(std::string_view path) {
  std::vector<std::string> parts;
  while (!path.empty()) {
    const std::size_t slash = path.find('/');
    if (slash != 0) parts.emplace_back(path.substr(0, slash));
    if (slash == std::string_view::npos) break;
    path.remove_prefix(slash + 1);
  }
  return parts;
}

std::string GetBearerToken(const http::Request& request) {
  constexpr std::string_view kScheme = "Bearer ";
  const auto header = request.headers.find("authorization");
  if (header == request.headers.end() || !header->second.starts_with(kScheme)) return {};
  return header->second.substr(kScheme.size());
}

}  // namespace

std::int64_t GetUnixTime() { return static_cast<std::int64_t>(std::time(nullptr)); }

Response Fail(int status, std::string_view code, std::string_view message) {
  return {.status = status, .body = {{"error", code}, {"message", message}}};
}

std::map<std::uint32_t, std::uint32_t> ReadContexts(const json& body) {
  std::map<std::uint32_t, std::uint32_t> contexts;
  const auto list = body.find("contexts");
  if (list == body.end()) return contexts;
  for (const auto& [id, value] : list->items()) {
    if (const auto number = ParseHex64(id); number && contexts.size() < 64) {
      contexts[static_cast<std::uint32_t>(*number)] = value.get<std::uint32_t>();
    }
  }
  return contexts;
}

std::map<std::uint32_t, std::int64_t> ReadProperties(const json& values) {
  std::map<std::uint32_t, std::int64_t> properties;
  for (const auto& [id, value] : values.items()) {
    if (const auto number = ParseHex64(id); number && properties.size() < 64) {
      properties[static_cast<std::uint32_t>(*number)] = value.get<std::int64_t>();
    }
  }
  return properties;
}

std::string FormatAddress(std::uint32_t address) {
  return std::to_string(address >> 24) + '.' + std::to_string(address >> 16 & 255) + '.' +
         std::to_string(address >> 8 & 255) + '.' + std::to_string(address & 255);
}

// ---------------------------------------------------------------------------------------------
// Life
// ---------------------------------------------------------------------------------------------

Service::Service(const Title& title, Relay& relay, PersistentState* state, ServiceOptions options)
    : title_(title), relay_(relay), state_(state), options_(std::move(options)),
      leaderboards_(title), last_sweep_(Clock::now()) {}

Service::~Service() { Stop(); }

void Service::Start() {
  const std::lock_guard lock(mutex_);
  is_stopping_ = false;
  if (!thread_.joinable()) thread_ = std::thread(&Service::Main, this);
}

void Service::Stop() {
  {
    const std::lock_guard lock(mutex_);
    is_stopping_ = true;
  }
  condition_.notify_all();
  if (thread_.joinable()) thread_.join();
  SaveIfChanged(false);
}

void Service::Main() {
  std::unique_lock lock(mutex_);
  while (!condition_.wait_for(lock, kSweepInterval, [this] { return is_stopping_; })) {
    lock.unlock();
    Sweep(Clock::now());
    SaveIfChanged(false);
    lock.lock();
  }
}

void Service::Sweep(Clock::time_point now) {
  const std::lock_guard lock(mutex_);
  // The clock goes on while the computer sleeps, but no console could say anything then.
  if (const auto gap = now - last_sweep_; gap > kSleepGap) {
    for (auto& [xuid, console] : consoles_) console.last_heard += gap;
  }
  last_sweep_ = now;

  std::vector<std::uint64_t> gone;
  for (const auto& [xuid, console] : consoles_) {
    const auto silence = std::min<Clock::duration>(now - console.last_heard,
                                                   relay_.GetSilence(console.address));
    if (silence > options_.console_timeout) gone.push_back(xuid);
  }
  for (const std::uint64_t xuid : gone) DropConsoleLocked(xuid);

  std::erase_if(access_tokens_, [now](const auto& item) { return item.second.expires <= now; });
  std::erase_if(page_codes_, [now](const auto& item) { return item.second.second <= now; });
  std::erase_if(sign_ins_, [&](const auto& item) {
    return now - item.second.refilled >
           std::chrono::duration<double>(kSecondsPerSignIn * options_.sign_in_attempts);
  });
  const std::int64_t unix_time = GetUnixTime();
  std::erase_if(invites_, [&](const auto& item) {
    return item.second.created + kInviteLifetime < unix_time || !sessions_.contains(item.second.session);
  });
  if (std::erase_if(refresh_tokens_,
                    [&](const auto& item) { return item.second.expires <= unix_time; }) != 0) {
    is_changed_ = true;
  }
}

// ---------------------------------------------------------------------------------------------
// Storage
// ---------------------------------------------------------------------------------------------

json Service::Save() const {
  json accounts = json::object();
  for (const auto& [xuid, account] : accounts_) {
    json friends = json::object(), achievements = json::object(), settings = json::object();
    json muted = json::array(), recent = json::array();
    for (const auto& [other, state] : account.friends) friends[ToHex64(other)] = static_cast<int>(state);
    for (const auto& [id, time] : account.achievements) achievements[std::to_string(id)] = time;
    for (const auto& [id, value] : account.settings) settings[ToHex64(id)] = value;
    for (const std::uint64_t other : account.muted) muted.push_back(ToHex64(other));
    for (const std::uint64_t other : account.recent) recent.push_back(ToHex64(other));
    accounts[ToHex64(xuid)] = {{"gamertag", account.gamertag},
                               {"address", account.address},
                               {"salt", account.salt},
                               {"password_hash", account.password_hash},
                               {"created", account.created},
                               {"last_online", account.last_online},
                               {"friends", std::move(friends)},
                               {"muted", std::move(muted)},
                               {"achievements", std::move(achievements)},
                               {"settings", std::move(settings)},
                               {"recent", std::move(recent)}};
  }
  json tokens = json::object();
  for (const auto& [hash, token] : refresh_tokens_) {
    tokens[hash] = {{"xuid", ToHex64(token.xuid)}, {"expires", token.expires}};
  }
  return {{"title", ToHex64(title_.id)},
          {"accounts", std::move(accounts)},
          {"refresh_tokens", std::move(tokens)},
          {"leaderboards", leaderboards_.Save()}};
}

bool Service::Load(std::string* error) {
  if (state_ == nullptr || !state_->has_snapshot()) return true;
  const std::lock_guard lock(mutex_);
  try {
    const json& document = state_->payload();
    if (document.at("title") != ToHex64(title_.id)) {
      *error = "the stored state belongs to another title";
      return false;
    }
    const auto read_xuid = [](const std::string& text) { return ParseHex64(text).value(); };
    for (const auto& [xuid, stored] : document.at("accounts").items()) {
      Account account{.xuid = read_xuid(xuid),
                      .address = stored.at("address"),
                      .gamertag = stored.at("gamertag"),
                      .salt = stored.at("salt"),
                      .password_hash = stored.at("password_hash"),
                      .created = stored.at("created"),
                      .last_online = stored.at("last_online")};
      for (const auto& [other, state] : stored.at("friends").items()) {
        account.friends[read_xuid(other)] = static_cast<FriendState>(state.get<int>());
      }
      for (const auto& [id, time] : stored.at("achievements").items()) {
        account.achievements[static_cast<std::uint32_t>(ParseDecimal(id).value())] = time;
      }
      for (const auto& [id, value] : stored.at("settings").items()) {
        account.settings[static_cast<std::uint32_t>(read_xuid(id))] = value;
      }
      for (const json& other : stored.at("muted")) account.muted.insert(read_xuid(other));
      for (const json& other : stored.at("recent")) account.recent.push_back(read_xuid(other));
      gamertags_[ToLower(account.gamertag)] = account.xuid;
      accounts_[account.xuid] = std::move(account);
    }
    for (const auto& [hash, stored] : document.at("refresh_tokens").items()) {
      refresh_tokens_[hash] = {read_xuid(stored.at("xuid")), stored.at("expires")};
    }
    leaderboards_.Load(document.at("leaderboards"));
  } catch (const std::exception& exception) {
    *error = exception.what();
    return false;
  }
  return true;
}

void Service::SaveIfChanged(bool is_forced) {
  const std::lock_guard save_lock(save_mutex_);
  json document;
  {
    const std::lock_guard lock(mutex_);
    if (state_ == nullptr || (!is_changed_ && !is_forced)) return;
    document = Save();
    is_changed_ = false;
  }
  if (!state_->Save(document)) {
    std::cerr << "tt-server: the state could not be saved: " << state_->error_detail() << '\n';
    const std::lock_guard lock(mutex_);
    is_changed_ = true;
  }
}

// ---------------------------------------------------------------------------------------------
// Requests
// ---------------------------------------------------------------------------------------------

std::optional<Service::Caller> Service::FindCallerLocked(const http::Request& request) {
  const std::string token = GetBearerToken(request);
  if (token.empty()) return std::nullopt;
  const auto access = access_tokens_.find(Sha256Hex(token));
  const auto now = Clock::now();
  if (access == access_tokens_.end() || access->second.expires <= now ||
      !accounts_.contains(access->second.xuid)) {
    return std::nullopt;
  }
  const Caller caller{access->second.xuid, !access->second.machine.empty()};
  if (caller.is_console) {
    const auto console = consoles_.find(caller.xuid);
    if (console == consoles_.end() || console->second.machine != access->second.machine) {
      return std::nullopt;    // the same player has signed in on another console
    }
    console->second.last_heard = now;
  } else {
    access->second.expires = now + kAccessLifetime;
  }
  return caller;
}

std::string Service::GetOwner(const http::Request& request) {
  const std::lock_guard lock(mutex_);
  const auto caller = FindCallerLocked(request);
  return caller ? ToHex64(caller->xuid) + (caller->is_console ? "c" : "p") : std::string();
}

Response Service::Handle(const http::Request& request) {
  try {
    const Path path = SplitPath(request.path);
    if (path.size() < 3 || path[0] != "api" || path[1] != "v1") {
      return Fail(404, "not_found", "there is nothing at this address");
    }
    return Route(request, Path(path.begin() + 2, path.end()));
  } catch (const json::exception&) {
    return Fail(400, "bad_request", "the request has a value that is missing or of the wrong kind");
  } catch (const std::exception& error) {
    std::cerr << "tt-server: " << request.method << ' ' << request.path << ": " << error.what() << '\n';
    return Fail(500, "server_error", "the server could not do this");
  }
}

Response Service::Route(const http::Request& request, const Path& path) {
  const json body = request.body.empty() ? json::object() : json::parse(request.body);
  if (!body.is_object()) return Fail(400, "bad_request", "the body has to be a JSON object");
  const std::string& method = request.method;
  const std::string& first = path[0];
  const bool is_post = method == "POST" && path.size() == 1;

  if (method == "GET" && first == "info" && path.size() == 1) return GetInfo();
  if (is_post && first == "accounts") return CreateAccount(request, body);
  if (is_post && first == "sign-in") return SignIn(request, body);
  if (is_post && first == "token") return GetToken(body);
  if (is_post && first == "sign-out") return SignOut(body);
  if (is_post && first == "page-token") return UsePageCode(body);

  std::optional<Caller> caller;
  {
    const std::lock_guard lock(mutex_);
    caller = FindCallerLocked(request);
  }
  if (!caller) return Fail(401, "not_signed_in", "sign in first");
  if (is_post && first == "page-code") return MakePageCode(*caller);
  if (is_post && first == "password") return ChangePassword(*caller, body);
  if (is_post && first == "delete-account") return DeleteAccount(*caller, body);
  if (is_post && first == "offline") return LeaveConsole(*caller);

  bool is_known = true;
  Response response = RouteSession(method, path, body, *caller, &is_known);
  if (!is_known) response = RouteStats(method, path, request, body, *caller, &(is_known = true));
  if (!is_known) response = RouteSocial(method, path, request, body, *caller, &(is_known = true));
  return is_known ? response : Fail(404, "not_found", "there is no such request");
}

Response Service::GetInfo() const {
  std::size_t online = 0, session_count = 0;
  {
    const std::lock_guard lock(mutex_);
    online = consoles_.size();
    session_count = sessions_.size();
  }
  return {.body = {{"name", options_.server_name},
                   {"title", title_.name},
                   {"title_id", ToHex64(title_.id)},
                   {"signup", options_.is_signup_open ? options_.signup_code.empty() ? "open" : "code"
                                                      : "closed"},
                   {"players_online", online},
                   {"sessions", session_count}}};
}

// ---------------------------------------------------------------------------------------------
// Accounts and tokens
// ---------------------------------------------------------------------------------------------

Service::Account* Service::FindAccountLocked(std::uint64_t xuid) {
  const auto account = accounts_.find(xuid);
  return account != accounts_.end() ? &account->second : nullptr;
}

Service::Account* Service::FindAccountLocked(std::string_view gamertag) {
  const auto xuid = gamertags_.find(ToLower(gamertag));
  return xuid != gamertags_.end() ? FindAccountLocked(xuid->second) : nullptr;
}

std::uint32_t Service::MakeAddressLocked() const {
  for (;;) {
    const auto address = kFirstAddress | static_cast<std::uint32_t>(Random64() & 0x0FFFFFFF);
    const auto last_byte = address & 255;
    const bool is_used = std::any_of(accounts_.begin(), accounts_.end(), [address](const auto& item) {
      return item.second.address == address;
    });
    if (last_byte != 0 && last_byte != 255 && !is_used) return address;
  }
}

bool Service::TakeSignInAttempt(const std::string& address) {
  const std::lock_guard lock(mutex_);
  const auto now = Clock::now();
  const auto [entry, is_new] = sign_ins_.try_emplace(address);
  Allowance& allowance = entry->second;
  const double most = options_.sign_in_attempts;
  allowance.left = is_new ? most
                          : std::min(most, allowance.left +
                                               std::chrono::duration<double>(now - allowance.refilled).count() /
                                                   kSecondsPerSignIn);
  allowance.refilled = now;
  if (allowance.left < 1.0) return false;
  allowance.left -= 1.0;
  return true;
}

std::string Service::AddRefreshTokenLocked(std::uint64_t xuid) {
  const std::string token = RandomHex(32);
  refresh_tokens_[Sha256Hex(token)] = {xuid, GetUnixTime() + kRefreshLifetime};
  is_changed_ = true;
  return token;
}

Response Service::CreateAccount(const http::Request& request, const json& body) {
  const std::string gamertag = GetText(body, "gamertag");
  const std::string password = GetText(body, "password");
  if (!options_.is_signup_open) {
    return Fail(403, "signup_closed", "This server does not take new players.");
  }
  if (!TakeSignInAttempt(request.remote_address)) {
    return Fail(429, "too_many_attempts", "Too many attempts. Wait a minute.");
  }
  if (!options_.signup_code.empty() &&
      !IsEqualInConstantTime(GetText(body, "code"), options_.signup_code)) {
    return Fail(403, "wrong_code", "This server asks new players for its sign-up code.");
  }
  if (!IsGamertag(gamertag)) {
    return Fail(400, "bad_gamertag",
                "A gamertag has 1 to 15 letters, digits and single spaces and starts with a letter.");
  }
  if (password.size() < kShortestPassword || password.size() > kLongestPassword) {
    return Fail(400, "bad_password", "A password needs at least 8 characters.");
  }
  const std::string salt = RandomHex(16);
  std::string hash;
  {
    const std::lock_guard lock(password_mutex_);
    hash = HashPassword(password, salt);
  }
  Response response{.status = 201};
  {
    const std::lock_guard lock(mutex_);
    if (FindAccountLocked(gamertag) != nullptr) {
      return Fail(409, "gamertag_taken", "Somebody else has this gamertag.");
    }
    std::uint64_t xuid = 0;
    do {
      xuid = kAccountKind | (Random64() & 0xFFFFFFFFFFFF);
    } while (accounts_.contains(xuid));
    accounts_[xuid] = {.xuid = xuid,
                       .address = MakeAddressLocked(),
                       .gamertag = gamertag,
                       .salt = salt,
                       .password_hash = hash,
                       .created = GetUnixTime()};
    gamertags_[ToLower(gamertag)] = xuid;
    response.body = {{"xuid", ToHex64(xuid)},
                     {"gamertag", gamertag},
                     {"refresh_token", AddRefreshTokenLocked(xuid)}};
  }
  SaveIfChanged(false);
  return response;
}

Response Service::SignIn(const http::Request& request, const json& body) {
  if (!TakeSignInAttempt(request.remote_address)) {
    return Fail(429, "too_many_attempts", "Too many attempts. Wait a minute.");
  }
  const std::string password = GetText(body, "password");
  std::string salt = "nobody", stored;
  {
    const std::lock_guard lock(mutex_);
    if (const Account* const account = FindAccountLocked(GetText(body, "gamertag"))) {
      salt = account->salt;
      stored = account->password_hash;
    }
  }
  // Also hashed for a gamertag that nobody has, so that the time does not tell which ones exist.
  std::string hash;
  if (password.size() <= kLongestPassword) {
    const std::lock_guard lock(password_mutex_);
    hash = HashPassword(password, salt);
  }
  const std::lock_guard lock(mutex_);
  const Account* const account = FindAccountLocked(GetText(body, "gamertag"));
  if (account == nullptr || stored.empty() || !IsEqualInConstantTime(hash, stored) ||
      account->password_hash != stored) {
    return Fail(403, "wrong_password", "The gamertag or the password is wrong.");
  }
  return {.body = {{"xuid", ToHex64(account->xuid)},
                   {"gamertag", account->gamertag},
                   {"refresh_token", AddRefreshTokenLocked(account->xuid)}}};
}

// With "machine", the network id of a console, the token is for the game; else for the web page.
Response Service::GetToken(const json& body) {
  const std::string machine = ToLower(GetText(body, "machine"));
  const auto machine_bytes = FromHex(machine);
  Relay::Machine machine_id{};
  if (!machine.empty()) {
    if (!machine_bytes || machine_bytes->size() != machine_id.size()) {
      return Fail(400, "bad_request", "a machine has twelve hexadecimal digits");
    }
    if (ParseHex64(GetText(body, "title_id")) != title_.id) {
      return Fail(403, "wrong_title", "This server is for another game.");
    }
    std::copy(machine_bytes->begin(), machine_bytes->end(), machine_id.begin());
  }
  const std::lock_guard lock(mutex_);
  const auto refresh = refresh_tokens_.find(Sha256Hex(GetText(body, "refresh_token")));
  Account* const account =
      refresh != refresh_tokens_.end() ? FindAccountLocked(refresh->second.xuid) : nullptr;
  if (account == nullptr || refresh->second.expires <= GetUnixTime()) {
    return Fail(403, "sign_in_again", "Sign in again with the password.");
  }
  const std::int64_t now = GetUnixTime();
  if (refresh->second.expires < now + kRefreshLifetime - 86400) {
    refresh->second.expires = now + kRefreshLifetime;
    is_changed_ = true;
  }
  const std::string token = RandomHex(32);
  Response response{.body = {{"access_token", token},
                             {"expires_in", kAccessLifetime.count()},
                             {"xuid", ToHex64(account->xuid)},
                             {"gamertag", account->gamertag}}};
  const Access access{account->xuid, machine, Clock::now() + kAccessLifetime};
  if (machine.empty()) {
    access_tokens_[Sha256Hex(token)] = access;
    return response;
  }

  // The game asks again every hour. Its sessions and its address stay, unless it is another console
  // or the game has started again: one that was killed could not close its sessions.
  const std::string run = body.value("run", "").substr(0, kLongestRun);
  const auto old = consoles_.find(account->xuid);
  const bool is_new = old == consoles_.end() || old->second.machine != machine || old->second.run != run;
  if (is_new && old != consoles_.end() && body.value("is_renewal", false)) {
    return Fail(409, "signed_in_elsewhere", "You have signed in on another console.");
  }
  if (is_new) {
    if (old != consoles_.end()) DropConsoleLocked(account->xuid);
    consoles_[account->xuid] = {.machine = machine,
                                .address = account->address,
                                .credentials = relay_.Open(account->address, machine_id),
                                .run = run};
  }
  Console& console = consoles_[account->xuid];
  console.last_heard = Clock::now();
  access_tokens_[Sha256Hex(token)] = access;    // DropConsoleLocked has removed those of the other console
  account->last_online = now;
  is_changed_ = true;
  response.body["address"] = FormatAddress(console.address);
  response.body["relay"] = {
      {"port", relay_.port()},
      {"tag", ToHex(console.credentials.tag.data(), console.credentials.tag.size())},
      {"key", ToHex(console.credentials.key.data(), console.credentials.key.size())}};
  if (is_new) TellFriendsLocked(account->xuid);
  return response;
}

Response Service::SignOut(const json& body) {
  const std::string hash = Sha256Hex(GetText(body, "refresh_token"));
  const std::lock_guard lock(mutex_);
  if (const auto token = refresh_tokens_.find(hash); token != refresh_tokens_.end()) {
    const std::uint64_t xuid = token->second.xuid;
    refresh_tokens_.erase(token);
    is_changed_ = true;
    if (body.value("is_console", false)) DropConsoleLocked(xuid);
  }
  return {};
}

// The game ends. Without this its console is dropped after a while, see kConsoleSilence.
Response Service::LeaveConsole(const Caller& caller) {
  if (!caller.is_console) return Fail(403, "console_only", "Only the game can do this.");
  const std::lock_guard lock(mutex_);
  DropConsoleLocked(caller.xuid);
  return {};
}

Response Service::ChangePassword(const Caller& caller, const json& body) {
  const std::string password = GetText(body, "new_password");
  if (password.size() < kShortestPassword || password.size() > kLongestPassword) {
    return Fail(400, "bad_password", "A password needs at least 8 characters.");
  }
  std::string salt, stored;
  {
    const std::lock_guard lock(mutex_);
    const Account* const account = FindAccountLocked(caller.xuid);
    if (account == nullptr) return Fail(401, "not_signed_in", "sign in first");
    salt = account->salt;
    stored = account->password_hash;
  }
  const std::string new_salt = RandomHex(16);
  std::string old_hash, new_hash;
  {
    const std::lock_guard lock(password_mutex_);
    old_hash = HashPassword(GetText(body, "password").substr(0, kLongestPassword), salt);
    new_hash = HashPassword(password, new_salt);
  }
  if (!IsEqualInConstantTime(old_hash, stored)) {
    return Fail(403, "wrong_password", "The old password is wrong.");
  }
  const std::lock_guard lock(mutex_);
  Account* const account = FindAccountLocked(caller.xuid);
  if (account == nullptr) return Fail(401, "not_signed_in", "sign in first");
  account->salt = new_salt;
  account->password_hash = new_hash;
  ClosePlayerLocked(caller.xuid, true);
  is_changed_ = true;
  return {.body = {{"refresh_token", AddRefreshTokenLocked(caller.xuid)}}};
}

Response Service::DeleteAccount(const Caller& caller, const json& body) {
  std::string salt, stored;
  {
    const std::lock_guard lock(mutex_);
    const Account* const account = FindAccountLocked(caller.xuid);
    if (account == nullptr) return Fail(401, "not_signed_in", "sign in first");
    salt = account->salt;
    stored = account->password_hash;
  }
  std::string hash;
  {
    const std::lock_guard lock(password_mutex_);
    hash = HashPassword(GetText(body, "password").substr(0, kLongestPassword), salt);
  }
  if (!IsEqualInConstantTime(hash, stored)) {
    return Fail(403, "wrong_password", "The password is wrong.");
  }
  {
    const std::lock_guard lock(mutex_);
    ClosePlayerLocked(caller.xuid, true);
    if (const Account* const account = FindAccountLocked(caller.xuid)) {
      gamertags_.erase(ToLower(account->gamertag));
    }
    accounts_.erase(caller.xuid);
    leaderboards_.Remove(caller.xuid);
    for (auto& [xuid, other] : accounts_) {
      other.friends.erase(caller.xuid);
      other.muted.erase(caller.xuid);
      std::erase(other.recent, caller.xuid);
    }
    std::erase_if(invites_, [&](const auto& item) {
      return item.second.from == caller.xuid || item.second.to == caller.xuid;
    });
    is_changed_ = true;
  }
  SaveIfChanged(false);
  return {};
}

// The game opens the web page with such a code, so that nobody has to type a password there.
Response Service::MakePageCode(const Caller& caller) {
  const std::string code = RandomHex(16);
  const std::lock_guard lock(mutex_);
  page_codes_[Sha256Hex(code)] = {caller.xuid, Clock::now() + kPageCodeLifetime};
  return {.body = {{"code", code}}};
}

Response Service::UsePageCode(const json& body) {
  const std::lock_guard lock(mutex_);
  const auto code = page_codes_.find(Sha256Hex(GetText(body, "code")));
  if (code == page_codes_.end() || code->second.second <= Clock::now()) {
    return Fail(403, "sign_in_again", "This link was already used.");
  }
  const std::uint64_t xuid = code->second.first;
  page_codes_.erase(code);
  const Account* const account = FindAccountLocked(xuid);
  if (account == nullptr) return Fail(403, "sign_in_again", "There is no such player.");
  const std::string token = RandomHex(32);
  access_tokens_[Sha256Hex(token)] = {xuid, {}, Clock::now() + kAccessLifetime};
  return {.body = {{"access_token", token}, {"xuid", ToHex64(xuid)}, {"gamertag", account->gamertag}}};
}

void Service::DropConsoleLocked(std::uint64_t xuid) {
  const auto console = consoles_.find(xuid);
  if (console == consoles_.end()) return;
  std::vector<std::uint64_t> joined;
  for (const auto& [id, session] : sessions_) {
    if (session.members.contains(xuid)) joined.push_back(id);
  }
  for (const std::uint64_t id : joined) DetachLocked(id, xuid);
  relay_.Close(console->second.address);
  std::erase_if(access_tokens_, [&](const auto& item) {
    return item.second.xuid == xuid && !item.second.machine.empty();
  });
  consoles_.erase(xuid);
  if (Account* const account = FindAccountLocked(xuid)) account->last_online = GetUnixTime();
  is_changed_ = true;
  TellFriendsLocked(xuid);
  ++event_generation_;
}

void Service::ClosePlayerLocked(std::uint64_t xuid, bool with_refresh_tokens) {
  DropConsoleLocked(xuid);
  std::erase_if(access_tokens_, [xuid](const auto& item) { return item.second.xuid == xuid; });
  if (with_refresh_tokens) {
    std::erase_if(refresh_tokens_, [xuid](const auto& item) { return item.second.xuid == xuid; });
  }
}

std::string Service::ResetPassword(std::string_view gamertag) {
  const std::string password = RandomHex(8);
  const std::string salt = RandomHex(16);
  const std::string hash = HashPassword(password, salt);
  {
    const std::lock_guard lock(mutex_);
    Account* const account = FindAccountLocked(gamertag);
    if (account == nullptr) return {};
    account->salt = salt;
    account->password_hash = hash;
    ClosePlayerLocked(account->xuid, true);
    is_changed_ = true;
  }
  SaveIfChanged(false);
  return password;
}

}  // namespace ttserver
