/**
 * pong_swing_aim.cpp — Where a shot goes: from the stick to the target on the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_player_internal.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_vibration_data.hpp"

#include <cmath>

using namespace pongGuest;

extern float g_swingSlotGridDefault; // @ 0x825CAF7C  step of the target grid, shared by the players

namespace rage { struct phCollider; }
void pongSwingTracker_CorrectServeTarget(pongSwingTracker* tracker, rage::phCollider* collider);  // @ 0x8219FBD8

namespace {

constexpr float kStickThreshold = 0.9f;             // @ 0x825C4930
constexpr float kRandomScale    = 1.1920929e-07f;   // @ 0x82079E68

/** Unit vectors of the eight directions of GetAimDirection, 1 to 8; 0 has none. */
constexpr float kDiagonal = 0.707f;
const vec3 s_directions[9] = {
    { 0.0f, 0.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 1.0f, 0.0f },
    { -kDiagonal, 0.0f, kDiagonal, 0.0f },
    { -1.0f, 0.0f, 0.0f, 0.0f },
    { -kDiagonal, 0.0f, -kDiagonal, 0.0f },
    { 0.0f, 0.0f, -1.0f, 0.0f },
    { kDiagonal, 0.0f, -kDiagonal, 0.0f },
    { 1.0f, 0.0f, 0.0f, 0.0f },
    { kDiagonal, 0.0f, kDiagonal, 0.0f },
};

float Length(const vec3& v) {
    const float squared = v.x * v.x + v.y * v.y + v.z * v.z;
    return squared == 0.0f ? 0.0f : squared * (1.0f / __builtin_sqrtf(squared));
}

/** 0 to 2^23, not scaled yet. */
float NextRandomNumber() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(g_prngState[0] & 0x7FFFFF);
}

/** How far a coordinate is outside of [low, high], or [high, low] when the grid is mirrored. */
float DistanceOutside(float value, float low, float high, bool isMirrored) {
    if (isMirrored ? value > low : value < low)
        return std::fabs(std::fabs(value) - std::fabs(low));
    if (isMirrored ? value < high : value > high)
        return std::fabs(std::fabs(value) - std::fabs(high));
    return 0.0f;
}

}  // namespace

/**
 * pongSwingTracker::UpdateAim @ 0x8219EF38 | size: 0x364 (was pongPlayer_EF38_g)
 *
 * Lets the two values at +4 and +8 run after the direction of the stick. The
 * weaker axis is scaled by the slope of the stick, and near the edge that the
 * aim moves to the way there gets slower.
 */
void pongSwingTracker::UpdateAim(float strengthX, float strengthY, const void* ball, float speed, uint8_t inPlayMode4,
                                 uint8_t side, uint8_t isShotType3) {
    const pongBallHitData* const shot = ShotEntry(m_pOwner->m_inputSlotIdx);
    if (m_bUseFixedTarget) {
        UpdateGridAim(isShotType3);
        return;
    }

    const gdPlyrLimits* const limits = g_pCharDataMgr->m_pLimits;
    float rate;
    switch (shot->m_swingType) {
    case 10: rate = limits->m_tgtApproachRateMaxITZ; break;
    case 9:
    case 8:  rate = limits->m_tgtApproachRateITZ; break;
    default: rate = limits->m_tgtApproachRate; break;
    }
    rate *= speed;

    const float timeStep = g_cm_frameTime;
    const bool setting = static_cast<uint8_t>(ActiveCamera_IsFirstShotSet(g_pActiveCamera)) != 0;
    const pongBallHitData* const entry = ShotEntry(m_pOwner->m_inputSlotIdx);
    const float aimX = entry->m_tableTargetPos[0];
    const float aimY = entry->m_tableTargetPos[1];
    const float signX = strengthX < 0.0f ? -1.0f : 1.0f;
    const float signY = strengthY < 0.0f ? -1.0f : 1.0f;

    const float roomX = 1.0f - std::fabs(aimX);
    const float roomY = 1.0f - std::fabs(aimY);
    float room = 0.0f;
    if (roomX < roomY)
        room = roomX;
    if (roomY < roomX)
        room = roomY;

    float slowdown = 1.0f;
    float goalX = 0.0f;
    float goalY = 0.0f;
    if (std::fabs(strengthX) > std::fabs(strengthY)) {
        if (std::fabs(strengthY) > 0.15f)
            strengthY = signY * 0.75f;
        const float outward = aimX * signX;
        if (setting ? outward > 0.0f : outward < 0.0f)
            slowdown = room;
        if (std::fabs(strengthX) > 0.0f)
            goalX = signX;
        goalY = strengthY / strengthX * goalX;
    } else if (std::fabs(strengthY) > std::fabs(strengthX)) {
        if (std::fabs(strengthX) > 0.15f)
            strengthX = signX * 0.75f;
        const float outward = aimY * signY;
        if (setting || !side ? outward > 0.0f : outward < 0.0f)
            slowdown = room;
        if (std::fabs(strengthY) > 0.0f)
            goalY = signY;
        goalX = strengthX / strengthY * goalY;
    } else {
        slowdown = 0.0f;
    }

    Float_Approach(&m_aimMoveX, goalX, slowdown * slowdown * rate, timeStep);
    Float_Approach(&m_aimMoveY, goalY, rate, timeStep);

    if (inPlayMode4) {
        const uint16_t levelIndex = static_cast<const rage::phInst*>(ball)->m_levelIndex;
        if (LevelState(levelIndex) == rage::PH_LEVEL_ACTIVE) {
            rage::phCollider* const collider = ActiveCollider(levelIndex);
            if (collider)
                pongSwingTracker_CorrectServeTarget(this, collider);
        }
    }

    if (m_bUseFixedTarget)
        ShotEntry(m_pOwner->m_inputSlotIdx)->UpdateWorldTargetWithoutKick();
    else
        ShotEntry(m_pOwner->m_inputSlotIdx)->UpdateWorldTarget(0);
}

