/**
 * pong_locomotion_controller.cpp - locomotion of a player's creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The input comes from the pongMover of the creature. While the creature is
 * not bound to a place, the mover in turn gets the velocity of the animation.
 *
 * Court side 0 faces the other way than the world: vectors of its mover are
 * negated.
 */

#include "locomotion_controller.hpp"

#include <cmath>
#include <cstring>

#include "anim/anim_library.hpp"
#include "game/player/pong_player.hpp"
#include "anim/pcr_anim_events.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/math/refined_estimate.hpp"
#include "rage/math/rounded_product.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/player/pong_player.hpp"
#include "pong_creature.hpp"
#include "pong_creature_inst.hpp"
#include "pong_mover.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/time_manager.hpp"

extern void* g_pPlayerMgr;              // @ 0x82606430
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00
extern uint8_t g_ballHitData[];         // @ 0x8261A3D0  netPlayerHitRecord of each player

/** Two corners of a player's half of the court. */
extern float pongMover_GetMaxSpeed(const pongMover* mover);                                 // @ 0x820CB4D0  speed of a full input
extern float ph_Atan2fSafe(float y, float x);                                   // @ 0x820D0550
extern void Vector_RotateY(float* vector, float angle);                         // @ 0x8223AB70
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0
extern void PostGameMessagef(int messageId, int targets, const char* format, ...);    // @ 0x8225E480

namespace {

constexpr float kPi = 3.1415927410125732f;                 // @ 0x82079B30
constexpr float kHalfPi = 1.5707963705062866f;             // @ 0x8202CFF0
constexpr float kDegreesToRadians = 0.01745329238474369f;  // @ 0x82079BAC
constexpr float kMinInput = 0.001f;                        // @ 0x8202D168

/** Values of pongCreature::m_playMode. */
constexpr int32_t kMovesToTarget = 2;
constexpr int32_t kWaitsToServe = 3;

const gdGameData& Slots() {
    return *g_pGameData;
}

/** Raised to at least low; low if the value is not a number. */
float Max(float value, float low) {
    return value - low >= 0.0f ? value : low;
}

float Min(float value, float high) {
    return value - high >= 0.0f ? high : value;
}

const float* PositionOf(const pongCreature* creature) {
    return creature->m_instance->Position();
}

/** What a message needs to reach the parts that belong to a player, and others. */
int MessageTargets(int playerIndex) {
    return 0x80 | ((1 << playerIndex) & 0x7F);
}

}  // namespace

// ---------------------------------------------------------------------------
// Start and update
// ---------------------------------------------------------------------------

/** pongLocomotionController::Start @ 0x820D3E40 | size: 0xB0 */
void pongLocomotionController::Start(int mode, const float* world, int stance) {
    LocomotionController::Start(mode, world, stance);

    alignas(16) float matrix[16];
    m_blender.m_state->GetLoopRootMatrix(matrix);
    m_animationRoot = {matrix[12], matrix[13], matrix[14], matrix[15]};
    m_velocity = {};
    const rage::cmVec4 root = {0.0f, m_animationRoot.y, 0.0f, 0.0f};
    AnimFrame_SetRootTranslation(&m_frame, 0, &root.x);

    m_idleSide = kLocomotionLeft;
    m_moverVelocity = {};
    m_isMoverIgnored = false;
    m_hasStopTarget = false;
}

/** Turns to the net unless the creature is far on its outer side. Expanded inline in Update. */
void pongLocomotionController::ChooseIdleSide() {
    const float border = Slots().m_middleWidth * 0.5f;
    const float x = Slots().GetPlayerMatrix(m_creature->m_playerIndex)[12];
    if (std::fabs(x) < border) {
        return;
    }
    const bool isRight = Slots().m_bFarSide[m_creature->m_playerIndex] == 0 ? x < -border : x > border;
    m_idleSide = isRight ? kLocomotionRight : kLocomotionLeft;
}

/** Gives the mover a velocity in the world. Expanded inline in Update. */
void pongLocomotionController::SetMoverVelocity(float x, float z) {
    pongMover* const mover = m_creature->m_mover;
    if (Slots().m_bFarSide[mover->m_creature->m_playerIndex] != 0) {
        mover->m_velocityX = x;
        mover->m_velocityZ = z;
    } else {
        mover->m_velocityX = -x;
        mover->m_velocityZ = -z;
    }
}

