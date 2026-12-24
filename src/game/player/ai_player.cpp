/**
 * ai_player.cpp — What the computer does with its player in every frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Moving is in ai_player_move.cpp, choosing a shot in ai_player_aim.cpp.
 */

#include "ai_player.hpp"

#include "anim/pcr_swing.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;

extern "C" void rage_free(void* ptr);   // @ 0x820C00C0

namespace {

/** Distance on the floor. */
float FloorDistance(const vec3& a, const vec3& b) {
    const float x = a.x - b.x;
    const float z = a.z - b.z;
    return std::sqrt(__builtin_fmaf(z, z, x * x));
}

gdBallPredictData* BallPath() {
    return g_pBallPredictManager->GetCorrectedPath();
}

float MatchTime() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}

}  // namespace

// ── Life cycle ──────────────────────────────────────────────────────────────

/** aiPlayer::PlaceResource @ 0x821A5FC8 | size: 0xB4. Relocates an aiPlayer that was loaded with its resource. */
aiPlayer* aiPlayer::PlaceResource(const rage::ResourceMap& map) {
    constexpr uint32_t kVtable = 0x8203A83C;
    constexpr uint32_t kSpinVtable = 0x8203A904;
    m_pVtable = kVtable;
    m_memory.Reset();
    rage::Relocate(FieldAt<uint32_t>(this, 0x34), map);     // m_pServePlan
    uint32_t& spin = FieldAt<uint32_t>(this, 0x38);
    rage::Relocate(spin, map);
    if (spin) {
        GuestPtr<aiSpin>(spin)->m_pVtable = kSpinVtable;
    }
    return this;
}

/** aiPlayer::Destroy @ 0x821A02F0 | size: 0x94 */
void aiPlayer::Destroy(uint32_t flags) {
    constexpr uint32_t kVtable = 0x8203A83C;
    constexpr uint32_t kDatBaseVtable = 0x820276C4;
    m_pVtable = kVtable;
    if (m_pServePlan)
        rage_free(m_pServePlan);
    if (m_pSpin)
        CallVirtual(m_pSpin, 0, 1);
    m_pVtable = kDatBaseVtable;
    if (flags & 1)
        rage_free(this);
}

/** aiPlayer::Reset @ 0x821A0A10 | size: 0x244 (was pongPlayer_0A10_g) */
bool aiPlayer::Reset() {
    m_pServePlan->Restart();
    m_wanderTimeLeft = NextRandomFrom(m_wanderInterval);
    m_wanderOffset = {};
    m_pSpin->Clear();
    m_unk464 = 0.0f;
    m_mustChooseCatchPosition = 1;
    m_hasStartedSwing = 0;
    m_leftPositionCount = 0;
    m_rightPositionCount = 0;
    m_isWalkingToCatch = 0;
    m_catchPosition = {};
    m_serveTimer = m_serveTimerStart;
    m_walkTarget = {};
    m_wanderInterval = 10.0f;
    m_mustRepeatWalk = 0;
    m_unk4E3 = 0;
    m_walkHoldTime = 0.0f;
    m_hasServed = 0;
    m_reactionStart = 0.0f;
    m_isSwingPressed = 0;
    m_reactionTime = 0.0f;
    m_unk4EC = 0.0f;
    m_softShotForce = 0.0f;
    m_wanderDistance = 0.05f;
    if (m_pPlayer) {
        m_pPlayer->m_isItzActivated = 0;
        m_pPlayer->m_isSoftShot = 0;
    }
    m_sideOffset = 0.0f;
    m_hasSeenShot = 0;
    m_aimStrength = 1.0f;
    m_wantsShortServe = 0;
    m_readyTimeLeft = 1.0f;
    m_aimDirection = 0;
    m_aimHoldLimit = 0.0f;
    m_usesTouch = 0;
    m_aimHoldTime = 0.0f;
    m_catchPositionCount = 0;
    m_serveMeterTarget = 90.0f;
    m_serveChargeTarget = 0.6f;

    const gdGameData* slots = MatchSlots();
    const float halfTable = TableDims()->m_extentZ * 0.5f;
    m_positionRange = __builtin_fmaf(TableDims()->m_extentZ, 0.5f, halfTable) + slots->m_areaDistance + slots->m_areaLength;
    for (vec3& position : m_catchPositions)
        position = {};

    m_isAimFinal = 0;
    m_isAimStopped = 0;
    m_isAimHeld = 0;
    m_aimsForEdge = 0;
    m_readyPosition = {};
    m_isShotPlanned = 0;
    m_catchWalkTime = 0.0f;
    m_isShotChosen = 0;
    m_aimX = 0.0f;
    m_aimsShort = 0;
    m_aimY = 0.0f;
    m_attacksWide = 0;
    m_minNetDistance = 0.13f;
    m_aimNearEdgeFactor = 1.0f;
    return true;
}

