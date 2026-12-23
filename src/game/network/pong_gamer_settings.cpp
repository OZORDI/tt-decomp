/**
 * pong_gamer_settings.cpp — what a gamer has set in his console, for all games
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_gamer_settings.hpp"

const uint32_t g_gamerSettingIds[GamerSettings::kCount] = {     // @ 0x8202C030
    GamerSettings::CONTROLLER_VIBRATION, GamerSettings::GAMERCARD_REGION, GamerSettings::GAMERCARD_CRED,
    GamerSettings::GAMERCARD_REP,        GamerSettings::GAMER_DIFFICULTY,
};

/** GamerSettings::Find @ 0x82369F90 | size: 0x78 */
bool GamerSettings::Find(uint32_t id, const Value** value) const {
    *value = nullptr;
    int index = 0;
    while (index < kCount && g_gamerSettingIds[index] != id) {
        ++index;
    }
    const Value* const found = &m_result.m_pValues[index < kCount ? index : -1];
    if (found->m_source != Value::SOURCE_NO_VALUE && found->m_source != Value::SOURCE_PERMISSION_DENIED) {
        *value = found;
    }
    return true;
}

void GamerSettings::SetWantsVibration(bool isWanted) {
    constexpr int kVibrationIndex = 0;   // the original looks for the id in g_gamerSettingIds
    const Value* value;
    // The original does not check that the console has given a value.
    if (Find(CONTROLLER_VIBRATION, &value) && value != nullptr) {
        const_cast<Value*>(value)->m_int = isWanted ? 3 : 0;
        m_changed |= 1u << kVibrationIndex;
    }
}

/** GamerSettings::GetDifficulty @ 0x82369E78 | size: 0xA0 */
GamerSettings::Difficulty GamerSettings::GetDifficulty() const {
    const Value* value;
    if (Find(GAMER_DIFFICULTY, &value)) {
        switch (value->m_int) {
        case DIFFICULTY_NORMAL:
        case DIFFICULTY_EASY:
        case DIFFICULTY_HARD:
            return static_cast<Difficulty>(value->m_int);
        }
    }
    return DIFFICULTY_UNKNOWN;
}

/** GamerSettings::IsVibrationWanted @ 0x82369F18 | size: 0x78 */
bool GamerSettings::IsVibrationWanted() const {
    const Value* value;
    return Find(CONTROLLER_VIBRATION, &value) && value->m_int == 3;
}
