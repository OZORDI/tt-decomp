/**
 * inline_camera.cpp — the camera of a short scene between two rallies
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "inline_camera.hpp"

#include <cmath>

#include "../creature/creature_slots.hpp"
#include "../data/player_slots.hpp"
#include "../player/pong_player_internal.hpp"
#include "inline_cinematics.hpp"
#include "match_camera.hpp"

using pongGuest::FieldAt;
using pongGuest::ReadGuestPtr;
using rage::cmVec4;

extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr
extern void* g_pMatchConfig;                 // @ 0x8271A32C  ActiveCamera
extern void* g_pPlayerMgr;                   // @ 0x82606430  its PlayerManagerView part
extern void* g_pInlineCinematics;            // @ 0x82606424  pongInlineCinematics
extern void* g_pIntensityMgr;                // @ 0x8271A308
extern void* g_pongMatchTiming;              // @ 0x8271A2E8
extern uint32_t g_gameBallStatePtr;          // @ 0x8271A2F4  guest address of a pointer to the ball
extern uint32_t g_activeBallNodePtr;         // @ 0x82606570  guest address of a gmBallNode
extern "C" void nop_8240E6D0(const char* format, ...);    // debug text, compiled out
extern "C" uint32_t g_phFrameIndex;          // @ 0x826065DC
extern "C" uint32_t g_grcDevicePtr;          // @ 0x8260637C  guest address

int32_t      phBoundCapsule_7D90_g(void* pActiveCamera);        // @ 0x821E7D90  the shot in the set of shots in use
void         PostGameMessage(int messageId, int targets, int count, void* arguments);     // @ 0x8225E6E0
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
    kMessageBegin = 0x4817,
    kMessageEnd = 0x4818,
    kMessageInterrupted = 0x4819,
};

void Post(int message) {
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

/** Part of the match clock at *0x8271A2E8. */
struct MatchTimingView {
    uint8_t m_unk00[0xC];
    float   m_speed;                         // +0x0C  how fast the match goes
    int32_t m_unk10;                         // +0x10
    uint8_t m_flags;                         // +0x14
};

/** Part of the object at *0x8271A308. */
struct IntensityView {
    uint8_t m_unk00[0x9D];
    bool    m_isBallInPlay;                  // +0x9D
};

void SetMatchSpeed(float speed) {
    MatchTimingView* const pTiming = static_cast<MatchTimingView*>(g_pongMatchTiming);
    pTiming->m_speed = speed;
    pTiming->m_unk10 = 0;
    pTiming->m_flags |= 0x40;
}

/** Of the picture, in frames per second. */
float GetFrameRate() {
    return FieldAt<float>(g_pShell, 0x208);
}

bool IsCameraPosZ() {
    return static_cast<const pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->m_isCameraPosZ;
}

/** The player at the end of the table with the camera, or the other one. */
int GetPlayerByDistance(bool isNear) {
    const int playerPosZ = static_cast<const CreatureSlots*>(g_pGameData)->m_courtSide[0] == 0;
    return IsCameraPosZ() == isNear ? playerPosZ : playerPosZ == 0;
}

const PlayerView* GetPlayer(int slot) {
    const PlayerManagerView* const pPlayers = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    return pPlayers->m_pPlayers[pPlayers->m_slotPlayers[slot]];
}

/** The two places that the game keeps for a player. */
const cmVec4& GetPlayerPosition(int slot) {
    return FieldAt<cmVec4>(GetPlayer(slot), 0x70);
}
const cmVec4& GetCreaturePosition(int slot) {
    return FieldAt<cmVec4>(GetPlayer(slot)->m_pUnk30, 0x50);
}

const pongTableDims& GetTable() {
    return *static_cast<const pongTableDims*>(g_pGlobalClock);
}

/** The messages that tell the game that a scene of a type begins; the next number tells that it ends. */
constexpr int kStartMessages[] = {
    0x4801, 0x4803, 0x4805, 0x4809, 0x4807, 0x480B, 0x480D, 0x480D, 0x480F, 0x480F, 0x4811, 0x4813, 0x4815, 0x4815,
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
    return m_count > 0 ? m_sum * (1.0f / static_cast<float>(m_count)) : cmVec4();
}

void positionAverager::Clear() {
    *this = positionAverager();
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
    m_request = inlineCinematicRequest();
    m_beginTime = 0.0f;
    m_isDone = false;
    m_isAtPlayer = false;
    m_player = 0;
    m_isAtPosition = false;
    m_position = cmVec4();
    m_height = 0.0f;
    m_lastTime = 0.0f;
    m_playerPositions.Clear();
    m_creaturePositions.Clear();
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
            Post(kMessageInterrupted);
        }
        m_clock.m_time = 0.0f;
        m_clock.m_isActive = false;
        Post(kMessageEnd);
        m_clock.m_hasBegun = false;
    }
    if (HasScene()) {
        hadScene = true;
        SendStopMessage();
        m_request = inlineCinematicRequest();
    }
    SetMatchSpeed(1.0f);
    return hadScene;
}

