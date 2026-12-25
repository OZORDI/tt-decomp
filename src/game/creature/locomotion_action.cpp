/**
 * locomotion_action.cpp - changes from one locomotion action to another
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * UpdateAction is one function in the original; the parts for the single
 * actions are methods here. Each of them first turns the heading and changes
 * the magnitude of the state that plays, and then looks whether another action
 * should begin. The comparisons are written so that they do the same as the
 * original when a value is not a number.
 */

#include <cmath>

#include "locomotion_controller.hpp"
#include "rage/animation/anim_math.hpp"

namespace {

constexpr float kPi = 3.1415927410125732f;             // @ 0x82079B30
constexpr float kHalfPi = 1.5707963705062866f;         // @ 0x8202CFF0
constexpr float kQuarterPi = 0.7853981852531433f;      // @ 0x82079EF8
constexpr float kThreeQuarterPi = 2.356194496154785f;  // @ 0x82079EF4
constexpr float kDegreesToRadians = 0.01745329238474369f;  // @ 0x82079BAC

/** Limits value to [low, high]; the upper limit wins. */
float Clamp(float value, float low, float high) {
    const float raised = value - low >= 0.0f ? value : low;
    return raised - high >= 0.0f ? high : raised;
}

/** Moves the heading towards a target by at most `limit`. */
float TurnTowards(float heading, float target, float limit) {
    return Angle_Wrap(Clamp(Angle_Wrap(target - heading), -limit, limit) + heading);
}

LocomotionSide SideOf(float heading) {
    return std::fabs(heading) >= kHalfPi ? kLocomotionLeft : kLocomotionRight;
}

}  // namespace

/** Index of the state for every mode, side and action; -1 where there is none. @ 0x825C9BB0 */
extern const int32_t g_locomotionStateTable[2][2][kLocomotionActionCount];
const int32_t g_locomotionStateTable[2][2][kLocomotionActionCount] = {
    {   // serve; the names of the states begin with Serve
        {13, 14, 15, 16, 17, 18, -1, -1, -1, 19, 20},
        {13, 21, 22, 23, 24, 25, -1, -1, -1, 26, 27},
    },
    {   // rally
        {0, -1, -1, -1, 1, 2, 3, 4, 5, 6, -1},
        {0, -1, -1, -1, 7, 8, 9, 10, 11, 12, -1},
    },
};

// ---------------------------------------------------------------------------
// LocomotionBlender
// ---------------------------------------------------------------------------

/** LocomotionBlender::DestroyStates @ 0x820E3548 | size: 0xB8 */
void LocomotionBlender::DestroyStates() {
    for (int i = 0; i < m_states.GetCount(); i++) {
        delete m_states[i];
    }
    m_states.Reset();
}

/** LocomotionBlender::StartState @ 0x820E3600 | size: 0x154 */
void LocomotionBlender::StartState(int stateIndex, float duration, float heading, float fromHeading,
                                   float magnitude, float phase) {
    LocomotionState* const next = m_states[stateIndex];

    // If the state is still being blended out further down, end that first.
    for (LocomotionState* state = m_state; state != nullptr; state = state->m_blendFrom) {
        if (state->m_blendFrom == next) {
            state->m_blendFrom->Stop();
            state->m_blendTimeLeft = 0.0f;
            state->m_blendFrom = nullptr;
            break;
        }
    }

    if (next->m_fullMagnitude) {
        const float low = m_controller->m_minMagnitude[m_controller->m_mode];
        const float high = m_controller->m_maxMagnitude[m_controller->m_mode];
        magnitude = Clamp((high - low) * magnitude + m_controller->m_magnitudeOffset + low, 0.0f, 1.0f);
    }
    next->m_heading = heading;
    next->m_fromHeading = fromHeading;
    next->m_magnitude = magnitude;
    next->OnHeadingChanged();

    next->BlendFrom(m_state, duration, phase);
    m_stateTime = 0.0f;
    m_state = next;
    m_phase = next->GetProgress();
}

// ---------------------------------------------------------------------------
// LocomotionController: lookups
// ---------------------------------------------------------------------------

/** LocomotionController::GetStateIndex @ 0x820E6930 | size: 0x48 */
int LocomotionController::GetStateIndex(int action, int side, int mode) const {
    if (mode < 0) {
        mode = m_mode;
    }
    if (side < 0) {
        side = m_side;
    }
    if (action < 0) {
        action = m_action;
    }
    return g_locomotionStateTable[mode][side][action];
}

