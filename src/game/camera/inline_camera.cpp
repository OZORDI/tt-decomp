/**
 * inline_camera.cpp — the camera of a short scene between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "inline_camera.hpp"

#include <cmath>

#include "../ball/pong_ball.hpp"
#include "../creature/pong_creature.hpp"
#include "../creature/pong_creature_inst.hpp"
#include "../match/match_timing.hpp"
#include "../match/pong_message_ids.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/pong_motion_blur.hpp"
#include "inline_camera_internal.hpp"
#include "inline_cinematics.hpp"
#include "rage/math/refined_estimate.hpp"
#include "graphics/draw_frames.h"
#include "game/match/event_targets.hpp"
#include "game/network/pong_net_events.hpp"
#include "rage/time_manager.hpp"
#include "platform/host_vector.hpp"

using namespace inlineCinematicParts;


float        pongCameraMgr_GetTuningFloat(const char* pName);   // @ 0x821734D0
uint32_t     pongCameraMgr_GetTuningInt(const char* pName);     // @ 0x82173548
uint8_t      pongCameraMgr_GetTuningBool(const char* pName);    // @ 0x821735C0
rage::cmVec4 pongCameraMgr_GetTuningVector(const char* pName);  // @ 0x82173638

namespace {

void Post(int message) {
    PostGameMessage(message, kEventSendNow, 0, nullptr);
}

/** The picture of this frame has nothing to do with the last one. */
void MarkFrameAsCut() {
    g_pMotionBlur->m_isCut[g_phFrameIndex] = true;
}

void SetMatchSpeed(float speed) {
    pongMatchTiming::SpeedRequest& request = g_pongMatchTiming->m_requests[1];
    request.m_speed = speed;
    request.m_priority = 0;
    request.m_flags |= pongMatchTiming::SpeedRequest::kIsTimeWarp;
}

/** The messages that tell the game that a scene of a type begins; the next number tells that it ends. */
constexpr int kStartMessages[] = {
    msgInline::kEnterFocusShot, msgInline::kEnterLunge,   msgInline::kEnterMiniEmote, msgInline::kEnterMissFar,
    msgInline::kEnterMiss,      msgInline::kEnterNetGlance, msgInline::kEnterNetStop, msgInline::kEnterNetStop,
    msgInline::kEnterOut,       msgInline::kEnterOut,     msgInline::kEnterServe,     msgInline::kEnterServeReady,
    msgInline::kEnterTableEdge, msgInline::kEnterTableEdge,
};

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
            Post(msgInline::kEnvelopeTransitionInStart);
        }
        if (passes(inEnd)) {
            Post(msgInline::kEnvelopeTransitionInStop);
        }
    } else if (oldTime <= inBegin && newTime > inEnd) {
        Post(msgInline::kEnvelopeCutIn);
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
            Post(msgInline::kEnvelopeTransitionOutStart);
        }
        if (passes(outEnd)) {
            Post(msgInline::kEnvelopeTransitionOutStop);
        }
    } else if (oldTime <= outBegin && newTime > outEnd) {
        Post(msgInline::kEnvelopeCutOut);
        MarkFrameAsCut();
    }

    if (m_eventShift != 0.0f && passes(-m_eventShift)) {
        Post(msgInline::kEnvelopeEvent);
    }

    const float end = m_timewarp.GetEndTime(kAfter);
    if (oldTime <= end && newTime >= end) {
        m_isFinished = true;
    }
    m_time = newTime;
    return newTime < end;
}