// ── Update ──────────────────────────────────────────────────────────────────

/**
 * aiPlayer::Update @ 0x821A0388 | size: 0x368 (was pongPlayer_0388_g)
 *
 * m_isSwingPressed stands for the button of a controller.
 */
void aiPlayer::Update() {
    if (m_isSwingPressed)
        m_isSwingPressed = 0;

    switch (m_pPlayer->m_playMode) {
    case 1: {
        const pongBlender* state = m_pPlayer->m_creature->m_blender;
        const bool isSwinging = state->IsSwinging() || state->IsServing();
        m_pServePlan->Restart();
        if (m_pPlayer->m_focusMeter * 0.001f > 0.9999f)
            m_wantsOnFire = 1;
        UpdateRally();
        if (isSwinging && !m_isShotPlanned)
            PlanShot();
        break;
    }
    case 0:
        m_hasStartedSwing = 0;
        m_isWalkingToCatch = 0;
        m_pServePlan->Restart();
        UpdateWander();
        break;
    case 3: {
        // Holds the button until the serve is charged, and lets go at a good value of the meter.
        const float target = m_serveChargeTarget;
        m_serveTimer -= g_cm_frameTime;
        m_isSwingPressed = !(ShotEntry(m_pPlayer->m_inputSlotIdx)->m_serveSpinFraction >= target)
                        || m_pPlayer->m_pServeMeter->GetValue() <= m_serveMeterTarget;
        break;
    }
    case 2:
        m_hasStartedSwing = 0;
        m_isWalkingToCatch = 0;
        m_pServePlan->Update(m_pPlayer, this);
        if ((m_pServePlan->m_timeLeft <= 0.0f && !m_hasServed) || m_pPlayer->m_isAutoServing)
            m_isSwingPressed = 1;
        m_serveTimer = m_serveTimerStart;
        break;
    case 4:
        m_hasServed = 1;
        m_pServePlan->m_isWaiting = 1;
        m_pServePlan->Update(m_pPlayer, this);
        m_hasStartedSwing = 0;
        m_isWalkingToCatch = 0;
        m_serveTimer -= g_cm_frameTime;
        break;
    case 5:
        ReconsiderReadyPosition();
        m_hasStartedSwing = 0;
        m_isWalkingToCatch = 0;
        m_pServePlan->Restart();
        UpdateReadyPosition();
        break;
    default:
        m_hasStartedSwing = 0;
        m_isWalkingToCatch = 0;
        m_pServePlan->Restart();
        break;
    }

    if (m_pPlayer->CanWalk()) {
        const pongPlayer* player = m_pPlayer;
        if (MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_CPU
                || pongPlayer_IsInAIBattle(player)) {
            if (m_mustRepeatWalk)
                WalkTo(&m_walkTarget, m_walkHoldTime, 0.25f);
        }
    }
    if (m_pPlayer->m_creature) {
        const float speed = pongPlayer_GetTopSpeed(m_pPlayer);
        pongMover* mover = m_pPlayer->m_creature->m_mover;
        mover->m_topSpeed = speed;
        mover->m_topSpeedSquared = speed * speed;
    }
}

/** First axis of a spin that is not zero, in the numbers of pongBallHitData::SpinDirection. */
static int32_t FirstSpinDirection(const vec3& axis) {
    if (axis.x > 0.0f)
        return pongBallHitData::SPIN_POSITIVE_X;
    if (axis.x < 0.0f)
        return pongBallHitData::SPIN_NEGATIVE_X;
    if (axis.y > 0.0f)
        return pongBallHitData::SPIN_POSITIVE_Y;
    return axis.y < 0.0f ? pongBallHitData::SPIN_NEGATIVE_Y : pongBallHitData::SPIN_NEGATIVE_X;
}

