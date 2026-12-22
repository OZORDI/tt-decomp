/**
 * locomotion_controller.cpp - start, update, input and bounds of a locomotion controller
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Angles are movement directions on the floor: 0 is towards +X and PI/2
 * towards +Z.
 */

#include "locomotion_controller.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/animation/motion_clip_factory.hpp"

#include <cfloat>
#include <cmath>
#include <cstdio>

struct LocomotionPad {
    uint8_t  m_pad00[4];     // +0x00
    uint32_t m_buttons;      // +0x04
    uint32_t m_lastButtons;  // +0x08
    uint8_t  m_stickX;       // +0x0C  0 to 255, centre 127.5
    uint8_t  m_stickY;       // +0x0D
    uint8_t  m_pad0E[0x0E];  // +0x0E
    uint8_t  m_isConnected;  // +0x1C
};

extern uint32_t lbl_82619AF0[4 * 0x24 / 4];     // @ 0x82619AF0  one LocomotionPad per controller, 0x24 bytes each
extern void* crAnimation_Construct(const char* name, int flag1, int flag2);  // @ 0x82248F98
extern float ph_Atan2fSafe(float y, float x);   // @ 0x820D0550

namespace {

constexpr float kPi = 3.1415927410125732f;            // @ 0x82079B30
constexpr float kTwoPi = 6.2831854820251465f;         // @ 0x8202C02C
constexpr float kHalfPi = 1.5707963705062866f;        // @ 0x8202CFF0
constexpr float kQuarterPi = 0.7853981852531433f;     // @ 0x82079EF8
constexpr float kThreeQuarterPi = 2.356194496154785f;  // @ 0x82079EF4
constexpr float kAlmostHalfPi = 1.5707789659500122f;  // @ 0x82079F08

/** Limits value to [low, high]; the upper limit wins. */
float Clamp(float value, float low, float high) {
    const float raised = value - low >= 0.0f ? value : low;
    return raised - high >= 0.0f ? high : raised;
}

/** 0 at or below near, 1 at far. */
float EdgeBlend(float distance, float nearDistance, float farDistance) {
    const float t = (distance - nearDistance) / (farDistance - nearDistance);
    return -t >= 0.0f ? 0.0f : t;
}

/** Position of a stick from -1 to 1. */
float StickToFloat(uint8_t value) {
    return Clamp(((float)value - 127.5f) * 0.007874015718698502f, -1.0f, 1.0f);
}

}  // namespace

// ---------------------------------------------------------------------------
// LocomotionController
// ---------------------------------------------------------------------------

/** LocomotionController::~LocomotionController @ 0x820E3CD0 | size: 0xA0 */
LocomotionController::~LocomotionController() {
    Unload();
    AnimFrame_Clear(&m_frame);
}

/** LocomotionController::Unload @ 0x820E3D70 | size: 0xD4 */
void LocomotionController::Unload() {
    m_blender.DestroyStates();
    for (int i = 0; i < m_speedSettings.m_count; i++) {
        m_speedSettings[i].Clear();
    }
    m_speedSettings.Clear();
    delete m_hierarchy;
    rage::mfMotionClipFactory_Get()->m_hierarchy = nullptr;
}

/** LocomotionBlender::Advance, part of LocomotionController::Update. */
void LocomotionBlender::Advance(float timeStep, float rate) {
    m_stateTime += timeStep;
    m_scaledStep = rate * timeStep;
    if (m_state != nullptr) {
        m_phase = m_state->GetProgress();
        m_state->Update(m_scaledStep);
    }
}

/** LocomotionController::Update @ 0x820E3E48 | size: 0x1AC */
bool LocomotionController::Update(float timeStep) {
    rage::mfMotionClipFactory_Get()->m_hierarchy = m_hierarchy;
    if (m_blender.m_state == nullptr) {
        Start(kLocomotionRally, nullptr, 0);
        return true;
    }

    LocomotionInput input;
    ReadInput(&input);
    LocomotionInput turned = input;
    turned.m_heading = Angle_Wrap(m_catchUpHeading + input.m_heading);
    UpdateAction(timeStep, &turned);

    m_blender.Advance(timeStep, Settings().m_playbackRate);
    m_blender.m_state->Evaluate(&m_frame);
    UpdateMovement(timeStep, &input);
    return false;
}