/** inlineCinematicClock::Load @ 0x82172F00 | size: 0x52C */
bool inlineCinematicClock::Load(const inlineCinematicRequest* pRequest) {
    const int32_t shot = ActiveCamera_GetShot(g_pActiveCamera);
    GetMatchCamera()->SelectTuning(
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
    for (int i = 0; i < cameraTimewarp::kStepCount; i++) {
        m_lookAtTargets.m_durations[i] = pDurations[i];
    }

    static constexpr const char* kLookAtNames[cameraTimewarp::kStepCount][2] = {
        {"IL_LookAtA", "IL_LookAtB"}, {"IL_LookAtC", "IL_LookAtD"}, {"IL_LookAtE", "IL_LookAtF"},
        {"IL_LookAtG", "IL_LookAtH"}, {"IL_LookAtI", "IL_LookAtJ"}, {"IL_LookAtK", "IL_LookAtL"},
    };
    const auto getTarget = [](const char* pName) {
        return static_cast<float>(static_cast<int32_t>(pongCameraMgr_GetTuningInt(pName)));
    };
    for (int i = 0; i < cameraTimewarp::kStepCount; i++) {
        m_lookAtTargets.m_steps[i].m_startSpeed = getTarget(kLookAtNames[i][0]);
        m_lookAtTargets.m_steps[i].m_endSpeed = getTarget(kLookAtNames[i][1]);
    }
    m_lookAtPosition = pongCameraMgr_GetTuningVector("IL_LookAt");
    m_lookAtOffset = pongCameraMgr_GetTuningVector("IL_LookAtOffset");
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

/** inlineCinematicClock::GetLookAt @ 0x821736C8 | size: 0x108 */
float inlineCinematicClock::GetLookAt(float time, int32_t* pFrom, int32_t* pTo) const {
    *pFrom = -1;
    *pTo = -1;
    float endTime = 0.0f;
    float fromTime = 0.0f;
    bool isPast = false;
    for (int i = 0; i < 2 * cameraTimewarp::kStepCount; i++) {
        const cameraTimewarp::Step& step = m_lookAtTargets.m_steps[i / 2];
        const bool isStart = i % 2 == 0;
        const float value = isStart ? step.m_startSpeed : step.m_endSpeed;
        const int32_t target = static_cast<int32_t>(value < 0.0f ? value - 0.5f : value + 0.5f);
        if (target >= 0) {
            if (isPast) {
                *pTo = target;
                const float length = endTime - fromTime;
                const float elapsed = time - fromTime;
                return length > 0.0f && elapsed > 0.0f ? elapsed / length : 0.0f;
            }
            fromTime = endTime;
            *pFrom = target;
        }
        if (isStart) {
            endTime += m_lookAtTargets.m_durations[i / 2];
            if (endTime >= time) {
                isPast = true;
            }
        }
    }
    *pTo = -1;
    *pFrom = -1;
    return 0.0f;
}

/** inlineCinematicClock::RemoveStep @ 0x82173430 | size: 0xA0 */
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
    m_lookAtTargets.m_durations[step] = 0.0f;
}

// ── positionAverager ────────────────────────────────────────────────────────

/** positionAverager::Add @ 0x82174858 | size: 0xC0 */
void positionAverager::Add(const cmVec4& position) {
    if (m_count < kSampleCount) {
        m_count++;
    } else {
        if (m_next == kSampleCount) {
            m_next = 0;
        }
        m_sum = m_sum - m_samples[m_next];
    }
    m_samples[m_next] = position;
    m_sum = m_sum + position;
    m_next++;
}

/** positionAverager::Get @ 0x82174918 | size: 0x70 */
cmVec4 positionAverager::Get() const {
    if (m_count <= 0) {
        return {};
    }
    const float count = static_cast<float>(m_count);
    const float scale = rage::RefinedReciprocal(count);
    return {m_sum.x * scale, m_sum.y * scale, m_sum.z * scale, m_sum.w * rage::RefinedReciprocalFourthLane(count)};
}

void positionAverager::Clear() {
    m_count = 0;
    m_next = 0;
    m_sum = cmVec4();
    for (cmVec4& sample : m_samples) {
        sample = cmVec4();
    }
}

/** inlineCinematicClock::operator= @ 0x82168E80 | size: 0xB8 */
inlineCinematicClock& inlineCinematicClock::operator=(const inlineCinematicClock& other) {
    m_time = other.m_time;
    m_isActive = other.m_isActive;
    m_isFinished = other.m_isFinished;
    m_eventShift = other.m_eventShift;
    m_timewarp = other.m_timewarp;
    m_lookAtTargets = other.m_lookAtTargets;
    m_hasTransitionIn = other.m_hasTransitionIn;
    m_hasTransitionOut = other.m_hasTransitionOut;
    m_lookAtPosition = other.m_lookAtPosition;
    m_lookAtOffset = other.m_lookAtOffset;
    m_isTVShotOfNearPlayer = other.m_isTVShotOfNearPlayer;
    m_isTVShotOfFarPlayer = other.m_isTVShotOfFarPlayer;
    m_hasBegun = other.m_hasBegun;
    return *this;
}

// ── inlineCameraMgr ─────────────────────────────────────────────────────────

/** inlineCameraMgr::Reset @ 0x821690B0 | size: 0x16C */
void inlineCameraMgr::Reset() {
    // The rest of the clock keeps its values.
    m_clock.m_time = 0.0f;
    m_clock.m_eventShift = 0.0f;
    m_clock.m_isActive = false;
    m_clock.m_isFinished = false;
    m_clock.m_hasTransitionIn = false;
    m_clock.m_hasTransitionOut = false;
    m_clock.m_isTVShotOfNearPlayer = false;
    m_clock.m_isTVShotOfFarPlayer = false;
    m_clock.m_hasBegun = false;
    m_request.Reset();
    m_beginTime = 0.0f;
    m_isDone = false;
    m_isAtPlayer = false;
    m_player = 0;
    m_isAtPosition = false;
    m_position = cmVec4();
    m_height = 0.0f;
    m_lastTime = 0.0f;
    m_playerPositions.Clear();
    m_paddlePositions.Clear();
    m_ballPositions.Clear();
    m_isStartSent = false;
    m_isAfterPoint = false;
    m_isAnytime = false;
}

/** inlineCameraMgr::Stop @ 0x821737D0 | size: 0x128 */
bool inlineCameraMgr::Stop() {
    bool hadScene = false;
    m_isDone = true;
    if (m_clock.m_isActive) {
        hadScene = true;
        if (!m_clock.m_isFinished) {
            Post(msgInline::kEnvelopeAborted);
        }
        m_clock.m_time = 0.0f;
        m_clock.m_isActive = false;
        Post(msgInline::kEnvelopeStop);
        m_clock.m_hasBegun = false;
    }
    if (HasScene()) {
        hadScene = true;
        SendStopMessage();
        m_request.Reset();
    }
    SetMatchSpeed(1.0f);
    return hadScene;
}

/** inlineCameraMgr::GetPosition @ 0x821738F8 | size: 0xB0 */
cmVec4 inlineCameraMgr::GetPosition() const {
    cmVec4 position;
    position.x = position.y = position.z = 0.0f;
    if (m_isAtPlayer) {
        const pongCreature* const pCreature = GetPlayer(m_player)->m_creature;
#if TT_PLATFORM_XBOX360     // hostVector_As would change the console's code
        position = reinterpret_cast<const cmVec4&>(pCreature->m_instance->m_matrix.row[3]);
#else
        position = hostVector_As<cmVec4>(pCreature->m_instance->m_matrix.row[3]);
#endif
        position.y = NotNegative(position.y);
    } else if (m_isAtPosition) {
        position = m_position;
    }
    position.y += m_height;
    return position;
}

/** inlineCameraMgr::SendLookAtPosition @ 0x821739A8 | size: 0x344 */
void inlineCameraMgr::SendLookAtPosition(const cmVec4& position) {
    m_playerPositions.Add(GetPlayerPosition(m_player));
    m_paddlePositions.Add(GetPaddlePosition(m_player));
    m_ballPositions.Add(hostVector_As<cmVec4>((*g_gameBallStatePtr)->Position()));
    const cmVec4 player = m_playerPositions.Get();
    const cmVec4 paddle = m_paddlePositions.Get();
    const cmVec4 ball = m_ballPositions.Get();

    CMtoCSAdapter* const pMatchCamera = GetMatchCamera();
    cmVec4 offset = m_clock.m_lookAtPosition + m_clock.m_lookAtOffset;
    if (!pMatchCamera->m_isCameraPosZ) {
        offset.x = -offset.x;
        offset.z = -offset.z;
    }
    if (m_request.m_isFlipped) {
        offset.x = -offset.x;
    }

    const cmVec4 playerAndPaddle = (player + paddle) * 0.5f;
    const cmVec4 paddleAndBall = (paddle + ball) * 0.5f;
    const cmVec4 ballAndPlayer = (ball + player) * 0.5f;
    const cmVec4 targets[] = {
        offset + position,
        player,
        playerAndPaddle,
        paddle,
        paddleAndBall,
        ball,
        ballAndPlayer,
        (player + paddle + ball) * (1.0f / 3.0f),
        (ball + playerAndPaddle) * 0.5f,
        (player + paddleAndBall) * 0.5f,
        (paddle + ballAndPlayer) * 0.5f,
    };
    int32_t from, to;
    const float fraction = m_clock.GetLookAt(m_clock.m_time, &from, &to);
    if (from >= 0 && to >= 0 && fraction >= 0.0f) {
        pMatchCamera->m_inlineLookAt = targets[from] + (targets[to] - targets[from]) * fraction;
    } else {
        rage_DebugLog("[INLINECAMERAMGR] Problem with SendLookAtPosition() a=%d,b=%d,frac=%f", from, to, fraction);
    }
}

/** inlineCameraMgr::Update @ 0x82173CF0 | size: 0x1FC */
bool inlineCameraMgr::Update(float beginTime) {
    float timeStep;
    if (beginTime > 0.0f) {
        timeStep = beginTime;
        m_clock.m_time = 0.0f;
        m_clock.m_isActive = true;
        Post(msgInline::kEnvelopeStart);
        m_clock.m_hasBegun = true;
        m_playerPositions.Clear();
        m_paddlePositions.Clear();
        m_ballPositions.Clear();
    } else {
        timeStep = g_timeManager.m_realFrameTime;
    }

    const bool isActive = m_clock.m_isActive;
    if (isActive) {
        float speed = 1.0f;
        if (m_clock.Advance(timeStep, m_request.m_isHeld)) {
            speed = m_clock.m_timewarp.GetSpeed(m_clock.m_time);
            if (speed == 0.0f) {
                speed = 1.0f;
            }
            const cmVec4 position = GetPosition();
            GetMatchCamera()->m_inlinePosition = position;
            SendLookAtPosition(position);
        } else {
            Stop();
        }
        SetMatchSpeed(speed);
    }
    m_lastTime = GetInlineCinematics()->m_time;
    return isActive;
}

/** inlineCameraMgr::CheckBegin @ 0x82173EF0 | size: 0x3A4 */
float inlineCameraMgr::CheckBegin(float pointEndTime) {
    constexpr float kCalledOff = -1.0f;
    constexpr float kMinTimeAfterPoint = 0.45f;               // @ 0x82079CD8
    if (!IsWaiting()) {
        return 0.0f;
    }
    if (m_request.m_isCalledOff) {
        return kCalledOff;
    }
    if (!GetIntensity().m_isPointRunning && m_isAfterPoint && !m_isAnytime) {
        return 0.0f;
    }

    // Does it begin in this frame, or between the last one and this one?
    const float now = GetInlineCinematics()->m_time;
    const float next = 1.0f / GetFrameRate() + now;
    float beginTime;
    if (now <= m_beginTime && next >= m_beginTime) {
        beginTime = next - m_beginTime;
    } else if (m_lastTime <= m_beginTime && now >= m_beginTime) {
        beginTime = now - m_beginTime;
    } else {
        return 0.0f;
    }
    if (!(beginTime > 0.0f)) {
        return 0.0f;
    }

    const bool isInRally = m_request.m_type != 10 && m_request.m_type != 11 && m_request.m_type != -1;
    const cmVec4& velocity = hostVector_As<cmVec4>(g_activeBallNodePtr->m_velocity);
    const float ballSpeed = rage::RefinedLength(cmDot3(velocity, velocity));
    const bool isNearPlayerMissing = m_request.m_needsNearPlayer && !IsPlayerAtTable(GetPlayerByDistance(true));
    const bool isFarPlayerMissing = m_request.m_needsFarPlayer && !IsPlayerAtTable(GetPlayerByDistance(false));
    const bool isHidden = m_request.m_needsClearView && IsHiddenByPlayer(GetPosition());
    const bool isTooSlow = m_request.m_minBallSpeed > 0.0f && ballSpeed < m_request.m_minBallSpeed;
    const bool isTooFast = m_request.m_maxBallSpeed > 0.0f && ballSpeed > m_request.m_maxBallSpeed;
    const bool isTooSoon = isInRally && now - pointEndTime < kMinTimeAfterPoint;
    m_request.m_isCalledOff =
        isNearPlayerMissing || isFarPlayerMissing || isHidden || isTooSlow || isTooFast || isTooSoon;
    return m_request.m_isCalledOff ? kCalledOff : beginTime;
}

/** inlineCameraMgr::Request @ 0x82174298 | size: 0x280 */
bool inlineCameraMgr::Request(inlineCinematicRequest* pRequest) {
    inlineCinematicClock clock;
    if (!clock.Load(pRequest)) {
        return false;
    }
    pRequest->m_needsFarPlayer |= clock.m_isTVShotOfFarPlayer;
    pRequest->m_needsNearPlayer |= clock.m_isTVShotOfNearPlayer;

    float beginTime = -1.0f;
    if (pRequest->m_isImmediate) {
        beginTime = pRequest->m_time;
    } else {
        // How long the match takes from the beginning of the scene to the event, at the speed of the scene.
        float lead = -clock.m_eventShift;
        if (!(lead < 0.0f)) {
            const float end = clock.m_timewarp.GetEndTime(inlineCinematicClock::kAfter);
            lead = lead > end ? lead - end + clock.m_timewarp.GetDistance(end) : clock.m_timewarp.GetDistance(lead);
        }
        float delay = pRequest->m_eventTime - lead - pRequest->m_time;
        if (!(delay >= 0.0f)) {
            const float roundingError = 0.5f / (GetFrameRate() * 100.0f);
            if (delay >= -pRequest->m_tolerance || delay >= -roundingError) {
                delay = 0.0f;
            }
        }
        if (delay >= 0.0f) {
            beginTime = pRequest->m_time + delay;
        }
    }
    if (!(beginTime >= 0.0f)) {
        return false;
    }

    Reset();
    m_clock = clock;
    m_request = *pRequest;
    m_beginTime = beginTime;
    switch (m_request.m_type) {
        case 2:
        case 3:
        case 4:
        case 6:
        case 7:
        case 8:
        case 9: m_isAfterPoint = true; break;
        default: m_isAfterPoint = false; break;
    }
    m_isAnytime = m_request.m_type == 2 || m_request.m_type == 3;
    return true;
}

/** inlineCameraMgr::SendStartMessage @ 0x82174518 | size: 0x1A0 */
void inlineCameraMgr::SendStartMessage() {
    if (HasScene()) {
        Post(kStartMessages[m_request.m_type]);
    } else {
        rage_DebugLog("[inlineEvent] Couldn't send an inline event start message %d", m_request.m_type);
    }
    m_isStartSent = true;
}

/** inlineCameraMgr::SendStopMessage @ 0x821746B8 | size: 0x1A0 */
void inlineCameraMgr::SendStopMessage() {
    if (HasScene()) {
        Post(kStartMessages[m_request.m_type] + 1);
    } else {
        rage_DebugLog("[inlineEvent] Couldn't send an inline event stop message %d", m_request.m_type);
    }
    m_isStartSent = false;
}

// ── Where the players are ───────────────────────────────────────────────────

/** IsHiddenByPlayer @ 0x8216B908 | size: 0x104 */
bool IsHiddenByPlayer(const cmVec4& position) {
    const bool isOtherSide = IsCameraPosZ() ? position.z < 0.0f : position.z > 0.0f;
    if (isOtherSide) {
        return false;
    }
    const int player = GetPlayerByDistance(true);
    const float limit = GetTable().m_extentX * 0.5f * 1.1f;
    return std::fabs(position.x - GetPlayerPosition(player).x) < limit ||
           std::fabs(position.x - GetPaddlePosition(player).x) < limit;
}

/** IsPlayerAtTable @ 0x8216BA10 | size: 0xDC */
bool IsPlayerAtTable(int player) {
    const cmVec4 middle = (GetPlayerPosition(player) + GetPaddlePosition(player)) * 0.5f;
    return std::fabs(middle.x) < GetTable().m_extentX * 0.5f * 1.1f &&
           std::fabs(middle.z) < GetTable().m_extentZ * 0.5f * 2.0f;
}
