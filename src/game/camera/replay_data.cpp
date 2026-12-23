/**
 * replay_data.cpp — shows a recorded rally again
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "replay_data.hpp"

#include <algorithm>
#include <cmath>

#include "anim/clip_player.hpp"
#include "game/match/pong_message_ids.hpp"

extern void* g_pReplayMgr;                   // @ 0x8271A2EC  gdReplayMgr
extern uint8_t g_unk8260648C;                // @ 0x8260648C  samples are not blended
extern void* g_pGameData;                    // @ 0x825EAB28
extern void* g_pongMatchTiming;              // @ 0x8271A2E8
extern "C" float g_frameTimer[];             // @ 0x825CAEB8  frame clock; [3] is the number of frames per second
extern "C" float g_audRealFrameTime;         // @ 0x825CAF0C  not changed by slow motion

extern "C" bool io_Input_poll_9D68(void* pGameData);    // @ 0x821C9D68
void PostGameMessage(int messageId, int targets, int count, void* arguments);     // @ 0x8225E6E0

namespace {

float Earlier(float a, float b) { return a - b >= 0.0f ? b : a; }
float Later(float a, float b) { return a - b >= 0.0f ? a : b; }

float Mix(float from, float to, float weight) { return std::fma(to - from, weight, from); }

/** The present time, not that of the replay. */
float GetNow() {
    return *reinterpret_cast<const float*>(static_cast<const uint8_t*>(g_pongMatchTiming) + 0x30);
}

/** The recorded pose of a player. @ 0x821CD9E8 | size: 0xBC (was LocomotionStateAnim_D9E8_fw) */
void SampleClip(int32_t side, int32_t frame, int32_t clip, const AnimFrame* pPose) {
    const AnimClip* const pClip = static_cast<const gdReplayMgr*>(g_pReplayMgr)->m_pClips[side][clip];
    float part = 0.0f;
    if (pClip->m_frameCount > 1) {
        part = static_cast<float>(frame) / static_cast<float>(pClip->m_frameCount - 1);
    }
    AnimClip_Sample(pClip, pClip->m_duration * std::clamp(part, 0.0f, 1.0f), pPose, true, true);
}

/**
 * Mixes two samples of the same player and computes the pose that is shown.
 * @ 0x821CAED0 | size: 0x178 (was LocomotionStateAnim_AED0_h)
 */
void BlendSamples(replayPlayerSample* pResult, float weight, const replayPlayerSample& first,
                  const replayPlayerSample& second) {
    const int32_t side = first.m_side;
    AnimFrame* const pPoses = static_cast<gdReplayMgr*>(g_pReplayMgr)->m_poses[side];
    if (g_unk8260648C) {
        const replayPlayerSample& nearest = weight < 0.5f ? first : second;
        SampleClip(side, nearest.m_frame, nearest.m_clip, &pPoses[0]);
        pResult->m_position = nearest.m_position;
        pResult->m_heading = nearest.m_heading;
        pResult->m_time = nearest.m_time;
        return;
    }

    SampleClip(side, first.m_frame, first.m_clip, &pPoses[1]);
    SampleClip(side, second.m_frame, second.m_clip, &pPoses[2]);
    AnimFrame_SetToBlend(&pPoses[0], weight, &pPoses[1], &pPoses[2]);
    const rage::cmVec4 from = first.m_position;
    const rage::cmVec4 to = second.m_position;
    pResult->m_position = {
        Mix(from.x, to.x, weight),
        Mix(from.y, to.y, weight),
        Mix(from.z, to.z, weight),
        Mix(from.w, to.w, weight),
    };
    pResult->m_heading = Mix(first.m_heading, second.m_heading, weight);
    pResult->m_time = Mix(first.m_time, second.m_time, weight);
}

}  // namespace

