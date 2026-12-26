// What Xbox Live did for the game: accounts, friends, sessions, statistics and achievements.
// Requests come in as HTTP with JSON bodies; docs in README.md. One lock guards all state.
#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "http_runtime.h"
#include "leaderboards.h"
#include "persistent_state.h"
#include "relay.h"
#include "title.h"

namespace ttserver {

struct Response {
  int status = 200;
  nlohmann::json body = nlohmann::json::object();
  std::string text;                 // sent instead of `body` if there is a type
  std::string content_type;
};

struct ServiceOptions {
  std::string server_name = "Table Tennis Server";
  bool is_signup_open = true;
  std::string signup_code;          // empty: none is asked for
  int sign_in_attempts = 10;        // of one address in a row, then one every six seconds
  // Consoles that say nothing for so long are gone.
  std::chrono::seconds console_timeout{75};
};

class Service {
 public:
  using Clock = std::chrono::steady_clock;
  using Json = nlohmann::json;

  // `state` may be null: then nothing is kept. All three must live longer than the service.
  Service(const Title& title, Relay& relay, PersistentState* state, ServiceOptions options);
  ~Service();
  Service(const Service&) = delete;
  Service& operator=(const Service&) = delete;

  // Reads the stored state. False, with a text, if it cannot be understood.
  bool Load(std::string* error);
  void Start();                     // the thread that looks for consoles that are gone, and saves
  void Stop();

  Response Handle(const http::Request& request);
  // Changes whenever there may be a new event for somebody.
  std::uint64_t event_generation() const { return event_generation_; }
  // Empty if the request has no valid token.
  std::string GetOwner(const http::Request& request);

  // For the owner of the server. Empty if there is no such player.
  std::string ResetPassword(std::string_view gamertag);
  // Forgets consoles that are gone. For the thread, and for tests.
  void Sweep(Clock::time_point now);

 private:
  enum class FriendState { kFriend, kAsked, kIsAsking };    // kAsked: this player has asked the other
  struct Account {
    std::uint64_t xuid = 0;
    std::uint32_t address = 0;                              // of his console, always the same
    std::string gamertag;
    std::string salt;
    std::string password_hash;
    std::int64_t created = 0;
    std::int64_t last_online = 0;
    std::map<std::uint64_t, FriendState> friends;
    std::set<std::uint64_t> muted;
    std::map<std::uint32_t, std::int64_t> achievements;     // and when
    std::map<std::uint32_t, std::int32_t> settings;
    std::deque<std::uint64_t> recent;                       // met in sessions, the last one first
  };
  struct RefreshToken {
    std::uint64_t xuid = 0;
    std::int64_t expires = 0;
  };
  struct Access {
    std::uint64_t xuid = 0;
    std::string machine;            // empty: the web page
    Clock::time_point expires{};
  };
  struct Event {
    std::uint64_t id = 0;
    Json body;
  };
  // A player who is signed in with the game.
  struct Console {
    std::string machine;
    std::uint32_t address = 0;      // that of the account
    Relay::Credentials credentials;
    Clock::time_point last_heard{};
    std::string run;    // chosen by the game at each start, may be empty
    std::map<std::uint32_t, std::uint32_t> contexts;
    std::map<std::uint32_t, std::int64_t> properties;
    std::deque<Event> events;
  };
  struct Member {
    bool is_attached = false;       // this console has opened the session itself
    bool is_member = false;         // has a slot
    bool is_private = false;
    bool is_registered = false;     // for arbitration
    bool is_playing = false;        // has started the match and not ended it
    std::uint64_t order = 0;
  };
  using Views = std::map<std::uint32_t, Properties>;
  enum class SessionState { kLobby, kPlaying, kEnded };
  struct Session {
    std::uint64_t id = 0;
    std::string key;
    std::uint64_t nonce = 0;
    std::uint64_t host = 0;         // 0: has left
    std::uint32_t flags = 0;
    std::uint32_t public_slots = 0;
    std::uint32_t private_slots = 0;
    std::map<std::uint32_t, std::uint32_t> contexts;
    std::map<std::uint32_t, std::int64_t> properties;
    SessionState state = SessionState::kLobby;
    std::uint64_t order = 0;
    std::map<std::uint64_t, Member> members;
    // What each console (second key) says about the result of a player (first key).
    std::map<std::uint64_t, std::map<std::uint64_t, Views>> reports;
  };
  struct Invite {
    std::uint64_t id = 0;
    std::uint64_t from = 0;
    std::uint64_t to = 0;
    std::uint64_t session = 0;
    std::int64_t created = 0;
  };
  struct Allowance {
    double left = 0.0;
    Clock::time_point refilled{};
  };
  struct Caller {
    std::uint64_t xuid = 0;
    bool is_console = false;
  };
  using Path = std::vector<std::string>;

  // service.cpp: requests, accounts and tokens
  Response Route(const http::Request& request, const Path& path);
  Response GetInfo() const;
  Response CreateAccount(const http::Request& request, const Json& body);
  Response SignIn(const http::Request& request, const Json& body);
  Response GetToken(const Json& body);
  Response SignOut(const Json& body);
  Response LeaveConsole(const Caller& caller);
  Response ChangePassword(const Caller& caller, const Json& body);
  Response DeleteAccount(const Caller& caller, const Json& body);
  Response MakePageCode(const Caller& caller);
  Response UsePageCode(const Json& body);
  bool TakeSignInAttempt(const std::string& address);
  std::optional<Caller> FindCallerLocked(const http::Request& request);
  std::string AddRefreshTokenLocked(std::uint64_t xuid);
  Account* FindAccountLocked(std::uint64_t xuid);
  Account* FindAccountLocked(std::string_view gamertag);
  std::uint32_t MakeAddressLocked() const;
  void DropConsoleLocked(std::uint64_t xuid);
  void ClosePlayerLocked(std::uint64_t xuid, bool with_refresh_tokens);
  Json Save() const;
  void SaveIfChanged(bool is_forced);
  void Main();

