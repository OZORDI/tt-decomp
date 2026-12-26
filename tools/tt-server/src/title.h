// What the server has to know about a game. It comes from a JSON file, so that nothing of a game is
// in the code; titles/table-tennis.json is the one that is built in.
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ttserver {

enum class Period { kForever, kYear, kWeek };

struct Leaderboard {
  std::uint32_t id = 0;
  std::string name;
  Period period = Period::kForever;
  std::uint32_t rating_property = 0;               // what the players are ranked by, the highest first
  std::map<std::uint16_t, std::uint32_t> columns;  // property of each column
  // A leaderboard of skill has no properties: the server computes it from the results of the
  // sessions whose context `mode_context` has the value `mode`.
  bool is_skill = false;
  std::uint32_t mode = 0;
};

struct Achievement {
  std::uint32_t id = 0;
  std::string name;
  std::uint32_t gamerscore = 0;
};

class Title {
 public:
  // Throws std::runtime_error with a readable text if something is wrong with the file.
  static Title Parse(const nlohmann::json& document);

  std::uint32_t id = 0;
  std::string name;
  std::map<std::uint32_t, Leaderboard> leaderboards;
  std::map<std::uint32_t, Achievement> achievements;
  // Properties whose value is written over the old one; all others are added up.
  std::vector<std::uint32_t> replaced_properties;
  // What a search may ask for, and what a found session tells about itself.
  std::vector<std::uint32_t> session_contexts;
  std::vector<std::uint32_t> session_properties;
  std::uint32_t type_context = 0;   // 0 ranked, 1 standard
  std::uint32_t mode_context = 0;

  bool IsReplaced(std::uint32_t property) const;
  // The line that friends see, with the values put in.
  std::string DescribePresence(const std::map<std::uint32_t, std::uint32_t>& contexts,
                               const std::map<std::uint32_t, std::int64_t>& properties) const;

 private:
  std::uint32_t presence_context_ = 0;
  std::map<std::uint32_t, std::string> presence_texts_;
  std::map<std::uint32_t, std::map<std::uint32_t, std::string>> context_names_;
};

}  // namespace ttserver
