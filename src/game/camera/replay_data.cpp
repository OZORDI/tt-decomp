/**
 * replay_data.cpp — the recorded samples of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "replay_data.hpp"

#include <algorithm>
#include <cmath>

#include "anim/clip_player.hpp"

extern void* g_pReplayMgr;                   // @ 0x8271A2EC  replayData
extern uint8_t g_unk8260648C;                // @ 0x8260648C  samples are not blended
extern "C" void nop_8240E6D0(const char* format, ...);

namespace {

/** The recorded pose of a player. @ 0x821CD9E8 | size: 0xBC (was LocomotionStateAnim_D9E8_fw) */
void SampleClip(int32_t side, int32_t frame, int32_t clip, const AnimFrame* pPose) {
    const AnimClip* const pClip = static_cast<const replayData*>(g_pReplayMgr)->m_pClips[side][clip];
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
    AnimFrame* const pPoses = static_cast<replayData*>(g_pReplayMgr)->m_poses[side];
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
        std::fma(to.x - from.x, weight, from.x),
        std::fma(to.y - from.y, weight, from.y),
        std::fma(to.z - from.z, weight, from.z),
        std::fma(to.w - from.w, weight, from.w),
    };
    pResult->m_heading = std::fma(second.m_heading - first.m_heading, weight, first.m_heading);
    pResult->m_time = std::fma(second.m_time - first.m_time, weight, first.m_time);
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

/** replayData::PurgeReplaySampleBallAfterTime @ 0x821CD168 | size: 0xDC */
void replayData::PurgeReplaySampleBallAfterTime(float time) {
    int dropCount = 0;
    while (m_ballPoints.m_count != 0 && m_ballPoints.At(m_ballPoints.m_count - 1).m_time > time) {
        pongLerpPoint_RemoveAt(&m_ballPoints, m_ballPoints.m_count - 1);
        dropCount++;
    }
    nop_8240E6D0("gdReplayMgr::PurgeReplaySampleBallAfterTime(%f) - dropped %d samples", time, dropCount);
}

/** replayData::GetPlayerPosition @ 0x821CDAA8 | size: 0xE0 (was pongLerpQueue_DAA8) */
void replayData::GetPlayerPosition(rage::cmVec4* pPosition, int32_t side, float timeOffset) {
    replayPlayerTrack& track = m_players[side != 0 ? 1 : 0];
    const float shownTime = track.m_sample.m_time;
    const float newestTime = track.m_ring.At(track.m_ring.m_count - 1).m_time;
    const float time = shownTime + timeOffset;
    track.Sample(time - newestTime >= 0.0f ? newestTime : time);
    *pPosition = track.m_sample.m_position;
    track.Sample(shownTime);
}

/** replayData::HasSamples @ 0x821CDC88 | size: 0x60 (was game_DC88) */
bool replayData::HasSamples() const {
    return m_ballPoints.m_count != 0 && m_players[0].m_ring.m_count != 0 && m_players[1].m_ring.m_count != 0;
}
