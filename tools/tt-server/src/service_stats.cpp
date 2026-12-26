#include "service.h"

#include <algorithm>

#include "encoding.h"

namespace ttserver {
namespace {

using json = nlohmann::json;
constexpr std::size_t kMostRows = 100;
constexpr std::size_t kMostViews = 32;

}  // namespace

Response Service::RouteStats(const std::string& method, const Path& path, const http::Request& request,
                             const json& body, const Caller& caller, bool* is_known) {
  if (path[0] == "leaderboards" && method == "GET" && path.size() == 1) return ListLeaderboards();
  if (path[0] == "leaderboards" && path.size() == 2) {
    const std::lock_guard lock(mutex_);
    if (method == "POST" && path[1] == "read") return ReadPlayers(body);
    const auto board = method == "GET" ? ParseDecimal(path[1]) : std::nullopt;
    if (board) return ReadLeaderboard(caller, static_cast<std::uint32_t>(*board), request);
  }
  *is_known = false;
  return {};
}

json Service::DescribeRowLocked(const LeaderboardRow& row) const {
  const auto account = accounts_.find(row.xuid);
  json columns = json::object();
  for (const auto& [column, value] : row.columns) columns[std::to_string(column)] = value;
  return {{"xuid", ToHex64(row.xuid)},
          {"gamertag", account != accounts_.end() ? account->second.gamertag : ""},
          {"rank", row.rank},
          {"rating", row.rating},
          {"columns", std::move(columns)}};
}

// The rows of certain players, one for each of them, also for those who have no entry.
Response Service::ReadPlayers(const json& body) {
  const std::int64_t now = GetUnixTime();
  json views = json::array();
  const json& boards = body.at("boards");
  const json& players = body.at("players");
  if (boards.size() > kMostViews || players.size() > kMostRows) {
    return Fail(400, "too_many", "That is too much for one request.");
  }
  for (const json& board : boards) {
    const auto id = board.get<std::uint32_t>();
    const auto rows = leaderboards_.Read(id, now);
    if (!rows) return Fail(404, "no_leaderboard", "There is no such leaderboard.");
    json list = json::array();
    for (const json& player : players) {
      const std::uint64_t xuid = ParseHex64(player.get<std::string>()).value_or(0);
      const auto row = std::find_if(rows->begin(), rows->end(),
                                    [xuid](const LeaderboardRow& entry) { return entry.xuid == xuid; });
      list.push_back(DescribeRowLocked(row != rows->end() ? *row : LeaderboardRow{.xuid = xuid}));
    }
    views.push_back({{"id", id}, {"total", rows->size()}, {"rows", std::move(list)}});
  }
  return {.body = {{"boards", std::move(views)}}};
}

// ?count=N with rank=N: from there on; around=XUID: with this player in the middle; friends=1.
Response Service::ReadLeaderboard(const Caller& caller, std::uint32_t board,
                                  const http::Request& request) {
  const std::int64_t now = GetUnixTime();
  auto rows = leaderboards_.Read(board, now);
  if (!rows) return Fail(404, "no_leaderboard", "There is no such leaderboard.");
  const auto get_number = [&request](const char* name, std::int64_t other) {
    const auto text = request.query.find(name);
    return text != request.query.end() ? ParseDecimal(text->second).value_or(other) : other;
  };
  const std::size_t total = rows->size();
  const auto count = static_cast<std::size_t>(
      std::clamp<std::int64_t>(get_number("count", 20), 1, static_cast<std::int64_t>(kMostRows)));
  std::size_t first = static_cast<std::size_t>(std::max<std::int64_t>(get_number("rank", 1), 1)) - 1;
  if (request.query.contains("friends")) {
    const auto& friends = accounts_.at(caller.xuid).friends;
    std::erase_if(*rows, [&](const LeaderboardRow& row) {
      const auto relation = friends.find(row.xuid);
      return row.xuid != caller.xuid &&
             (relation == friends.end() || relation->second != FriendState::kFriend);
    });
  }
  if (const auto around = request.query.find("around"); around != request.query.end()) {
    const auto xuid = ParseHex64(around->second);
    const auto row = std::find_if(rows->begin(), rows->end(),
                                  [&](const LeaderboardRow& entry) { return entry.xuid == xuid; });
    if (row == rows->end()) {
      first = rows->size();       // not in the list, so nobody is around him
    } else {
      const auto position = static_cast<std::size_t>(row - rows->begin());
      first = position > count / 2 ? position - count / 2 : 0;
      if (first + count > rows->size()) first = rows->size() > count ? rows->size() - count : 0;
    }
  }
  json list = json::array();
  for (std::size_t i = first; i < rows->size() && list.size() < count; ++i) {
    list.push_back(DescribeRowLocked((*rows)[i]));
  }
  const Period period = title_.leaderboards.at(board).period;
  return {.body = {{"id", board},
                   {"total", total},
                   {"ends", Leaderboards::GetPeriodEnd(period, now)},
                   {"rows", std::move(list)}}};
}

Response Service::ListLeaderboards() const {
  json boards = json::array();
  for (const auto& [id, board] : title_.leaderboards) {
    boards.push_back({{"id", id},
                      {"name", board.name},
                      {"period", board.period == Period::kWeek   ? "week"
                                 : board.period == Period::kYear ? "year"
                                                                 : "forever"},
                      {"is_skill", board.is_skill}});
  }
  return {.body = {{"boards", std::move(boards)}}};
}

}  // namespace ttserver