/** LocomotionController::GetMoverPosition @ 0x820D3468 | size: 0x10 */
void LocomotionController::GetMoverPosition(float* position) const {
    std::memcpy(position, &m_position, 4 * sizeof(float));
}

/** LocomotionController::Start @ 0x820E3FF8 | size: 0x18C */
void LocomotionController::Start(int mode, const float* world, int stance) {
    rage::mfMotionClipFactory_Get()->m_hierarchy = m_hierarchy;
    UpdateMagnitudeRange();

    m_mode = mode;
    m_unk28 = 1.0f;
    m_side = kLocomotionLeft;
    m_action = kLocomotionIdle;
    m_position = m_velocity = m_animationOffset = m_error = {};
    if (world != nullptr) {
        std::memcpy(&m_position, &world[12], 4 * sizeof(float));
    }
    m_position.y = 0.0f;
    m_catchUpHeading = 0.0f;
    m_magnitudeOffset = 0.0f;
    m_stanceIndex = stance;

    const int stateIndex = GetStateIndex(m_action, m_side, m_mode);
    if (m_blender.m_state != nullptr) {
        m_blender.m_state->Stop();
    }
    m_blender.m_state = m_blender.m_states[stateIndex];
    m_blender.m_state->Start(world);
    m_blender.m_stateTime = 0.0f;
    m_blender.m_phase = -1.0f;

    for (int i = 0; i < m_frame.m_dofCount; i++) {
        m_frame.m_dofs[i]->SetToIdentity();
    }
    m_blender.m_state->Evaluate(&m_frame);
}

/** LocomotionController::FindClip @ 0x820E6978 | size: 0x40 */
AnimClip* LocomotionController::FindClip(const char* name) {
    char path[256];
    std::sprintf(path, "..\\default\\%s", name);
    return (AnimClip*)crAnimation_Construct(path, 0, 0);
}

/** LocomotionController::GetFrameTime @ 0x820DF638 | size: 0xC */
float LocomotionController::GetFrameTime() const {
    return 0.01666666753590107f;
}

/** LocomotionPad_GetStickX @ 0x820DEFF8 | size: 0x54. From -1 to 1. */
static float LocomotionPad_GetStickX(const LocomotionPad* pad) {
    return StickToFloat(pad->m_stickX);
}

/** LocomotionPad_GetStickY @ 0x820DF050 | size: 0x54. From -1 to 1. */
static float LocomotionPad_GetStickY(const LocomotionPad* pad) {
    return StickToFloat(pad->m_stickY);
}

/**
 * LocomotionController::ReadInput @ 0x820E4408 | size: 0x194
 *
 * Reads the first pad, for tests without a player. Two of its buttons start
 * the controller again, one in the other mode. Returns false without a pad.
 */
bool LocomotionController::ReadInput(LocomotionInput* input) {
    constexpr uint32_t kInnerIdleButton = 0x40;
    constexpr uint32_t kRestartButton = 0x08;
    constexpr uint32_t kNextModeButton = 0x04;
    constexpr float kDeadZone = 0.3f;                        // @ 0x825C4890
    constexpr float kMagnitudeScale = 1.4285714626312256f;   // @ 0x82079F0C, 1 / (1 - kDeadZone)

    const LocomotionPad* const pad = (const LocomotionPad*)lbl_82619AF0;
    if (!pad->m_isConnected) {
        return false;
    }

    input->m_direction.x = -LocomotionPad_GetStickX(pad);
    input->m_direction.z = -LocomotionPad_GetStickY(pad);
    input->m_magnitude = std::sqrt(input->m_direction.z * input->m_direction.z +
                                   input->m_direction.x * input->m_direction.x);
    input->m_heading = ph_Atan2fSafe(input->m_direction.z, input->m_direction.x);
    input->m_isStopped = input->m_magnitude <= kDeadZone;
    input->m_magnitude = Clamp((input->m_magnitude - kDeadZone) * kMagnitudeScale, 0.0f, 1.0f);
    input->m_wantsInnerIdle = (pad->m_buttons & kInnerIdleButton) != 0;

    const uint32_t pressed = (pad->m_lastButtons ^ pad->m_buttons) & pad->m_buttons;
    if (pressed & (kRestartButton | kNextModeButton)) {
        if (pressed & kNextModeButton) {
            Start((m_mode + 1) % kLocomotionModeCount, nullptr, 0);
        } else {
            Start(m_mode, nullptr, 0);
        }
    }
    return true;
}