/** Velocity towards m_stopTarget, with half of the time left as the time to get there. Expanded inline in Update. */
void pongLocomotionController::SteerToStopTarget(float timeStep) {
    const float* const position = PositionOf(m_creature);
    const bool isLastStep = m_stopTime <= timeStep;
    if (isLastStep && m_stopTime < 0.0f) {
        SetMoverVelocity(0.0f, 0.0f);
    } else {
        const float time = isLastStep ? timeStep : Max(m_stopTime * 0.5f, timeStep);
        const rage::cmVec4 way = m_stopTarget - rage::cmVec4{position[0], position[1], position[2], position[3]};
        const float perSecond = rage::RefinedReciprocal(time);
        rage::cmVec4 velocity = {way.x * perSecond, way.y * perSecond, way.z * perSecond,
                                 way.w * rage::RefinedReciprocalFourthLane(time)};
        if (position[2] < 0.0f) {
            Vector_RotateY(&velocity.x, kPi);
        }
        SetMoverVelocity(velocity.x, velocity.z);
        m_moverVelocity = isLastStep ? rage::cmVec4{} : velocity;
    }
    m_stopTime -= timeStep;
}

/** Tells that the creature has begun its serve stance. Expanded inline in Update. */
void pongLocomotionController::SendIdleMessages(int previousAction) {
    const int targets = MessageTargets(m_creature->m_playerIndex);
    if (previousAction != kLocomotionIdleEnter && m_action == kLocomotionIdleEnter) {
        PostGameMessagef(msgPlyr::kEnterServeReady, targets, "i", m_side == kLocomotionRight ? 1 : 0);
    } else if (previousAction != kLocomotionIdleInner && m_action == kLocomotionIdleInner) {
        PostGameMessage(msgPlyr::kServeReallyReady, targets, 0, nullptr);
    }
}

/** pongLocomotionController::Update @ 0x820D37C0 | size: 0x67C */
bool pongLocomotionController::Update(float timeStep) {
    if (!m_isEnabled) {
        return true;
    }
    if (m_mode == kLocomotionServe && m_action != kLocomotionIdleInner && m_action != kLocomotionIdleEnter &&
        m_action != kLocomotionIdleExit) {
        ChooseIdleSide();
    }

    const int previousAction = m_action;
    m_hasJustStarted = LocomotionController::Update(timeStep);

    // The pose is kept at the origin: the instance holds the position.
    const rage::cmVec4 lastRoot = m_animationRoot;
    alignas(16) float matrix[16];
    m_blender.m_state->GetLoopRootMatrix(matrix);
    m_animationRoot =
        rage::cmVec4{matrix[12], matrix[13], matrix[14], matrix[15]} - (m_animationOffset - m_error);
    rage::cmVec4 root;
    AnimFrame_GetRootTranslation(&m_frame, 0, &root.x);
    const rage::cmVec4 localRoot = {root.x - m_animationRoot.x, root.y, root.z - m_animationRoot.z, 0.0f};
    AnimFrame_SetRootTranslation(&m_frame, 0, &localRoot.x);

    if (!m_isMoverIgnored && IsMoverFree()) {
        if (m_hasStopTarget) {
            SteerToStopTarget(timeStep);
        } else {
            const float perSecond = 1.0f / timeStep;
            m_moverVelocity = {(m_animationRoot.x - lastRoot.x) * perSecond, 0.0f,
                               (m_animationRoot.z - lastRoot.z) * perSecond, m_moverVelocity.w};
            SetMoverVelocity(m_moverVelocity.x, m_moverVelocity.z);
            if (PositionOf(m_creature)[2] < 0.0f) {
                Vector_RotateY(&m_moverVelocity.x, kPi);
            }
        }
    } else {
        pongMover* const mover = m_creature->m_mover;
        if ((mover->m_flags & pongMover::kUseRemoteRestMatrix) && PositionOf(m_creature)[2] < 0.0f) {
            mover->m_velocityX = -mover->m_velocityX;
            mover->m_velocityZ = -mover->m_velocityZ;
        }
    }

    if (std::fabs(m_heightOffset) > 0.001f) {
        AnimFrame_GetRootTranslation(&m_frame, 0, &root.x);
        root.y += m_heightOffset;
        AnimFrame_SetRootTranslation(&m_frame, 0, &root.x);
    }
    if (m_mode == kLocomotionServe) {
        SendIdleMessages(previousAction);
    }
    return true;
}

/**
 * pongLocomotionController::ReadInput @ 0x820D3550 | size: 0x270
 *
 * The return value is not used; it is always false here.
 */
