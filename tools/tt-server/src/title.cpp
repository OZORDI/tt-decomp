#include "title.h"

#include <algorithm>
#include <stdexcept>

#include "encoding.h"

namespace ttserver {
namespace {

using json = nlohmann::json;

std::uint32_t ReadId(const json& value) {
  if (value.is_number_unsigned()) return value.get<std::uint32_t>();
  if (value.is_string()) {
    const auto id = ParseHex64(value.get<std::string>());
    if (id && *id <= 0xFFFFFFFFu) return static_cast<std::uint32_t>(*id);
  }
  throw std::runtime_error("title file: not an id: " + value.dump());
}

std::uint32_t ReadKey(const std::string& key) {
  const auto number = ParseDecimal(key);
  if (!number || *number < 0) throw std::runtime_error("title file: not a number: " + key);
  return static_cast<std::uint32_t>(*number);
}

std::vector<std::uint32_t> ReadIds(const json& list) {
  std::vector<std::uint32_t> ids;
  for (const json& id : list) ids.push_back(ReadId(id));
  return ids;
}

Period ReadPeriod(const std::string& name) {
  if (name == "forever") return Period::kForever;
  if (name == "year") return Period::kYear;
  if (name == "week") return Period::kWeek;
  throw std::runtime_error("title file: unknown period: " + name);
}

}  // namespace

Title Title::Parse(const json& document) {
  Title title;
  try {
    title.id = ReadId(document.at("title_id"));
    title.name = document.at("name").get<std::string>();
    title.type_context = ReadId(document.at("type_context"));
    title.mode_context = ReadId(document.at("mode_context"));
    title.session_contexts = ReadIds(document.at("session_contexts"));
    title.session_properties = ReadIds(document.at("session_properties"));
    title.replaced_properties = ReadIds(document.at("replaced_properties"));
    for (const json& entry : document.at("leaderboards")) {
      Leaderboard board;
      board.id = ReadId(entry.at("id"));
      board.name = entry.at("name").get<std::string>();
      board.period = ReadPeriod(entry.at("period").get<std::string>());
      if (entry.contains("skill_mode")) {
        board.is_skill = true;
        board.mode = entry.at("skill_mode").get<std::uint32_t>();
      } else {
        board.rating_property = ReadId(entry.at("rating"));
        std::uint16_t column = 0;
        for (const json& property : entry.at("columns")) board.columns[++column] = ReadId(property);
      }
      if (!title.leaderboards.emplace(board.id, board).second) {
        throw std::runtime_error("title file: two leaderboards with the same id");
      }
    }
    for (const json& entry : document.at("achievements")) {
      const Achievement achievement{.id = entry.at("id").get<std::uint32_t>(),
                                    .name = entry.at("name").get<std::string>(),
                                    .gamerscore = entry.at("gamerscore").get<std::uint32_t>()};
      title.achievements[achievement.id] = achievement;
    }
    const json& presence = document.at("presence");
    title.presence_context_ = ReadId(presence.at("context"));
    for (const auto& [value, text] : presence.at("texts").items()) {
      title.presence_texts_[ReadKey(value)] = text.get<std::string>();
    }
    for (const auto& [context, names] : document.at("context_names").items()) {
      auto& target = title.context_names_[ReadId(json(context))];
      for (const auto& [value, name] : names.items()) target[ReadKey(value)] = name.get<std::string>();
    }
  } catch (const json::exception& error) {
    throw std::runtime_error(std::string("title file: ") + error.what());
  }
  return title;
}

bool Title::IsReplaced(std::uint32_t property) const {
  return std::find(replaced_properties.begin(), replaced_properties.end(), property) !=
         replaced_properties.end();
}

// "{c2}" stands for the name of the value of context 2, "{p1000000b}" for the value of a property.
std::string Title::DescribePresence(const std::map<std::uint32_t, std::uint32_t>& contexts,
                                    const std::map<std::uint32_t, std::int64_t>& properties) const {
  const auto chosen = contexts.find(presence_context_);
  const auto text = presence_texts_.find(chosen != contexts.end() ? chosen->second : 0);
  if (text == presence_texts_.end()) return name;
  std::string result;
  const std::string& source = text->second;
  for (std::size_t i = 0; i < source.size(); ++i) {
    const std::size_t end = source[i] == '{' ? source.find('}', i) : std::string::npos;
    if (end == std::string::npos || end < i + 3) {
      result.push_back(source[i]);
      continue;
    }
    const auto id = ParseHex64(std::string_view(source).substr(i + 2, end - i - 2));
    std::string value = "?";
    if (id && source[i + 1] == 'c') {
      const auto context = contexts.find(static_cast<std::uint32_t>(*id));
      const auto names = context_names_.find(static_cast<std::uint32_t>(*id));
      if (context != contexts.end() && names != context_names_.end() &&
          names->second.contains(context->second)) {
        value = names->second.at(context->second);
      }
    } else if (id && source[i + 1] == 'p') {
      const auto property = properties.find(static_cast<std::uint32_t>(*id));
      if (property != properties.end()) value = std::to_string(property->second);
    }
    result += value;
    i = end;
  }
  return result;
}

}  // namespace ttserver