/** inlineCameraMgr::GetPosition @ 0x821738F8 | size: 0xB0 */
cmVec4 inlineCameraMgr::GetPosition() const {
    cmVec4 position;
    if (m_isAtPlayer) {
        const void* const pCreature = GetPlayer(m_player)->m_pUnk1C4;
        position = FieldAt<cmVec4>(ReadGuestPtr<void>(pCreature, 0xA4), 0x40);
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
    m_creaturePositions.Add(GetCreaturePosition(m_player));
    const uint32_t ballState = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(g_gameBallStatePtr));
    m_ballPositions.Add(*reinterpret_cast<const cmVec4*>(static_cast<uintptr_t>(ballState) + 0x40));
    const cmVec4 player = m_playerPositions.Get();
    const cmVec4 creature = m_creaturePositions.Get();
    const cmVec4 ball = m_ballPositions.Get();

    CMtoCSAdapter* const pMatchCamera = static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera;
    cmVec4 offset = m_clock.m_lookAtPosition + m_clock.m_lookAtOffset;
    if (!pMatchCamera->m_isCameraPosZ) {
        offset.x = -offset.x;
        offset.z = -offset.z;
    }
    if (m_request.m_isFlipped) {
        offset.x = -offset.x;
    }

    const cmVec4 playerAndCreature = (player + creature) * 0.5f;
    const cmVec4 creatureAndBall = (creature + ball) * 0.5f;
    const cmVec4 ballAndPlayer = (ball + player) * 0.5f;
    const cmVec4 targets[] = {
        offset + position,
        player,
        playerAndCreature,
        creature,
        creatureAndBall,
        ball,
        ballAndPlayer,
        (player + creature + ball) * (1.0f / 3.0f),
        (ball + playerAndCreature) * 0.5f,
        (player + creatureAndBall) * 0.5f,
        (creature + ballAndPlayer) * 0.5f,
    };
    int32_t from, to;
    const float fraction = m_clock.GetLookAt(m_clock.m_time, &from, &to);
    if (from >= 0 && to >= 0 && fraction >= 0.0f) {
        pMatchCamera->m_inlineLookAt = targets[from] + (targets[to] - targets[from]) * fraction;
    } else {
        nop_8240E6D0("[INLINECAMERAMGR] Problem with SendLookAtPosition() a=%d,b=%d,frac=%f", from, to, fraction);
    }
}

/** inlineCameraMgr::Update @ 0x82173CF0 | size: 0x1FC */
bool inlineCameraMgr::Update(float beginTime) {
    float timeStep;
    if (beginTime > 0.0f) {
        timeStep = beginTime;
        m_clock.m_time = 0.0f;
        m_clock.m_isActive = true;
        Post(kMessageBegin);
        m_clock.m_hasBegun = true;
        m_playerPositions.Clear();
        m_creaturePositions.Clear();
        m_ballPositions.Clear();
    } else {
        timeStep = rage::g_cm_unwarpedFrameTime;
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
            static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->m_inlinePosition = position;
            SendLookAtPosition(position);
        } else {
            Stop();
        }
        SetMatchSpeed(speed);
    }
    m_lastTime = static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->m_time;
    return isActive;
}

/** inlineCameraMgr::CheckBegin @ 0x82173EF0 | size: 0x3A4 (was pongInlineCinematics_3EF0_2h) */
float inlineCameraMgr::CheckBegin(float pointEndTime) {
    constexpr float kCalledOff = -1.0f;
    constexpr float kMinTimeAfterPoint = 0.45f;               // @ 0x82079CD8
    if (!IsWaiting()) {
        return 0.0f;
    }
    if (m_request.m_isCalledOff) {
        return kCalledOff;
    }
    if (!static_cast<const IntensityView*>(g_pIntensityMgr)->m_isBallInPlay && m_isAfterPoint && !m_isAnytime) {
        return 0.0f;
    }

    // Does it begin in this frame, or between the last one and this one?
    const float now = static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->m_time;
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
    const cmVec4& velocity = *reinterpret_cast<const cmVec4*>(static_cast<uintptr_t>(g_activeBallNodePtr) + 0x130);
    const float ballSpeed = std::sqrt(cmDot3(velocity, velocity));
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

/** inlineCameraMgr::Request @ 0x82174298 | size: 0x280 (was phBoundCapsule_4298) */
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

/** inlineCameraMgr::SendStartMessage @ 0x82174518 | size: 0x1A0 (was pongInlineCinematics_4518_wrh) */
void inlineCameraMgr::SendStartMessage() {
    if (HasScene()) {
        Post(kStartMessages[m_request.m_type]);
    } else {
        nop_8240E6D0("[inlineEvent] Couldn't send an inline event start message %d", m_request.m_type);
    }
    m_isStartSent = true;
}

/** inlineCameraMgr::SendStopMessage @ 0x821746B8 | size: 0x1A0 */
void inlineCameraMgr::SendStopMessage() {
    if (HasScene()) {
        Post(kStartMessages[m_request.m_type] + 1);
    } else {
        nop_8240E6D0("[inlineEvent] Couldn't send an inline event stop message %d", m_request.m_type);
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
           std::fabs(position.x - GetCreaturePosition(player).x) < limit;
}

/** IsPlayerAtTable @ 0x8216BA10 | size: 0xDC */
bool IsPlayerAtTable(int player) {
    const cmVec4 middle = (GetPlayerPosition(player) + GetCreaturePosition(player)) * 0.5f;
    return std::fabs(middle.x) < GetTable().m_extentX * 0.5f * 1.1f &&
           std::fabs(middle.z) < GetTable().m_extentZ * 0.5f * 2.0f;
}
