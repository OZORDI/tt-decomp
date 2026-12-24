/**
 * pong_net_messages_swing.cpp — SwingStartedMessage and the swing plan it carries
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_messages_rally.hpp"

#include <algorithm>
#include <cfloat>

#include "anim/pcr_swing.hpp"
#include "anim/pcr_swing_blender.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_ball_hits.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_remote_player.hpp"
#include "game/pong_lerp_queue.hpp"

extern "C" float g_audRealFrameTime;   // @ 0x825CAF0C  seconds, not changed by slow motion

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail

extern float g_audRealFrameTime;              // @ 0x825CAF0C — not changed by slow motion
extern float g_lastBallHitTime;               // @ 0x82606574 — base of the times in a swing plan

void* pongBlender_GetSolver(pongPlayer* playerState, uint32_t slot);      // @ 0x820CE3F0 (was pongPlayer_E3F0_p45)
}

// The swing plan. Its own code is in the player and animation areas.
bool SwingPlan_CanHitBall(void* plan);                                    // @ 0x820D6AA0 (was pongPlayer_IsLocoStateReady)

void TimedBitSet_Copy(pongnet_misc::TimedBitSet* to, const pongnet_misc::TimedBitSet* from);    // @ 0x821D6D90

using pongnet::GetCreature;

namespace {

pongBlender* GetPlayerState(pongPlayer* player) {
    return static_cast<pongBlender*>(GetCreature(player)->m_blender);
}

pcrSwingSolver* GetSwing(pongBlender* state, int slot) {
    return static_cast<pcrSwingSolver*>(pongBlender_GetSolver(state, static_cast<uint32_t>(slot)));
}

/** The flags of the predicted path of the ball and when they are decided. */
pongnet_misc::TimedBitSet* PredictedFlags() {
    return &pongnet::GetBallPrediction()->m_outcome;
}

/** Copy of an own hit with this update count, null if there is none. */
pongnet::netBallHitRecord* FindHitRecord(int16_t updateCount) {
    const pongnet::PongBallHitDataStack& hits = pongnet::GetBallHitManager()->m_ownHits;
    for (int index = hits.m_count - 1; index >= 0; --index) {
        if (hits.m_records[index]->m_hit.UpdateCount() == updateCount) {
            return hits.m_records[index];
        }
    }
    return nullptr;
}

} // namespace

/**
 * pongBlender_GetSelectedSolverIndex @ 0x820CE380 | size: 0x6C (was pongPlayerState_GetSelectedSlot)
 *
 * Index of the chosen solver of a blender, -1 if it is none of its five. With several equal ones
 * the first one counts.
 */
static int pongBlender_GetSelectedSolverIndex(const pongBlender* state) {
    int slot = 0;
    for (const pcrSwingSolver* swing : state->m_pSwingSolvers) {
        if (swing == state->m_pSelectedSolver) {
            return slot;
        }
        ++slot;
    }
    return -1;
}

// ── netSwingPlan ────────────────────────────────────────────────────────────

netSwingPlan::netSwingPlan() = default;

bool netSwingPlan::IsReady() {
    return SwingPlan_CanHitBall(&m_plan);
}

void netSwingPlan::Read(PongNetMessage::Buffer& buffer) {
    m_plan.ReadFrom(&buffer);
    buffer.ReadBytes(m_clipIndices, sizeof(m_clipIndices));
    uint32_t isSwinging = 0;
    buffer.ReadU32(&isSwinging, 1);
    m_isSwinging = isSwinging != 0;
}

void netSwingPlan::Write(PongNetMessage::Buffer& buffer) {
    m_plan.WriteTo(&buffer);
    buffer.AppendBytes(m_clipIndices, sizeof(m_clipIndices));
    buffer.AppendBool(m_isSwinging);
}

// ── SwingStartedMessage ─────────────────────────────────────────────────────

/** SwingStartedMessage::SwingStartedMessage @ 0x823B99E8 | size: 0xD0 */
SwingStartedMessage::SwingStartedMessage() {
    m_predictionBits.Reset();
}

