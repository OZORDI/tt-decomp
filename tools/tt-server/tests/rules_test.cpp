// The data of the title, its leaderboards, and the skill of the players.
#include <fstream>

#include "check.h"
#include "encoding.h"
#include "leaderboards.h"
#include "title.h"

using namespace ttserver;

namespace {

constexpr std::int64_t kMonday = 1766966400;        // 29 December 2025, 0:00 UTC
constexpr std::int64_t kDay = 86400;

void TestEncoding() {
  CHECK(ToHex64(0x1F) == "000000000000001f");
  CHECK(ParseHex64("0x1f") == 0x1F);
  CHECK(ParseHex64("AE00000000000001") == 0xAE00000000000001);
  CHECK(!ParseHex64(""));
  CHECK(!ParseHex64("12345678123456781"));
  CHECK(!ParseHex64("xyz"));
  CHECK(!ParseDecimal("12a"));
  CHECK(HashPassword("password", "salt") == HashPassword("password", "salt"));
  CHECK(HashPassword("password", "salt") != HashPassword("password", "other"));
  CHECK(IsEqualInConstantTime("abc", "abc") && !IsEqualInConstantTime("abc", "abcd"));
}

void TestTitle(const Title& title) {
  CHECK(title.id == 0x545407DF);
  CHECK(title.leaderboards.size() == 20);
  std::uint32_t sum = 0;
  for (const auto& [id, achievement] : title.achievements) sum += achievement.gamerscore;
  CHECK(title.achievements.size() == 29 && sum == 1000);
  CHECK(!title.DescribePresence({}, {}).empty());
  for (const auto& [id, board] : title.leaderboards) {
    CHECK(!board.name.empty());
    CHECK(board.is_skill || board.rating_property != 0);
  }
}

void TestPeriods() {
  const auto number = [](std::int64_t time) { return Leaderboards::GetPeriodNumber(Period::kWeek, time); };
  CHECK(number(kMonday) == number(kMonday + 7 * kDay - 1));
  CHECK(number(kMonday - 1) + 1 == number(kMonday));
  CHECK(Leaderboards::GetPeriodEnd(Period::kWeek, kMonday) == kMonday + 7 * kDay);
  CHECK(Leaderboards::GetPeriodNumber(Period::kYear, kMonday) == 2025);
  CHECK(Leaderboards::GetPeriodNumber(Period::kYear, kMonday + 3 * kDay) == 2026);
  CHECK(Leaderboards::GetPeriodEnd(Period::kForever, kMonday) == 0);
}

void TestLeaderboards(const Title& title) {
  Leaderboards boards(title);
  constexpr std::uint32_t kWinsOfWeek = 5;
  const std::uint32_t wins = title.leaderboards.at(kWinsOfWeek).rating_property;
  boards.Add(kWinsOfWeek, 1, {{wins, 1}}, kMonday);
  boards.Add(kWinsOfWeek, 2, {{wins, 1}}, kMonday + 1);
  boards.Add(kWinsOfWeek, 2, {{wins, 1}}, kMonday + 2);
  boards.Add(kWinsOfWeek, 3, {{wins, 1}}, kMonday + 3);
  boards.Add(12345, 1, {{wins, 1}}, kMonday);
  CHECK(!boards.Read(12345, kMonday));

  auto rows = *boards.Read(kWinsOfWeek, kMonday + 4);
  CHECK(rows.size() == 3);
  CHECK(rows[0].xuid == 2 && rows[0].rank == 1 && rows[0].rating == 2);
  CHECK(rows[1].xuid == 1 && rows[2].xuid == 3);      // equal: who was there first

  Leaderboards copy(title);
  copy.Load(nlohmann::json::parse(boards.Save().dump()));
  CHECK(copy.Read(kWinsOfWeek, kMonday + 4)->size() == 3);
  copy.Remove(2);
  CHECK(copy.Read(kWinsOfWeek, kMonday + 4)->size() == 2);

  CHECK(boards.Read(kWinsOfWeek, kMonday + 7 * kDay)->empty());
  boards.Add(kWinsOfWeek, 2, {{wins, 1}}, kMonday + 7 * kDay);
  CHECK(boards.Read(kWinsOfWeek, kMonday + 7 * kDay)->front().rating == 1);
}

void TestSkill(const Title& title) {
  Leaderboards boards(title);
  const auto skill = std::find_if(title.leaderboards.begin(), title.leaderboards.end(),
                                  [](const auto& item) { return item.second.is_skill; });
  CHECK(skill != title.leaderboards.end());
  const std::uint32_t mode = skill->second.mode;
  const int start = boards.GetSkill(mode, 1).Level();
  for (int i = 0; i < 20; ++i) CHECK(boards.AddSkillResult(mode, {{1, 2, 0}, {2, 0, 1}}, kMonday + i));
  CHECK(boards.GetSkill(mode, 1).Level() > start);
  CHECK(boards.GetSkill(mode, 1).mean > boards.GetSkill(mode, 2).mean);
  CHECK(boards.GetSkill(mode, 1).games == 20);
  CHECK(boards.Read(skill->first, kMonday)->front().xuid == 1);
  CHECK(!boards.AddSkillResult(999, {{1, 1, 0}, {2, 0, 1}}, kMonday));
  // Nobody can play himself up.
  const double before = boards.GetSkill(mode, 1).mean;
  boards.AddSkillResult(mode, {{1, 5, 0}}, kMonday);
  CHECK(boards.GetSkill(mode, 1).mean == before);
}

}  // namespace

int main() {
  std::ifstream file(TT_SERVER_TITLES "/table-tennis.json");
  const Title title = Title::Parse(nlohmann::json::parse(file));
  TestEncoding();
  TestTitle(title);
  TestPeriods();
  TestLeaderboards(title);
  TestSkill(title);
  std::cout << "rules: ok\n";
}