/**
 * aiPlayer::UpdateRally @ 0x821A5328 | size: 0x430 (was pongPlayer_5328_g)
 *
 * After its reaction time the computer looks at the shot of the opponent, walks
 * to where the ball will come and starts the swing in time.
 */
void aiPlayer::UpdateRally() {
    UpdateCatchPosition();
    if (m_pPlayer->m_creature->m_blender->IsSwinging()) {
        CorrectAim();
        if (m_isAimStopped) {
            m_strengthX = 0.0f;
            m_strengthY = 0.0f;
        }
    }
    const vec3 position = PlayerPosition(m_pPlayer->m_inputSlotIdx);
    if (m_hasStartedSwing || !HasReacted())
        return;

    if (!m_hasSeenShot) {
        const pongBallHitData* shot = ShotEntry(g_currentInputSlot);
        const int32_t spinDirection = FirstSpinDirection(shot->m_spinAxis);
        aiShotMemory::Entry* entry = m_memory.AddShot(spinDirection, shot->m_swingType);
        if (!entry->m_isEmpty) {
            if (entry->m_kind == aiShotMemory::KIND_POSITION)
                m_memory.LearnFromPosition(entry);
            else if (entry->m_kind == aiShotMemory::KIND_SHOT)
                m_memory.LearnFromShot(entry);
        }
        m_hasSeenShot = 1;
    }

    if ((IsAtCatchPosition() && IsTimeToSwing()) || MustSwingNow()) {
        m_hasStartedSwing = 1;
        m_isSwingPressed = 1;
        m_hasSeenShot = 0;
        if (IsBehindOrLevel())
            m_sideOffset = 0.0f;
        else if (position.x < -0.5f)
            m_sideOffset = -0.2f;
        else if (position.x > 0.5f)
            m_sideOffset = 0.2f;
        else
            m_sideOffset = 0.0f;
        if (ShotEntry(g_currentInputSlot)->m_postHitSpeed < 15.0f)
            m_extraDepth = 0.0f;
    }

    if (!m_isWalkingToCatch) {
        const float radius = AiData()->GetIntelligence() >= 1.0f ? 0.275f : 0.4f;
        if (ShotEntry(g_currentInputSlot)->m_flags & pongBallHitData::kFlagServe) {
            WalkTo(&m_catchPosition, 10.0f, radius);
        } else {
            m_catchWalkTime = 0.001f;
            WalkTo(&m_catchPosition, 0.001f, radius);
        }
        m_isWalkingToCatch = 1;
    }
}

// ── Timing ──────────────────────────────────────────────────────────────────

/**
 * aiPlayer::HasReacted @ 0x821A49E8 | size: 0xF4 (was pongPlayer_49E8_g)
 *
 * The first call for something new chooses how long the reaction takes.
 */
bool aiPlayer::HasReacted() {
    if (m_reactionTime == 0.0f) {
        const gdaiDataMgr* data = AiData();
        const gdaiSkillStats* stats = AiSkillStats(data);
        m_reactionTime = stats ? stats->m_worstReactionTime : 0.0f;
        const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
        g_prngState[0] = static_cast<uint32_t>(product);
        g_prngState[1] = static_cast<uint32_t>(product >> 32);
        const float random = static_cast<float>(static_cast<uint32_t>(product) & 0x7FFFFF);
        m_reactionTime = random * std::fabs(1.0f - data->GetReactionTime()) * m_reactionTime * 1.1920929e-07f;
    }
    return std::fabs(MatchTime() - m_reactionStart) >= m_reactionTime;
}

/** aiPlayer::IsAtCatchPosition @ 0x821A4AE0 | size: 0x188 (was pongPlayer_4AE0_g) */
bool aiPlayer::IsAtCatchPosition() const {
    constexpr float kLateTime = 0.275f;
    const float limit = AiData()->GetIntelligence() >= 1.0f ? 0.275f : 0.4f;
    if (FloorDistance(PlayerPosition(m_pPlayer->m_inputSlotIdx), m_catchPosition) <= limit)
        return true;

    // When there is no time left, any other place beside the path will do.
    const gdBallPredictSample* ball = gdBallPredictData_FindNearestDepth(BallPath(), m_catchPosition.z);
    if (ball->m_time - MatchTime() < kLateTime) {
        for (int32_t i = 0; i < m_catchPositionCount; ++i) {
            if (FloorDistance(PlayerPosition(m_pPlayer->m_inputSlotIdx), m_catchPositions[i]) <= limit)
                return true;
        }
    }
    return false;
}

