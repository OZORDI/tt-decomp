/**
 * service.cpp - the connection to the online service
 * Rockstar Presents Table Tennis
 *
 * One thread keeps the player online: it gets the keys of an hour, opens the relay, and then waits for what the server has
 * to tell. The sign-in screen answers in a thread of its own.
 */
#include "xam/live/service.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <random>
#include <set>
#include <thread>
#include <vector>

#include "platform/host_achievements.h"
#include "platform/host_http.h"
#include "platform/host_screens.h"
#include "xam/live/account_file.hpp"
#include "xam/live/console_network.h"
#include "xam/live/player.h"
#include "xam/live/player_script.hpp"
#include "xam/live/requests.hpp"
#include "xam/user.h"

namespace xlive {
namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr const char* kTitle = "545407df";
constexpr const char* kDefaultPort = "3074";
constexpr uint32_t kRequestTime = 15000;        // milliseconds
constexpr uint32_t kProbeTime = 5000;
constexpr const char* kNoServer = "There is no server for this game at that address.";

struct State {
    std::mutex m_mutex;                         // for everything here
    std::condition_variable m_changed;
    AccountFile m_account;
    std::string m_accessToken;
    std::string m_relayTag;                     // tells whether the server still knows this console
    bool m_isOnline = false;
    uint32_t m_generation = 0;                  // counts signing in and out; the connection starts anew
    uint32_t m_triedGeneration = 0;             // the last one that the connection has tried
    std::string m_connectError;                 // of this try
    std::set<uint64_t> m_muted;
    std::optional<Invite> m_invite;
    std::string m_askedInvite;                  // that the player sees now

