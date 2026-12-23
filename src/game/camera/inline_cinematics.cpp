/**
 * inline_cinematics.cpp — short scenes between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "inline_cinematics.hpp"

#include <cmath>
#include <cstring>

#include "match_camera.hpp"
#include "rage/misc/rage_cm_types.hpp"

extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr
extern void* g_pMatchConfig;                 // @ 0x8271A32C  ActiveCamera
extern "C" uint32_t g_phFrameIndex;          // @ 0x826065DC
extern "C" uint32_t g_grcDevicePtr;          // @ 0x8260637C  guest address

int32_t      phBoundCapsule_7D90_g(void* pActiveCamera);        // @ 0x821E7D90  the shot in the set of shots in use
void         PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0
float        pongCameraMgr_GetTuningFloat(const char* pName);   // @ 0x821734D0
uint32_t     pongCameraMgr_GetTuningInt(const char* pName);     // @ 0x82173548
uint8_t      pongCameraMgr_GetTuningBool(const char* pName);    // @ 0x821735C0
rage::cmVec4 pongCameraMgr_GetTuningVector(const char* pName);  // @ 0x82173638

namespace {

enum InlineMessage {
    kMessageCutIn = 0x481A,                  // the scene begins without a transition
    kMessageCutOut = 0x481B,
    kMessageTransitionInBegins = 0x481C,
    kMessageTransitionInEnds = 0x481D,
    kMessageTransitionOutBegins = 0x481E,
    kMessageTransitionOutEnds = 0x481F,
    kMessageEvent = 0x4820,
};

void Post(InlineMessage message) {
    PostGameMessage(message, 0x40, 0, nullptr);
}

/** The picture of this frame has nothing to do with the last one. */
void MarkFrameAsCut() {
    constexpr int kIsCutOffset = 0x91;
    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(g_grcDevicePtr))[g_phFrameIndex + kIsCutOffset] = 1;
}

float NotNegative(float value) {
    return -value >= 0.0f ? 0.0f : value;
}

/** Of a transition, whose start may also be given as its length. */
float GetTransitionTime(const char* pFromZeroName, const char* pStartName, const char* pStopName) {
    const bool isFromZero = pongCameraMgr_GetTuningBool(pFromZeroName) != 0;
    const float start = pongCameraMgr_GetTuningFloat(pStartName);
    const float stop = pongCameraMgr_GetTuningFloat(pStopName);
    return NotNegative(isFromZero ? start : stop - start);
}

}  // namespace

/** cameraTimewarp::GetSpeed @ 0x82172AE8 | size: 0x78 */
float cameraTimewarp::GetSpeed(float time) const {
    if (time < 0.0f) {
        return 0.0f;
    }
    for (int i = 0; i < kStepCount; i++) {
        const float duration = m_durations[i];
        if (duration <= 0.0f) {
            continue;
        }
        if (time < duration) {
            const Step& step = m_steps[i];
            return std::fma(time / duration, step.m_endSpeed - step.m_startSpeed, step.m_startSpeed);
        }
        time -= duration;
    }
    return 0.0f;
}

/** cameraTimewarp::GetDistance @ 0x82172B60 | size: 0xA8 */
float cameraTimewarp::GetDistance(float time) const {
    if (time < 0.0f) {
        return 0.0f;
    }
    float distance = 0.0f;
    for (int i = 0; i < kStepCount; i++) {
        float duration = m_durations[i];
        if (duration <= 0.0f) {
            continue;
        }
        const float start = m_steps[i].m_startSpeed;
        float end = m_steps[i].m_endSpeed;
        if (time < duration) {
            end = std::fma(end - start, time / duration, start);
            duration = time;
        }
        // A rectangle and a triangle.
        const float low = start - end >= 0.0f ? end : start;
        const float high = start - end >= 0.0f ? start : end;
        distance = std::fma((high - low) * duration, 0.5f, distance);
        distance = std::fma(low, duration, distance);
        time -= duration;
        if (time <= 0.0f) {
            break;
        }
    }
    return distance;
}

/** cameraTimewarp::GetEndTime @ 0x82172C08 | size: 0x90 */
float cameraTimewarp::GetEndTime(int step) const {
    float time = 0.0f;
    for (int i = 0; i <= step; i++) {
        time += m_durations[i];
    }
    return time;
}

/** inlineCinematicClock::Advance @ 0x82172C98 | size: 0x268 */
bool inlineCinematicClock::Advance(float timeStep, bool isHeld) {
    const float oldTime = m_time;
    const float newTime = oldTime + timeStep;
    const auto passes = [=](float time) { return oldTime <= time && newTime > time; };

    const float inBegin = m_timewarp.GetEndTime(kBefore);
    const float inEnd = m_timewarp.GetEndTime(kTransitionIn);
    if (m_timewarp.m_durations[kTransitionIn] > 0.0f) {
        if (passes(inBegin)) {
            Post(kMessageTransitionInBegins);
        }
        if (passes(inEnd)) {
            Post(kMessageTransitionInEnds);
        }
    } else if (oldTime <= inBegin && newTime > inEnd) {
        Post(kMessageCutIn);
        MarkFrameAsCut();
    }

    const float outBegin = m_timewarp.GetEndTime(kTransitionOut - 1);
    if (isHeld) {
        const float time = m_time + timeStep;
        m_time = outBegin - time >= 0.0f ? time : outBegin;
        return true;
    }
    const float outEnd = m_timewarp.GetEndTime(kTransitionOut);
    if (m_timewarp.m_durations[kTransitionOut] > 0.0f) {
        if (passes(outBegin)) {
            Post(kMessageTransitionOutBegins);
        }
        if (passes(outEnd)) {
            Post(kMessageTransitionOutEnds);
        }
    } else if (oldTime <= outBegin && newTime > outEnd) {
        Post(kMessageCutOut);
        MarkFrameAsCut();
    }

    if (m_eventShift != 0.0f && passes(-m_eventShift)) {
        Post(kMessageEvent);
    }

    const float end = m_timewarp.GetEndTime(kAfter);
    if (oldTime <= end && newTime >= end) {
        m_isFinished = true;
    }
    m_time = newTime;
    return newTime < end;
}