/** LocomotionController::GetIdleSide @ 0x820DF5C8 | size: 0x50. Right unless the root has moved along +X. */
int LocomotionController::GetIdleSide() {
    alignas(16) float matrix[16];
    m_blender.m_state->GetRootMatrix(matrix);
    return matrix[12] > 0.0f ? kLocomotionLeft : kLocomotionRight;
}

/** LocomotionController::GetPosition @ 0x820E6C38 | size: 0x10 */
rage::cmVec4 LocomotionController::GetPosition() const {
    return m_position;
}

/** LocomotionController::GetMoverSpeeds @ 0x820D3478 | size: 0x6C */
void LocomotionController::GetMoverSpeeds(float* minSpeed, float* acceleration, float* maxSpeed,
                                          bool /*isLimited*/) {
    Settings().GetMoverSpeeds(m_action, minSpeed, acceleration, maxSpeed);
}

/**
 * LocomotionController::UpdateMagnitudeRange @ 0x820E4188 | size: 0x280
 *
 * The states blend between a slowest and a fastest animation. This finds the
 * magnitudes at which they move as fast as the mover does.
 */
void LocomotionController::UpdateMagnitudeRange() {
    float minSpeeds[kLocomotionModeCount];
    float maxSpeeds[kLocomotionModeCount];
    float accelerations[kLocomotionModeCount];

    float key = 1.0f;
    for (int mode = 0; mode < kLocomotionModeCount; mode++) {
        const int savedMode = m_mode;
        const int savedAction = m_action;
        m_mode = mode;
        m_action = kLocomotionMove;
        GetMoverSpeeds(&minSpeeds[mode], &accelerations[mode], &maxSpeeds[mode], false);
        m_mode = savedMode;
        m_action = savedAction;
        const float product = maxSpeeds[mode] * accelerations[mode] * minSpeeds[mode];
        key = product * key + maxSpeeds[mode] + accelerations[mode] + minSpeeds[mode];
    }
    if (key == m_magnitudeKey) {
        return;
    }

    static const char* const kModeNames[kLocomotionModeCount] = {"serve", "rally"};  // @ 0x825C9B80
    constexpr float kLowest = 0.05000000074505806f;
    constexpr float kHighest = 0.949999988079071f;
    for (int mode = 0; mode < kLocomotionModeCount; mode++) {
        // The mean of both sides.
        const auto limit = [&](bool highest) {
            const int left = GetStateIndex(kLocomotionMove, kLocomotionLeft, mode);
            const float leftHalf = m_blender.m_states[left]->GetMovementLimit(false, highest) * 0.5f;
            const int right = GetStateIndex(kLocomotionMove, kLocomotionRight, mode);
            return m_blender.m_states[right]->GetMovementLimit(false, highest) * 0.5f + leftHalf;
        };
        m_minMoveAmount[mode] = limit(false);
        m_maxMoveAmount[mode] = limit(true);
        const float scale = 1.0f / (m_maxMoveAmount[mode] - m_minMoveAmount[mode]);
        m_minMagnitude[mode] = (minSpeeds[mode] - m_minMoveAmount[mode]) * scale;
        m_maxMagnitude[mode] = (maxSpeeds[mode] - m_minMoveAmount[mode]) * scale;
        nop_8240E6D0("Motion Families: calculated %s magnitude limits min %.3f max %.3f\n", kModeNames[mode],
                     (double)m_minMagnitude[mode], (double)m_maxMagnitude[mode]);
        if (m_minMagnitude[mode] < kLowest) {
            nop_8240E6D0("Motion Families: min mover vel <= anim vel - to prevent poor mover tracking will clamp "
                         "at runtime");
            m_minMagnitude[mode] = kLowest;
        }
        if (m_maxMagnitude[mode] > kHighest) {
            nop_8240E6D0("Motion Families: max mover vel >= anim vel - to prevent poor mover tracking will clamp "
                         "at runtime");
            m_maxMagnitude[mode] = kHighest;
        }
    }
    m_magnitudeKey = key;
}

/** LocomotionController::GetBounds @ 0x820DF618 | size: 0x20. No bounds by default. */
bool LocomotionController::GetBounds(float* lower, float* upper) {
    for (int i = 0; i < 4; i++) {
        upper[i] = 0.0f;  // the original copies the zero vector @ 0x82606740
        lower[i] = upper[i];
    }
    return false;
}

