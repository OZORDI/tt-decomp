/**
 * locomotion_movement.cpp - velocity of a creature and the correction of its pose
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The animation has a root motion of its own that never quite matches the
 * mover. m_animationOffset is the distance between the two. A change of it
 * goes into m_error at first, so that the picture does not jump, and is then
 * worked off. While it is large, the magnitude and the heading are changed so
 * that the animation catches up.
 */

#include <cmath>

#include "locomotion_controller.hpp"
#include "platform/host_frame_time.hpp"
#include "rage/math/refined_estimate.hpp"

namespace {

constexpr float kPi = 3.1415927410125732f;             // @ 0x82079B30
constexpr float kHalfPi = 1.5707963705062866f;         // @ 0x8202CFF0
constexpr float kQuarterPi = 0.7853981852531433f;      // @ 0x82079EF8
constexpr float kThreeQuarterPi = 2.356194496154785f;  // @ 0x82079EF4
constexpr float kDegreesToRadians = 0.01745329238474369f;  // @ 0x82079BAC
constexpr float kTuningFrameTime = 0.01666666753590107f;   // @ 0x82079AE0  the frame time the values are made for

float Clamp(float value, float low, float high) {
    const float raised = value - low >= 0.0f ? value : low;
    return raised - high >= 0.0f ? high : raised;
}

float Min(float value, float high) {
    return value - high >= 0.0f ? high : value;
}

float Sign(float value) {
    return value > 0.0f ? 1.0f : (value < 0.0f ? -1.0f : 0.0f);
}

float Length(const rage::cmVec4& v) {
    return rage::RefinedLength(rage::cmDot3(v, v));
}

/** Moves a value towards a target by at most `rate` * `timeStep`. */
float Approach(float value, float target, float rate, float timeStep) {
    if (value < target) {
        value = __builtin_fmaf(rate, timeStep, value);
        return value > target ? target : value;
    }
    if (value > target) {
        value = __builtin_fmaf(-rate, timeStep, value);
        return value < target ? target : value;
    }
    return value;
}

/** Converts a factor per 1/60 s to one per frame. */
float ScaleToFrame(float factor, float frameTime) {
    if (std::fabs(frameTime - kTuningFrameTime) > 0.0001f) {
        return std::pow(factor, kTuningFrameTime / frameTime);
    }
    return factor;
}

}  // namespace

/** Lets the velocity follow the input and moves the creature. Expanded inline in UpdateMovement. */
void LocomotionController::UpdateVelocity(float timeStep, const LocomotionInput* input) {
    float moveX = 0.0f;
    float moveZ = 0.0f;
    const float squaredLength = rage::cmDot3(input->m_direction, input->m_direction);
    if (!input->m_isStopped && squaredLength > 0.0f) {
        float heading = input->m_heading;
        float x = input->m_direction.x;
        float z = input->m_direction.z;
        const float length = Min(rage::RefinedLength(squaredLength), 1.0f);

        // At an edge that is straight ahead only the movement along the closest axis is left.
        if (LimitWeightNearEdge(1.0f, heading) <= 0.001f) {
            if (std::fabs(heading) < kQuarterPi) {
                heading = 0.0f;
                x = length;
                z = 0.0f;
            } else if (std::fabs(heading) > kThreeQuarterPi) {
                heading = kPi;
                x = -length;
                z = 0.0f;
            } else {
                x = 0.0f;
                z = heading > 0.0f ? length : -length;
                heading = heading > 0.0f ? kHalfPi : -kHalfPi;
            }
        }
        moveX = LimitWeightNearEdge(std::fabs(x), heading) * Sign(x);
        moveZ = LimitWeightNearEdge(std::fabs(z), heading) * Sign(z);
    }

    float minSpeed;
    float acceleration;
    float maxSpeed;
    GetMoverSpeeds(&minSpeed, &acceleration, &maxSpeed, true);
    const float targetX = __builtin_fmaf(maxSpeed - minSpeed, std::fabs(moveX), minSpeed) * Sign(moveX);
    const float targetZ = __builtin_fmaf(maxSpeed - minSpeed, std::fabs(moveZ), minSpeed) * Sign(moveZ);
    m_velocity.x = Approach(m_velocity.x, targetX, acceleration, timeStep);
    m_velocity.z = Approach(m_velocity.z, targetZ, acceleration, timeStep);
    m_position = m_position + m_velocity * timeStep;
}

/**
 * Finds how much faster or slower and in which direction the animation must
 * go to work off the error. Expanded inline in UpdateMovement.
 */