/** inlineCinematicClock::Load @ 0x82172F00 | size: 0x52C (was pongCameraMgr_2F00) */
bool inlineCinematicClock::Load(const inlineCinematicRequest* pRequest) {
    const int32_t shot = phBoundCapsule_7D90_g(g_pMatchConfig);
    static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->SelectTuning(
        shot, pRequest->m_type, pRequest->m_isNear, pRequest->m_isBack, pRequest->m_speed);

    cameraTimewarp::Step* const pSteps = m_timewarp.m_steps;
    pSteps[0].m_startSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpA");
    pSteps[0].m_endSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpB");
    pSteps[1].m_startSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpTransInStart");
    pSteps[1].m_endSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpTransInStop");
    pSteps[2].m_startSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpE");
    pSteps[2].m_endSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpF");
    pSteps[3].m_startSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpG");
    pSteps[3].m_endSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpH");
    pSteps[4].m_startSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpTransOutStart");
    pSteps[4].m_endSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpTransOutStop");
    pSteps[5].m_startSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpK");
    pSteps[5].m_endSpeed = pongCameraMgr_GetTuningFloat("IL_TimewarpL");

    float* const pDurations = m_timewarp.m_durations;
    pDurations[0] = NotNegative(pongCameraMgr_GetTuningFloat("IL_IntervalAB"));
    pDurations[2] = NotNegative(pongCameraMgr_GetTuningFloat("IL_IntervalEF"));
    pDurations[3] = NotNegative(pongCameraMgr_GetTuningFloat("IL_IntervalGH"));
    pDurations[5] = NotNegative(pongCameraMgr_GetTuningFloat("IL_IntervalKL"));
    pDurations[1] = GetTransitionTime("IL_TransInFromZero", "IL_TransInStart", "IL_TransInStop");
    pDurations[4] = GetTransitionTime("IL_TransOutFromZero", "IL_TransOutStart", "IL_TransOutStop");
    m_eventShift = pongCameraMgr_GetTuningFloat("IL_EventShift");
    std::memcpy(m_loadedDurations, pDurations, sizeof(m_loadedDurations));

    static constexpr const char* kLookAtNames[] = {
        "IL_LookAtA", "IL_LookAtB", "IL_LookAtC", "IL_LookAtD", "IL_LookAtE", "IL_LookAtF",
        "IL_LookAtG", "IL_LookAtH", "IL_LookAtI", "IL_LookAtJ", "IL_LookAtK", "IL_LookAtL",
    };
    for (int i = 0; i < 12; i++) {
        m_lookAtValues[i] = static_cast<float>(static_cast<int32_t>(pongCameraMgr_GetTuningInt(kLookAtNames[i])));
    }
    const rage::cmVec4 lookAt = pongCameraMgr_GetTuningVector("IL_LookAt");
    std::memcpy(m_lookAt, &lookAt, sizeof(m_lookAt));
    const rage::cmVec4 offset = pongCameraMgr_GetTuningVector("IL_LookAtOffset");
    std::memcpy(m_lookAtOffset, &offset, sizeof(m_lookAtOffset));
    m_hasTransitionIn = pongCameraMgr_GetTuningBool("IL_EnableTransIn");
    m_hasTransitionOut = pongCameraMgr_GetTuningBool("IL_EnableTransOut");
    m_isTVShotOfNearPlayer = pongCameraMgr_GetTuningBool("IL_TVShotNearPlayer");
    m_isTVShotOfFarPlayer = pongCameraMgr_GetTuningBool("IL_TVShotFarPlayer");
    const bool isEnabled = pongCameraMgr_GetTuningBool("IL_Enable");

    if (!m_hasTransitionIn) {
        RemoveStep(kTransitionIn);
    }
    if (!m_hasTransitionOut) {
        RemoveStep(kTransitionOut);
    }
    return isEnabled;
}

/** inlineCinematicClock::RemoveStep @ 0x82173430 | size: 0xA0 (was pongCameraMgr_3430_2h) */
void inlineCinematicClock::RemoveStep(int step) {
    float eventTime = -m_eventShift;
    float end = 0.0f;
    for (int i = 0; i <= step; i++) {
        const float start = end;
        end = start + m_timewarp.m_durations[i];
        if (end >= eventTime) {
            break;
        }
        if (i == step) {
            eventTime -= end <= eventTime ? end - start : eventTime - start;
        }
    }
    m_eventShift = -eventTime;
    m_timewarp.m_durations[step] = 0.0f;
    m_loadedDurations[step] = 0.0f;
}

/** pongInlineCinematics::IsRunning @ 0x8216EA00 | size: 0x78 */
bool pongInlineCinematics::IsRunning() const {
    const cameraTimewarp& timewarp = m_clock.m_timewarp;
    return m_clock.m_isActive && m_clock.m_time > timewarp.GetEndTime(0) && m_clock.m_time <= timewarp.GetEndTime(4);
}