/** LocomotionController::SteerHeading @ 0x820E71D0 | size: 0xC4 */
float LocomotionController::SteerHeading(float angle) {
    const float heading = SteerAlongEdge(angle);
    const LocomotionSpeedSettings& settings = Settings();
    for (int i = 0; i < settings.m_blockedAngles.GetCount(); i++) {
        const float begin = settings.m_blockedAngles[i].m_begin * kDegreesToRadians;
        const float end = settings.m_blockedAngles[i].m_end * kDegreesToRadians;
        if (heading > begin && heading < end) {
            return heading < (begin + end) * 0.5f ? begin : end;
        }
    }
    return heading;
}

/**
 * LocomotionController::FindTransition @ 0x820E69B8 | size: 0x1B4
 *
 * The last test is meant for a window that was stepped over. It never
 * succeeds, because begin has been moved below phase by then.
 */
bool LocomotionController::FindTransition(int from, int to, float phase, float lastPhase, float* place) const {
    float begin;
    float center;
    float end;
    Settings().GetPhaseWindow(from, to, false, &begin, &center, &end);

    if (end < begin) {
        if (phase < begin) {
            begin -= 1.0f;
        } else {
            end += 1.0f;
        }
    }

    if (phase >= begin && phase <= end) {
        if (center < begin) {
            center += 1.0f;
        } else if (center > end) {
            center -= 1.0f;
        }
        if (phase < center && begin != center) {
            *place = Clamp((phase - begin) / (center - begin), 0.0f, 1.0f) * 0.5f;
            return true;
        }
        if (end != center) {
            *place = (Clamp((phase - center) / (end - center), 0.0f, 1.0f) + 1.0f) * 0.5f;
            return true;
        }
    }

    if (lastPhase >= 0.0f) {
        if (phase < lastPhase) {
            lastPhase -= 1.0f;
        }
        if (begin > phase) {
            begin -= 1.0f;
        }
        if (lastPhase >= begin && phase < begin) {
            *place = 1.0f;
            return true;
        }
    }
    return false;
}

/** LocomotionController::GetTransitionPhase @ 0x820E6B70 | size: 0xC4 */
float LocomotionController::GetTransitionPhase(int from, int to, float place) const {
    float begin;
    float center;
    float end;
    Settings().GetPhaseWindow(from, to, true, &begin, &center, &end);

    float phase;
    if (place < 0.5f) {
        if (begin > center) {
            begin -= 1.0f;
        }
        phase = (center - begin) * place * 2.0f + begin;
    } else {
        if (center > end) {
            center -= 1.0f;
        }
        phase = (end - center) * (place - 0.5f) * 2.0f + center;
    }
    return phase < 0.0f ? phase + 1.0f : phase;
}

// ---------------------------------------------------------------------------
// LocomotionController::UpdateAction
// ---------------------------------------------------------------------------

/** What the parts of UpdateAction have in common. */
struct LocomotionController::ActionUpdate {
    const LocomotionInput& input;
    LocomotionState*       state;     // the state that played when the update began
    float                  timeStep;
    float                  maxTurn;   // largest change of the heading in this step
    float                  speedUp;   // largest changes of the magnitude in a second
    float                  slowDown;

    /** The magnitude of the state, moved towards a target. */
    float ApproachMagnitude(float target) const {
        return Clamp(target, __builtin_fmaf(-slowDown, timeStep, state->m_magnitude),
                     __builtin_fmaf(speedUp, timeStep, state->m_magnitude));
    }
    bool HasTimeLeft(float time) const { return !(state->GetTimeRemaining() <= time); }
    /** True if a direction is more than a quarter turn away from the input. */
    bool IsFarFromInput(float heading) const {
        return std::fabs(Angle_Wrap(input.m_heading - heading)) > kHalfPi;
    }
};

/** False when serving: then every new direction needs a stop. */
bool LocomotionController::CanChange() const {
    return g_locomotionStateTable[m_mode][m_side][kLocomotionChange] >= 0;
}

/** Starts the state for the action that has just been set. */
void LocomotionController::StartAction(float duration, float heading, float fromHeading, float magnitude,
                                       float phase) {
    m_blender.StartState(g_locomotionStateTable[m_mode][m_side][m_action], duration, heading, fromHeading,
                         magnitude, phase);
}