/** replayPlayerTrack::Sample @ 0x821CED20 | size: 0x114 (was pongLerpQueue_ED20) */
replayPlayerSample* replayPlayerTrack::Sample(float time) {
    int32_t first = -1;
    int32_t second = -1;
    float weight = 0.0f;
    // The function for the points of the ball only looks at the time, which both begin with.
    if (pongLerpPoint_FindNeighborIndices(reinterpret_cast<pongLerpPointRing*>(&m_ring), time, &first, &second,
                                          &weight)) {
        BlendSamples(&m_sample, weight, m_ring.At(first), m_ring.At(second));
    }
    return &m_sample;
}

/** replayBallTrack::Sample @ 0x821CE478 | size: 0x118 (was pongLerpQueue_E478) */
pongLerpPoint* replayBallTrack::Sample(float time) {
    int32_t first = -1;
    int32_t second = -1;
    float weight = 0.0f;
    if (pongLerpPoint_FindNeighborIndices(&m_ring, time, &first, &second, &weight)) {
        pongLerpQueue_InterpolateSmooth(&m_sample, weight, &m_ring.At(first), &m_ring.At(second));
    }
    return &m_sample;
}

/** replayBallTrack::SampleWithBounces @ 0x821CE590 | size: 0x1F0 (was pongLerpQueue_E590) */
pongLerpPoint* replayBallTrack::SampleWithBounces(float time) {
    int32_t first = -1;
    int32_t second = -1;
    float weight = 0.0f;
    if (pongLerpPoint_FindNeighborIndices(&m_ring, time, &first, &second, &weight)) {
        if (first > 0) {
            pongLerpPoint_InterpolateWithBounce(&m_sample, weight, &m_ring.At(first - 1), &m_ring.At(first),
                                                &m_ring.At(second));
        } else {
            pongLerpQueue_InterpolateSmooth(&m_sample, weight, &m_ring.At(first), &m_ring.At(second));
        }
    }
    return &m_sample;
}

/** replayNetTrack::Sample @ 0x821CEA30 | size: 0x170 (was pongLerpQueue_EA30) */
pongLerpWords* replayNetTrack::Sample(float time) {
    int32_t first = -1;
    int32_t second = -1;
    float weight = 0.0f;
    if (pongLerpWords_FindNeighborIndices(&m_ring, time, &first, &second, &weight)) {
        const pongLerpWords& from = m_ring.At(first);
        const pongLerpWords& to = m_ring.At(second);
        if (g_unk8260648C) {
            m_sample = weight < 0.5f ? from : to;
        } else {
            m_sample.m_strength = Mix(from.m_strength, to.m_strength, weight);
            m_sample.m_unk08 = Mix(from.m_unk08, to.m_unk08, weight);
            m_sample.m_time = Mix(from.m_time, to.m_time, weight);
        }
    }
    return &m_sample;
}

/** replayCrowdTrack::Sample @ 0x821CEEE0 | size: 0x128 (was pongLerpQueue_EEE0) */
replayCrowdSample* replayCrowdTrack::Sample(float time) {
    int32_t first = -1;
    int32_t second = -1;
    float weight = 0.0f;
    if (replayCrowd_FindNeighborIndices(&m_ring, time, &first, &second, &weight)) {
        m_sample = m_ring.At(weight < 0.5f ? first : second);
    }
    return &m_sample;
}

/** replayJudgeTrack::Sample @ 0x821CF008 | size: 0x170 (was pongLerpQueue_F008) */
replayJudgeSample* replayJudgeTrack::Sample(float time) {
    int32_t first = -1;
    int32_t second = -1;
    float weight = 0.0f;
    // The function for the net only looks at the time, which both begin with.
    if (pongLerpWords_FindNeighborIndices(reinterpret_cast<pongLerpWordRing*>(&m_ring), time, &first, &second,
                                          &weight)) {
        const replayJudgeSample& from = m_ring.At(first);
        const replayJudgeSample& to = m_ring.At(second);
        if (!g_unk8260648C && from.m_pClip == to.m_pClip) {
            m_sample.m_pClip = from.m_pClip;
            m_sample.m_clipTime = Mix(from.m_clipTime, to.m_clipTime, weight);
            m_sample.m_time = Mix(from.m_time, to.m_time, weight);
        } else {
            m_sample = weight < 0.5f ? from : to;
        }
    }
    return &m_sample;
}

