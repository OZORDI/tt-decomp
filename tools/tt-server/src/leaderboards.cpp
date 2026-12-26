#include "leaderboards.h"

#include <algorithm>
#include <chrono>
#include <limits>

#include "encoding.h"

namespace ttserver {
namespace {

using json = nlohmann::json;
constexpr std::int64_t kSecondsPerDay = 86400;

std::int64_t AddWithLimit(std::int64_t left, std::int64_t right) {
  constexpr auto kLeast = std::numeric_limits<std::int64_t>::min();
  constexpr auto kMost = std::numeric_limits<std::int64_t>::max();
  if (right > 0 && left > kMost - right) return kMost;
  if (right < 0 && left < kLeast - right) return kLeast;
  return left + right;
}

std::chrono::year GetYear(std::int64_t unix_time) {
  const std::chrono::sys_seconds time{std::chrono::seconds(unix_time)};
  return std::chrono::year_month_day(std::chrono::floor<std::chrono::days>(time)).year();
}

}  // namespace

std::int64_t Leaderboards::GetPeriodNumber(Period period, std::int64_t unix_time) {
  constexpr std::int64_t kFirstMonday = 4;    // 1 January 1970 was a Thursday
  switch (period) {
    case Period::kWeek: return (unix_time / kSecondsPerDay - kFirstMonday + 7) / 7;
    case Period::kYear: return static_cast<int>(GetYear(unix_time));
    case Period::kForever: break;
  }
  return 0;
}

std::int64_t Leaderboards::GetPeriodEnd(Period period, std::int64_t unix_time) {
  using namespace std::chrono;
  switch (period) {
    case Period::kWeek: return (GetPeriodNumber(period, unix_time) * 7 + 4) * kSecondsPerDay;
    case Period::kYear:
      return duration_cast<seconds>(
                 sys_days{(GetYear(unix_time) + years{1}) / January / 1}.time_since_epoch())
          .count();
    case Period::kForever: break;
  }
  return 0;
}

void Leaderboards::Add(std::uint32_t board, std::uint64_t xuid, const Properties& values,
                       std::int64_t now) {
  const auto found = title_.leaderboards.find(board);
  if (found == title_.leaderboards.end() || found->second.is_skill) return;
  const Leaderboard& description = found->second;
  const std::int64_t period = GetPeriodNumber(description.period, now);
  Entry& entry = entries_[board][xuid];
  if (entry.period != period) entry = Entry{.period = period};
  const auto store = [&](std::uint32_t property) {
    const auto value = values.find(property);
    if (value == values.end()) return;
    std::int64_t& stored = entry.values[property];
    stored = title_.IsReplaced(property) ? value->second : AddWithLimit(stored, value->second);
  };
  store(description.rating_property);
  for (const auto& [column, property] : description.columns) {
    (void)column;
    store(property);
  }
  entry.changed = now;
}

bool Leaderboards::AddSkillResult(std::uint32_t mode, const std::vector<Score>& scores,
                                  std::int64_t now) {
  const bool is_known =
      std::any_of(title_.leaderboards.begin(), title_.leaderboards.end(), [mode](const auto& item) {
        return item.second.is_skill && item.second.mode == mode;
      });
  if (!is_known || scores.size() < 2) return false;
  std::vector<SkillResult> results;
  for (const Score& score : scores) {
    SkillEntry& entry = skills_[mode][score.xuid];
    entry.changed = now;
    results.push_back({&entry.rating, score.score, score.team});
  }
  UpdateSkill(results);
  return true;
}

SkillRating Leaderboards::GetSkill(std::uint32_t mode, std::uint64_t xuid) const {
  const auto players = skills_.find(mode);
  if (players == skills_.end()) return {};
  const auto entry = players->second.find(xuid);
  return entry != players->second.end() ? entry->second.rating : SkillRating{};
}

std::optional<std::vector<LeaderboardRow>> Leaderboards::Read(std::uint32_t board,
                                                              std::int64_t now) const {
  const auto found = title_.leaderboards.find(board);
  if (found == title_.leaderboards.end()) return std::nullopt;
  const Leaderboard& description = found->second;

  struct Ordered {
    LeaderboardRow row;
    double order;
    std::int64_t changed;
  };
  std::vector<Ordered> rows;
  if (description.is_skill) {
    if (const auto players = skills_.find(description.mode); players != skills_.end()) {
      for (const auto& [xuid, entry] : players->second) {
        const int level = entry.rating.Level();
        rows.push_back({{.xuid = xuid,
                         .rating = level,
                         .columns = {{kSkillColumn, level}, {kGamesColumn, entry.rating.games}}},
                        entry.rating.Conservative(),
                        entry.changed});
      }
    }
  } else if (const auto entries = entries_.find(board); entries != entries_.end()) {
    const std::int64_t period = GetPeriodNumber(description.period, now);
    for (const auto& [xuid, entry] : entries->second) {
      if (entry.period != period) continue;
      const auto get = [&values = entry.values](std::uint32_t property) {
        const auto value = values.find(property);
        return value != values.end() ? value->second : 0;
      };
      LeaderboardRow row{.xuid = xuid, .rating = get(description.rating_property)};
      for (const auto& [column, property] : description.columns) row.columns[column] = get(property);
      const auto order = static_cast<double>(row.rating);
      rows.push_back({std::move(row), order, entry.changed});
    }
  }
  std::sort(rows.begin(), rows.end(), [](const Ordered& left, const Ordered& right) {
    if (left.order != right.order) return left.order > right.order;
    if (left.changed != right.changed) return left.changed < right.changed;
    return left.row.xuid < right.row.xuid;
  });
  std::vector<LeaderboardRow> result;
  result.reserve(rows.size());
  for (Ordered& entry : rows) {
    result.push_back(std::move(entry.row));
    result.back().rank = static_cast<std::int64_t>(result.size());
  }
  return result;
}

void Leaderboards::Remove(std::uint64_t xuid) {
  for (auto& [board, entries] : entries_) entries.erase(xuid);
  for (auto& [mode, players] : skills_) players.erase(xuid);
}

json Leaderboards::Save() const {
  json document = {{"boards", json::object()}, {"skills", json::object()}};
  for (const auto& [board, entries] : entries_) {
    json& target = document["boards"][ToHex64(board)] = json::object();
    for (const auto& [xuid, entry] : entries) {
      json values = json::object();
      for (const auto& [property, value] : entry.values) values[ToHex64(property)] = value;
      target[ToHex64(xuid)] = {
          {"period", entry.period}, {"changed", entry.changed}, {"values", std::move(values)}};
    }
  }
  for (const auto& [mode, players] : skills_) {
    json& target = document["skills"][ToHex64(mode)] = json::object();
    for (const auto& [xuid, entry] : players) {
      target[ToHex64(xuid)] = {{"mean", entry.rating.mean},
                               {"deviation", entry.rating.deviation},
                               {"games", entry.rating.games},
                               {"changed", entry.changed}};
    }
  }
  return document;
}

void Leaderboards::Load(const json& document) {
  entries_.clear();
  skills_.clear();
  for (const auto& [board, entries] : document.at("boards").items()) {
    auto& target = entries_[static_cast<std::uint32_t>(ParseHex64(board).value())];
    for (const auto& [xuid, stored] : entries.items()) {
      Entry entry{.period = stored.at("period"), .changed = stored.at("changed")};
      for (const auto& [property, value] : stored.at("values").items()) {
        entry.values[static_cast<std::uint32_t>(ParseHex64(property).value())] = value;
      }
      target[ParseHex64(xuid).value()] = std::move(entry);
    }
  }
  for (const auto& [mode, players] : document.at("skills").items()) {
    auto& target = skills_[static_cast<std::uint32_t>(ParseHex64(mode).value())];
    for (const auto& [xuid, stored] : players.items()) {
      target[ParseHex64(xuid).value()] = {.rating = {.mean = stored.at("mean"),
                                                     .deviation = stored.at("deviation"),
                                                     .games = stored.at("games")},
                                          .changed = stored.at("changed")};
    }
  }
}

}  // namespace ttserver
