// How good the players are, from the results of their matches. A rating is a guess with an
// uncertainty, in the way of TrueSkill: it moves more the less is known and the less a result was expected.
#pragma once

#include <cstdint>
#include <vector>

namespace ttserver {

struct SkillRating {
  double mean = 25.0;
  double deviation = 25.0 / 3.0;
  std::int64_t games = 0;

  // 1 to 50, what the game shows. Low while little is known about the player.
  int Level() const;
  // Orders players of the same level.
  double Conservative() const { return mean - 3.0 * deviation; }
};

struct SkillResult {
  SkillRating* rating = nullptr;
  std::int64_t score = 0;     // relative to the others: the higher the better
  std::int64_t team = 0;      // players of the same team are not compared
};

// Changes the ratings of all who took part.
void UpdateSkill(const std::vector<SkillResult>& results);

}  // namespace ttserver