/** SwingStartedMessage::Read @ 0x823B9EA8 | size: 0x16C */
void SwingStartedMessage::Read(Buffer& buffer) {
    ReadTime(buffer);
    m_swing.Read(buffer);
    buffer.ReadFloat(&m_hitTime);
    buffer.ReadFloat(&m_positionX);
    buffer.ReadFloat(&m_positionZ);
    buffer.ReadFloat(&m_endPositionX);
    buffer.ReadFloat(&m_endPositionZ);
    buffer.ReadS16(&m_updateCount);
    buffer.ReadU8(&m_playerIndex, 8);
    uint8_t bits = 0;
    buffer.ReadU8(&bits, 8);
    m_predictionBits.SetFromByte(bits);
    buffer.ReadFloat(&m_predictionBits.m_time);
    buffer.ReadU8(&m_swingSlot, 8);
    buffer.ReadU8(&m_swingSelectResult, 8);
}

/** SwingStartedMessage::Write @ 0x823BA018 | size: 0x100. m_hasPredictionBits is not sent. */
void SwingStartedMessage::Write(Buffer& buffer) {
    WriteTime(buffer);
    m_swing.Write(buffer);
    buffer.AppendFloat(m_hitTime);
    buffer.AppendFloat(m_positionX);
    buffer.AppendFloat(m_positionZ);
    buffer.AppendFloat(m_endPositionX);
    buffer.AppendFloat(m_endPositionZ);
    buffer.AppendSigned(m_updateCount, 16);
    buffer.AppendUnsigned(m_playerIndex, 8);
    buffer.AppendUnsigned(m_predictionBits.ToByte(), 8);
    buffer.AppendFloat(m_predictionBits.m_time);
    buffer.AppendUnsigned(m_swingSlot, 8);
    buffer.AppendUnsigned(m_swingSelectResult, 8);
}

/** SwingStartedMessage::Set @ 0x823B9B60 | size: 0x344 */
void SwingStartedMessage::Set(uint8_t playerIndex) {
    m_playerIndex = playerIndex;
    m_hasPredictionBits = false;
    m_time = pongnet::GetClock()->GetTime();
    TimedBitSet_Copy(&m_predictionBits, PredictedFlags());

    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const float* position = pongnet::PlayerPosition(player);
    m_positionX = position[0];
    m_positionZ = position[2];
    const vec3& endPosition = PlaybackOf(pongnet::PlayerIndex(player))->m_endPosition;
    m_endPositionX = endPosition.x;
    m_endPositionZ = endPosition.z;

    pongBlender* state = GetPlayerState(player);
    const pcrSwingSolver* selected = GetSwing(state, pongBlender_GetSelectedSolverIndex(state));
    m_swing.m_isSwinging = selected != nullptr && state->m_swingSelectResult == 0;
    if (!m_swing.m_isSwinging) {
        m_hitTime = -FLT_MAX;
        m_updateCount = -1;
        return;
    }

    m_swingSlot = static_cast<uint8_t>(pongBlender_GetSelectedSolverIndex(state));
    m_swingSelectResult = static_cast<uint8_t>(state->m_swingSelectResult);
    m_swing.m_plan.CopyFrom(state->m_pSelectedSolver->m_plan);
    std::fill_n(m_swing.m_clipIndices, netSwingPlan::kClipCount, static_cast<int16_t>(-1));
    for (int clip = 0; clip < netSwingPlan::kClipCount; ++clip) {
        if (const AnimClip* pointer = m_swing.m_plan.m_clips.m_clips[clip]) {
            int32_t index = 0;
            GetCreature(player)->FindIndexByKey(&index, pointer);
            m_swing.m_clipIndices[clip] = static_cast<int16_t>(index);
        }
    }
    gdBallPredictSample& ball = m_swing.m_plan.m_snapshot;
    ball.m_time -= g_lastBallHitTime;
    ball.m_simulationTime -= g_lastBallHitTime;

    const netBallHitData& hit = pongnet::GetPredictedHit();
    if (!hit.IsFinalized() && !hit.IsServe() && m_swing.IsReady()) {
        m_updateCount = static_cast<int16_t>(hit.UpdateCount());
    } else {
        m_updateCount = -1;
        m_hitTime = -1.0f;
    }

    if (m_swing.IsReady()) {
        float estimate = 0.0f;
        pongPlayer_GetHitTime(player, &estimate);
        const pongHitTiming& timing = pongnet::HitTimingOf(player);
        float extraTime = timing.m_hitDelay.m_average;
        if (extraTime == 0.0f) {
            extraTime = timing.m_delay.m_average;
        }
        const float matchDelay = estimate - pongnet::GetGameTime();
        const float frameRatio = pongnet::GetMainClock()->m_pFrameTime->m_frameTimeRatio;
        m_hitTime = frameRatio * matchDelay + pongnet::GetClock()->GetTime() + extraTime;

        rage_DebugLog("SwingStartedMessage: local realTime hit estimate:\t\t%s",
                      pongnet::FormatTime(m_hitTime));
    }
}