bool pongLocomotionController::ReadInput(LocomotionInput* input) {
    input->m_wantsInnerIdle = m_mode == kLocomotionServe && m_creature->m_playMode == kWaitsToServe;

    float x = 0.0f;
    float z = 0.0f;
    if (!m_hasJustStarted) {
        const pongMover* const mover = m_creature->m_mover;
        const bool isTurned = Slots().m_bFarSide[mover->m_creature->m_playerIndex] == 0;
        x = isTurned ? -mover->m_inputX : mover->m_inputX;
        z = isTurned ? -mover->m_inputZ : mover->m_inputZ;
    }

    const float length = std::sqrt(z * z + x * x);
    if (length <= kMinInput || input->m_wantsInnerIdle) {
        input->m_magnitude = 0.0f;
        input->m_direction.z = 0.0f;
        input->m_direction.x = 0.0f;
        input->m_isStopped = true;
        input->m_heading = 0.0f;
        return false;
    }

    const float scale = 1.0f / pongMover_GetMaxSpeed(m_creature->m_mover);
    input->m_heading = ph_Atan2fSafe(z, x);
    input->m_isStopped = false;
    input->m_magnitude = std::pow(Min(Max(scale * length, 0.0f), 1.0f), m_inputExponent);
    input->m_direction.x = std::pow(scale * x, m_inputExponent);
    input->m_direction.z = std::pow(scale * z, m_inputExponent);

    // Directions close to an axis are put on it.
    const float heading = input->m_heading;
    const float snapAngle = m_snapAngle * kDegreesToRadians;
    if (std::fabs(std::fabs(heading) - kHalfPi) <= snapAngle) {
        input->m_heading = heading < 0.0f ? -kHalfPi : kHalfPi;
    } else if (std::fabs(heading) <= snapAngle) {
        input->m_heading = 0.0f;
    } else if (std::fabs(heading) >= kPi - snapAngle) {
        input->m_heading = kPi;
    }
    return false;
}

/** pongLocomotionController::IsMoverFree @ 0x820D44B0 | size: 0xEC */
bool pongLocomotionController::IsMoverFree() const {
    const pongMover* const mover = m_creature->m_mover;
    if (!(mover->m_flags & pongMover::kUseRemoteRestMatrix)) {
        return true;
    }
    if (m_creature->m_playMode == kMovesToTarget) {
        if (!(mover->m_flags & pongMover::kHasTarget)) {
            return true;
        }
        const float* const position = PositionOf(mover->m_creature);
        const float x = mover->m_posX - position[0];
        const float z = mover->m_posZ - position[2];
        return !(z * z + x * x <= mover->m_arrivalRadiusSquared);
    }
    return m_creature->m_playMode == kWaitsToServe;
}

/**
 * pongLocomotionController::PredictStop @ 0x820D42E0 | size: 0x14C
 *
 * The velocity is taken to fall to zero at an even rate over the time.
 */
void pongLocomotionController::PredictStop(float maxTime, float* time, float* position) {
    maxTime = -maxTime >= 0.0f ? 0.0f : maxTime;
    if (m_action == kLocomotionIdle) {
        *time = 0.0f;
    } else if (m_action == kLocomotionStop) {
        const float remaining = m_blender.m_state->GetTimeRemaining();
        *time = Min(remaining >= 0.0f ? remaining : 0.0f, maxTime);
    } else {
        *time = maxTime;
    }

    const float* const start = PositionOf(m_creature);
    const float* const velocity = &m_moverVelocity.x;
    float rest[4];
    for (int i = 0; i < 4; i++) {
        rest[i] = start[i] + rage::RoundedProduct(velocity[i] * 0.5f, *time);
    }
    std::memcpy(position, rest, sizeof(rest));

    alignas(16) float lower[4];
    alignas(16) float upper[4];
    g_pGameData->GetPlayerArea(m_creature->m_playerIndex, lower, upper);
    for (int axis = 0; axis < 3; axis += 2) {
        position[axis] = Min(Max(position[axis], lower[axis]), upper[axis]);
    }
}

/** pongLocomotionController::SetStopTarget @ 0x820D4430 | size: 0x60 */
void pongLocomotionController::SetStopTarget() {
    constexpr float kMaxStopTime = 1.5f;  // @ 0x825C9C8C
    float time;
    rage::cmVec4 position;
    PredictStop(kMaxStopTime, &time, &position.x);
    m_stopTime = time;
    m_stopTarget = position;
    m_hasStopTarget = true;
}

// ---------------------------------------------------------------------------
// Values for the base class
// ---------------------------------------------------------------------------

/** pongLocomotionController::FindClip @ 0x820D3FC0 | size: 0x7C */
crAnimation* pongLocomotionController::FindClip(const char* name) {
    crAnimation* const clip = g_pAnimLibrary->Find(name, false);
    if (clip != nullptr && (clip->m_flags & crAnimation::kHasMover)) {
        rage_DebugLog("locomotion anim '%s' has mover", clip->m_name);
    }
    return clip;
}