    std::atomic<uint32_t> m_changeCount{0};
    std::atomic<bool> m_isAsking{false};
    std::atomic<bool> m_isReadingMuted{false};  // that request waits: a second one would tell nothing new
    std::array<std::atomic<uint32_t>, LIVE_NEWS_COUNT> m_news{};
};

State& GetState() {
    static State& s_state = *new State;         // its threads run until the end of the program
    return s_state;
}

// ── Requests ────────────────────────────────────────────────────────────────

struct Cancel {
    uint32_t m_generation;
};

bool IsOutdated(void* pContext) {
    const std::lock_guard lock(GetState().m_mutex);
    return static_cast<const Cancel*>(pContext)->m_generation != GetState().m_generation;
}

/** Leaves out what lies deeper than anything the server has to say: copies of it could use up the stack. */
json ParseAnswer(const char* pText) {
    constexpr int kMostDepth = 16;
    return json::parse(pText, [](int depth, json::parse_event_t, const json&) { return depth < kMostDepth; }, false);
}

Reply Send(const char* method, const std::string& url, const std::string& token, const json& body, uint32_t timeout,
           Cancel* pCancel = nullptr) {
    const std::string text = body.is_null() ? "" : body.dump(-1, ' ', false, json::error_handler_t::replace);
    hostHttpRequest request = {};
    request.m_method = method;
    request.m_url = url.c_str();
    request.m_token = token.empty() ? nullptr : token.c_str();
    request.m_body = body.is_null() ? nullptr : text.c_str();
    request.m_timeoutMs = timeout;
    request.m_isCancelled = pCancel != nullptr ? IsOutdated : nullptr;
    request.m_context = pCancel;
    char* pAnswer = nullptr;
    Reply reply;
    reply.m_status = hostHttp_Send(&request, &pAnswer);
    if (pAnswer != nullptr) {
        json answer = ParseAnswer(pAnswer);
        std::free(pAnswer);
        if (answer.is_object()) {
            reply.m_body = std::move(answer);
        }
    }
    return reply;
}

std::string GetApi(const std::string& server) { return server + "/api/v1/"; }

// ── Finding the server ──────────────────────────────────────────────────────

/** A computer at home or this one: nobody else can read what goes there without encryption. */
bool IsPrivateHost(const std::string& host) {
    if (!host.empty() && host.front() == '[') {
        in6_addr address;
        return inet_pton(AF_INET6, host.substr(1, host.find(']') - 1).c_str(), &address) == 1 &&
               (IN6_IS_ADDR_LOOPBACK(&address) || IN6_IS_ADDR_LINKLOCAL(&address) || (address.s6_addr[0] & 0xFE) == 0xFC);
    }
    in_addr address;
    if (inet_pton(AF_INET, host.c_str(), &address) == 1) {
        const uint32_t ip = ntohl(address.s_addr);
        return ip >> 24 == 127 || ip >> 24 == 10 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8 || ip >> 16 == 0xA9FE;
    }
    const auto endsWith = [&host](const char* pEnd) {
        const size_t size = std::strlen(pEnd);
        return host.size() >= size && host.compare(host.size() - size, size, pEnd) == 0;
    };
    // A number without a dot can be any address, as 134744072 is 8.8.8.8.
    const bool isShortName = host.find('.') == std::string::npos && host.find_first_of("0123456789") != 0;
    return isShortName || endsWith(".local") || endsWith(".localhost");
}

struct ServerName {
    std::string m_scheme;       // empty if the player has not given one
    std::string m_host;
    std::string m_port;
};

ServerName SplitServer(std::string text) {
    ServerName name;
    if (const size_t end = text.find("://"); end != std::string::npos) {
        name.m_scheme = text.substr(0, end);
        text = text.substr(end + 3);
    }
    text = text.substr(0, text.find('/'));
    const size_t bracket = text.find(']');
    const size_t colon = text.find(':', bracket != std::string::npos ? bracket : 0);
    name.m_host = text.substr(0, colon);
    name.m_port = colon != std::string::npos ? text.substr(colon + 1) : "";
    return name;
}

/** Tries the usual addresses for what the player has typed. Empty if there is no server. */
std::string FindServer(const std::string& text) {
    const ServerName name = SplitServer(text);
    if (name.m_host.empty()) {
        return "";
    }
    const auto make = [&name](const char* scheme, const std::string& port) {
        return std::string(scheme) + "://" + name.m_host + (port.empty() ? "" : ":" + port);
    };
    std::vector<std::string> candidates;
    if (!name.m_scheme.empty()) {
        candidates.push_back(make(name.m_scheme.c_str(), name.m_port));
        if (name.m_port.empty()) {
            candidates.push_back(make(name.m_scheme.c_str(), kDefaultPort));
        }
    } else {
        const std::string port = name.m_port.empty() ? kDefaultPort : name.m_port;
        candidates = {make("https", port), make("http", port)};
        if (name.m_port.empty()) {
            candidates.insert(candidates.begin() + 1, make("https", ""));
        }
        if (IsPrivateHost(name.m_host)) {
            std::reverse(candidates.begin(), candidates.end());
        }
    }
    for (const std::string& candidate : candidates) {
        const Reply reply = Send("GET", GetApi(candidate) + "info", "", nullptr, kProbeTime);
        if (reply.IsOk() && reply.m_body.contains("title_id")) {
            return candidate;
        }
    }
    return "";
}

// ── What the server tells ───────────────────────────────────────────────────

void AddNews(liveNews news) { ++GetState().m_news[news]; }

void ReadMuted() {
    GetState().m_isReadingMuted = false;        // what the server tells from here on needs another look
    const Reply reply = Call("GET", "muted");
    if (!reply.IsOk()) {
        return;
    }
    std::set<uint64_t> muted;
    for (const json& player : Get(reply.m_body, "players", json::array())) {
        muted.insert(FromHex(Get(player, "xuid", "")));
    }
    {
        const std::lock_guard lock(GetState().m_mutex);
        GetState().m_muted = std::move(muted);
    }
    AddNews(LIVE_NEWS_MUTES);
}

void PostReadMuted() {
    if (!GetState().m_isReadingMuted.exchange(true)) {
        requests::Post(requests::Queue::kReports, ReadMuted);
    }
}

/** What the player has reached on another console counts here as well. */
void ReadAchievements() {
    const Reply reply = Call("GET", "players/" + ToHex(GetXuid()) + "/achievements");
    std::vector<uint32_t> ids;
    for (const json& achievement : Get(reply.m_body, "achievements", json::array())) {
        if (Get(achievement, "achieved", int64_t{0}) != 0) {
            ids.push_back(Get(achievement, "id", 0u));
        }
    }
    if (!ids.empty()) {
        User_AddAchievements(GetXuid(), ids.data(), static_cast<uint32_t>(ids.size()));
        HostAchievements_Unlock(ids.data(), static_cast<uint32_t>(ids.size()));     // earned on another computer
    }
}

void AnswerInvite(bool isAccepted) {
    std::string id;
    {
        const std::lock_guard lock(GetState().m_mutex);
        id = std::exchange(GetState().m_askedInvite, "");
    }
    if (id.empty()) {
        return;
    }
    const Reply reply = isAccepted ? Call("POST", "invites/" + id + "/accept") : Call("DELETE", "invites/" + id);
    if (isAccepted && !reply.IsOk()) {
        std::fprintf(stderr, "[live] the invitation: %s\n", reply.GetMessage().c_str());
    }
}

void HandleEvent(const json& event) {
    const std::string type = Get(event, "type", "");
    if (type == "friends") {
        AddNews(LIVE_NEWS_FRIENDS);
    } else if (type == "muted") {
        PostReadMuted();
    } else if (type == "invite") {
        {
            const std::lock_guard lock(GetState().m_mutex);
            GetState().m_askedInvite = Get(event, "invite", "");
        }
        hostScreens_ShowInvite(Get(event, "gamertag", "").c_str(), AnswerInvite);
    } else if (type == "join") {
        Invite invite;
        if (event.contains("session") && ReadSessionInfo(event["session"], &invite.m_info)) {
            invite.m_inviter = FromHex(Get(event, "inviter", ""));
            invite.m_isInvited = Get(event, "is_invited", false);
            {
                const std::lock_guard lock(GetState().m_mutex);
                GetState().m_invite = invite;
            }
            AddNews(LIVE_NEWS_INVITE);
        }
    }
}

// ── Staying online ──────────────────────────────────────────────────────────

enum class Result { kDone, kTryAgain, kStartAgain, kGiveUp };

/** Tells the server that sessions of an earlier start of the game are over. */
const std::string& GetRun() {
    static const std::string s_run = [] {
        std::random_device random;
        char digits[17];
        std::snprintf(digits, sizeof(digits), "%08x%08x", random(), random());
        return std::string(digits);
    }();
    return s_run;
}

/** Gets new keys. Also opens the relay, unless this only makes the time longer. */
Result GetKeys(const AccountFile& account, uint32_t generation, bool isRenewal, std::string* pError) {
    std::string machine;
    for (const uint8_t byte : account.m_machine) {
        char digits[3];
        std::snprintf(digits, sizeof(digits), "%02x", byte);
        machine += digits;
    }
    Cancel cancel = {generation};
    const Reply reply = Send("POST", GetApi(account.m_server) + "token", "",
                             {{"refresh_token", account.m_refreshToken}, {"machine", machine}, {"title_id", kTitle},
                              {"is_renewal", isRenewal}, {"run", GetRun()}},
                             kRequestTime, &cancel);
    if (!reply.IsOk()) {
        *pError = reply.GetMessage();
        const bool isRefused = reply.m_status >= 400 && reply.m_status < 500 && reply.m_status != 429;
        if (reply.GetError() == "sign_in_again") {
            const std::lock_guard lock(GetState().m_mutex);
            if (generation == GetState().m_generation) {
                GetState().m_account.m_refreshToken.clear();
                WriteAccountFile(GetState().m_account);
            }
        }
        return isRefused ? Result::kGiveUp : Result::kTryAgain;
    }

    network::RelayAccess relay;
    const json keys = Get(reply.m_body, "relay", json::object());
    relay.m_host = SplitServer(account.m_server).m_host;
    if (relay.m_host.size() > 2 && relay.m_host.front() == '[') {
        relay.m_host = relay.m_host.substr(1, relay.m_host.size() - 2);
    }
    relay.m_port = Get(keys, "port", uint16_t{0});
    if (inet_pton(AF_INET, Get(reply.m_body, "address", "").c_str(), &relay.m_address) != 1 ||
        !ReadBytes(Get(keys, "tag", ""), relay.m_tag.data(), relay.m_tag.size()) ||
        !ReadBytes(Get(keys, "key", ""), relay.m_key.data(), relay.m_key.size())) {
        *pError = "The server has given an answer that this game does not understand.";
        return Result::kGiveUp;
    }
    {
        const std::lock_guard lock(GetState().m_mutex);
        const std::string tag = Get(keys, "tag", "");
        if (generation != GetState().m_generation || (isRenewal && tag != GetState().m_relayTag)) {
            *pError = "The server has started again.";
            return Result::kStartAgain;
        }
        GetState().m_relayTag = tag;
        GetState().m_accessToken = Get(reply.m_body, "access_token", "");
        GetState().m_account.m_gamertag = Get(reply.m_body, "gamertag", account.m_gamertag);
    }
    if (!isRenewal && !network::OpenRelay(relay)) {
        std::fprintf(stderr, "[live] the server does not answer on UDP port %u: matches are not possible until it does\n",
                     relay.m_port);
    }
    return Result::kDone;
}

/** Nobody goes online with the account of an earlier generation. */
void SetOnline(bool isOnline, uint32_t generation) {
    if (!isOnline) {
        network::CloseRelay();
    }
    {
        const std::lock_guard lock(GetState().m_mutex);
        if (GetState().m_isOnline == isOnline || (isOnline && GetState().m_generation != generation)) {
            return;
        }
        GetState().m_isOnline = isOnline;
        if (!isOnline) {
            GetState().m_accessToken.clear();
        }
    }
    ++GetState().m_changeCount;
    std::fprintf(stderr, "[live] %s\n", isOnline ? "online" : "offline");
}

/** Returns when the connection is lost or another player has signed in. */
Result StayOnline(const AccountFile& account, uint32_t generation) {
    constexpr auto kKeyTime = 50min;            // the keys are good for an hour
    constexpr auto kLostTime = 60s;             // the server forgets a console after 75
    constexpr uint32_t kEventTime = 25000;
    constexpr auto kShortestTime = 100ms;       // between two questions, even if the server answers at once

    uint64_t lastEvent = 0;
    auto keysFrom = Clock::now(), lastAnswer = keysFrom;
    const auto isCurrent = [generation] {
        const std::lock_guard lock(GetState().m_mutex);
        return generation == GetState().m_generation;
    };
    for (auto asked = Clock::now() - kShortestTime; isCurrent();) {
        std::this_thread::sleep_until(asked + kShortestTime);
        asked = Clock::now();
        bool needsKeys = Clock::now() - keysFrom > kKeyTime;
        if (!needsKeys) {
            std::string token;
            {
                const std::lock_guard lock(GetState().m_mutex);
                token = GetState().m_accessToken;
            }
            Cancel cancel = {generation};
            const std::string path = "events?after=" + std::to_string(lastEvent) + "&wait_ms=" + std::to_string(kEventTime);
            const Reply reply =
                Send("GET", GetApi(account.m_server) + path, token, nullptr, kEventTime + kRequestTime, &cancel);
            if (reply.IsOk()) {
                lastAnswer = Clock::now();
                for (const json& event : Get(reply.m_body, "events", json::array())) {
                    lastEvent = std::max(lastEvent, Get(event, "id", uint64_t{0}));
                    HandleEvent(event);
                }
                continue;
            }
            needsKeys = reply.m_status == 401;
        }
        if (!isCurrent()) {             // new keys would bring the player back
            break;
        }
        if (needsKeys) {
            std::string error;
            const Result result = GetKeys(account, generation, true, &error);
            if (result == Result::kGiveUp || result == Result::kStartAgain) {
                std::fprintf(stderr, "[live] %s\n", error.c_str());
                return result;
            }
            if (result == Result::kDone) {
                keysFrom = lastAnswer = Clock::now();
                continue;
            }
        }
        if (Clock::now() - lastAnswer > kLostTime) {
            return Result::kTryAgain;
        }
        std::this_thread::sleep_for(1s);
    }
    return Result::kTryAgain;
}

void RunConnection() {
    constexpr std::chrono::seconds kPauses[] = {5s, 10s, 30s, 60s};

    State& state = GetState();
    uint32_t generation = UINT32_MAX;
    size_t failureCount = 0;
    std::unique_lock lock(state.m_mutex);
    for (;;) {
        if (generation == state.m_generation) {     // that try has failed
            if (failureCount == 0) {
                state.m_changed.wait(lock, [&] { return generation != state.m_generation; });
            } else {
                const auto pause = kPauses[std::min(failureCount, std::size(kPauses)) - 1];
                state.m_changed.wait_for(lock, pause, [&] { return generation != state.m_generation; });
            }
        }
        if (generation != state.m_generation) {
            generation = state.m_generation;
            failureCount = 0;
        }
        const AccountFile account = state.m_account;
        std::string error;
        Result result = Result::kGiveUp;
        if (!account.m_refreshToken.empty()) {
            lock.unlock();
            result = GetKeys(account, generation, false, &error);
            lock.lock();
        }
        state.m_connectError = error;
        if (result == Result::kDone) {
            failureCount = 0;
            lock.unlock();
            SetOnline(true, generation);
            PostReadMuted();
            requests::Post(requests::Queue::kReports, ReadAchievements);
            lock.lock();
            state.m_triedGeneration = generation;
            state.m_changed.notify_all();
            lock.unlock();
            result = StayOnline(account, generation);
            SetOnline(false, generation);
            lock.lock();
        }
        state.m_triedGeneration = generation;
        state.m_changed.notify_all();
        failureCount = result == Result::kGiveUp ? 0 : failureCount + 1;
    }
}

// ── Signing in ──────────────────────────────────────────────────────────────

/** Takes another account, or none if it has no xuid. */
void SetAccount(const std::string& server, const std::string& gamertag, uint64_t xuid, const std::string& refreshToken) {
    State& state = GetState();
    {
        const std::lock_guard lock(state.m_mutex);
        state.m_account.m_server = server;
        state.m_account.m_gamertag = gamertag;
        state.m_account.m_xuid = xuid;
        state.m_account.m_refreshToken = refreshToken;
        state.m_accessToken.clear();        // it is for the server of the last account
        state.m_invite.reset();
        state.m_muted.clear();
        WriteAccountFile(state.m_account);
        ++state.m_generation;
        state.m_changed.notify_all();
    }
    ++state.m_changeCount;
}

/** Waits until the connection has tried the account. Returns what went wrong, for the player. */
std::string WaitForConnection() {
    constexpr auto kLongestTime = 25s;

    State& state = GetState();
    std::unique_lock lock(state.m_mutex);
    state.m_changed.wait_for(lock, kLongestTime, [&state] { return state.m_triedGeneration == state.m_generation; });
    return state.m_isOnline ? "" : state.m_connectError.empty() ? "The server does not answer." : state.m_connectError;
}

/** Returns what went wrong, for the player. The server may have said nothing about the password: then `pIsDecided` stays false. */
std::string SignIn(hostSignInForm& form, bool isNew, bool* pIsDecided = nullptr) {
    if (form.m_gamertag[0] == '\0' || form.m_password[0] == '\0') {
        return "Enter the server, a gamertag and a password.";
    }
    const std::string server = FindServer(form.m_server);
    if (server.empty()) {
        return kNoServer;
    }
    const bool isOpen = server.compare(0, 5, "http:") == 0 && !IsPrivateHost(SplitServer(server).m_host);
    if (isOpen && server != form.m_server) {
        std::snprintf(form.m_server, sizeof(form.m_server), "%s", server.c_str());      // the second time he knows it
        return "This server has no encryption: others on the way could read the password. Go on only with a password that "
               "you use nowhere else.";
    }
    const Reply reply = Send("POST", GetApi(server) + (isNew ? "accounts" : "sign-in"), "",
                             {{"gamertag", form.m_gamertag}, {"password", form.m_password}}, kRequestTime);
    if (pIsDecided != nullptr) {
        *pIsDecided = reply.IsOk() || (reply.m_status >= 400 && reply.m_status < 500 && reply.m_status != 429);
    }
    if (!reply.IsOk()) {
        return reply.GetMessage();
    }
    SetAccount(server, Get(reply.m_body, "gamertag", form.m_gamertag), FromHex(Get(reply.m_body, "xuid", "")),
               Get(reply.m_body, "refresh_token", ""));
    return WaitForConnection();
}

void SignOut() {
    AccountFile account;
    {
        const std::lock_guard lock(GetState().m_mutex);
        account = GetState().m_account;
    }
    if (!account.m_refreshToken.empty()) {
        Send("POST", GetApi(account.m_server) + "sign-out", "",
             {{"refresh_token", account.m_refreshToken}, {"is_console", true}}, kProbeTime);
    }
    SetAccount(account.m_server, "", 0, "");
}

/** The server only knows this after a while if the program just ends. */
void LeaveAtExit() {
    constexpr uint32_t kShortTime = 700;
    std::string server, token;
    {
        const std::unique_lock lock(GetState().m_mutex, std::try_to_lock);
        if (!lock.owns_lock() || !GetState().m_isOnline) {
            return;
        }
        server = GetState().m_account.m_server;
        token = GetState().m_accessToken;
        GetState().m_account.m_refreshToken.clear();    // or the connection would come back at once; the file keeps it
        ++GetState().m_generation;
    }
    Send("POST", GetApi(server) + "offline", token, json::object(), kShortTime);
}

void OnSignInAnswer(hostSignInChoice choice, const hostSignInForm* pForm);

bool ShowSignInScreen(const char* pMessage, const hostSignInForm* pOld) {
    hostSignInForm form = {};
    if (pOld != nullptr) {
        form = *pOld;
        std::memset(form.m_password, 0, sizeof(form.m_password));
    } else {
        const std::lock_guard lock(GetState().m_mutex);
        const AccountFile& account = GetState().m_account;
        std::snprintf(form.m_server, sizeof(form.m_server), "%s", account.m_server.c_str());
        std::snprintf(form.m_gamertag, sizeof(form.m_gamertag), "%s", account.m_gamertag.c_str());
        form.m_isSignedIn = GetState().m_isOnline;
    }
    std::snprintf(form.m_message, sizeof(form.m_message), "%s", pMessage);
    return hostScreens_ShowSignIn(&form, OnSignInAnswer);
}

void OnSignInAnswer(hostSignInChoice choice, const hostSignInForm* pForm) {
    std::string error;
    hostSignInForm form = *pForm;
    switch (choice) {
    case HOST_SIGN_IN:
    case HOST_SIGN_IN_CREATE:
        error = SignIn(form, choice == HOST_SIGN_IN_CREATE);
        break;
    case HOST_SIGN_IN_SIGN_OUT:
        SignOut();
        break;
    case HOST_SIGN_IN_OPEN_PAGE:
        livePlayer_ShowPage("friends", 0);
        break;
    default:
        break;
    }
    if (error.empty() || !ShowSignInScreen(error.c_str(), &form)) {
        GetState().m_isAsking = false;      // last: the game looks who has signed in when the screen has closed
    }
}

/** For hosts without a screen: sign_in.txt. Does nothing without the file. */
void SignInFromFile() {
    const std::optional<SignInFile> file = ReadSignInFile();
    if (!file) {
        return;
    }
    hostSignInForm form = {};
    std::snprintf(form.m_server, sizeof(form.m_server), "%s", file->m_server.c_str());
    std::snprintf(form.m_gamertag, sizeof(form.m_gamertag), "%s", file->m_gamertag.c_str());
    std::snprintf(form.m_password, sizeof(form.m_password), "%s", file->m_password.c_str());
    bool isDecided = false;
    const std::string error = SignIn(form, file->m_isNew, &isDecided);
    if (isDecided) {                    // otherwise the next start tries again
        TakePasswordOutOfSignInFile();
    }
    if (error.empty()) {
        std::fprintf(stderr, "[live] signed in with sign_in.txt\n");
    } else if (!GetState().m_isAsking.exchange(true) && !ShowSignInScreen(error.c_str(), &form)) {
        GetState().m_isAsking = false;
    }
}

/** For checks and for hosts without a screen: TT_SERVER, TT_GAMERTAG and TT_PASSWORD. */
void SignInFromEnvironment() {
    const char* const pServer = std::getenv("TT_SERVER");
    const char* const pGamertag = std::getenv("TT_GAMERTAG");
    const char* const pPassword = std::getenv("TT_PASSWORD");
    if (pServer == nullptr || pGamertag == nullptr || pPassword == nullptr) {
        SignInFromFile();
        return;
    }
    {
        const std::lock_guard lock(GetState().m_mutex);
        const AccountFile& account = GetState().m_account;
        if (!account.m_refreshToken.empty() && account.m_gamertag == pGamertag &&
            account.m_server.find(SplitServer(pServer).m_host) != std::string::npos) {
            return;                     // still signed in from the last time
        }
    }
    hostSignInForm form = {};
    std::snprintf(form.m_server, sizeof(form.m_server), "%s", pServer);
    std::snprintf(form.m_gamertag, sizeof(form.m_gamertag), "%s", pGamertag);
    std::snprintf(form.m_password, sizeof(form.m_password), "%s", pPassword);
    const std::string error = SignIn(form, false);
    if (!error.empty()) {
        std::fprintf(stderr, "[live] %s\n", error.c_str());
    }
}

}  // namespace