/** LocomotionController::UpdateAction @ 0x820E45A0 | size: 0x189C */
void LocomotionController::UpdateAction(float timeStep, const LocomotionInput* input) {
    const LocomotionSpeedSettings& settings = Settings();
    const atArray<float>& own = settings.m_actions[m_action].m_rates;
    const atArray<float>& any = settings.m_actions[kLocomotionAnyAction].m_rates;

    const float turn = (own[kLocomotionTurn] >= 0.0f ? own[kLocomotionTurn] : any[kLocomotionTurn]) * kDegreesToRadians;
    const float speedUp = own[kLocomotionSpeedUp] >= 0.0f ? own[kLocomotionSpeedUp] : any[kLocomotionSpeedUp];
    const float slowDown = own[kLocomotionSlowDown] >= 0.0f ? own[kLocomotionSlowDown] : any[kLocomotionSlowDown];
    const ActionUpdate update = {*input, m_blender.m_state, timeStep, turn * timeStep, speedUp, slowDown};

    // The original does not use the result of this call.
    float begin;
    float center;
    float end;
    settings.GetPhaseWindow(m_action, kLocomotionAnyAction, false, &begin, &center, &end);

    switch (m_action) {
    case kLocomotionIdle:
        UpdateIdle(update);
        break;
    case kLocomotionIdleEnter:
        UpdateIdleEnter(update);
        break;
    case kLocomotionIdleExit:
        UpdateIdleExit(update);
        break;
    case kLocomotionIdleInner:
        UpdateIdleInner(update);
        break;
    case kLocomotionStart:
        UpdateStart(update);
        break;
    case kLocomotionMove:
        UpdateMove(update);
        break;
    case kLocomotionChange:
    case kLocomotionChangeFlip:
    case kLocomotionChangeFlipWrong:
        UpdateChange(update);
        break;
    case kLocomotionStop:
    case kLocomotionStopWrong:
        UpdateStop(update);
        break;
    default:
        break;
    }
}

void LocomotionController::UpdateIdle(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    if (!input.m_isStopped && !input.m_wantsInnerIdle) {
        const float heading = SteerHeading(input.m_heading);
        const float magnitude = LimitWeightNearEdge(input.m_magnitude, heading);
        if (!(magnitude > 0.0f)) {
            return;
        }
        const float time = Settings().GetTransitionTime(m_action, kLocomotionStart);
        m_action = kLocomotionStart;
        m_side = SideOf(heading);
        StartAction(time, heading, 0.0f, Settings().m_startsAtMagnitude ? magnitude : 0.0f, 0.0f);
        return;
    }

    if (g_locomotionStateTable[m_mode][m_side][kLocomotionIdleEnter] < 0 || !input.m_wantsInnerIdle) {
        return;
    }
    const float time = Settings().GetTransitionTime(kLocomotionIdle, kLocomotionIdleEnter);
    m_action = kLocomotionIdleEnter;
    m_side = GetIdleSide();
    StartAction(time, 0.0f, 0.0f, 0.0f, 0.0f);
}

void LocomotionController::UpdateIdleEnter(const ActionUpdate& update) {
    const float time = Settings().GetTransitionTime(kLocomotionIdleEnter, kLocomotionIdleInner);
    if (update.HasTimeLeft(time)) {
        return;
    }
    m_action = kLocomotionIdleInner;
    StartAction(time, 0.0f, 0.0f, 0.0f, 0.0f);
}

void LocomotionController::UpdateIdleExit(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    const float inputHeading = SteerHeading(input.m_heading);
    const float heading = input.m_isStopped ? m_blender.m_state->m_heading : inputHeading;
    const int next =
        LimitWeightNearEdge(input.m_magnitude, heading) > 0.0f ? kLocomotionStart : kLocomotionIdle;

    const float time = Settings().GetTransitionTime(m_action, next);
    if (update.HasTimeLeft(time)) {
        return;
    }
    m_action = next;
    m_side = SideOf(heading);
    StartAction(time, heading, 0.0f, 0.0f, 0.0f);
}

/** Without input the inner idle animation begins again when there is none to leave it with. */
void LocomotionController::UpdateIdleInner(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    if (input.m_wantsInnerIdle) {
        return;
    }
    const float heading = SteerHeading(input.m_heading);
    if (g_locomotionStateTable[m_mode][m_side][kLocomotionIdleExit] >= 0) {
        m_action = kLocomotionIdleExit;
    } else if (!input.m_isStopped && LimitWeightNearEdge(input.m_magnitude, heading) != 0.0f) {
        m_action = kLocomotionStart;
        m_side = SideOf(heading);
    }
    StartAction(Settings().GetTransitionTime(kLocomotionIdleInner, m_action), heading, 0.0f, 0.0f, 0.0f);
}

