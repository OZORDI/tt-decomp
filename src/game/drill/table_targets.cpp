/**
 * table_targets.cpp — targets drawn on the table, or on the floor, in training
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/drill/table_targets.hpp"

#include "game/player/pong_player_internal.hpp"

extern float g_tableTargetMargin;       // @ 0x8271A360  margin of the area tested last

static const float kActiveMargin = 0.025f;      // @ 0x825C8144, a writable global in the original

/** tableTargets::SetPosition @ 0x82113BA8 | size: 0x8C */
void tableTargets::SetPosition(const float target[4]) {
    m_position[0] = target[0];
    m_position[1] = target[1];
    m_position[2] = target[2];
    m_radius = target[3];

    if (m_isOnTable) {
        const float halfWidth = TableDims()->m_extentX * 0.5f;
        const float halfLength = TableDims()->m_extentZ * 0.5f;
        m_position[0] = pongGuest::ClampToRange(m_position[0], -halfWidth, halfWidth);
        m_position[2] = pongGuest::ClampToRange(m_position[2], -halfLength, halfLength);
    }
    m_position[1] = m_baseHeight + m_position[1];
}

/** tableTargets::Contains @ 0x82113C38 | size: 0xD4 */
bool tableTargets::Contains(float /*radius*/, const float position[3]) {
    for (int i = 0; i < kAreaCount; i++) {
        const tableTargetArea& area = g_tableTargetAreas[i];
        const bool isActive = g_tableTargetActive[i] == 1;
        const float margin = isActive ? kActiveMargin : 0.0f;
        g_tableTargetMargin = margin;

        if (isActive && position[0] >= area.m_minX - margin && position[0] <= area.m_maxX + margin &&
            position[2] >= area.m_minZ - margin && position[2] <= area.m_maxZ + margin) {
            m_wasHit = true;
            return true;
        }
    }
    return false;
}
