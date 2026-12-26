#include "service.h"

#include <algorithm>
#include <cmath>

#include "encoding.h"

namespace ttserver {
namespace {

using json = nlohmann::json;

// XSESSION_CREATE_* of the console
enum SessionFlag : std::uint32_t {
  kUsesPresence = 0x002,
  kUsesStats = 0x004,
  kUsesMatchmaking = 0x008,
  kUsesArbitration = 0x010,
  kInvitesDisabled = 0x100,
  kJoinViaPresenceDisabled = 0x200,
  kJoinInProgressDisabled = 0x400,
};

constexpr std::uint32_t kGameTypeRanked = 0;
constexpr std::uint32_t kMostSlots = 64;
constexpr std::size_t kMostSessionsOfPlayer = 8;
constexpr std::size_t kMostResults = 50;
constexpr std::size_t kMostRecentPlayers = 50;
constexpr std::uint64_t kSessionKind = 0xAE00000000000000;      // the ids of Xbox Live sessions start so

// The result of a player for the skill, as the game writes it.
constexpr std::uint32_t kSkillView = 0xFFFF0000;
constexpr std::uint32_t kRelativeScore = 0x1000800A;
constexpr std::uint32_t kSessionTeam = 0x1000800B;

template <class Value>
void KeepOnly(std::map<std::uint32_t, Value>& values, const std::vector<std::uint32_t>& ids) {
  std::erase_if(values, [&ids](const auto& item) {
    return std::find(ids.begin(), ids.end(), item.first) == ids.end();
  });
}

json ToJson(const auto& values) {
  json object = json::object();
  for (const auto& [id, value] : values) object[ToHex64(id)] = value;
  return object;
}

}  // namespace

Response Service::RouteSession(const std::string& method, const Path& path, const json& body,
                               const Caller& caller, bool* is_known) {
  *is_known = path[0] == "sessions" && method == "POST" && path.size() <= 3;
  if (!*is_known) return {};
  if (!caller.is_console) return Fail(403, "console_only", "Only the game can do this.");
  const std::lock_guard lock(mutex_);
  if (!consoles_.contains(caller.xuid)) return Fail(401, "not_signed_in", "sign in first");
  if (path.size() == 1) return CreateSession(caller, body);
  if (path.size() == 2 && path[1] == "search") return SearchSessions(caller, body);
  if (path.size() == 3) {
    const auto id = ParseHex64(path[1]);
    const auto found = id ? sessions_.find(*id) : sessions_.end();
    if (found == sessions_.end()) return Fail(404, "no_session", "The session has ended.");
    Session& session = found->second;
    const std::string& action = path[2];
    if (action == "attach") return AttachSession(caller, session);
    const auto member = session.members.find(caller.xuid);
    if (member == session.members.end() || !member->second.is_attached) {
      return Fail(403, "not_in_session", "This console has not opened the session.");
    }
    if (action == "modify") return ModifySession(caller, session, body);
    if (action == "join") return ChangeMembers(caller, session, body, true);
    if (action == "leave") return ChangeMembers(caller, session, body, false);
    if (action == "start") return StartSession(caller, session);
    if (action == "end") return EndSession(caller, session);
    if (action == "arbitrate") return Arbitrate(caller, session, body);
    if (action == "stats") return WriteStatistics(caller, session, body);
    if (action == "detach") {
      DetachLocked(session.id, caller.xuid);
      return {};
    }
  }
  *is_known = false;
  return {};
}

std::uint32_t Service::CountSlots(const Session& session, bool is_private) const {
  return static_cast<std::uint32_t>(
      std::count_if(session.members.begin(), session.members.end(), [is_private](const auto& item) {
        return item.second.is_member && item.second.is_private == is_private;
      }));
}

bool Service::HasRoom(const Session& session, bool is_invited) const {
  return CountSlots(session, false) < session.public_slots ||
         (is_invited && CountSlots(session, true) < session.private_slots);
}

json Service::DescribeSessionLocked(const Session& session) const {
  json info = {{"id", ToHex64(session.id)}, {"key", session.key}, {"nonce", ToHex64(session.nonce)}};
  if (const auto host = consoles_.find(session.host); host != consoles_.end()) {
    info["address"] = FormatAddress(host->second.address);
    info["machine"] = host->second.machine;
  }
  return info;
}

void Service::ReadAttributes(Session& session, const json& body) const {
  if (body.contains("contexts")) {
    session.contexts = ReadContexts(body);
    KeepOnly(session.contexts, title_.session_contexts);
  }
  if (body.contains("properties")) {
    session.properties = ReadProperties(body.at("properties"));
    KeepOnly(session.properties, title_.session_properties);
  }
}

Response Service::CreateSession(const Caller& caller, const json& body) {
  const auto count = std::count_if(sessions_.begin(), sessions_.end(), [&](const auto& item) {
    return item.second.members.contains(caller.xuid);
  });
  if (static_cast<std::size_t>(count) >= kMostSessionsOfPlayer) {
    return Fail(429, "too_many_sessions", "This console has too many sessions open.");
  }
  Session session;
  do {
    session.id = kSessionKind | (Random64() & 0x00FFFFFFFFFFFFFF);
  } while (sessions_.contains(session.id));
  session.key = RandomHex(16);
  session.nonce = Random64() | 1;
  session.host = caller.xuid;
  session.flags = body.at("flags").get<std::uint32_t>();
  session.public_slots = std::min(body.at("public_slots").get<std::uint32_t>(), kMostSlots);
  session.private_slots = std::min(body.at("private_slots").get<std::uint32_t>(), kMostSlots);
  session.order = ++next_order_;
  session.members[caller.xuid] = {.is_attached = true, .order = ++next_order_};
  ReadAttributes(session, body);
  const Session& stored = sessions_[session.id] = std::move(session);
  UpdateRelayLocked(stored);
  return {.status = 201, .body = DescribeSessionLocked(stored)};
}

Response Service::AttachSession(const Caller& caller, Session& session) {
  if (session.host == 0) return Fail(410, "no_host", "The host has left the session.");
  Member& member = session.members[caller.xuid];
  if (!member.is_attached) {
    member.is_attached = true;
    member.order = ++next_order_;
    UpdateRelayLocked(session);
  }
  return {.body = DescribeSessionLocked(session)};
}

// What a guest wants is only true for his own console, so nothing changes here.
Response Service::ModifySession(const Caller& caller, Session& session, const json& body) {
  if (session.host == caller.xuid) {
    session.flags = body.at("flags").get<std::uint32_t>();
    session.public_slots = std::min(body.at("public_slots").get<std::uint32_t>(), kMostSlots);
    session.private_slots = std::min(body.at("private_slots").get<std::uint32_t>(), kMostSlots);
    ReadAttributes(session, body);
    TellFriendsLocked(caller.xuid);
  }
  return {};
}

// Every console reports all players, also those of the others. The host's word counts for everybody,
// that of a guest only for himself.
Response Service::ChangeMembers(const Caller& caller, Session& session, const json& body,
                                bool is_joining) {
  const json& players = body.at("players");
  for (const json& player : players) {
    const auto xuid = ParseHex64(player.at("xuid").get<std::string>());
    if (!xuid || !accounts_.contains(*xuid)) return Fail(400, "no_player", "There is no such player.");
    if (*xuid != caller.xuid && session.host != caller.xuid) continue;
    if (is_joining) {
      Member& member = session.members[*xuid];
      const bool is_private = player.value("is_private", false);
      const bool is_there = member.is_member && member.is_private == is_private;
      const std::uint32_t slots = is_private ? session.private_slots : session.public_slots;
      if (!is_there && CountSlots(session, is_private) >= slots) {
        if (!member.is_attached && !member.is_member) session.members.erase(*xuid);
        return Fail(409, "session_full", "The session has no more room.");
      }
      member.is_member = true;
      member.is_private = is_private;
      AddRecentLocked(session, *xuid);
    } else if (const auto member = session.members.find(*xuid); member != session.members.end()) {
      member->second.is_member = false;
      if (!member->second.is_attached) session.members.erase(member);
    }
    TellFriendsLocked(*xuid);
  }
  return {};
}

void Service::AddRecentLocked(const Session& session, std::uint64_t xuid) {
  const auto add = [this](std::uint64_t player, std::uint64_t other) {
    Account* const account = FindAccountLocked(player);
    if (account == nullptr) return;
    std::erase(account->recent, other);
    account->recent.push_front(other);
    if (account->recent.size() > kMostRecentPlayers) account->recent.pop_back();
    is_changed_ = true;
  };
  for (const auto& [other, member] : session.members) {
    if (other != xuid && member.is_member) {
      add(xuid, other);
      add(other, xuid);
    }
  }
}

Response Service::StartSession(const Caller& caller, Session& session) {
  if (session.host == caller.xuid || session.state == SessionState::kLobby) {
    session.state = SessionState::kPlaying;
  }
  session.members[caller.xuid].has_ended = false;
  return {};
}

Response Service::EndSession(const Caller& caller, Session& session) {
  session.members[caller.xuid].has_ended = true;
  const bool is_over =
      std::all_of(session.members.begin(), session.members.end(), [](const auto& item) {
        return !item.second.is_attached || !item.second.is_member || item.second.has_ended;
      });
  if (is_over) {
    CountResultsLocked(session);
    session.state = SessionState::kEnded;
  }
  return {};
}

Response Service::Arbitrate(const Caller& caller, Session& session, const json& body) {
  if (ParseHex64(body.at("nonce").get<std::string>()) != session.nonce) {
    return Fail(403, "wrong_nonce", "This is not the match that was agreed on.");
  }
  if (session.state != SessionState::kLobby) {
    return Fail(409, "already_started", "The match has already started.");
  }
  session.members[caller.xuid].is_registered = true;
  json registrants = json::array();
  for (const auto& [xuid, member] : session.members) {
    if (!member.is_registered) continue;
    const auto console = consoles_.find(xuid);
    registrants.push_back({{"machine", console != consoles_.end() ? console->second.machine : ""},
                           {"players", json::array({ToHex64(xuid)})}});
  }
  return {.body = {{"registrants", std::move(registrants)}}};
}

Response Service::SearchSessions(const Caller& caller, const json& body) {
  const auto contexts = ReadContexts(body);
  const auto properties = ReadProperties(body.value("properties", json::object()));
  const auto most = std::min<std::size_t>(body.value("count", 10u), kMostResults);
  const auto players = std::max(body.value("players", 1u), 1u);
  const auto has_all = [](const auto& wanted, const auto& values) {
    return std::all_of(wanted.begin(), wanted.end(), [&values](const auto& item) {
      const auto value = values.find(item.first);
      return value != values.end() && value->second == item.second;
    });
  };
  const Account& searcher = accounts_.at(caller.xuid);

  struct Match {
    const Session* session;
    double distance;
  };
  std::vector<Match> matches;
  for (const auto& [id, session] : sessions_) {
    const bool is_open = (session.flags & kUsesMatchmaking) != 0 && session.host != 0 &&
                         session.state != SessionState::kEnded &&
                         !(session.state == SessionState::kPlaying &&
                           (session.flags & (kJoinInProgressDisabled | kUsesArbitration)) != 0);
    if (!is_open || session.members.contains(caller.xuid) ||
        CountSlots(session, false) + players > session.public_slots ||
        !has_all(contexts, session.contexts) || !has_all(properties, session.properties)) {
      continue;
    }
    // Nobody finds somebody whom he does not want to hear.
    if (searcher.muted.contains(session.host) || accounts_.at(session.host).muted.contains(caller.xuid)) {
      continue;
    }
    double distance = 0.0;
    const auto type = session.contexts.find(title_.type_context);
    if (type != session.contexts.end() && type->second == kGameTypeRanked) {
      const auto mode = session.contexts.find(title_.mode_context);
      const std::uint32_t number = mode != session.contexts.end() ? mode->second : 0;
      distance = std::abs(leaderboards_.GetSkill(number, caller.xuid).mean -
                          leaderboards_.GetSkill(number, session.host).mean);
    }
    matches.push_back({&session, distance});
  }
  // Ranked matches with an equal opponent first, then those who have waited longest.
  std::stable_sort(matches.begin(), matches.end(), [](const Match& left, const Match& right) {
    return left.distance != right.distance ? left.distance < right.distance
                                           : left.session->order < right.session->order;
  });
  json results = json::array();
  for (const Match& match : matches) {
    if (results.size() == most) break;
    const Session& session = *match.session;
    const std::uint32_t filled = CountSlots(session, false), filled_private = CountSlots(session, true);
    json result = DescribeSessionLocked(session);
    result.erase("nonce");
    result["host_name"] = accounts_.at(session.host).gamertag;
    result["filled_public"] = filled;
    result["open_public"] = session.public_slots - filled;
    result["filled_private"] = filled_private;
    result["open_private"] =
        session.private_slots > filled_private ? session.private_slots - filled_private : 0;
    result["contexts"] = ToJson(session.contexts);
    result["properties"] = ToJson(session.properties);
    results.push_back(std::move(result));
  }
  return {.body = {{"sessions", std::move(results)}}};
}

const Service::Session* Service::FindJoinableLocked(std::uint64_t xuid, bool is_invited) const {
  const Session* best = nullptr;
  for (const auto& [id, session] : sessions_) {
    const auto member = session.members.find(xuid);
    if (member == session.members.end() || !member->second.is_attached || !member->second.is_member ||
        session.host == 0 || (session.flags & kUsesPresence) == 0 ||
        (session.flags & (is_invited ? kInvitesDisabled : kJoinViaPresenceDisabled)) != 0 ||
        session.state == SessionState::kEnded || !HasRoom(session, is_invited) ||
        (session.state == SessionState::kPlaying &&
         (session.flags & (kJoinInProgressDisabled | kUsesArbitration)) != 0)) {
      continue;
    }
    if (best == nullptr || session.order > best->order) best = &session;
  }
  return best;
}

// ---------------------------------------------------------------------------------------------
// Results
// ---------------------------------------------------------------------------------------------

Response Service::WriteStatistics(const Caller& caller, Session& session, const json& body) {
  constexpr std::size_t kMostViews = 32;
  const auto xuid = ParseHex64(body.at("xuid").get<std::string>());
  const auto subject = xuid ? session.members.find(*xuid) : session.members.end();
  if (subject == session.members.end() && (!xuid || !accounts_.contains(*xuid))) {
    return Fail(400, "no_player", "There is no such player.");
  }
  if ((session.flags & kUsesStats) == 0 || session.state != SessionState::kPlaying ||
      session.members[caller.xuid].has_ended) {
    return Fail(409, "not_playing", "Results can only be written during a match.");
  }
  Views& views = session.reports[*xuid][caller.xuid];
  for (const json& view : body.at("views")) {
    if (views.size() >= kMostViews) break;
    Properties& values = views[view.at("id").get<std::uint32_t>()];
    for (const auto& [id, value] : ReadProperties(view.at("properties"))) values[id] = value;
  }
  return {};
}

// The consoles can disagree, and a changed game can lie. In a ranked match the result that most of them
// report counts, and with as many on both sides what the opponents say about a player. In other matches it
// is what the player's own console says, or else the host.
void Service::CountResultsLocked(Session& session) {
  const std::int64_t now = GetUnixTime();
  const bool is_arbitrated = (session.flags & kUsesArbitration) != 0;
  std::vector<Leaderboards::Score> scores;
  for (const auto& [xuid, reports] : session.reports) {
    if (!accounts_.contains(xuid)) continue;
    const Views* chosen = nullptr;
    if (is_arbitrated) {
      double most = 0.0;
      for (const auto& [reporter, views] : reports) {
        double votes = 0.0;
        for (const auto& [other, other_views] : reports) {
          if (other_views == views) votes += other == xuid ? 0.5 : 1.0;
        }
        if (votes > most) {
          most = votes;
          chosen = &views;
        }
      }
    } else {
      auto report = reports.find(xuid);
      if (report == reports.end()) report = reports.find(session.host);
      if (report == reports.end()) report = reports.begin();
      chosen = &report->second;
    }
    if (chosen == nullptr) continue;
    for (const auto& [view, values] : *chosen) {
      if (view != kSkillView) {
        leaderboards_.Add(view, xuid, values, now);
      } else if (const auto score = values.find(kRelativeScore); score != values.end()) {
        const auto team = values.find(kSessionTeam);
        scores.push_back({xuid, score->second,
                          team != values.end() ? team->second : static_cast<std::int64_t>(xuid)});
      }
    }
    is_changed_ = true;
  }
  const auto type = session.contexts.find(title_.type_context);
  const auto mode = session.contexts.find(title_.mode_context);
  if (type != session.contexts.end() && type->second == kGameTypeRanked &&
      mode != session.contexts.end()) {
    leaderboards_.AddSkillResult(mode->second, scores, now);
  }
  session.reports.clear();
}

// ---------------------------------------------------------------------------------------------
// End
// ---------------------------------------------------------------------------------------------

void Service::DetachLocked(std::uint64_t id, std::uint64_t xuid) {
  const auto found = sessions_.find(id);
  if (found == sessions_.end()) return;
  Session& session = found->second;
  session.members.erase(xuid);
  if (session.host == xuid) session.host = 0;
  UpdateRelayLocked(session);
  DropIfEmptyLocked(id);
  TellFriendsLocked(xuid);
}

void Service::DropIfEmptyLocked(std::uint64_t id) {
  const auto found = sessions_.find(id);
  if (found == sessions_.end()) return;
  Session& session = found->second;
  const bool has_console = std::any_of(session.members.begin(), session.members.end(),
                                       [](const auto& item) { return item.second.is_attached; });
  // Those who are left have written their results: nobody has to wait for a player who is gone.
  const bool is_over =
      !session.reports.empty() &&
      std::all_of(session.members.begin(), session.members.end(), [](const auto& item) {
        return !item.second.is_attached || !item.second.is_member || item.second.has_ended;
      });
  if (is_over) {
    CountResultsLocked(session);
    session.state = SessionState::kEnded;
  }
  if (!has_console) {
    relay_.SetSession(id, {}, 0);
    sessions_.erase(found);
  }
}

void Service::UpdateRelayLocked(const Session& session) {
  std::set<std::uint32_t> addresses;
  for (const auto& [xuid, member] : session.members) {
    const auto console = consoles_.find(xuid);
    if (member.is_attached && console != consoles_.end()) addresses.insert(console->second.address);
  }
  const auto host = consoles_.find(session.host);
  relay_.SetSession(session.id, addresses, host != consoles_.end() ? host->second.address : 0);
}

}  // namespace ttserver