void LocomotionController::UpdateStart(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    LocomotionState* const state = update.state;

    state->m_magnitude =
        update.ApproachMagnitude(LimitWeightNearEdge(input.m_magnitude, state->m_heading));
    state->OnHeadingChanged();

    if (!input.m_isStopped) {
        const float target = SteerHeading(input.m_heading);
        float heading = TurnTowards(state->m_heading, target, update.maxTurn);
        // The second test includes the first.
        if ((!CanChange() && update.IsFarFromInput(heading)) || update.IsFarFromInput(heading)) {
            heading = state->m_heading;
        }

        // A start cannot leave the side it was made for.
        if (m_side == kLocomotionRight) {
            heading = Clamp(heading, -kHalfPi, kHalfPi);
        } else if (heading < 0.0f) {
            heading = Clamp(heading, -kPi, -kHalfPi);
        } else {
            heading = Clamp(heading, kHalfPi, kPi);
        }
        state->m_heading = heading;
        state->OnHeadingChanged();

        // Begins again to the other side. The angle is in radians, so 45 is never
        // reached: 45 degrees were probably meant (@ 0x825C2AB4).
        constexpr float kMinRestartAngle = 45.0f;
        const LocomotionSide side = SideOf(target);
        if (side != m_side && input.m_magnitude > 0.5f &&
            std::fabs(Angle_Wrap(target - state->m_heading)) > kMinRestartAngle) {
            // Not while one start is blended with another. 23, the serve start to
            // the right, is missing in the original.
            const LocomotionState* const blendFrom = m_blender.m_state->m_blendFrom;
            const bool isRestarting = blendFrom != nullptr && (blendFrom->m_index == 1 || blendFrom->m_index == 7 ||
                                                               blendFrom->m_index == 17);
            if (!isRestarting) {
                const float lastPhase = m_blender.m_phase;
                float place;
                if (FindTransition(m_action, kLocomotionStart, m_blender.m_state->GetProgress(), lastPhase,
                                   &place)) {
                    const float time = Settings().GetTransitionTime(m_action, kLocomotionStart);
                    m_side = side;
                    m_action = kLocomotionStart;
                    StartAction(time, target, 0.0f, 0.0f, 0.0f);
                }
            }
        }
    }

    if (m_blender.m_state->m_blendFrom != nullptr) {
        return;
    }
    const int next = input.m_isStopped ? kLocomotionStop : kLocomotionMove;
    const float time = Settings().GetTransitionTime(m_action, next);
    if (update.HasTimeLeft(time)) {
        return;
    }
    m_action = next;
    StartAction(time, state->m_heading, 0.0f, state->m_magnitude, 0.0f);
}