/**
 * pongSwingTracker::UpdateGridAim @ 0x8219E830 | size: 0x654 (was phBoundCapsule_E830_g)
 *
 * The aim with a target grid: the direction of the stick chooses the cell and
 * moves the grid. A target close to the edge of the table, or outside of it,
 * is reported by a vibration of the controller.
 */
void pongSwingTracker::UpdateGridAim(uint8_t isShotType3) {
    pongBallHitData* const shot = ShotEntry(m_pOwner->m_inputSlotIdx);
    const int32_t direction = pongPlayer_GetAimDirection(m_pOwner);
    int32_t column = 1;
    int32_t row = 1;
    bool hasDirection = direction >= 1 && direction <= 8;
    switch (direction) {
    case 1: column = 2; row = 1; break;
    case 2: column = 2; row = 0; break;
    case 3: column = 1; row = 0; break;
    case 4: column = 0; row = 0; break;
    case 5: column = 0; row = 1; break;
    case 6: column = 0; row = 2; break;
    case 7: column = 1; row = 2; break;
    case 8: column = 2; row = 2; break;
    }
    if (IsZoneOfGroup(shot->m_hitZone) && m_pOwner->m_isSpinBlocked) {
        hasDirection = true;
        column = 0;
    }

    vec3 movement = { 0.0f, 0.0f, 0.0f, 0.0f };
    const vec3 kick = ShotEntry(m_pOwner->m_inputSlotIdx)->m_tableTargetKick;
    const vec3 ball = ShotEntry(m_pOwner->m_inputSlotIdx)->m_ballPos;
    if (!IsInServeMode(m_pOwner))
        movement.x = ball.x * 0.25f;
    const float strength = pongPlayer_GetAimStrength(m_pOwner);

    pongPlayer* const owner = m_pOwner;
    const int32_t slot = owner->m_inputSlotIdx;
    const int32_t swingType = shot->m_swingType;
    const gdPlyrAttr* const attributes =
        static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, slot))->m_pAttributes;
    const float resistance = owner->m_accuracy
        * (swingType == 10 ? attributes->m_accuracyMaxITZ
           : swingType == 9 || swingType == 8 ? attributes->m_accuracyITZ : attributes->m_accuracy);

    if (!owner->m_isPointOver || (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe)) {
        const vec3 target = ShotEntry(slot)->m_worldTargetPos;
        const float extentX = TableDims()->m_extentX;
        const float extentZ = TableDims()->m_extentZ;
        const bool isServe = (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) != 0;
        const float overX = __builtin_fmaf(-(extentX * 0.5f), isServe ? 0.975f : 0.85f, std::fabs(target.x));
        const float overZ = __builtin_fmaf(-(extentZ * 0.5f), isServe ? 0.975f : 0.9f, std::fabs(target.z));
        if (__builtin_fmaf(-extentX, 0.4975f, std::fabs(target.x)) > 0.0f
            || __builtin_fmaf(-extentZ, 0.4955f, std::fabs(target.z)) > 0.0f)
            m_isTargetOutside = 1;

        const float edgeX = ClampToRange(overX, 0.0f, 1.0f);
        const float edgeZ = ClampToRange(overZ, 0.0f, 1.0f);
        const bool isInside = edgeX <= 0.0f && edgeZ <= 0.0f;
        if (!isInside)
            (isShotType3 ? m_gridA : m_gridB).m_isNearEdge = 1;

        float vibration = 0.0f;
        if (!isInside && MatchSlots()->m_controlModes[m_pOwner->m_inputSlotIdx] == gdGameData::CONTROL_HUMAN) {
            float extra = 0.0f;
            if (edgeX > edgeZ)
                extra = edgeX / extentX * 0.5f * 0.5f;
            else if (edgeZ > edgeX)
                extra = edgeZ / (extentZ * 0.5f) * 0.5f * 0.5f;
            vibration = ClampToRange(extra + (m_isTargetOutside ? 0.8f : 0.2f), 0.0f, 1.0f);
        }
        if (!pongPlayer_IsInAIBattle(m_pOwner))
            g_pVibMgr->PulseForPlayer(slot, 1, vibration);
    }

    pongSwingGrid& grid = isShotType3 ? m_gridA : m_gridB;
    if (isShotType3)
        grid.MoveByStick(&kick, direction, &ball, &movement.x, strength, resistance, m_isTargetOutside, 0, 0);
    else
        grid.MoveByStick(&kick, direction, &ball, &movement.x, strength, resistance, m_isTargetOutside, shot->m_isAimPushed,
                         IsInServeMode(m_pOwner));
    if (hasDirection && !m_isTargetOutside) {
        grid.m_column = column;
        grid.m_row = row;
    }
    // The original looks at the second grid even when the first one is used.
    if (m_gridB.m_kickPitchOffset < 0)
        ShotEntry(m_pOwner->m_inputSlotIdx)->m_kickPitchOffset = m_gridB.m_kickPitchOffset;
    const vec3* const target = grid.UpdateTargetPosition();
    ShotEntry(m_pOwner->m_inputSlotIdx)->m_fixedTarget = *target;
    ShotEntry(m_pOwner->m_inputSlotIdx)->UpdateWorldTargetWithoutKick();
}