/** gdReplayMgr::Update @ 0x821CC838 | size: 0xD0 (was pongLerpQueue_C838_g) */
void gdReplayMgr::Update() {
    if (m_state == kPlaying) {
        UpdateTime();
        Sample(m_time);
    }
    if (m_requestedState != m_state) {
        if (m_state == kRecording) {
            StopRecording(0);
            StopRecording(1);
        } else if (m_state == kPlaying) {
            PostGameMessage(msgGame::kExitReplay, 0xC0, 0, nullptr);
        }
        m_state = m_requestedState;
        EnterState(static_cast<State>(m_requestedState));
    }
}

/** gdReplayMgr::EnterState @ 0x821CE1B0 | size: 0x160 (was pongLerpQueue_E1B0_g) */
void gdReplayMgr::EnterState(State state) {
    if (state == kPlaying) {
        m_isTrimRequested = false;
        if (HasSegments()) {
            m_segment = 0;
            m_time = (*m_pSegments)[0].m_start;
        } else {
            m_speed = 1.0f;
            m_segment = -1;
            m_time = m_previousTime = GetStartTime();
        }
        Sample(m_time);
        PostGameMessage(msgGame::kEnterReplay, 0xC0, 0, nullptr);
    } else if (state == kRecording) {
        Reset();
        m_requestedState = kRecording;
        m_state = kRecording;
        m_startTimes[0] = GetNow();
        m_startTimes[1] = GetNow();
    }
}

/** gdReplayMgr::UpdateTime @ 0x821CC908 | size: 0x2C8 (was pongLerpQueue_C908_g) */
void gdReplayMgr::UpdateTime() {
    m_previousTime = m_time;
    m_time += gdGameData_GetPlaybackSpeed(this) / g_frameTimer[3];

    if (HasSegments()) {
        const replaySegment& segment = (*m_pSegments)[m_segment];
        if (m_time > segment.m_end || m_time > GetEndTime()) {
            if (m_segment == m_pSegments->GetCount() - 1) {
                m_time = Earlier(GetEndTime(), segment.m_end);
            } else {
                m_segment++;
                m_time = m_previousTime = (*m_pSegments)[m_segment].m_start;
            }
        } else if (m_time < segment.m_start || m_time < GetStartTime()) {
            if (m_segment == 0) {
                m_time = Later(GetStartTime(), segment.m_start);
            } else {
                m_segment--;
                m_time = (*m_pSegments)[m_segment].m_end;
            }
        }
    }
    m_time = Clamp(m_time);
    m_previousTime = Clamp(m_previousTime);

    const float step = m_state == kPlaying ? m_time - m_previousTime : 0.0f;
    if (!(m_envelope.m_level < 0.0f)) {
        const float attack = m_envelope.m_overshoot / m_envelope.m_attackRate;
        const float decay =
            std::fma(m_envelope.m_overshoot, m_envelope.m_level, -m_envelope.m_level) / m_envelope.m_decayRate;
        const float release = m_envelope.m_level / m_envelope.m_releaseRate;
        m_envelope.m_time += step;
        if (m_envelope.m_time >= std::fma(attack, m_envelope.m_level, decay) + release + m_envelope.m_holdTime) {
            m_envelope.m_level = -1.0f;
        }
    }

    const float difference = m_targetSpeed - m_currentSpeed;
    const float change = g_audRealFrameTime * (static_cast<float>(std::pow(std::fabs(difference), 0.75)) * 12.0f);
    m_currentSpeed += difference > 0.0f ? change : -change;
}

/** Expanded inline in the original. */
float gdReplayMgr::Clamp(float time) const {
    const float end = GetEndTime();
    return Earlier(Later(time, GetStartTime()), end);
}