// ── For the other files of the client ───────────────────────────────────────

std::string Reply::GetError() const { return Get(m_body, "error", ""); }

std::string Reply::GetMessage() const {
    const std::string message = Get(m_body, "message", "");
    return !message.empty() ? message
           : m_status == 0  ? "The server does not answer."
                            : "The server has refused this (" + std::to_string(m_status) + ").";
}

bool IsOnline() {
    const std::lock_guard lock(GetState().m_mutex);
    return GetState().m_isOnline;
}

uint64_t GetXuid() {
    const std::lock_guard lock(GetState().m_mutex);
    return GetState().m_account.m_xuid;
}

Reply Call(const char* method, const std::string& path, const json& body) {
    std::string server, token;
    {
        const std::lock_guard lock(GetState().m_mutex);
        if (!GetState().m_isOnline) {
            return {};
        }
        server = GetState().m_account.m_server;
        token = GetState().m_accessToken;
    }
    const bool needsBody = body.is_null() && std::strcmp(method, "POST") == 0;
    return Send(method, GetApi(server) + path, token, needsBody ? json::object() : body, kRequestTime);
}

bool IsMuted(uint64_t xuid) {
    const std::lock_guard lock(GetState().m_mutex);
    return GetState().m_muted.count(xuid) != 0;
}