/**
 * pongSwingTracker::ApplyAim @ 0x8219F2A0 | size: 0x50C (was pongPlayer_F2A0_g)
 *
 * Sets the target of the shot from the aim. The first call for a shot takes
 * the place of the player into account. A serve from beside the table cannot
 * go straight down the line.
 */
void pongSwingTracker::ApplyAim(const float* playerPosition) {
    vec3 lower, upper;
    g_pGameData->GetPlayerArea(m_pOwner->m_inputSlotIdx, &lower.x, &upper.x);
    const float center = __builtin_fmaf(upper.x - lower.x, 0.5f, lower.x);
    const float sideways = (playerPosition[0] - center) / (std::fabs(lower.x - upper.x) * 0.5f);

    pongBallHitData* const shot = ShotEntry(m_pOwner->m_inputSlotIdx);
    const bool setting = static_cast<uint8_t>(ActiveCamera_IsFirstShotSet(g_pActiveCamera)) != 0;
    const float ballX = shot->m_ballPos.x;
    if (!m_hasAimStart) {
        m_hasAimStart = 1;
        if (shot->m_swingType == 3)
            UpdateTimingAdjustment();
        m_offsetX = __builtin_fmaf(m_edgeAimX, sideways, ballX);
        if (!setting) {
            m_offsetX = m_offsetX * -1.0f;
            m_offsetY = m_offsetY * -1.0f;
        }
    }

    const pongBallHitData* const entry = ShotEntry(m_pOwner->m_inputSlotIdx);
    const float wayX = entry->m_ballPos.x - entry->m_worldTargetPos.x;
    const float wayZ = entry->m_ballPos.z - entry->m_worldTargetPos.z;
    const float squared = __builtin_fmaf(wayZ, wayZ, wayX * wayX);
    if (m_softShotMoveY <= 0.0f)
        m_softShotMoveY = squared > 8.0f ? 1.0f - ClampToRange((squared - 8.0f) * 0.33333334f, 0.0f, 1.0f) : 1.0f;
    m_softShotMoveY = ClampToRange(m_softShotMoveY, 0.0f, 0.75f);

    const float moveX = m_aimMoveX * 2.0f;
    float moveY = 0.0f;
    const int32_t slot = m_pOwner->m_inputSlotIdx;
    if (ShotEntry(slot)->m_swingType == 3 && !(ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe)) {
        moveY = setting ? -m_softShotMoveY : m_softShotMoveY;
        m_offsetY = 0.0f;
    }

    const uint8_t side = MatchSlots()->m_bFarSide[slot];
    float target[2];
    if (!side) {
        const float x = ClampToRange(m_offsetX + moveX, -m_limitX, m_limitX);
        const float y = ClampToRange(m_offsetY + moveY, -m_limitZ, m_limitZ);
        target[0] = ClampToRange(setting ? x : -x, -1.0f, 1.0f);
        target[1] = ClampToRange(setting ? y : -y, -1.0f, 1.0f);
    } else {
        const float x = ClampToRange(m_offsetX - moveX, -m_limitX, m_limitX);
        const float y = ClampToRange(m_offsetY - moveY, -m_limitZ, m_limitZ);
        target[0] = ClampToRange(setting ? -x : x, -1.0f, 1.0f);
        target[1] = ClampToRange(setting ? -y : y, -1.0f, 1.0f);
    }

    const float sign = side ? -1.0f : 1.0f;
    if ((shot->m_flags & pongBallHitData::kFlagServe) && std::fabs(ballX) > TableDims()->m_extentX * 0.5f) {
        if (ballX > 0.0f && target[0] < 0.0f)
            target[0] = ClampToRange(target[0], sign * 0.5f, sign);
        else if (ballX < 0.0f && target[0] > 0.0f)
            target[0] = ClampToRange(target[0], sign * -0.5f, sign * -1.0f);
    }

    if (m_bUseFixedTarget) {
        ShotEntry(slot)->UpdateWorldTargetWithoutKick();
        return;
    }
    shot->m_tableTargetPos[0] = target[0];
    shot->m_tableTargetPos[1] = target[1];
    shot->UpdateWorldTarget(0);
}