/** aiPlayer::IsTimeToSwing @ 0x821A4C68 | size: 0x128 (was pongPlayer_4C68_g) */
bool aiPlayer::IsTimeToSwing() {
    const gdBallPredictSample* ball = gdBallPredictData_FindNearestDepth(BallPath(), m_catchPosition.z);
    const gdaiDataMgr* data = AiData();
    const float timeLeft = ball->m_time - MatchTime();
    const float error = 1.0f - data->GetShotTiming();
    const gdaiSkillStats* stats = AiSkillStats(data);
    float limit = -__builtin_fmaf(stats ? stats->m_worstShotTiming : 0.0f, error, -0.4f);
    if (limit <= 0.0f)
        limit = 0.125f;
    if (ShotEntry(g_currentInputSlot)->m_swingType == 3)
        SetMeterUse(false);
    return timeLeft >= limit;
}

/**
 * aiPlayer::MustSwingNow @ 0x821A4D90 | size: 0x2E4 (was pongPlayer_4D90_g)
 *
 * Whether the ball arrives so soon that the swing cannot wait until the player
 * is in the right place. The further away, the earlier.
 */
bool aiPlayer::MustSwingNow() {
    gdBallPredictData* const path = BallPath();
    const vec3 position = PlayerPosition(m_pPlayer->m_inputSlotIdx);
    float depth = m_catchPosition.z;
    const gdBallPredictSample* ball = gdBallPredictData_FindNearestDepth(path, depth);
    const float minimumHeight = TableDims()->m_surfaceY * 0.1f;
    const float step = MatchSlots()->m_bFarSide[m_pPlayer->m_inputSlotIdx] ? -0.2f : 0.2f;
    float reach = 0.75f;

    const gdaiDataMgr* data = AiData();
    if (data->GetIntelligence() >= 1.0f) {
        reach = 0.25f;
        depth = ball->m_position.z;
        if (ball->m_position.y < minimumHeight || !ball->IsHittable()) {
            bool isFound = false;
            for (int i = 0; i < 30 && !isFound; ++i) {
                depth += step;
                ball = gdBallPredictData_FindNearestDepth(path, depth);
                isFound = ball->m_position.y >= minimumHeight && ball->IsHittable()
                       && std::fabs(ball->m_position.z) < std::fabs(position.z) + 0.2f;
            }
        }
    }

    ball = gdBallPredictData_FindNearestDepth(path, depth);
    const float timeLeft = ball->m_time - MatchTime();
    const float wayX = ball->m_position.x - position.x;
    const float wayZ = ball->m_position.z - position.z;
    const float error = 1.0f - data->GetShotTiming();
    const gdaiSkillStats* stats = AiSkillStats(data);
    const float worstError = (stats ? stats->m_worstShotTiming : 0.0f) * error;
    const float distance = std::sqrt(__builtin_fmaf(wayZ, wayZ, wayX * wayX)) / reach;
    const float farness = ClampToRange(distance, 0.0f, 1.0f);
    const float slope = AiData()->GetIntelligence() >= 1.0f ? 0.475f : 0.225f;
    const float limit = ClampToRange(__builtin_fmaf(farness, slope, 0.275f) - worstError, 0.15f, 1.5f);
    if (!(timeLeft < limit))
        return false;
    m_pPlayer->m_isSoftShot = 0;
    return true;
}

// ── Serve ───────────────────────────────────────────────────────────────────

/** aiServePlan::Restart @ 0x821A6A98 | size: 0xE4 (was pongPlayer_6A98_g) */
void aiServePlan::Restart() {
    const auto random = [](float base, float range) {
        const uint64_t next = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
        g_prngState[0] = static_cast<uint32_t>(next);
        g_prngState[1] = static_cast<uint32_t>(next >> 32);
        const float bits = static_cast<float>(g_prngState[0] & 0x7FFFFF);
        return __builtin_fmaf(bits * range, 1.0f / 8388608.0f, base);  // @ 0x82079E68
    };
    m_hasTarget = 0;
    m_walkTimeLeft = m_walkTime;
    m_isWalking = 0;
    m_timeLeft = random(m_timeBase, m_timeRange);
    m_targetZ = 0.0f;
    m_targetX = 0.0f;

    m_waitTime = 0.0f;
    m_isWaiting = 0;
    m_unk4D = 1;
    m_secondValue = random(m_secondBase, m_secondRange);
}