std::optional<Invite> GetInvite() {
    const std::lock_guard lock(GetState().m_mutex);
    return GetState().m_invite;
}

std::string ToHex(uint64_t number) {
    char text[17];
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(number));
    return text;
}

uint64_t FromHex(const std::string& text) { return std::strtoull(text.c_str(), nullptr, 16); }

bool ReadBytes(const std::string& text, uint8_t* bytes, size_t size) {
    if (text.size() != 2 * size || text.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
        return false;
    }
    for (size_t i = 0; i < size; ++i) {
        bytes[i] = static_cast<uint8_t>(FromHex(text.substr(2 * i, 2)));
    }
    return true;
}

bool ReadSessionInfo(const json& source, XSESSION_INFO* info) {
    constexpr uint16_t kOnlinePort = 3074;

    *info = {};
    info->hostAddress.wPortOnline = htons(kOnlinePort);
    return ReadBytes(Get(source, "id", ""), info->sessionID.ab, sizeof(info->sessionID.ab)) &&
           ReadBytes(Get(source, "key", ""), info->keyExchangeKey.ab, sizeof(info->keyExchangeKey.ab)) &&
           ReadBytes(Get(source, "machine", ""), info->hostAddress.abEnet, sizeof(info->hostAddress.abEnet)) &&
           inet_pton(AF_INET, Get(source, "address", "").c_str(), &info->hostAddress.inaOnline) == 1;
}

}  // namespace xlive

