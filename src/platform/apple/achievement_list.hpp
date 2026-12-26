/**
 * achievement_list.hpp — the achievements of the game and their identifiers in Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The entries are in achievement_list.inc.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

struct Achievement {
    uint32_t m_id;                  // of the title on Xbox Live
    const char* m_pKey;             // end of the identifier
    uint32_t m_points;
    bool m_isHidden;
    const char* m_pName;
};

constexpr size_t kAchievementCount = 29;

/** In the order of their ids. */
extern const Achievement g_achievements[kAchievementCount];

/** Place in g_achievements, or -1 if the title has no such achievement. */
int achievementList_Find(uint32_t id);

/** The identifier that App Store Connect has to know: the prefix from the bundle identifier (CMakeLists.txt) and the key. */
std::string achievementList_GetIdentifier(const Achievement& achievement);