/**
 * pongSwingTracker::AddAimError @ 0x8219F7B0 | size: 0x20C (was pongPlayer_F7B0_g)
 *
 * Puts the target of a computer player off by a random distance; the less
 * accurate the player, the further. The distance is the same on both axes.
 */
void pongSwingTracker::AddAimError() {
    pongBallHitData* const shot = ShotEntry(m_pOwner->m_inputSlotIdx);
    const gdaiDataMgr* const data = AiData();
    const gdaiSkillStats* const stats = AiSkillStats(data);
    const float worst = stats ? stats->m_worstAccuracy : 0.0f;
    const float range = (1.0f - data->GetAccuracy()) * worst;

    vec3 error = { 0.0f, 0.0f, 0.0f, 0.0f };
    const float distance = range * NextRandomNumber() * kRandomScale;
    if (IsComputerControlled(m_pOwner)) {
        error.x = NextRandomFraction() <= 0.5f ? distance : distance * -1.0f;
        error.z = NextRandomFraction() <= 0.5f ? distance : distance * -1.0f;
    }
    shot->m_tableTargetError = error;
    if (m_bUseFixedTarget)
        shot->UpdateWorldTargetWithoutKick();
    else
        shot->UpdateWorldTarget(0);
}

/** pongSwingTracker::MoveBySpin @ 0x8219EE88 | size: 0xB0 (was game_EE88) */
void pongSwingTracker::MoveBySpin(int /*unused*/, float left, float right, float up, float down) {
    const bool isComputer = IsComputerControlled(m_pOwner);
    m_gridB.MoveTargetOffset(left, right, up, down, isComputer, IsInServeMode(m_pOwner));
}

/**
 * pongSwingGrid::MoveTargetOffset @ 0x8219D0F0 | size: 0x1B8 (was game_D0F0)
 *
 * Moves the target within its cell while spin buttons are pressed. The offset
 * may get larger the longer that goes on.
 */