/**
 * LocomotionController::GetDistanceToEdge @ 0x820E6C48 | size: 0x18C
 *
 * Distance the creature can move at this angle before it leaves the bounds,
 * or FLT_MAX without bounds.
 */
float LocomotionController::GetDistanceToEdge(float angle) {
    alignas(16) float lower[4];
    alignas(16) float upper[4];
    if (!GetBounds(lower, upper)) {
        return FLT_MAX;
    }

    const rage::cmVec4 position = GetPosition();
    const float x = Clamp(position.x, lower[0], upper[0]);
    const float z = Clamp(position.z, lower[2], upper[2]);

    const float size = std::fabs(angle);
    float distance = FLT_MAX;

    const float fromXAxis = size < kHalfPi ? size : kPi - size;
    if (fromXAxis < kAlmostHalfPi) {
        const float gap = size > kHalfPi ? x - lower[0] : upper[0] - x;
        const float reach = gap / (float)std::cos((double)fromXAxis);
        distance = reach - FLT_MAX >= 0.0f ? FLT_MAX : reach;
    }

    const float fromZAxis = std::fabs(size - kHalfPi);
    if (fromZAxis < kAlmostHalfPi) {
        const float gap = angle < 0.0f ? z - lower[2] : upper[2] - z;
        const float reach = gap / (float)std::cos((double)fromZAxis);
        distance = reach - distance >= 0.0f ? distance : reach;
    }
    return distance;
}

/** LocomotionController::SteerAlongEdge @ 0x820E6E90 | size: 0x340 */
float LocomotionController::SteerAlongEdge(float angle) {
    alignas(16) float lower[4];
    alignas(16) float upper[4];
    if (!GetBounds(lower, upper)) {
        return angle;
    }

    const rage::cmVec4 position = GetPosition();
    const float x = Clamp(position.x, lower[0], upper[0]);
    const float z = Clamp(position.z, lower[2], upper[2]);

    const LocomotionSpeedSettings& settings = Settings();
    const float nearDistance = settings.m_nearDistance;
    const float farDistance = settings.m_farDistance;

    const float size = std::fabs(angle);
    const bool movesAlongX = size <= kQuarterPi || size >= kThreeQuarterPi;

    if (!movesAlongX) {
        const float toLower = std::fabs(x - lower[0]);
        const float toUpper = std::fabs(x - upper[0]);
        const bool nearerLower = toLower < toUpper;
        const bool headsLower = vfn_14() ? size < kHalfPi : size > kHalfPi;
        if (headsLower != nearerLower) {
            return angle;
        }
        const float distance = toLower - toUpper >= 0.0f ? toUpper : toLower;
        if (distance >= farDistance) {
            return angle;
        }
        const float t = EdgeBlend(distance, nearDistance, farDistance);
        if (angle > 0.0f) {
            return (angle - kHalfPi) * t + kHalfPi;
        }
        return (angle + kHalfPi) * t - kHalfPi;
    }

    const float toLower = std::fabs(z - lower[2]);
    const float toUpper = std::fabs(z - upper[2]);
    const bool nearerLower = toLower < toUpper;
    const bool headsLower = vfn_14() ? angle > 0.0f : angle < 0.0f;
    if (headsLower != nearerLower) {
        return angle;
    }
    const float distance = toLower - toUpper >= 0.0f ? toUpper : toLower;
    if (distance >= farDistance) {
        return angle;
    }
    const float t = EdgeBlend(distance, nearDistance, farDistance);
    if (size <= kQuarterPi) {
        return t * angle;
    }
    const float turned = angle < 0.0f ? angle + kTwoPi : angle;
    return Angle_Wrap((turned - kPi) * t + kPi);
}

/** LocomotionController::LimitWeightNearEdge @ 0x820E6DD8 | size: 0xB4 */
float LocomotionController::LimitWeightNearEdge(float maxWeight, float angle) {
    const float distance = GetDistanceToEdge(SteerAlongEdge(angle));
    const LocomotionSpeedSettings& settings = Settings();

    if (distance < settings.m_nearDistance) {
        return 0.0f;
    }
    if (distance < settings.m_farDistance) {
        const float fraction =
            (distance - settings.m_nearDistance) / (settings.m_farDistance - settings.m_nearDistance);
        const float weight = fraction * 0.99f + 0.01f;
        return weight - maxWeight >= 0.0f ? maxWeight : weight;
    }
    return maxWeight;
}
