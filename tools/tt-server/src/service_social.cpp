#include "service.h"

#include <algorithm>

#include "encoding.h"

namespace ttserver {
namespace {

using json = nlohmann::json;

constexpr std::size_t kMostEvents = 64;
constexpr std::size_t kMostFriends = 100;
constexpr std::size_t kMostInvites = 20;        // that wait for one player
constexpr std::size_t kMostSettings = 64;

std::optional<std::uint64_t> GetXuid(const json& body) {
  const auto text = body.find("xuid");
  return text != body.end() && text->is_string() ? ParseHex64(text->get<std::string>()) : std::nullopt;
}

}  // namespace

Response Service::RouteSocial(const std::string& method, const Path& path,
                              const http::Request& request, const json& body, const Caller& caller,
                              bool* is_known) {
  const std::string& first = path[0];
  const bool is_get = method == "GET", is_post = method == "POST", is_delete = method == "DELETE";
  const auto id = path.size() >= 2 ? ParseHex64(path[1]) : std::nullopt;
  const std::string action = path.size() >= 3 ? path[2] : std::string();
  const std::lock_guard lock(mutex_);
  if (!accounts_.contains(caller.xuid)) return Fail(401, "not_signed_in", "sign in first");

  if (path.size() == 1) {
    if (first == "events" && is_get) return GetEvents(request, caller);
    if (first == "friends" && is_get) return ListFriends(caller);
    if (first == "friends" && is_post) return AddFriend(caller, body);
    if (first == "invites" && is_get) return ListInvites(caller);
    if (first == "invites" && is_post) return SendInvite(caller, body);
    if (first == "muted" && is_get) return ListMuted(caller);
    if (first == "recent" && is_get) return ListRecent(caller);
    if (first == "presence" && is_post) return SetPresence(caller, body);
    if (first == "settings" && is_post) return SetSettings(caller, body);
    if (first == "achievements" && is_post) return AddAchievements(caller, body);
  } else if (path.size() == 2 && id) {
    if (first == "friends" && is_delete) return RemoveFriend(caller, *id);
    if (first == "muted" && (is_post || is_delete)) return SetMuted(caller, *id, is_post);
    if (first == "invites" && is_delete) return AnswerInvite(caller, *id, false);
    if (first == "players" && is_get) return GetPlayer(caller, *id);
  } else if (path.size() == 3 && id) {
    if (first == "friends" && action == "join" && is_post) return JoinFriend(caller, *id);
    if (first == "invites" && action == "accept" && is_post) return AnswerInvite(caller, *id, true);
    if (first == "players" && action == "achievements" && is_get) return GetAchievements(*id);
    if (first == "players" && action == "settings" && is_get) return GetPlayerSettings(*id);
  }
  *is_known = false;
  return {};
}

// ---------------------------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------------------------

// Those with a higher number than "after"; the caller gives the last one it knows.
Response Service::GetEvents(const http::Request& request, const Caller& caller) {
  if (!caller.is_console) return Fail(403, "console_only", "Only the game can do this.");
  const auto text = request.query.find("after");
  const auto after = text != request.query.end() ? ParseDecimal(text->second) : std::int64_t{0};
  if (!after || *after < 0) return Fail(400, "bad_request", "\"after\" has to be a number");
  std::deque<Event>& events = consoles_.at(caller.xuid).events;
  while (!events.empty() && events.front().id <= static_cast<std::uint64_t>(*after)) events.pop_front();
  json list = json::array();
  for (const Event& event : events) {
    json body = event.body;
    body["id"] = event.id;
    list.push_back(std::move(body));
  }
  return {.body = {{"events", std::move(list)}}};
}

void Service::AddEventLocked(std::uint64_t xuid, json body) {
  const auto console = consoles_.find(xuid);
  if (console == consoles_.end()) return;
  std::deque<Event>& events = console->second.events;
  // Lists are read anew anyway, so one event for any number of changes is enough.
  if (body.size() == 1) std::erase_if(events, [&body](const Event& event) { return event.body == body; });
  events.push_back({++next_event_, std::move(body)});
  if (events.size() > kMostEvents) events.pop_front();
  ++event_generation_;
}

void Service::TellFriendsLocked(std::uint64_t xuid) {
  const Account* const account = FindAccountLocked(xuid);
  if (account == nullptr) return;
  for (const auto& [other, state] : account->friends) {
    if (state == FriendState::kFriend) AddEventLocked(other, {{"type", "friends"}});
  }
}

// ---------------------------------------------------------------------------------------------
// Friends
// ---------------------------------------------------------------------------------------------

std::string Service::DescribePresenceLocked(std::uint64_t xuid) const {
  const auto console = consoles_.find(xuid);
  if (console == consoles_.end()) return "Offline";
  return title_.DescribePresence(console->second.contexts, console->second.properties);
}

json Service::DescribePlayerLocked(const Caller& caller, const Account& account) const {
  std::uint32_t gamerscore = 0;
  for (const auto& [id, time] : account.achievements) {
    if (const auto achievement = title_.achievements.find(id); achievement != title_.achievements.end()) {
      gamerscore += achievement->second.gamerscore;
    }
  }
  const Account& self = accounts_.at(caller.xuid);
  const auto relation = self.friends.find(account.xuid);
  const char* friend_state = "none";
  if (relation != self.friends.end()) {
    friend_state = relation->second == FriendState::kFriend  ? "friend"
                   : relation->second == FriendState::kAsked ? "asked"
                                                             : "is_asking";
  }
  json player = {{"xuid", ToHex64(account.xuid)},
                 {"gamertag", account.gamertag},
                 {"gamerscore", gamerscore},
                 {"is_self", account.xuid == caller.xuid},
                 {"is_muted", self.muted.contains(account.xuid)},
                 {"friend", friend_state}};
  // Where somebody is and what he does is for his friends only.
  if (relation != self.friends.end() && relation->second == FriendState::kFriend) {
    const Session* const session = FindJoinableLocked(account.xuid, false);
    player["is_online"] = consoles_.contains(account.xuid);
    player["presence"] = DescribePresenceLocked(account.xuid);
    player["last_online"] = account.last_online;
    player["session"] = session != nullptr ? ToHex64(session->id) : ToHex64(0);
    player["is_joinable"] = session != nullptr && !session->members.contains(caller.xuid);
  }
  return player;
}

Response Service::ListFriends(const Caller& caller) {
  const Account& self = accounts_.at(caller.xuid);
  json friends = json::array();
  for (const auto& [xuid, state] : self.friends) {
    if (const Account* const other = FindAccountLocked(xuid)) {
      friends.push_back(DescribePlayerLocked(caller, *other));
    }
  }
  std::stable_sort(friends.begin(), friends.end(), [](const json& left, const json& right) {
    const bool is_left_online = left.value("is_online", false);
    const bool is_right_online = right.value("is_online", false);
    if (is_left_online != is_right_online) return is_left_online;
    return ToLower(left.at("gamertag").get<std::string>()) < ToLower(right.at("gamertag").get<std::string>());
  });
  return {.body = {{"friends", std::move(friends)},
                   {"can_invite", FindJoinableLocked(caller.xuid, true) != nullptr}}};
}

// Asks somebody, or says yes to somebody who has asked.
Response Service::AddFriend(const Caller& caller, const json& body) {
  const auto xuid = GetXuid(body);
  Account* const other = xuid ? FindAccountLocked(*xuid)
                              : FindAccountLocked(std::string_view(body.value("gamertag", std::string())));
  if (other == nullptr) return Fail(404, "no_player", "There is no player with this gamertag.");
  if (other->xuid == caller.xuid) return Fail(400, "is_self", "That is you.");
  Account& self = accounts_.at(caller.xuid);
  const auto relation = self.friends.find(other->xuid);
  if (relation != self.friends.end() && relation->second != FriendState::kIsAsking) return {};
  if (relation != self.friends.end()) {
    relation->second = FriendState::kFriend;
    other->friends[caller.xuid] = FriendState::kFriend;
    AddEventLocked(caller.xuid, {{"type", "friends"}});
  } else {
    if (self.friends.size() >= kMostFriends || other->friends.size() >= kMostFriends) {
      return Fail(409, "list_full", "One of the two lists of friends is full.");
    }
    self.friends[other->xuid] = FriendState::kAsked;
    // Somebody who has muted this player does not see that he asks.
    if (!other->muted.contains(caller.xuid)) other->friends[caller.xuid] = FriendState::kIsAsking;
  }
  is_changed_ = true;
  AddEventLocked(other->xuid, {{"type", "friends"}});
  return {};
}

Response Service::RemoveFriend(const Caller& caller, std::uint64_t other) {
  accounts_.at(caller.xuid).friends.erase(other);
  if (Account* const account = FindAccountLocked(other)) account->friends.erase(caller.xuid);
  is_changed_ = true;
  AddEventLocked(caller.xuid, {{"type", "friends"}});
  AddEventLocked(other, {{"type", "friends"}});
  return {};
}

Response Service::JoinFriend(const Caller& caller, std::uint64_t other) {
  const Account& self = accounts_.at(caller.xuid);
  const auto relation = self.friends.find(other);
  if (relation == self.friends.end() || relation->second != FriendState::kFriend) {
    return Fail(403, "no_friend", "Only friends can be joined.");
  }
  const Session* const session = FindJoinableLocked(other, false);
  if (session == nullptr) return Fail(409, "not_joinable", "This match cannot be joined now.");
  if (!consoles_.contains(caller.xuid)) return Fail(409, "game_not_running", "Start the game first.");
  AddEventLocked(caller.xuid, {{"type", "join"},
                               {"is_invited", false},
                               {"inviter", ToHex64(other)},
                               {"session", DescribeSessionLocked(*session)}});
  return {};
}

// ---------------------------------------------------------------------------------------------
// Invitations
// ---------------------------------------------------------------------------------------------

Response Service::ListInvites(const Caller& caller) {
  json invites = json::array();
  for (const auto& [id, invite] : invites_) {
    const Account* const from = FindAccountLocked(invite.from);
    if (invite.to != caller.xuid || from == nullptr || !sessions_.contains(invite.session)) continue;
    invites.push_back({{"id", ToHex64(id)},
                       {"from", ToHex64(invite.from)},
                       {"gamertag", from->gamertag},
                       {"created", invite.created}});
  }
  return {.body = {{"invites", std::move(invites)}}};
}

Response Service::SendInvite(const Caller& caller, const json& body) {
  const auto to = GetXuid(body);
  const Account* const other = to ? FindAccountLocked(*to) : nullptr;
  if (other == nullptr) return Fail(404, "no_player", "There is no such player.");
  const Session* const session = FindJoinableLocked(caller.xuid, true);
  if (session == nullptr) {
    return Fail(409, "no_session", "Open a match that has room first, then invite.");
  }
  if (other->muted.contains(caller.xuid)) return {};    // he never hears of it
  std::size_t waiting = 0;
  for (const auto& [id, invite] : invites_) {
    if (invite.to != *to) continue;
    ++waiting;
    if (invite.from == caller.xuid && invite.session == session->id) return {};
  }
  if (waiting >= kMostInvites) return Fail(409, "list_full", "This player has too many invitations.");
  Invite invite{.id = Random64() | 1,
                .from = caller.xuid,
                .to = *to,
                .session = session->id,
                .created = GetUnixTime()};
  AddEventLocked(*to, {{"type", "invite"},
                       {"invite", ToHex64(invite.id)},
                       {"gamertag", accounts_.at(caller.xuid).gamertag}});
  invites_[invite.id] = invite;
  return {.status = 201};
}

Response Service::AnswerInvite(const Caller& caller, std::uint64_t id, bool is_accepted) {
  const auto found = invites_.find(id);
  if (found == invites_.end() || found->second.to != caller.xuid) {
    return Fail(404, "no_invite", "This invitation is no longer valid.");
  }
  if (!is_accepted) {
    invites_.erase(found);
    return {};
  }
  if (!consoles_.contains(caller.xuid)) return Fail(409, "game_not_running", "Start the game first.");
  const Invite invite = found->second;
  const auto session = sessions_.find(invite.session);
  invites_.erase(found);
  if (session == sessions_.end() || session->second.host == 0) {
    return Fail(410, "no_session", "The match is over.");
  }
  if (!HasRoom(session->second, true)) return Fail(409, "session_full", "The match has no more room.");
  AddEventLocked(caller.xuid, {{"type", "join"},
                               {"is_invited", true},
                               {"inviter", ToHex64(invite.from)},
                               {"session", DescribeSessionLocked(session->second)}});
  return {};
}

// ---------------------------------------------------------------------------------------------
// Players
// ---------------------------------------------------------------------------------------------

Response Service::SetPresence(const Caller& caller, const json& body) {
  if (!caller.is_console) return Fail(403, "console_only", "Only the game can do this.");
  Console& console = consoles_.at(caller.xuid);
  const std::string old = DescribePresenceLocked(caller.xuid);
  console.contexts = ReadContexts(body);
  console.properties = ReadProperties(body.value("properties", json::object()));
  if (DescribePresenceLocked(caller.xuid) != old) TellFriendsLocked(caller.xuid);
  return {};
}

Response Service::SetMuted(const Caller& caller, std::uint64_t other, bool is_muted) {
  if (is_muted && (!accounts_.contains(other) || other == caller.xuid)) {
    return Fail(404, "no_player", "There is no such player.");
  }
  auto& muted = accounts_.at(caller.xuid).muted;
  if (is_muted) {
    muted.insert(other);
  } else {
    muted.erase(other);
  }
  is_changed_ = true;
  AddEventLocked(caller.xuid, {{"type", "muted"}});
  return {};
}

Response Service::ListMuted(const Caller& caller) {
  json players = json::array();
  for (const std::uint64_t xuid : accounts_.at(caller.xuid).muted) {
    if (const Account* const other = FindAccountLocked(xuid)) {
      players.push_back({{"xuid", ToHex64(xuid)}, {"gamertag", other->gamertag}});
    }
  }
  return {.body = {{"players", std::move(players)}}};
}

Response Service::ListRecent(const Caller& caller) {
  json players = json::array();
  for (const std::uint64_t xuid : accounts_.at(caller.xuid).recent) {
    if (const Account* const other = FindAccountLocked(xuid)) {
      players.push_back(DescribePlayerLocked(caller, *other));
    }
  }
  return {.body = {{"players", std::move(players)}}};
}

Response Service::GetPlayer(const Caller& caller, std::uint64_t xuid) {
  const Account* const account = FindAccountLocked(xuid);
  if (account == nullptr) return Fail(404, "no_player", "There is no such player.");
  json player = DescribePlayerLocked(caller, *account);
  player["achievement_count"] = account->achievements.size();
  player["member_since"] = account->created;
  json skills = json::array();
  for (const auto& [id, board] : title_.leaderboards) {
    if (!board.is_skill) continue;
    const SkillRating rating = leaderboards_.GetSkill(board.mode, xuid);
    skills.push_back({{"name", board.name}, {"level", rating.Level()}, {"games", rating.games}});
  }
  player["skills"] = std::move(skills);
  return {.body = std::move(player)};
}

// Settings of the profile in the game: whoever plays with somebody may read them, as on the console.
Response Service::GetPlayerSettings(std::uint64_t xuid) {
  const Account* const account = FindAccountLocked(xuid);
  if (account == nullptr) return Fail(404, "no_player", "There is no such player.");
  json settings = json::object();
  for (const auto& [id, value] : account->settings) settings[ToHex64(id)] = value;
  return {.body = {{"settings", std::move(settings)}}};
}

Response Service::SetSettings(const Caller& caller, const json& body) {
  auto& settings = accounts_.at(caller.xuid).settings;
  for (const auto& [id, value] : body.at("settings").items()) {
    const auto number = ParseHex64(id);
    if (!number || settings.size() >= kMostSettings) continue;
    settings[static_cast<std::uint32_t>(*number)] = value.get<std::int32_t>();
  }
  is_changed_ = true;
  return {};
}

// ---------------------------------------------------------------------------------------------
// Achievements
// ---------------------------------------------------------------------------------------------

Response Service::AddAchievements(const Caller& caller, const json& body) {
  if (!caller.is_console) return Fail(403, "console_only", "Only the game can do this.");
  auto& achievements = accounts_.at(caller.xuid).achievements;
  const std::int64_t now = GetUnixTime();
  json added = json::array();
  for (const json& entry : body.at("ids")) {
    const auto id = entry.get<std::uint32_t>();
    if (!title_.achievements.contains(id)) return Fail(400, "no_achievement", "There is no such achievement.");
    if (achievements.emplace(id, now).second) added.push_back(id);
  }
  is_changed_ = is_changed_ || !added.empty();
  return {.body = {{"added", std::move(added)}}};
}

Response Service::GetAchievements(std::uint64_t xuid) {
  const Account* const account = FindAccountLocked(xuid);
  if (account == nullptr) return Fail(404, "no_player", "There is no such player.");
  json list = json::array();
  for (const auto& [id, achievement] : title_.achievements) {
    const auto achieved = account->achievements.find(id);
    list.push_back({{"id", id},
                    {"name", achievement.name},
                    {"gamerscore", achievement.gamerscore},
                    {"achieved", achieved != account->achievements.end() ? achieved->second : 0}});
  }
  return {.body = {{"achievements", std::move(list)}}};
}

}  // namespace ttserver