/** gdReplayMgr::Sample @ 0x821CDB88 | size: 0x100 (was pongLerpQueue_DB88) */
void gdReplayMgr::Sample(float time) {
    time = Clamp(time);
    m_players[0].Sample(time);
    m_players[1].Sample(time);
    if (io_Input_poll_9D68(g_pGameData)) {
        m_ball.Sample(time);
    } else {
        m_ball.SampleWithBounces(time);
    }
    m_net.Sample(time);
    for (replayCrowdTrack& track : m_crowd) {
        if (track.m_ring.m_count >= 2) {
            track.Sample(time);
        }
    }
    if (m_judge.m_ring.m_count >= 2) {
        m_judge.Sample(time);
    }
}

/** gdReplayMgr::IsFinished @ 0x821CE310 | size: 0x168 (was stateReplay_E310_fw) */
bool gdReplayMgr::IsFinished(float ahead) const {
    if (m_state != kPlaying) {
        return m_requestedState != kPlaying;
    }
    if (m_isTrimRequested) {
        return true;
    }
    const float time = m_time + ahead;
    return (HasSegments() && time >= GetLastSegment().m_end) || time >= GetEndTime();
}

/** gdReplayMgr::FindBallSample @ 0x821CD8F0 | size: 0xF8 (was pongLerpQueue_D8F0) */
int32_t gdReplayMgr::FindBallSample() {
    pongLerpPointRing& ring = m_ball.m_ring;
    if (ring.At(ring.m_count - 1).m_time < m_time || ring.At(0).m_time > m_time) {
        return -1;
    }
    int32_t first = 0;
    int32_t second;
    float weight;
    pongLerpPoint_FindNeighborIndices(&ring, m_time, &first, &second, &weight);
    return first;
}

/** gdReplayMgr::GetPlayerPosition @ 0x821CDAA8 | size: 0xE0 (was pongLerpQueue_DAA8) */
void gdReplayMgr::GetPlayerPosition(rage::cmVec4* pPosition, int32_t side, float timeOffset) {
    replayPlayerTrack& track = m_players[side != 0 ? 1 : 0];
    const float shownTime = track.m_sample.m_time;
    const float newestTime = track.m_ring.At(track.m_ring.m_count - 1).m_time;
    const float time = shownTime + timeOffset;
    track.Sample(time - newestTime >= 0.0f ? newestTime : time);
    *pPosition = track.m_sample.m_position;
    track.Sample(shownTime);
}

/** gdReplayMgr::HasSamples @ 0x821CDC88 | size: 0x60 (was game_DC88) */
bool gdReplayMgr::HasSamples() const {
    return m_ball.m_ring.m_count != 0 && m_players[0].m_ring.m_count != 0 && m_players[1].m_ring.m_count != 0;
}

/** gdReplayMgr::GetStartTime @ 0x821CDCE8 | size: 0x1EC (was pongLerpQueue_DCE8_g) */
float gdReplayMgr::GetStartTime() const {
    float start = Later(m_ball.m_ring.At(0).m_time, m_players[0].m_ring.At(0).m_time);
    start = Later(start, m_players[1].m_ring.At(0).m_time);
    start = Later(start, m_net.m_ring.At(0).m_time);
    for (const replayCrowdTrack& track : m_crowd) {
        if (track.m_ring.m_count != 0) {
            start = Later(start, track.m_ring.At(0).m_time);
        }
    }
    if (m_judge.m_ring.m_count != 0) {
        start = Later(start, m_judge.m_ring.At(0).m_time);
    }
    return start;
}

/** gdReplayMgr::GetEndTime @ 0x821CDED8 | size: 0x218 (was pongLerpQueue_DED8_g) */
float gdReplayMgr::GetEndTime() const {
    const auto getNewest = [](const auto& track) { return track.m_ring.At(track.m_ring.m_count - 1).m_time; };
    float end = Earlier(getNewest(m_ball), getNewest(m_players[0]));
    end = Earlier(end, getNewest(m_players[1]));
    end = Earlier(end, getNewest(m_net));
    for (const replayCrowdTrack& track : m_crowd) {
        if (track.m_ring.m_count != 0) {
            end = Earlier(end, getNewest(track));
        }
    }
    if (m_judge.m_ring.m_count != 0) {
        end = Earlier(end, getNewest(m_judge));
    }
    return end;
}