void LocomotionController::UpdateMove(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    LocomotionState* const state = update.state;

    if (!input.m_isStopped) {
        float heading = TurnTowards(state->m_heading, SteerHeading(input.m_heading), update.maxTurn);
        float magnitude = input.m_magnitude;
        // The second test includes the first.
        if ((!CanChange() && update.IsFarFromInput(heading)) || update.IsFarFromInput(heading)) {
            if (!CanChange()) {
                magnitude = 0.0f;
            }
            heading = state->m_heading;
        }

        magnitude = update.ApproachMagnitude(LimitWeightNearEdge(magnitude, heading));
        state->m_heading = heading;
        state->m_magnitude = magnitude;
        state->OnHeadingChanged();

        const LocomotionSide side = SideOf(heading);
        if (m_blender.m_state->m_blendFrom == nullptr && m_side != side) {
            const float time = Settings().GetTransitionTime(m_action, m_action);
            m_side = side;
            float phase = Settings().GetStartPhase(heading < 0.0f, magnitude);
            if (side == kLocomotionLeft) {
                phase = 1.0f - phase;
            }
            StartAction(time, heading, state->m_fromHeading, magnitude, -phase);
        }
    } else {
        state->m_magnitude = update.ApproachMagnitude(input.m_magnitude);
        state->OnHeadingChanged();
    }

    bool isStopping = input.m_isStopped || LimitWeightNearEdge(input.m_magnitude, state->m_heading) <= 0.0f;
    bool isChanging = false;
    if (input.m_magnitude > 0.0f && std::fabs(Angle_Wrap(input.m_heading - state->m_heading)) > kQuarterPi) {
        if (LimitWeightNearEdge(input.m_magnitude, input.m_heading) <= 0.0f ||
            (!CanChange() && update.IsFarFromInput(state->m_heading))) {
            isStopping = true;
        } else if (CanChange()) {
            isChanging = true;
        }
    }

    if (isChanging) {
        const LocomotionSide side = SideOf(input.m_heading);
        const int change = m_side == side ? kLocomotionChange : kLocomotionChangeFlip;
        const float size = std::fabs(input.m_heading);
        const float lastPhase = m_blender.m_phase;
        float place;
        int next = -1;
        if (FindTransition(m_action, change, m_blender.m_state->GetProgress(), lastPhase, &place)) {
            next = change;
        } else if (change == kLocomotionChangeFlip) {
            const int wrong = g_locomotionStateTable[m_mode][m_side][kLocomotionChangeFlipWrong];
            if (wrong >= 0 && m_blender.m_states[wrong] != nullptr &&
                (size <= kQuarterPi || size > kThreeQuarterPi) &&
                FindTransition(m_action, kLocomotionChangeFlipWrong, m_blender.m_state->GetProgress(), lastPhase,
                               &place)) {
                next = kLocomotionChangeFlipWrong;
            }
        }
        if (next >= 0) {
            const float phase = GetTransitionPhase(m_action, next, place);
            const float time = Settings().GetTransitionTime(m_action, next);
            m_side = side;
            m_action = next;
            StartAction(time, input.m_heading, state->m_heading, state->m_magnitude, phase);
        }
    }

    if (!isStopping || m_blender.m_state->m_blendFrom != nullptr) {
        return;
    }
    const float lastPhase = m_blender.m_phase;
    float place = -1.0f;
    int next = kLocomotionStop;
    if (!FindTransition(m_action, kLocomotionStop, m_blender.m_state->GetProgress(), lastPhase, &place) &&
        g_locomotionStateTable[m_mode][m_side][kLocomotionStopWrong] >= 0) {
        next = kLocomotionStopWrong;
        FindTransition(m_action, kLocomotionStopWrong, m_blender.m_state->GetProgress(), m_blender.m_phase, &place);
    }
    if (!(place >= 0.0f)) {
        return;
    }
    const float time = Settings().GetTransitionTime(m_action, next);
    const float phase = GetTransitionPhase(m_action, next, place);
    m_action = next;
    StartAction(time, state->m_heading, 0.0f, state->m_magnitude, phase);
}

void LocomotionController::UpdateChange(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    LocomotionState* const state = update.state;

    const float magnitude =
        update.ApproachMagnitude(LimitWeightNearEdge(input.m_magnitude, state->m_heading));
    state->m_magnitude = magnitude;
    state->OnHeadingChanged();

    const float target = SteerHeading(input.m_heading);
    float heading = TurnTowards(state->m_heading, target, update.maxTurn);
    const LocomotionSide side = SideOf(target);

    const float progress = state->GetProgress();
    const float lastPhase = m_blender.m_phase;
    const bool isMoving = !input.m_isStopped && !(magnitude <= 0.0f);
    float place;
    if (isMoving) {
        if (side != m_side && m_action != kLocomotionChangeFlipWrong) {
            const int next = m_action == kLocomotionChange ? kLocomotionChangeFlip : kLocomotionChange;
            if (FindTransition(m_action, next, progress, lastPhase, &place)) {
                const float time = Settings().GetTransitionTime(m_action, next);
                const float phase = GetTransitionPhase(m_action, next, place);
                m_side = side;
                m_action = next;
                StartAction(time, target, state->m_fromHeading, state->m_magnitude, phase);
            }
        }
    } else if (FindTransition(m_action, kLocomotionStop, progress, lastPhase, &place)) {
        const float time = Settings().GetTransitionTime(m_action, kLocomotionStop);
        const float phase = GetTransitionPhase(m_action, kLocomotionStop, place);
        m_side = side;
        m_action = kLocomotionStop;
        StartAction(time, target, state->m_heading, state->m_magnitude, phase);
    }

    if (!input.m_isStopped) {
        if (update.IsFarFromInput(heading)) {
            heading = m_blender.m_state->m_heading;
        }
        // Keeps the heading on the side of the animation.
        const float limit = m_action == kLocomotionChangeFlipWrong ? kQuarterPi : kHalfPi;
        if (m_side == kLocomotionRight) {
            heading = Clamp(heading, -limit, limit);
        } else {
            const float size = std::fabs(heading);
            const float smallest = kPi - limit;
            heading = (heading >= 0.0f ? 1.0f : -1.0f) * (size - smallest >= 0.0f ? size : smallest);
        }
        m_blender.m_state->m_heading = heading;
        m_blender.m_state->OnHeadingChanged();
    }

    LocomotionState* const current = m_blender.m_state;
    if (current->m_blendFrom != nullptr) {
        return;
    }

    // The two tests of the angle leave out nothing.
    if (!input.m_isStopped && m_action == kLocomotionChangeFlipWrong && m_side != side &&
        (std::fabs(target) <= kThreeQuarterPi || std::fabs(target) >= kQuarterPi)) {
        const float time = Settings().GetTransitionTime(kLocomotionChangeFlipWrong, kLocomotionChangeFlipWrong);
        if (!(current->GetTimeRemaining() <= time)) {
            return;
        }
        m_side = side;
        m_action = kLocomotionChangeFlipWrong;
        StartAction(-1.0f, target, state->m_heading, state->m_magnitude, 0.0f);
        return;
    }

    const int next = isMoving ? kLocomotionMove : kLocomotionStop;
    const float time = Settings().GetTransitionTime(m_action, next);
    if (!(current->GetTimeRemaining() <= time)) {
        return;
    }
    m_action = next;
    StartAction(-1.0f, state->m_heading, 0.0f, state->m_magnitude, 0.0f);
}