void pongSwingGrid::MoveTargetOffset(float left, float right, float up, float down, uint8_t isComputer,
                                     uint8_t isServing) {
    constexpr float kStep = 0.0015f;
    const float stepZ = (isServing ? 0.75f : 1.0f) * kStep;
    m_isMovingLeft = left > 0.0f;
    m_isMovingRight = right > 0.0f;
    m_isMovingUp = up > 0.0f;
    m_isMovingDown = down > 0.0f;
    if (left > 0.0f || right > 0.0f || up > 0.0f || down > 0.0f) {
        m_movementLimit.x += 0.0075f;
        m_movementLimit.z += 0.0075f;
    }

    // Which way is left depends on the camera, for a person.
    const bool isTurned = static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isCameraPosZ != 0;
    const bool isLeftPositive = m_mode ? (isComputer || !isTurned) : (!isComputer && !isTurned);
    if (isLeftPositive)
        m_targetOffset.x = __builtin_fmaf(left, kStep, __builtin_fmaf(-right, kStep, m_targetOffset.x));
    else
        m_targetOffset.x = __builtin_fmaf(-left, kStep, __builtin_fmaf(right, kStep, m_targetOffset.x));
    if (m_mode)
        m_targetOffset.z = __builtin_fmaf(-stepZ, up, __builtin_fmaf(stepZ, down, m_targetOffset.z));
    else
        m_targetOffset.z = __builtin_fmaf(stepZ, up, __builtin_fmaf(-stepZ, down, m_targetOffset.z));
    LimitTargetOffset();
}

/**
 * pongSwingGrid::LimitTargetOffset @ 0x8219D2A8 | size: 0x2AC (was pongPlayer_D2A8_fw)
 *
 * Shortens the offset of the target so that it stays in the selected cell.
 */
void pongSwingGrid::LimitTargetOffset() {
    alignas(16) pongGridCell cell = m_cells[m_column * 3 + m_row];
    const float centerX = cell.UpdateTarget()->x;
    const float centerZ = cell.UpdateTarget()->z;
    const float outsideX = DistanceOutside(m_targetOffset.x + centerX, cell.m_corner[0].x, cell.m_corner[1].x, m_mode != 0);
    const float outsideZ = DistanceOutside(m_targetOffset.z + centerZ, cell.m_corner[0].z, cell.m_corner[3].z, m_mode != 0);
    const float signX = m_targetOffset.x < 0.0f ? -1.0f : 1.0f;
    const float signZ = m_targetOffset.z < 0.0f ? -1.0f : 1.0f;
    m_targetOffset.x = (std::fabs(m_targetOffset.x) - std::fabs(outsideX)) * signX;
    m_targetOffset.z = (std::fabs(m_targetOffset.z) - std::fabs(outsideZ)) * signZ;
}

/**
 * pongSwingGrid::MoveByStick @ 0x8219D8E8 | size: 0x530 (was pongPlayer_D8E8_g)
 *
 * Moves the grid in the direction of the stick. The step grows while the stick
 * is held; `resistance` is taken off it once the target is outside of the table.
 */
void pongSwingGrid::MoveByStick(const vec3* kick, int32_t direction, const vec3* ball, float* movement, float strength,
                                float resistance, uint8_t isOutside, uint8_t, uint8_t isServing) {
    m_lastStickOffset = m_stickOffset;
    ClampMovementToCourtBounds(movement);
    if (isServing)
        m_isServe = 1;

    if (!m_isServe || isOutside || m_isNearEdge) {
        const float force = ClampToRange(strength, 0.25f, 1.0f);
        const float slowed = 1.015f - resistance;
        if (m_isNearEdge && (!isOutside || IsDirectionOutward(direction)))
            g_swingSlotGridDefault = slowed * force * 0.01f;
        else
            Float_Approach(&g_swingSlotGridDefault, force * 0.01f, 0.25f, g_cm_frameTime);
        const float step = g_swingSlotGridDefault * force;
        m_stickStep = m_mode ? -step : step;
        if (direction >= 1 && direction <= 8) {
            const vec3& way = s_directions[direction];
            m_stickOffset.x = m_lastStickOffset.x + way.x * m_stickStep;
            m_stickOffset.y = m_lastStickOffset.y + way.y * m_stickStep;
            m_stickOffset.z = m_lastStickOffset.z + way.z * m_stickStep;
            m_stickOffset._pad = m_lastStickOffset._pad + way._pad * m_stickStep;
        }
    }

    InitializeEdges(3, 3, m_mode, 0);
    InitializeCells(3, 3, m_mode);
    m_offset = { kick->x + m_stickOffset.x, kick->y + m_stickOffset.y, kick->z + m_stickOffset.z, kick->_pad + m_stickOffset._pad };
    // abs() is taken of the comparison in the original, so only the positive side is checked.
    if (m_offset.x > 1.0f || m_offset.z > 1.25f)
        m_stickOffset = m_lastStickOffset;
    UpdatePitchOffset(kick, &m_stickOffset, ball->z >= 0.0f);

    m_offset.x = ClampToRange(m_offset.x, -0.75f, 0.75f);
    m_offset.z = ball->z > 0.0f ? ClampToRange(m_offset.z, -1.25f, 0.5f) : ClampToRange(m_offset.z, -0.5f, 1.25f);
    g_gridCellOffset = m_offset;
}