void LocomotionController::CatchUp(float* magnitudeChange) {
    const LocomotionSpeedSettings& settings = Settings();
    const LocomotionActionSettings& own = settings.m_actions[m_action];

    float nearDistance = own.m_catchUpDistance[0];
    float farDistance = own.m_catchUpDistance[1];
    if (nearDistance < 0.0f) {
        settings.GetCatchUpValues(kLocomotionAnyAction, 2, &nearDistance, &farDistance);
    }
    if (!(rage::cmDot3(m_error, m_error) > nearDistance * nearDistance) ||
        !(rage::cmDot3(m_velocity, m_velocity) > 0.00001f)) {
        return;
    }

    const rage::cmVec4 toMover = rage::cmVec4{} - m_error;
    const float angle = rage::cmAngleBetween(m_velocity, toMover);
    const float ahead = std::cos(angle) * Length(m_error);
    if (std::fabs(ahead) > nearDistance) {
        float slowDown;
        float speedUp;
        settings.GetCatchUpAmounts(m_action, &slowDown, &speedUp);
        if (ahead < 0.0f) {
            *magnitudeChange = Min(-(ahead / farDistance), 1.0f) * slowDown;
        } else {
            *magnitudeChange = Min(ahead / farDistance, 1.0f) * speedUp;
        }
    }

    float minAngle = own.m_catchUpAngle;
    float turn = own.m_catchUpTurn;
    if (minAngle < 0.0f) {
        settings.GetCatchUpValues(kLocomotionAnyAction, 3, &minAngle, &turn);
    }
    minAngle *= kDegreesToRadians;
    turn *= kDegreesToRadians;
    if (angle > minAngle && angle < kPi - minAngle && turn > 0.0f) {
        // The largest turn is for an error at a right angle to the movement.
        const float cross = __builtin_fmaf(-m_velocity.x, toMover.z, m_velocity.z * toMover.x);
        if (cross > 0.0f) {
            turn = -turn;
        }
        constexpr float kTwoOverPi = 0.6366197466850281f;  // @ 0x82079F10
        m_catchUpHeading = __builtin_fmaf(-turn * std::fabs(std::fabs(angle) - kHalfPi), kTwoOverPi, turn);
    }
}

/** LocomotionController::UpdateMovement @ 0x820E5E40 | size: 0xAEC */
void LocomotionController::UpdateMovement(float timeStep, const LocomotionInput* input) {
    UpdateVelocity(timeStep, input);

    // The root of the pose moves with the mover; what the animation adds to it stays.
    rage::cmVec4 root;
    AnimFrame_GetRootTranslation(&m_frame, 0, &root.x);
    alignas(16) float matrix[16];
    const bool hasRoot = m_blender.m_state->GetLoopRootMatrix(matrix);
    const rage::cmVec4 animationRoot = {matrix[12], matrix[13], matrix[14], matrix[15]};
    rage::cmVec4 poseOffset = {0.0f, root.y, 0.0f, 0.0f};
    if (hasRoot) {
        poseOffset.x = root.x - animationRoot.x;
        poseOffset.z = root.z - animationRoot.z;
    }
    AnimFrame_SetRootTranslation(&m_frame, 0, &poseOffset.x);

    // An idle creature is moved to where the animation has it.
    const float errorTaken =
        hostFrameTime_Take(ScaleToFrame(Settings().m_idleErrorTaken, hostFrameTime_PerConsolePicture(GetFrameTime())));
    if (errorTaken > 0.0f && m_action == kLocomotionIdle && input->m_isStopped) {
        const rage::cmVec4 taken = m_error * errorTaken;
        m_position = m_position + taken;
        m_error = m_error - taken;
        m_animationOffset = m_animationOffset - taken;
    }

    const rage::cmVec4 lastOffset = m_animationOffset;
    m_animationOffset = animationRoot - m_position;
    m_animationOffset.y = 0.0f;
    const rage::cmVec4 lastError = m_error;
    m_error = lastError + (m_animationOffset - lastOffset);
    m_error.y = 0.0f;
    m_catchUpHeading = 0.0f;
    const rage::cmVec4 newError = m_error;

    // Difference between the speed of the mover and that of the animation.
    float speedDifference = 0.0f;
    if (m_action == kLocomotionMove) {
        const float speed = Length(m_velocity);
        const float slowest = m_blender.m_state->GetMovementLimit(true, false);
        const float fastest = m_blender.m_state->GetMovementLimit(true, true);
        const float low = m_minMagnitude[m_mode];
        const float high = m_maxMagnitude[m_mode];
        speedDifference = (speed - slowest) / (fastest - slowest) -
                          __builtin_fmaf(high - low, m_blender.m_state->m_magnitude, low);
    }

    float catchUp = 0.0f;
    if (rage::cmDot3(m_error, m_error) > 0.0001f * 0.0001f) {
        float errorKept = Settings().m_actions[m_action].m_errorKept;
        if (errorKept < 0.0f) {
            Settings().GetCatchUpValues(kLocomotionAnyAction, 0, &errorKept, &errorKept);
        }
        errorKept = hostFrameTime_Keep(ScaleToFrame(errorKept, hostFrameTime_PerConsolePicture(GetFrameTime())));

        // What this frame has already taken away counts.
        const float lastLength = Length(lastError);
        const float length = Length(m_error);
        float kept = length * errorKept;
        if (lastLength > length) {
            const float missing = __builtin_fmaf(1.0f - errorKept, length, -(lastLength - length));
            kept = length - (missing >= 0.0f ? missing : 0.0f);
        }
        m_error = m_error * (kept / length);
        CatchUp(&catchUp);
    } else {
        m_animationOffset = m_animationOffset - m_error;
        m_error = {};
    }

    m_animationOffset = m_animationOffset - (m_error - newError);
    const rage::cmVec4 poseRoot = poseOffset + m_position + m_error;
    AnimFrame_SetRootTranslation(&m_frame, 0, &poseRoot.x);

    float minimum;
    float fall;
    float rise;
    float maximum;
    Settings().GetOffsetLimits(m_action, &minimum, &fall, &rise, &maximum);
    const float offset =
        Clamp(catchUp + speedDifference, __builtin_fmaf(fall, timeStep, m_magnitudeOffset),
              __builtin_fmaf(rise, timeStep, m_magnitudeOffset));
    m_magnitudeOffset = Clamp(offset, minimum, maximum);
}