/** aiServePlan::Update @ 0x821A68C0 | size: 0x6C (was game_68C0) */
bool aiServePlan::Update(pongPlayer* player, aiPlayer* ai) {
    const bool isReady = UpdateWalk(player, ai);
    if (isReady)
        m_timeLeft -= g_cm_frameTime;
    if (m_isWaiting)
        m_waitTime += g_cm_frameTime;
    return isReady;
}

/** aiServePlan::UpdateWalk @ 0x821A6930 | size: 0x164. True when the walk is over or has taken too long. */
bool aiServePlan::UpdateWalk(pongPlayer* player, aiPlayer* ai) {
    m_walkTimeLeft -= g_cm_frameTime;
    if (!m_hasTarget) {
        alignas(16) float matrix[16];
        pongMover::CalcInitMatrix(matrix, player->m_creature->m_mover, false);
        ChooseTarget(matrix + 12, &m_targetX);
        m_hasTarget = 1;
    }
    vec3 target;
    target.y = 0.0f;
    if (!m_isWalking) {
        target.x = m_targetX;
        target.z = m_targetZ + m_offsetZ;
        ai->WalkTo(&target, 10.0f, 0.25f);
        m_isWalking = 1;
    }
    target.x = m_targetX;
    target.z = m_targetZ;
    if (FloorDistance(PlayerPosition(player->m_inputSlotIdx), target) < 1.0f)
        return true;
    return m_walkTimeLeft <= 0.0f;
}

/**
 * aiServePlan::ChooseTarget @ 0x821A6B80 | size: 0x1EC
 *
 * A random place near the player. The better the computer, the closer to the
 * middle.
 */
void aiServePlan::ChooseTarget(const float* playerPosition, float* outXZ) const {
    const auto random = [](float factor, float base) {
        const uint64_t next = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
        g_prngState[0] = static_cast<uint32_t>(next);
        g_prngState[1] = static_cast<uint32_t>(next >> 32);
        return __builtin_fmaf(static_cast<float>(g_prngState[0] & 0x7FFFFF) * factor, 1.1920929e-07f, base);
    };
    const float signX = NextRandomFraction() < 0.5f ? 1.0f : -1.0f;
    const float signZ = NextRandomFraction() < 0.5f ? 1.0f : -1.0f;
    outXZ[0] = random(m_rangeX * signX, playerPosition[0]);
    outXZ[0] *= 2.0f;
    outXZ[1] = random(m_rangeZ * signZ, playerPosition[2]);

    const gdaiDataMgr* data = AiData();
    const float level = ClampToRange(data->m_difficulty / static_cast<float>(data->m_pData->m_exhibitionAllStar), 0.0f, 1.0f);
    outXZ[0] *= -__builtin_fmaf(level, 0.9f, -1.0f);
    outXZ[1] *= -__builtin_fmaf(level, 0.4f, -0.5f);
}

// ── Memory ──────────────────────────────────────────────────────────────────

/** aiShotMemory::Reset @ 0x821A6080 | size: 0x8C (was pongPlayer_6080_p33) */
void aiShotMemory::Reset() {
    for (Entry& entry : m_shots) {
        entry.m_unk04 = 0;
        entry.m_isLocked = 0;
        entry.m_isEmpty = 1;
    }
    for (Entry& entry : m_positions) {
        entry.m_unk04 = 0;
        entry.m_isLocked = 0;
        entry.m_isEmpty = 1;
    }
    m_shotCount = 0;
    m_positionCount = 0;
}

/** Starts again at the first entry after the last one. */
aiShotMemory::Entry* aiShotMemory::AddShot(int32_t spinDirection, int32_t swingType) {
    if (m_shotCount < kEntryCount) {
        Entry* entry = &m_shots[m_shotCount];
        if (entry->m_isLocked)
            return entry;
        entry->m_kind = KIND_SHOT;
        entry->m_spinDirection = spinDirection;
        entry->m_swingType = swingType;
        entry->m_isLocked = 0;
        entry->m_isEmpty = 0;
        return entry;
    }
    for (Entry& entry : m_shots)
        entry.m_isLocked = 0;
    m_shotCount = 0;
    m_shots[0].m_kind = KIND_SHOT;
    m_shots[0].m_spinDirection = spinDirection;
    m_shots[0].m_swingType = swingType;
    m_shots[0].m_isLocked = 0;
    m_shots[0].m_isEmpty = 0;
    return &m_shots[0];
}