// ── For the rest of the system ──────────────────────────────────────────────

using namespace xlive;

void livePlayer_Start(void) {
    {
        const std::lock_guard lock(GetState().m_mutex);
        GetState().m_account = ReadAccountFile();
        network::SetMachine(GetState().m_account.m_machine);
        if (GetState().m_account.m_xuid != 0) {
            ++GetState().m_changeCount;
        }
    }
    if (PlayerScript::Get().IsUsed()) {
        return;
    }
    std::thread(RunConnection).detach();
    std::thread(SignInFromEnvironment).detach();
    // Not atexit(): that one belongs to the game (src/crt/exit.c), and nothing runs its functions here.
    static const struct AtExit {
        ~AtExit() { livePlayer_Leave(); }
    } s_atExit;
}

void livePlayer_Leave(void) {
    constexpr int kSteps = 100;
    constexpr auto kStep = 10ms;        // the time limit of a request does not count the search for the name of a server

    if (!IsOnline()) {
        return;
    }
    static std::atomic<bool> s_isDone{false};
    std::thread([] {
        LeaveAtExit();
        s_isDone = true;
    }).detach();
    for (int i = 0; i < kSteps && !s_isDone; ++i) {
        std::this_thread::sleep_for(kStep);
    }
}

uint32_t livePlayer_GetChangeCount(void) {
    return PlayerScript::Get().IsUsed() ? PlayerScript::Get().Update() : GetState().m_changeCount.load();
}

