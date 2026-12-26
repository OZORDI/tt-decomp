/**
 * achievement_list.cpp — the achievements of the game and their identifiers in Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/apple/achievement_list.hpp"

#ifndef TT_ACHIEVEMENT_PREFIX
#error "CMakeLists.txt makes TT_ACHIEVEMENT_PREFIX from the bundle identifier"
#endif

const Achievement g_achievements[kAchievementCount] = {
#define ACHIEVEMENT(id, key, points, isHidden, name, textBefore, textAfter) {id, key, points, isHidden, name},
#include "platform/apple/achievement_list.inc"
#undef ACHIEVEMENT
};

int achievementList_Find(uint32_t id) {
    for (size_t i = 0; i < kAchievementCount; ++i) {
        if (g_achievements[i].m_id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

std::string achievementList_GetIdentifier(const Achievement& achievement) {
    return std::string(TT_ACHIEVEMENT_PREFIX) + achievement.m_pKey;
}