/** pongLocomotionController::GetFrameTime @ 0x820D4040 | size: 0xC */
float pongLocomotionController::GetFrameTime() const {
    return g_timeManager.m_frameTime;
}

/** pongLocomotionController::GetMoverSpeeds @ 0x820D4050 | size: 0x1A8. The character's speeds replace those of the settings. */
void pongLocomotionController::GetMoverSpeeds(float* minSpeed, float* acceleration, float* maxSpeed,
                                              bool isLimited) {
    LocomotionController::GetMoverSpeeds(minSpeed, acceleration, maxSpeed, isLimited);

    const gdPlyrLimits& limits = *g_pCharDataMgr->m_pLimits;
    const auto attributes = [&]() -> const gdPlyrAttr& {
        return *static_cast<const gdCharData*>(plrPlayerMgr_GetCharData(g_pGameData, m_creature->m_playerIndex))
                    ->m_pAttributes;
    };
    if (m_mode == kLocomotionRally) {
        *acceleration = m_creature->m_mover->m_usesSpeedUpAcceleration != 0
                            ? attributes().m_locoRallyAccel * limits.m_locoRallyMaxAccel
                            : attributes().m_locoRallyCIDAccel * limits.m_locoRallyMaxCIDAccel;
        *maxSpeed = attributes().m_locoRallySpeed * limits.m_locoRallyMaxSpeed;
    } else {
        *acceleration = attributes().m_locoServeAccel * limits.m_locoServeMaxAccel;
        *maxSpeed = attributes().m_locoServeSpeed * limits.m_locoServeMaxSpeed;
    }

    if (isLimited) {
        const float slowest = m_minMoveAmount[m_mode];
        const float range = m_maxMoveAmount[m_mode] - slowest;
        const float low = range * 0.05f + slowest;
        *minSpeed = low - *minSpeed >= 0.0f ? low : *minSpeed;
        const float high = range * 0.95f + slowest;
        *maxSpeed = high - *maxSpeed >= 0.0f ? *maxSpeed : high;
    }
}

/** pongLocomotionController::GetSpeedIndex @ 0x820D41F8 | size: 0xE4 */
int pongLocomotionController::GetSpeedIndex() {
    const int playerIndex = m_creature->m_playerIndex;
    if (Slots().m_onFire[playerIndex][2].m_isSet) {
        return 3;
    }
    const pongPlayer* const player = GetMatchPlayer(playerIndex);
    if (player == nullptr) {
        return 0;
    }
    const netBallHitData& hit = ((const netPlayerHitRecord*)g_ballHitData)[player->m_inputSlotIdx].m_hit;
    const bool isSpecialShot = hit.m_swingType >= 6 && hit.m_swingType <= 11;
    if (hit.IsFinalized() && isSpecialShot) {
        return 2;
    }
    const int level = player->m_swingLogic.m_focusLevel.m_value;
    return level == 1 || level == 2 ? level : 0;
}

/** pongLocomotionController::OnClipAdvanced @ 0x820D4490 | size: 0x10 */
void pongLocomotionController::OnClipAdvanced(const char* clipName, float from, float to) {
    m_creature->m_animObserver->OnClipPlayed(clipName, from, to);
}

/** pongLocomotionController::AreAlternativesBlocked @ 0x820D44A0 | size: 0x10 */
bool pongLocomotionController::AreAlternativesBlocked() {
    return g_pGameData->IsOnlineMatch();
}

/**
 * pongLocomotionController::GetDistanceToEdge @ 0x820D3F18 | size: 0x4C
 *
 * A creature on side 0 faces the other way, so its angle is turned round.
 */
float pongLocomotionController::GetDistanceToEdge(float angle) {
    if (Slots().m_bFarSide[m_creature->m_playerIndex] == 0) {
        angle += angle > 0.0f ? -kPi : kPi;
    }
    return LocomotionController::GetDistanceToEdge(angle);
}

/** pongLocomotionController::GetBounds @ 0x820D3F68 | size: 0x3C */
bool pongLocomotionController::GetBounds(float* lower, float* upper) {
    g_pGameData->GetPlayerArea(m_creature->m_playerIndex, lower, upper);
    return true;
}

/** pongLocomotionController::GetPosition @ 0x820D3FA8 | size: 0x18 */
rage::cmVec4 pongLocomotionController::GetPosition() const {
    const float* const translation = m_creature->m_instance->Position();
    return {translation[0], translation[1], translation[2], translation[3]};
}

/** pongLocomotionController::IsTurnedAround @ 0x820D3EF0 | size: 0x28 */
bool pongLocomotionController::IsTurnedAround() {
    return Slots().m_bFarSide[m_creature->m_playerIndex] == 0;
}