void LocomotionController::UpdateStop(const ActionUpdate& update) {
    const LocomotionInput& input = update.input;
    LocomotionState* const state = update.state;

    float wanted = input.m_magnitude;
    if (!input.m_isStopped && !CanChange() && update.IsFarFromInput(state->m_heading)) {
        wanted = 0.0f;
    }
    wanted = LimitWeightNearEdge(wanted, state->m_heading);
    const float magnitude = update.ApproachMagnitude(wanted);
    state->m_magnitude = magnitude;
    state->OnHeadingChanged();

    if (!input.m_isStopped && magnitude > 0.0f && wanted > 0.0f && CanChange()) {
        const LocomotionSide side = SideOf(input.m_heading);
        const int change = m_side == side ? kLocomotionChange : kLocomotionChangeFlip;
        const float size = std::fabs(input.m_heading);
        const float progress = state->GetProgress();
        const float lastPhase = m_blender.m_phase;
        float place;
        int next = -1;
        if (FindTransition(m_action, change, progress, lastPhase, &place)) {
            next = change;
        } else if (change == kLocomotionChangeFlip) {
            const int wrong = g_locomotionStateTable[m_mode][m_side][kLocomotionChangeFlipWrong];
            if (wrong >= 0 && m_blender.m_states[wrong] != nullptr &&
                FindTransition(m_action, kLocomotionChangeFlipWrong, progress, lastPhase, &place) &&
                (size <= kQuarterPi || size > kThreeQuarterPi)) {
                next = kLocomotionChangeFlipWrong;
            }
        }
        if (next >= 0) {
            const float time = Settings().GetTransitionTime(m_action, next);
            const float phase = GetTransitionPhase(m_action, next, place);
            m_side = side;
            m_action = next;
            StartAction(time, input.m_heading, state->m_heading, state->m_magnitude, phase);
        }
    }

    if (m_blender.m_state->m_blendFrom != nullptr) {
        return;
    }
    const float heading = SteerHeading(input.m_heading);
    const float startMagnitude = LimitWeightNearEdge(input.m_magnitude, heading);
    if (!input.m_isStopped && !(startMagnitude <= 0.0f)) {
        const float time = Settings().GetTransitionTime(m_action, kLocomotionStart);
        if (update.HasTimeLeft(time)) {
            return;
        }
        m_action = kLocomotionStart;
        m_side = SideOf(heading);
        StartAction(-1.0f, heading, 0.0f, Settings().m_startsAtMagnitude ? startMagnitude : 0.0f, 0.0f);
        return;
    }

    const float time = Settings().GetTransitionTime(m_action, kLocomotionIdle);
    if (update.HasTimeLeft(time)) {
        return;
    }
    m_action = kLocomotionIdle;
    StartAction(-1.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}