/**
 * Inlined in Use. Bends the predicted path of the ball to the hit data the
 * other machine has used for its swing, if there is time left.
 */
void SwingStartedMessage::MergePrediction(pongPlayer* player) {
    const float timeLeft = m_hitTime - pongnet::GetFrameTime();
    if (!(timeLeft > g_audRealFrameTime)) {
        return;
    }
    float mergeTime = pongnet::GetNetworkTuning()->m_mergeTime;
    if (timeLeft < mergeTime) {
        mergeTime = timeLeft;
    }
    rage_DebugLog("re-merging to non-finalized data\nrealTime difference Estimate: %s\nmerge time: %f",
                  pongnet::FormatTime(timeLeft), mergeTime);

    // The original does not check whether the data was found; MergeHit then
    // gets the address 0x10.
    pongnet::netBallHitRecord* hit = FindHitRecord(m_updateCount);
    const int ownIndex = pongnet::PlayerIndex(player);
    netPlayerHitRecord* records = &pongnet::PlayerHitRecord(player) - ownIndex;
    records[ownIndex == 0 ? 1 : 0].MergeHit(mergeTime, hit->m_hit, true);
}

/** SwingStartedMessage::Use @ 0x823BA118 | size: 0x3F0 */
void SwingStartedMessage::Use() {
    pongPlayer* player = pongnet::FindPlayer(m_playerIndex);
    const float now = pongnet::GetClock()->GetTime();
    // The hit time on the clock that drives the ball and the swings.
    const float hitTime = (m_hitTime - now) * pongnet::GetMainClock()->m_pFrameTime->m_frameRateRatio +
                          pongnet::GetGameTime();
    if (!m_swing.m_isSwinging) {
        pongRemotePlayer_StartJunkSwing(player, pongnet::GetNetworkTuning()->m_junkSwingSpeedUp);
        return;
    }

    AnimClip* clips[netSwingPlan::kClipCount] = {};
    for (int clip = 0; clip < netSwingPlan::kClipCount; ++clip) {
        const int32_t index = static_cast<uint16_t>(m_swing.m_clipIndices[clip]);
        if (index != 0xFFFF) {
            GetCreature(player)->LookupHashValue(&clips[clip], &index);
        }
    }
    for (int clip = 0; clip < netSwingPlan::kClipCount; ++clip) {
        m_swing.m_plan.m_clips.m_clips[clip] = clips[clip];
    }

    if (m_swing.IsReady() && m_updateCount != -1 && !m_hasPredictionBits) {
        MergePrediction(player);
    }
    float& contactTime = m_swing.m_plan.m_snapshot.m_time;
    if (m_hitTime > 0.0f) {
        contactTime = hitTime;
        pongnet::PlayerHitRecord(player).m_hitElapsedTime = hitTime;
    } else {
        contactTime += g_lastBallHitTime;
        if (contactTime <= 0.0f) {
            contactTime = pongnet::GetGameTime() + 1.0f;
        }
    }
    pongnet::PostEvent(msgNet::kStartCharging, pongnet::EventPlayer(pongnet::PlayerIndex(player)) | pongnet::kEvent40);
    if (m_hasPredictionBits) {
        TimedBitSet_Copy(PredictedFlags(), &m_predictionBits);
    }

    pongBlender* state = GetPlayerState(player);
    pcrSwingSolver* swing = GetSwing(state, m_swingSlot);
    state->m_pSelectedSolver = swing;
    swing->m_plan.CopyFrom(m_swing.m_plan);
    state->m_swingSelectResult = m_swingSelectResult;

    // Both positions get the height of the player.
    const float height = pongnet::PlayerPosition(player)[1];
    alignas(16) const vec3 position = {m_positionX, height, m_positionZ, 0.0f};
    alignas(16) const vec3 secondPosition = {m_endPositionX, height, m_endPositionZ, 0.0f};
    pongRemotePlayer* remotePlayer = pongnet::GetRemotePlayer(player);
    if (remotePlayer->IsActive()) {
        remotePlayer->StartSwing(position, secondPosition);
    }
    pongnet::PostEvent(msgNet::kRemoteStartSwing, pongnet::kEvent40);
}