bool livePlayer_Get(livePlayer* pPlayer) {
    if (PlayerScript::Get().IsUsed()) {
        return PlayerScript::Get().GetPlayer(pPlayer);
    }
    const std::lock_guard lock(GetState().m_mutex);
    const AccountFile& account = GetState().m_account;
    pPlayer->m_xuid = account.m_xuid;
    pPlayer->m_isOnline = GetState().m_isOnline;
    std::snprintf(pPlayer->m_name, sizeof(pPlayer->m_name), "%s", account.m_gamertag.c_str());
    return account.m_xuid != 0;
}

bool livePlayer_ShowSignIn(void) {
    if (PlayerScript::Get().IsUsed()) {
        return PlayerScript::Get().Ask();
    }
    if (GetState().m_isAsking.exchange(true)) {
        return true;
    }
    if (!ShowSignInScreen("", nullptr)) {
        GetState().m_isAsking = false;
        return false;
    }
    return true;
}

bool livePlayer_IsAsking(void) {
    return PlayerScript::Get().IsUsed() ? PlayerScript::Get().IsAsking() : GetState().m_isAsking.load();
}

bool livePlayer_ShowPage(const char* tab, uint64_t xuid) {
    if (!IsOnline()) {
        return false;
    }
    requests::Post(requests::Queue::kReads, [tab = std::string(tab), xuid] {
        const Reply reply = Call("POST", "page-code");
        if (!reply.IsOk()) {
            std::fprintf(stderr, "[live] the page cannot be opened: %s\n", reply.GetMessage().c_str());
            return;
        }
        std::string url;
        {
            const std::lock_guard lock(GetState().m_mutex);
            url = GetState().m_account.m_server;
        }
        url += "/#code=" + Get(reply.m_body, "code", "") + "&tab=" + tab;
        if (xuid != 0) {
            url += "&player=" + ToHex(xuid);
        }
        hostScreens_OpenPage(url.c_str());
    });
    return true;
}

uint32_t livePlayer_GetNewsCount(liveNews news) { return GetState().m_news[news]; }

void livePlayer_SendSettings(const uint32_t* ids, const int32_t* values, uint32_t count) {
    json settings = json::object();
    for (uint32_t i = 0; i < count; ++i) {
        settings[ToHex(ids[i]).substr(8)] = values[i];
    }
    if (count > 0 && IsOnline()) {
        requests::Post(requests::Queue::kReports, [settings] { Call("POST", "settings", {{"settings", settings}}); });
    }
}

void livePlayer_SendAchievements(const uint32_t* ids, uint32_t count) {
    if (count > 0 && IsOnline()) {
        requests::Post(requests::Queue::kReports, [list = std::vector<uint32_t>(ids, ids + count)] {
            Call("POST", "achievements", {{"ids", list}});
        });
    }
}
