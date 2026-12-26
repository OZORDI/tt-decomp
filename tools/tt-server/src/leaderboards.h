// The leaderboards of one title. Those of a week or a year start anew with the next one.
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include <nlohmann/json.hpp>

#include "skill.h"
#include "title.h"

namespace ttserver {

using Properties = std::map<std::uint32_t, std::int64_t>;

struct LeaderboardRow {
  std::uint64_t xuid = 0;
  std::int64_t rank = 0;      // the first is 1; 0: the player has no entry
  std::int64_t rating = 0;
  std::map<std::uint16_t, std::int64_t> columns;
};

class Leaderboards {
 public:
  // The columns of every leaderboard of skill.
  static constexpr std::uint16_t kSkillColumn = 61;
  static constexpr std::uint16_t kGamesColumn = 62;

  explicit Leaderboards(const Title& title) : title_(title) {}

  // Adds the results of a session. Unknown leaderboards and properties are ignored.
  void Add(std::uint32_t board, std::uint64_t xuid, const Properties& values, std::int64_t now);
  // `scores`: how each player did, compared with the others. False if there is no such leaderboard.
  struct Score {
    std::uint64_t xuid;
    std::int64_t score;
    std::int64_t team;
  };
  bool AddSkillResult(std::uint32_t mode, const std::vector<Score>& scores, std::int64_t now);
  SkillRating GetSkill(std::uint32_t mode, std::uint64_t xuid) const;

  // Nothing if there is no such leaderboard. All of its rows, the best first.
  std::optional<std::vector<LeaderboardRow>> Read(std::uint32_t board, std::int64_t now) const;

  void Remove(std::uint64_t xuid);
  nlohmann::json Save() const;
  void Load(const nlohmann::json& document);

  // Number of the week (from Monday, UTC) or of the year that a time belongs to.
  static std::int64_t GetPeriodNumber(Period period, std::int64_t unix_time);
  // When it ends. 0 for kForever.
  static std::int64_t GetPeriodEnd(Period period, std::int64_t unix_time);

 private:
  struct Entry {
    std::int64_t period = 0;
    std::int64_t changed = 0;       // who was there first is ahead of others with the same rating
    Properties values;
  };
  struct SkillEntry {
    SkillRating rating;
    std::int64_t changed = 0;
  };

  const Title& title_;
  std::map<std::uint32_t, std::map<std::uint64_t, Entry>> entries_;
  std::map<std::uint32_t, std::map<std::uint64_t, SkillEntry>> skills_;   // by mode
};

}  // namespace ttserver