/**
 * pongSwingGrid::IsDirectionOutward @ 0x8219D630 | size: 0x2B8 (was pongPlayer_D630_w)
 *
 * Whether a direction leads away from the middle of the table at the target,
 * seen from the side that the grid is for.
 */
bool pongSwingGrid::IsDirectionOutward(int32_t direction) {
    const vec3 target = *UpdateTargetPosition();
    const vec3& way = s_directions[direction >= 1 && direction <= 8 ? direction : 0];
    if (!(Length(target) > 0.0f) || !(Length(way) > 0.0f))
        return false;
    const vec3 position = NormalizeOrZero(target);
    const float along = position.x * way.x + position.y * way.y + position.z * way.z;
    return m_mode ? along <= 0.0f : along >= 0.0f;
}

/**
 * pongSwingGrid::UpdatePitchOffset @ 0x8219DE18 | size: 0x120 (was pongPlayer_DE18_wrh)
 *
 * A kick to the end of the table makes the shot flatter; the grid offset is
 * added to it.
 */
void pongSwingGrid::UpdatePitchOffset(const vec3* kick, const vec3* offset, uint8_t isFarSide) {
    m_kickPitchOffset = 0;
    float depth;
    if (isFarSide) {
        if (!(kick->z > 0.0f))
            return;
        depth = ClampToRange(offset->z + kick->z, 0.0f, 0.5f);
        if (!(depth > 0.0f))
            return;
    } else {
        if (!(kick->z < 0.0f))
            return;
        depth = ClampToRange(offset->z + kick->z, -0.5f, 0.0f);
        if (!(depth < 0.0f))
            return;
        depth = std::fabs(depth);
    }
    m_kickPitchOffset = static_cast<int32_t>(ClampToRange(depth * 2.0f, 0.0f, 1.0f) * -15.0f);
}

/**
 * pongPlayer_GetAimDirection @ 0x82191F28 | size: 0x1CC (was phBoundCapsule_1F28_g)
 *
 * Which of eight directions the left stick of a person points at: 1 up, then
 * clockwise to 8, 0 while it is not pressed far enough. The computer answers
 * with the direction that it has chosen.
 */
int32_t pongPlayer_GetAimDirection(pongPlayer* player) {
    const int32_t controlMode = MatchSlots()->m_controlModes[player->m_inputSlotIdx];
    if (controlMode == gdGameData::CONTROL_HUMAN && !pongPlayer_IsInAIBattle(player)) {
        float stick[2];
        pongPlayer_GetStickVector(stick, player);
        const float lengthSquared = __builtin_fmaf(stick[1], stick[1], stick[0] * stick[0]);
        if (!(std::sqrt(lengthSquared) >= kStickThreshold)) {
            player->m_isSpinStickCentered = 1;
            return 0;
        }
        const float scale = lengthSquared == 0.0f ? 0.0f : 1.0f / __builtin_sqrtf(lengthSquared);
        const float down = scale * stick[1];
        const float right = scale * stick[0];
        // The direction to the upper right is wider than the others.
        if (right > 0.28268f)
            return down > 0.22268f ? 4 : down < -0.05268f ? 2 : 3;
        if (right < -0.28268f)
            return down > 0.22268f ? 6 : down < -0.22268f ? 8 : 7;
        return down < 0.0f ? 1 : 5;
    }
    if (controlMode != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(player))
        return 0;
    return static_cast<const aiPlayer*>(player->m_pActionState)->m_aimDirection;
}

/** pongPlayer_GetAimStrength @ 0x821920F8 | size: 0xD4 (was phBoundCapsule_20F8_g). How far the stick is pressed. */
float pongPlayer_GetAimStrength(pongPlayer* player) {
    const int32_t controlMode = MatchSlots()->m_controlModes[player->m_inputSlotIdx];
    if (controlMode == gdGameData::CONTROL_HUMAN && !pongPlayer_IsInAIBattle(player)) {
        float stick[2];
        pongPlayer_GetStickVector(stick, player);
        return std::sqrt(__builtin_fmaf(stick[0], stick[0], stick[1] * stick[1]));
    }
    if (controlMode != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(player))
        return 0.0f;    // TODO: the original leaves the float register as it is
    return static_cast<const aiPlayer*>(player->m_pActionState)->m_aimStrength;
}
