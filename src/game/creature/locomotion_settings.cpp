/**
 * locomotion_settings.cpp - tuning values of the locomotion of a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Tables are indexed by LocomotionAction, with kLocomotionAnyAction as the
 * entry that is used where one for an action is not set.
 */

#include "locomotion_controller.hpp"

/** LocomotionSpeedSettings::Clear @ 0x820E3A50 | size: 0xD0 */
void LocomotionSpeedSettings::Clear() {
    m_actions.Reset();
    m_transitions.Reset();
    m_leftStartPhases.Reset();
    m_rightStartPhases.Reset();
    m_blockedAngles.Reset();
}

/**
 * LocomotionSpeedSettings::GetTransitionTime @ 0x820DF220 | size: 0x6C
 *
 * Returns 0 when nothing is set, not even for (any, any).
 */
float LocomotionSpeedSettings::GetTransitionTime(int from, int to) const {
    float time = m_transitions[from][to].m_time;
    while (time < 0.0f) {
        if (to == kLocomotionAnyAction && from == kLocomotionAnyAction) {
            return 0.0f;
        }
        if (to == kLocomotionAnyAction) {
            from = kLocomotionAnyAction;
        }
        to = kLocomotionAnyAction;
        time = m_transitions[from][kLocomotionAnyAction].m_time;
    }
    return time;
}

/**
 * LocomotionSpeedSettings::GetPhaseWindow @ 0x820DF380 | size: 0xA0
 *
 * The outputs are left alone when nothing is set.
 */
void LocomotionSpeedSettings::GetPhaseWindow(int from, int to, bool isTarget, float* begin, float* center,
                                             float* end) const {
    const auto window = [&]() -> const LocomotionPhaseWindow& {
        const LocomotionTransition& transition = m_transitions[from][to];
        return isTarget ? transition.m_target : transition.m_source;
    };
    while (window().m_begin < 0.0f) {
        if (to == kLocomotionAnyAction) {
            if (from == kLocomotionAnyAction) {
                return;
            }
            from = kLocomotionAnyAction;
        }
        to = kLocomotionAnyAction;
    }
    *begin = window().m_begin;
    *center = window().m_center;
    *end = window().m_end;
}

/** LocomotionSpeedSettings::GetStartPhase @ 0x820DF290 | size: 0xEC */
float LocomotionSpeedSettings::GetStartPhase(bool isLeft, float magnitude) const {
    const atArray<float>& samples = isLeft ? m_leftStartPhases : m_rightStartPhases;
    if (samples.GetCount() > 1) {
        const float intervals = (float)(samples.GetCount() - 1);
        const float width = 1.0f / intervals;
        int index = (int)(magnitude * intervals);
        if (index >= samples.GetCount() - 2) {
            index = samples.GetCount() - 2;
        }
        const float t = (magnitude - (float)index * width) * intervals;
        const float raised = t >= 0.0f ? t : 0.0f;
        const float fraction = raised - 1.0f >= 0.0f ? 1.0f : raised;
        return (samples[index + 1] - samples[index]) * fraction + samples[index];
    }
    return samples.GetCount() > 0 ? samples[0] : 0.5f;
}

/**
 * LocomotionSpeedSettings::GetCatchUpValues @ 0x820DF420 | size: 0xC4
 *
 * If the values for any action are negative as well, the original never
 * returns; nor would this.
 */
void LocomotionSpeedSettings::GetCatchUpValues(int action, int kind, float* first, float* second) const {
    for (;;) {
        const LocomotionActionSettings& settings = m_actions[action];
        switch (kind) {
        case 0:
            *second = settings.m_errorKept;
            *first = settings.m_errorKept;
            break;
        case 2:
            *first = settings.m_catchUpDistance[0];
            *second = settings.m_catchUpDistance[1];
            break;
        case 1:
            *first = settings.m_unk0C[0];
            *second = settings.m_unk0C[1];
            break;
        case 3:
            *first = settings.m_catchUpAngle;
            *second = settings.m_catchUpTurn;
            break;
        default:
            break;
        }
        if (!(*first < 0.0f)) {
            return;
        }
        action = kLocomotionAnyAction;
    }
}

/** LocomotionSpeedSettings::GetCatchUpAmounts @ 0x820DF4E8 | size: 0x60. Without values the outputs are left alone. */
void LocomotionSpeedSettings::GetCatchUpAmounts(int action, float* slowDown, float* speedUp) const {
    while (m_actions[action].m_speedUpAmount < 0.0f) {
        if (action == kLocomotionAnyAction) {
            return;
        }
        action = kLocomotionAnyAction;
    }
    *slowDown = m_actions[action].m_slowDownAmount;
    *speedUp = m_actions[action].m_speedUpAmount;
}

/** LocomotionSpeedSettings::GetOffsetLimits @ 0x820DF548 | size: 0x80. Without values the outputs are left alone. */
void LocomotionSpeedSettings::GetOffsetLimits(int action, float* minimum, float* fall, float* rise,
                                              float* maximum) const {
    while (m_actions[action].m_maxOffset < 0.0f) {
        if (action == kLocomotionAnyAction) {
            return;
        }
        action = kLocomotionAnyAction;
    }
    const LocomotionActionSettings& settings = m_actions[action];
    *minimum = settings.m_minOffset;
    *fall = settings.m_offsetFall;
    *rise = settings.m_offsetRise;
    *maximum = settings.m_maxOffset;
}

/** LocomotionSpeedSettings::GetMoverSpeeds @ 0x820D3408 | size: 0x60. Without values the outputs are left alone. */
void LocomotionSpeedSettings::GetMoverSpeeds(int action, float* minSpeed, float* acceleration,
                                             float* maxSpeed) const {
    while (m_actions[action].m_moverAcceleration < 0.0f) {
        if (action == kLocomotionAnyAction) {
            return;
        }
        action = kLocomotionAnyAction;
    }
    const LocomotionActionSettings& settings = m_actions[action];
    *minSpeed = settings.m_minSpeed;
    *maxSpeed = settings.m_maxSpeed;
    *acceleration = settings.m_moverAcceleration;
}
