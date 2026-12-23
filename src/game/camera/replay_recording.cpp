/**
 * replay_recording.cpp — records a rally for the replay
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "replay_data.hpp"

extern void* g_pongMatchTiming;              // @ 0x8271A2E8
extern "C" float lbl_825CAEB8[];             // @ 0x825CAEB8  frame clock; [3] is the number of frames per second,
                                             //               [20] the pace of the game
extern "C" void nop_8240E6D0(const char* format, ...);

namespace {

float GetNow() {
    return *reinterpret_cast<const float*>(static_cast<const uint8_t*>(g_pongMatchTiming) + 0x30);
}

/** With the normal pace every frame is recorded. In slow motion some are left out. */
template <typename Ring>
bool IsSampleDue(const Ring& ring) {
    if (ring.m_count == 0 || lbl_825CAEB8[20] == 1.0f) {
        return true;
    }
    return GetNow() - ring.At(ring.m_count - 1).m_time > 1.0f / lbl_825CAEB8[3] - 0.0001f;
}

/** The oldest sample makes room for a new one. */
template <typename Ring, typename Sample>
void PushSample(Ring* pRing, const Sample& sample) {
    if (pRing->m_count == Ring::kCapacity) {
        pRing->PopFront();
    }
    if (Sample* const pNewest = pRing->PushSlot()) {
        *pNewest = sample;
    }
}

}  // namespace

/** Closes the gap that a point leaves. @ 0x821CE910 | size: 0x11C (was game_E910) */
void pongLerpPoint_RemoveAt(pongLerpPointRing* pRing, int32_t index) {
    for (int32_t i = index + 1; i < pRing->m_count; i++) {
        pRing->At(i - 1).CopyFrom(pRing->At(i));
    }
    pRing->m_count--;
    pRing->m_writeIndex = pRing->m_writeIndex == 0 ? pongLerpPointRing::kCapacity - 1 : pRing->m_writeIndex - 1;
}

/** replayPlayerTrack::Push @ 0x821CEE38 | size: 0xA4 (was game_EE38) */
bool replayPlayerTrack::Push(const replayPlayerSample& sample) {
    replayPlayerSample* const pNewest = m_ring.PushSlot();
    if (pNewest == nullptr) {
        return false;
    }
    pNewest->m_time = sample.m_time;
    pNewest->m_side = sample.m_side;
    pNewest->m_frame = sample.m_frame;
    pNewest->m_clip = sample.m_clip;
    pNewest->m_position = sample.m_position;
    pNewest->m_heading = sample.m_heading;
    return true;
}

/** gdReplayMgr::IsBallDue @ 0x821CCEE8 | size: 0xF8 (was pongGameContext_CEE8_wrh) */
bool gdReplayMgr::IsBallDue() const {
    return m_state == kRecording && IsSampleDue(m_ball.m_ring);
}

/** gdReplayMgr::IsPlayerDue @ 0x821CCFE0 | size: 0x118 (was game_CFE0) */
bool gdReplayMgr::IsPlayerDue(int32_t side) const {
    return m_state == kRecording && IsSampleDue(m_players[side != 0 ? 1 : 0].m_ring);
}

/** gdReplayMgr::RecordCrowdSample @ 0x821CD2B0 | size: 0xD0 (was LocomotionStateAnim_D2B0_wrh) */
void gdReplayMgr::RecordCrowdSample(int32_t index, const replayCrowdSample* pSample) {
    PushSample(&m_crowd[index].m_ring, *pSample);
}

/** gdReplayMgr::RecordJudgeSample @ 0x821CD380 | size: 0xE0 (was fxAmbientMgr_D380_wrh) */
void gdReplayMgr::RecordJudgeSample(const void* pClip, float clipTime) {
    m_judge.m_sample.m_clipTime = clipTime;
    m_judge.m_sample.m_pClip = pClip;
    m_judge.m_sample.m_time = GetNow();
    PushSample(&m_judge.m_ring, m_judge.m_sample);
}

/** gdReplayMgr::PurgeReplaySampleBallAfterTime @ 0x821CD168 | size: 0xDC */
void gdReplayMgr::PurgeReplaySampleBallAfterTime(float time) {
    int dropCount = 0;
    while (m_ball.m_ring.m_count != 0 && m_ball.m_ring.At(m_ball.m_ring.m_count - 1).m_time > time) {
        pongLerpPoint_RemoveAt(&m_ball.m_ring, m_ball.m_ring.m_count - 1);
        dropCount++;
    }
    nop_8240E6D0("gdReplayMgr::PurgeReplaySampleBallAfterTime(%f) - dropped %d samples", time, dropCount);
}

/** gdReplayMgr::RecordNetSample @ 0x821CD248 | size: 0x64 (was game_D248) */
void gdReplayMgr::RecordNetSample(const pongLerpWords* pSample) {
    if (m_net.m_ring.m_count == pongLerpWordRing::kCapacity) {
        m_net.m_ring.PopFront();
    }
    pongLerpWords_InsertByTime(&m_net.m_ring, pSample);
}

/** gdReplayMgr::ClearEvents @ 0x821CE0F0 | size: 0xBC (was game_E0F0) */
void gdReplayMgr::ClearEvents() {
    if (!m_isInitialized) {
        return;
    }
    m_requestedState = kRecording;
    for (int32_t i = 0; i < m_pTimeline->m_eventCount; i++) {
        m_pTimeline->m_pEvents[i].Clear();
    }
    m_pTimeline->m_begin.m_index = m_pTimeline->m_end.m_index;
    m_pTimeline->m_cursor.m_index = m_pTimeline->m_end.m_index;
    for (int32_t i = 0; i < m_pAttributes->m_count; i++) {
        m_pAttributes->m_pAttributes[i].m_type = kAttributeNone;
    }
}