/** aiShotMemory::AddPosition @ 0x821A65D8 | size: 0xCC (was pongPlayer_65D8_wrh) */
aiShotMemory::Entry* aiShotMemory::AddPosition(int32_t playerIndex) {
    if (m_positionCount < kEntryCount) {
        Entry* entry = &m_positions[m_positionCount];
        if (entry->m_isLocked)
            return entry;
        entry->m_kind = KIND_POSITION;
        entry->m_position = PlayerPosition(playerIndex);
        entry->m_playerIndex = playerIndex;
        entry->m_isLocked = 0;
        entry->m_isEmpty = 0;
        return entry;
    }
    for (Entry& entry : m_positions)
        entry.m_isLocked = 0;
    m_positionCount = 0;
    m_positions[0].m_kind = KIND_POSITION;
    m_positions[0].m_position = PlayerPosition(playerIndex);
    m_positions[0].m_playerIndex = playerIndex;
    m_positions[0].m_isLocked = 0;
    m_positions[0].m_isEmpty = 0;
    return &m_positions[0];
}

/** aiShotMemory::LearnFromPosition @ 0x821A6110 | size: 0x180 (was pongPlayer_6110_g) */
void aiShotMemory::LearnFromPosition(const Entry* entry) {
    if (!entry->m_isEmpty) {
        const float random = NextRandomFraction();
        if (std::fabs(entry->m_position.x) > 0.5f) {
            if (random >= 0.5f) {
                gdaiDataMgr* data = g_pAIDataMgr;
                data->m_defPosLearned += data->GetDefPosLearningModifier();
                data->m_shotSelectionLearned += data->GetShotSelectionLearningModifier();
                data->m_meterLogicLearned += data->GetMeterLogicLearningModifier();
                m_ai->m_avoidShortShotChance = ClampToRange(m_ai->m_avoidShortShotChance + 0.1f, 0.0f, 1.0f);
            }
        } else if (random >= 0.5f) {
            m_ai->m_counterNegativeXChance = ClampToRange(m_ai->m_counterNegativeXChance + 0.1f, 0.0f, 1.0f);
        }
    }
    ++m_positionCount;
}

/**
 * aiShotMemory::LearnFromShot @ 0x821A6290 | size: 0x344 (was pongPlayer_6290_g)
 *
 * The timing gets better while the opponent repeats its shot, except for swings
 * of type 6 and 11, and worse when it changes the shot.
 */
void aiShotMemory::LearnFromShot(const Entry* entry) {
    gdaiDataMgr* const data = g_pAIDataMgr;
    const float level = data->m_difficulty / static_cast<float>(data->m_difficulties.m_count);
    bool isRepeated;
    if (m_shotCount > 0) {
        int32_t last = m_shotCount - 1;
        if (last < 0)
            last = 0;
        else if (last > kEntryCount)
            last = kEntryCount;
        const Entry* previous = &m_shots[last];
        isRepeated = entry->m_spinDirection == previous->m_spinDirection && entry->m_swingType == previous->m_swingType
                  && entry->m_swingType != 6 && entry->m_swingType != 11;
    } else {
        // Entry 4 of the shots, unless it is the end of the list before it.
        const Entry* previous = &m_shots[kEntryCount - 1];
        isRepeated = !previous->m_isEmpty && entry->m_spinDirection == previous->m_spinDirection
                  && entry->m_swingType == previous->m_swingType;
    }

    constexpr float kRange = 0.099999994f;
    const float maximum = level * 0.3f;
    if (isRepeated) {
        data->m_shotTimingLearned = ClampToRange(data->m_shotTimingLearned + 0.025f,
                                                 -__builtin_fmaf(level, kRange, 0.3f), maximum);
    } else {
        const float step = -__builtin_fmaf(level, 0.0075f, -0.01f);
        data->m_shotTimingLearned = ClampToRange(data->m_shotTimingLearned - step,
                                                 __builtin_fmaf(level, kRange, -0.5f), maximum);
    }
    ++m_shotCount;
}