  // service_social.cpp: friends, invitations, presence, achievements
  Response RouteSocial(const std::string& method, const Path& path, const http::Request& request,
                       const Json& body, const Caller& caller, bool* is_known);
  Response GetEvents(const http::Request& request, const Caller& caller);
  Response ListFriends(const Caller& caller);
  Response AddFriend(const Caller& caller, const Json& body);
  Response RemoveFriend(const Caller& caller, std::uint64_t other);
  Response JoinFriend(const Caller& caller, std::uint64_t other);
  Response ListInvites(const Caller& caller);
  Response SendInvite(const Caller& caller, const Json& body);
  Response AnswerInvite(const Caller& caller, std::uint64_t id, bool is_accepted);
  Response SetPresence(const Caller& caller, const Json& body);
  Response SetMuted(const Caller& caller, std::uint64_t other, bool is_muted);
  Response ListMuted(const Caller& caller);
  Response ListRecent(const Caller& caller);
  Response GetPlayer(const Caller& caller, std::uint64_t xuid);
  Response GetPlayerSettings(std::uint64_t xuid);
  Response SetSettings(const Caller& caller, const Json& body);
  Response AddAchievements(const Caller& caller, const Json& body);
  Response GetAchievements(std::uint64_t xuid);
  Json DescribePlayerLocked(const Caller& caller, const Account& account) const;
  std::string DescribePresenceLocked(std::uint64_t xuid) const;
  void AddEventLocked(std::uint64_t xuid, Json body);
  void TellFriendsLocked(std::uint64_t xuid);

  // service_sessions.cpp
  Response RouteSession(const std::string& method, const Path& path, const Json& body,
                        const Caller& caller, bool* is_known);
  Response CreateSession(const Caller& caller, const Json& body);
  Response SearchSessions(const Caller& caller, const Json& body);
  Response AttachSession(const Caller& caller, Session& session);
  Response ModifySession(const Caller& caller, Session& session, const Json& body);
  Response ChangeMembers(const Caller& caller, Session& session, const Json& body, bool is_joining);
  Response StartSession(const Caller& caller, Session& session);
  Response EndSession(const Caller& caller, Session& session);
  Response Arbitrate(const Caller& caller, Session& session, const Json& body);
  Response WriteStatistics(const Caller& caller, Session& session, const Json& body);
  void ReadAttributes(Session& session, const Json& body) const;
  // Both may delete the session.
  void DetachLocked(std::uint64_t session, std::uint64_t xuid);
  void DropIfEmptyLocked(std::uint64_t session);
  void UpdateRelayLocked(const Session& session);
  void FinishIfOver(Session& session);
  void CountResultsLocked(Session& session);
  void AddRecentLocked(const Session& session, std::uint64_t xuid);
  const Session* FindJoinableLocked(std::uint64_t xuid, bool is_invited) const;
  std::uint32_t CountSlots(const Session& session, bool is_private) const;
  bool HasRoom(const Session& session, bool is_invited) const;
  Json DescribeSessionLocked(const Session& session) const;

  // service_stats.cpp
  Response RouteStats(const std::string& method, const Path& path, const http::Request& request,
                      const Json& body, const Caller& caller, bool* is_known);
  Response ReadPlayers(const Json& body);
  Response ReadLeaderboard(const Caller& caller, std::uint32_t board, const http::Request& request);
  Response ListLeaderboards() const;
  Json DescribeRowLocked(const LeaderboardRow& row) const;

  const Title& title_;
  Relay& relay_;
  PersistentState* const state_;
  const ServiceOptions options_;

  mutable std::mutex mutex_;        // for everything below
  std::mutex save_mutex_;           // one thread writes the file; taken before mutex_
  std::mutex password_mutex_;       // one password at a time: its hash takes 32 MB
  std::map<std::uint64_t, Account> accounts_;
  std::unordered_map<std::string, std::uint64_t> gamertags_;            // in lower case
  std::unordered_map<std::string, RefreshToken> refresh_tokens_;        // by the hash of the token
  std::unordered_map<std::string, Access> access_tokens_;               // the same
  std::unordered_map<std::string, std::pair<std::uint64_t, Clock::time_point>> page_codes_;
  std::map<std::uint64_t, Console> consoles_;                           // by the xuid of the player
  std::map<std::uint64_t, Session> sessions_;
  std::map<std::uint64_t, Invite> invites_;
  std::unordered_map<std::string, Allowance> sign_ins_;                 // by address
  Leaderboards leaderboards_;
  std::uint64_t next_event_ = 0;
  std::uint64_t next_order_ = 0;
  bool is_changed_ = false;         // since the last save
  Clock::time_point last_sweep_{};

  std::atomic<std::uint64_t> event_generation_{0};
  std::condition_variable condition_;
  bool is_stopping_ = false;
  std::thread thread_;
};

// Small helpers of the files service*.cpp
std::int64_t GetUnixTime();
Response Fail(int status, std::string_view code, std::string_view message);
std::map<std::uint32_t, std::uint32_t> ReadContexts(const nlohmann::json& body);
std::map<std::uint32_t, std::int64_t> ReadProperties(const nlohmann::json& values);
std::string FormatAddress(std::uint32_t address);

}  // namespace ttserver
