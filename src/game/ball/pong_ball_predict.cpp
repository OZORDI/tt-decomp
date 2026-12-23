/**
 * pong_ball_predict.cpp - the predicted path of the ball
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * gdBallPredictData holds samples of the path in order of time; the first one
 * is the current one. "Fudging" (the game's word) bends a path so that it
 * meets the racket of a chosen swing.
 */

#include "rage/data/bit_set.hpp"
#include "game/pong_lerp_queue.hpp"

#include "anim/pcr_swing.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/camera/replay_data.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_network_helpers.hpp"
#include "game/player/pong_player_internal.hpp"
#include "physics/ph_field_access.hpp"
#include "game/data/gd_game_data.hpp"

#include <cmath>
#include <new>
#include <utility>

using namespace pongGuest;

extern void* g_pPongNet;                                      // @ 0x8271A328
extern float lbl_82606574;                                    // @ 0x82606574  time of the hit
extern bool netBallHitData_IsEqual(const netBallHitData* first, const netBallHitData* second);  // @ 0x821D5290
extern uint32_t g_phSimulatorPtr;                             // @ 0x825F5BD0  guest address
extern void* pongNet_GetTimeText(void* self);                   // @ 0x82391510  text of the network time
extern bool pongPlayer_IsLocoStateReady(void* plan);          // @ 0x820D6AA0

namespace rage { void ReleaseSingleton(void* object); }                         // @ 0x821A9420  rage::xmlNode destructor body
extern "C" void rage_free(void* memory);                      // @ 0x820C00C0
extern "C" uint32_t g_phFrameIndex;                           // @ 0x826065DC  the frame that is being filled

namespace {

constexpr float kTableEdgeWidth  = 0.05f;    // @ 0x820290F0
constexpr float kTableEdgeHeight = 0.02f;    // @ 0x825C8138
constexpr float kRacketThickness = 0.006f;   // @ 0x825D30BC
constexpr float kTableMargin     = 0.1f;     // @ 0x8202CFE8
constexpr uint32_t kReplayIsPlaying = 0x68CF0;

float MatchTime() {
    return FieldAt<float>(g_pongMatchTiming, 0x30);
}

/** Radius of the ball's bound, 0 when there is no ball. */
float BallRadius() {
    void* ball = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
    if (!ball)
        return 0.0f;
    void* archetype = ReadGuestPtr<void>(ball, 0x04);
    return FieldAt<float>(ReadGuestPtr<void>(archetype, 0x0C), 0x08);
}

/** Path 0 or 1 of the prediction manager. */
gdBallPredictData* Path(int32_t queue) {
    return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x10 + 4 * queue);
}

float Dot(const vec3& a, const vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

/** Velocities of the ball's collider. False if the ball is not active in the physics. */
bool GetColliderVelocity(vec3* outVelocity, vec3* outAngularVelocity) {
    void* level = ReadGuestPtr<void>(GuestPtr<void>(g_phSimulatorPtr), 0x04);
    void* ball = ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
    const uint16_t index = FieldAt<uint16_t>(ball, 0x08);
    if ((ReadGuestPtr<uint8_t>(level, 0x1C)[index] & 7) != 0)
        return false;
    const uint32_t collider = CallVirtual<uint32_t>(level, 4, static_cast<uint32_t>(index));
    if (!collider)
        return false;
    *outVelocity = FieldAt<vec3>(GuestPtr<void>(collider), 0xE0);
    *outAngularVelocity = FieldAt<vec3>(GuestPtr<void>(collider), 0xF0);
    return true;
}

/**
 * Index of the first bounce after `first`. A bounce at `first` itself and
 * those directly after it do not count. -1 if the ball falls below the floor
 * first, -3 if there is none.
 */
int32_t NextBounce(pongRing<pongLerpEntry, 120>& ring, int32_t first) {
    bool wasInAir = false;
    for (int32_t i = first; i < ring.m_count; ++i) {
        const pongLerpEntry& sample = ring.At(i);
        if (sample.m_position.y <= 0.0f)
            return -1;
        if (!sample.m_unk08)
            wasInAir = true;
        else if (wasInAir)
            return i;
    }
    return -3;
}

}  // namespace

// ── Construction ────────────────────────────────────────────────────────────

/** pongLerpQueue::CopySamples @ 0x821D4110 | size: 0x4B4 (was atSingleton_4110_p46) */
pongLerpQueue* pongLerpQueue::CopySamples(const pongLerpQueue& other) {
    for (int i = 0; i < decltype(m_ring)::kCapacity; ++i)
        m_ring.m_entries[i].CopyFrom(other.m_ring.m_entries[i]);
    m_ring.m_writeIndex = other.m_ring.m_writeIndex;
    m_ring.m_readIndex  = other.m_ring.m_readIndex;
    m_ring.m_count      = other.m_ring.m_count;
    return this;
}

/** gdBallPredictData::CopyFrom @ 0x821D3E78 | size: 0x150 (was rage_3E78) */
gdBallPredictData* gdBallPredictData::CopyFrom(const gdBallPredictData& other) {
    m_initialAngularVelocity = other.m_initialAngularVelocity;
    m_initialVelocity        = other.m_initialVelocity;
    m_queue.CopySamples(other.m_queue);
    m_queue.m_sample.CopyFrom(other.m_queue.m_sample);
    m_unk2600   = other.m_unk2600;
    m_fudgeTime = other.m_fudgeTime;
    rage::BitSet_Assign(reinterpret_cast<rage::BitSetLayout*>(&m_pFlags),
                        reinterpret_cast<const rage::BitSetLayout*>(&other.m_pFlags));
    m_outcomeTime = other.m_outcomeTime;
    reinterpret_cast<pongBallHitData*>(m_hit)->CopyFrom(*reinterpret_cast<const pongBallHitData*>(other.m_hit));
    for (int i = 0; i < kMaxBounces; ++i)
        m_bounces[i] = other.m_bounces[i];
    m_bounceCount     = other.m_bounceCount;
    m_hasBounces      = other.m_hasBounces;
    m_onSampleExpired = other.m_onSampleExpired;
    return this;
}

/** gdBallPredictData::Construct @ 0x821D75B0 | size: 0xB8 (was pongNetMessageHolder_75B0) */
gdBallPredictData* gdBallPredictData::Construct() {
    m_initialAngularVelocity.x = m_initialAngularVelocity.y = m_initialAngularVelocity.z = 0.0f;
    m_initialVelocity.x = m_initialVelocity.y = m_initialVelocity.z = 0.0f;
    m_queue.Construct();
    m_fudgeTime = -1.0f;
    m_unk2600 = 0;
    new (&m_pFlags) pongnet_misc::TimedBitSet();
    reinterpret_cast<pongBallHitData*>(m_hit)->Construct();
    m_bounceCount = 0;
    m_hasBounces = 0;
    m_onSampleExpired = *reinterpret_cast<const pongSampleCallback*>(g_zeroVector);
    return this;
}

/** gdBallPredictData::Reset @ 0x821D7750 | size: 0xF0 (was game_7750). `caller` is only logged. */
void gdBallPredictData::Reset(const char* caller) {
    nop_8240E6D0("%s called BallPredictData::Reset() %s", caller, pongNet_GetTimeText(g_pPongNet));
    m_queue.m_ring.m_count = 0;
    m_queue.m_ring.m_readIndex = 0;
    m_queue.m_ring.m_writeIndex = 0;
    for (int i = 0; i < m_flagWordCount; ++i)
        GuestPtr<uint32_t>(m_pFlags)[i] = 0;
    m_outcomeTime = -1.0f;
    m_unk2600 = 0;
    m_fudgeTime = -1.0f;
    m_initialAngularVelocity = {};
    m_onSampleExpired = *reinterpret_cast<const pongSampleCallback*>(g_zeroVector);
    m_bounceCount = 0;
    m_hasBounces = 0;
}

// ── Adding and removing samples ─────────────────────────────────────────────

/**
 * gdBallPredictData::RemoveExpiredSamples @ 0x821D7840 | size: 0x278 (was gdBallPredictData_7840_wrh)
 *
 * Drops the first sample as long as the second one is due, and returns how
 * many went. Samples from the fudged contact on stay. With `record` each new
 * current sample goes to the replay.
 */
int gdBallPredictData::RemoveExpiredSamples(bool record) {
    auto& ring = m_queue.m_ring;
    int removed = 0;
    while (ring.m_count > 1) {
        if (!(MatchTime() >= ring.At(1).m_time))
            break;
        if (!(m_fudgeTime < 0.0f) && !(ring.At(0).m_time < m_fudgeTime))
            break;

        if (record) {
            pongLerpPoint point;
            point.m_time    = ring.At(1).m_time;
            point.m_unk04   = ring.At(1).m_unk04;
            point.m_blended = ring.At(1).m_position;
            point.m_stepped = ring.At(0).m_angularVelocity;
            void* replay = GuestPtr<void>(g_pReplayMgr);
            if (FieldAt<uint32_t>(replay, kReplayIsPlaying) == 0)
                pongReplay_RecordBallPoint(static_cast<pongReplayBuffers*>(replay), &point);
        }
        if (m_onSampleExpired.m_kind != 0)
            reinterpret_cast<netCallback*>(&m_onSampleExpired)->Invoke(&ring.At(0));
        ring.PopFront();
        ++removed;
    }
    return removed;
}

/** pongReplay_RecordBallPoint @ 0x821CD0F8 | size: 0x6C (was util_D0F8) */
void pongReplay_RecordBallPoint(pongReplayBuffers* replay, const pongLerpPoint* point) {
    if (replay->m_ballPoints.m_count == pongLerpPointRing::kCapacity)
        replay->m_ballPoints.PopFront();
    pongLerpPoint_InsertByTime(&replay->m_ballPoints, point);
}

/** gdBallPredictData::TruncateAfter @ 0x821D7AB8 | size: 0x158 (was gdBallPredictData_7AB8_fw) */
int gdBallPredictData::TruncateAfter(int32_t index) {
    auto& ring = m_queue.m_ring;
    int removed = 0;
    while (ring.m_count > index + 1) {
        const int32_t last = ring.m_count - 1;
        if (ring.At(last).m_unk08) {
            const float time = ring.At(last).m_time;
            for (int32_t i = 0; i < m_bounceCount; ++i) {
                if (m_bounces[i].m_time == time) {
                    for (; i < m_bounceCount; ++i)
                        m_bounces[i] = m_bounces[i + 1];
                    --m_bounceCount;
                    break;
                }
            }
        }
        m_queue.RemoveAt(last);
        ++removed;
    }
    return removed;
}

/** gdBallPredictData::PushSample @ 0x821D7C10 | size: 0x74 (was gdBallPredictData_7C10). Nothing happens when full. */
void gdBallPredictData::PushSample(const pongLerpEntry& sample) {
    if (pongLerpEntry* slot = m_queue.m_ring.PushSlot())
        slot->CopyFrom(sample);
}

/** gdBallPredictData::AppendRest @ 0x821D7C88 | size: 0x104 (was gdBallPredictData_7C88). The last sample again, one second later. */
void gdBallPredictData::AppendRest() {
    pongLerpEntry rest;
    rest.CopyFrom(m_queue.m_ring.At(m_queue.m_ring.m_count - 1));
    rest.m_time += 1.0f;
    rest.m_unk04 += 1.0f;
    rest.m_unk08 = 0;
    rest.m_unk0A = 0;
    m_unk2600 = 0;
    PushSample(rest);
    m_unk2600 = 1;
}

// ── Searching ───────────────────────────────────────────────────────────────

/** pongLerpEntry_IsAtTableEdge @ 0x821D70F8 | size: 0x1C8 (was phBoundCapsule_70F8_2hr) */
bool pongLerpEntry_IsAtTableEdge(const pongLerpEntry* sample) {
    const pongTableDims& table = *TableDims();
    const float radius = BallRadius();
    if (!sample->m_unk08 && !(sample->m_position.y <= table.m_surfaceY + radius))
        return false;

    const float halfX = table.m_extentX * 0.5f;
    const float halfZ = table.m_extentZ * 0.5f;
    const float x = std::fabs(sample->m_position.x);
    const float z = std::fabs(sample->m_position.z);
    const bool atSurface = std::fabs(table.m_surfaceY - (sample->m_position.y - radius)) < kTableEdgeHeight;
    const bool atSide = std::fabs(halfX - x) < kTableEdgeWidth;
    const bool atEnd  = std::fabs(halfZ - z) < kTableEdgeWidth;
    const bool insideX = x < halfX + kTableEdgeWidth;
    const bool insideZ = z < halfZ + kTableEdgeWidth;
    return (atSide && insideZ && atSurface) || (atEnd && insideX && atSurface);
}

/** gdBallPredictData::HasHitSinceLastFrame @ 0x821D7D90 | size: 0x144 (was pg_7D90_wrh) */
bool gdBallPredictData::HasHitSinceLastFrame() {
    auto& ring = m_queue.m_ring;
    const float now = MatchTime();
    for (int32_t i = 1; i < ring.m_count; ++i) {
        const pongLerpEntry& sample = ring.At(i);
        if (!(now >= sample.m_time))
            return false;
        if (FieldAt<float>(g_pongMatchTiming, 0x34) < sample.m_time && sample.m_unk09)
            return true;
    }
    return false;
}

/** gdBallPredictData::FindNearestToPlane @ 0x821D7FD8 | size: 0x18C (was phBoundCapsule_7FD8_wrh) */
pongLerpEntry* gdBallPredictData::FindNearestToPlane(const vec3* point, const vec3* normal,
                                                     bool onlyHittable, int32_t* outIndex) {
    auto& ring = m_queue.m_ring;
    float nearest = 0.0f;
    *outIndex = -1;
    for (int32_t i = 1; i < ring.m_count; ++i) {
        const pongLerpEntry& sample = ring.At(i);
        if (onlyHittable && !sample.IsHittable())
            continue;
        if (!(sample.m_time > 0.0f) || Dot(sample.m_velocity, *normal) >= 0.0f)
            continue;
        const vec3 offset = { sample.m_position.x - point->x, sample.m_position.y - point->y,
                              sample.m_position.z - point->z };
        const float distance = std::fabs(Dot(offset, *normal));
        if (*outIndex >= 0 && !(nearest > distance))
            continue;
        *outIndex = i;
        nearest = distance;
    }
    return *outIndex >= 0 ? &ring.At(*outIndex) : nullptr;
}

/** gdBallPredictData::FindNearestHittableSample @ 0x821D8298 | size: 0x1A8. Null and -1 if no sample is hittable. */
pongLerpEntry* gdBallPredictData::FindNearestHittableSample(const pongLerpEntry* sample,
                                                            int32_t* outIndex) {
    auto& ring = m_queue.m_ring;
    *outIndex = -1;
    const int32_t first = BallPath_FindFirstBounced(this);
    if (first < 0) {
        nop_8240E6D0("gdBallPredictData::FindNearestHittableSample - Could not find a hittable samples!");
        return nullptr;
    }
    int32_t last = BallPath_FindEndOfBounced(this, first) - 1;
    if (last < 0)
        last = ring.m_count - 1;

    int32_t nearest = first;
    float smallest = 0.0f;
    for (int32_t i = first; i == first || i <= last; ++i) {
        const vec3& position = ring.At(i).m_position;
        const vec3 offset = { position.x - sample->m_position.x, position.y - sample->m_position.y,
                              position.z - sample->m_position.z };
        const float distanceSquared = Dot(offset, offset);
        if (i == first || distanceSquared < smallest) {
            smallest = distanceSquared;
            nearest = i;
        }
    }
    *outIndex = nearest;
    return &ring.At(nearest);
}

/**
 * gdBallPredictData::FindBounceOnSide @ 0x821D8440 | size: 0xF8 (was atSingleton_8440_2hr)
 *
 * Index of the next bounce if it is on the given side. -2 if it is on the
 * other one, -1 if the ball falls below the floor first, -3 if there is none.
 */
int32_t gdBallPredictData::FindBounceOnSide(bool negativeZ, int32_t first) {
    const int32_t index = NextBounce(m_queue.m_ring, first);
    if (index < 0)
        return index;
    return (m_queue.m_ring.At(index).m_position.z < 0.0f) == negativeZ ? index : -2;
}

/** gdBallPredictData::FindFirstUnk09 @ 0x821D8538 | size: 0xA0 (was game_8538) */
int32_t gdBallPredictData::FindFirstUnk09(int32_t first) {
    auto& ring = m_queue.m_ring;
    for (int32_t i = first; i < ring.m_count; ++i) {
        const pongLerpEntry& sample = ring.At(i);
        if (sample.m_position.y <= 0.0f)
            return -1;
        if (sample.m_unk09)
            return i;
    }
    return -1;
}

/** gdBallPredictData::FindSideChange @ 0x821D85D8 | size: 0x120 (was atSingleton_85D8_2h). First sample beyond the net, -1 if there is none. */
int32_t gdBallPredictData::FindSideChange(int32_t first) {
    auto& ring = m_queue.m_ring;
    const float start = ring.At(first).m_position.z;
    if (start == 0.0f)
        return -1;
    for (int32_t i = first + 1; i < ring.m_count; ++i) {
        const pongLerpEntry& sample = ring.At(i);
        if (sample.m_position.y <= 0.0f)
            return -1;
        if ((sample.m_position.z > 0.0f) == (start < 0.0f))
            return i;
    }
    return -1;
}

/** gdBallPredictData::FindTableEdge @ 0x821D86F8 | size: 0xF0 (was phBoundCapsule_86F8_fw) */
int32_t gdBallPredictData::FindTableEdge(int32_t first, vec3* outPosition, vec3* outVelocity) {
    auto& ring = m_queue.m_ring;
    const int32_t count = ring.m_count;
    for (int32_t i = first; i < count; ++i) {
        const pongLerpEntry& sample = ring.At(i);
        if (sample.m_position.y <= 0.0f)
            return -1;
        if (pongLerpEntry_IsAtTableEdge(&sample)) {
            *outPosition = sample.m_position;
            *outVelocity = sample.m_velocity;
            return i;
        }
    }
    return -1;
}

/** gdBallPredictData::FindLeavingTable @ 0x821D87E8 | size: 0x138 (was gdBallPredictData_87E8_p46). First sample past an edge that is moving away. */
int32_t gdBallPredictData::FindLeavingTable(int32_t first) {
    auto& ring = m_queue.m_ring;
    const pongTableDims& table = *TableDims();
    for (int32_t i = first; i < ring.m_count; ++i) {
        const vec3& position = ring.At(i).m_position;
        const vec3& velocity = ring.At(i).m_velocity;
        if ((position.x > table.m_extentX * 0.5f && velocity.x > 0.0f)
            || (position.x < table.m_extentX * -0.5f && velocity.x < 0.0f)
            || (position.z > table.m_extentZ * 0.5f && velocity.z > 0.0f)
            || (position.z < table.m_extentZ * -0.5f && velocity.z < 0.0f)
            || (position.y < table.m_surfaceY && velocity.y < 0.0f)) {
            return i;
        }
    }
    return -1;
}

/** gdBallPredictData::FindBounceAtOrBefore @ 0x821D8920 | size: 0x70 (was gdBallPredictData_8920). 0 if there is none. */
int32_t gdBallPredictData::FindBounceAtOrBefore(int32_t index) {
    while (index > 0 && !m_queue.m_ring.At(index).m_unk08)
        --index;
    return index;
}

/**
 * gdBallPredictData::MayStillReachSide @ 0x821D8AD0 | size: 0x1A0 (was atSingleton_8AD0_2h)
 *
 * Judged from the last sample: false when it falls below the table, moves away
 * beyond an edge, or moves away on the other side.
 */
bool gdBallPredictData::MayStillReachSide(bool negativeZ) {
    const pongTableDims& table = *TableDims();
    const pongLerpEntry& last = m_queue.m_ring.At(m_queue.m_ring.m_count - 1);
    const vec3 position = last.m_position;
    const vec3 velocity = last.m_velocity;
    if (position.y < table.m_surfaceY - kTableMargin && velocity.y < 0.0f)
        return false;
    if (std::signbit(position.z) == std::signbit(velocity.z)) {
        if (std::fabs(position.z) > table.m_extentZ * 0.5f + kTableMargin)
            return false;
        if ((position.z < -1.0f) != negativeZ)
            return false;
    }
    if (std::signbit(position.x) == std::signbit(velocity.x)) {
        if (std::fabs(position.x) > table.m_extentX * 0.5f + kTableMargin)
            return false;
    }
    return true;
}

/** gdBallPredictData::GetNextVelocity @ 0x821D8C70 | size: 0x118 (was game_8C70). From the second sample, else from the physics. */
bool gdBallPredictData::GetNextVelocity(vec3* outVelocity, vec3* outAngularVelocity) {
    if (m_queue.m_ring.m_count > 1) {
        const pongLerpEntry& sample = m_queue.m_ring.At(1);
        *outVelocity = sample.m_velocity;
        *outAngularVelocity = sample.m_angularVelocity;
        return true;
    }
    return GetColliderVelocity(outVelocity, outAngularVelocity);
}

/** gdBallPredictData::GetCurrentVelocity @ 0x821D8D88 | size: 0x118 (was fxBallSplash2D_8D88). As above from the first sample. */
bool gdBallPredictData::GetCurrentVelocity(vec3* outVelocity, vec3* outAngularVelocity) {
    if (m_queue.m_ring.m_count > 1) {
        const pongLerpEntry& sample = m_queue.m_ring.At(0);
        *outVelocity = sample.m_velocity;
        *outAngularVelocity = sample.m_angularVelocity;
        return true;
    }
    return GetColliderVelocity(outVelocity, outAngularVelocity);
}

/** BallPath_MeanVelocity @ 0x821D8EA0 | size: 0x214 (was pongCameraMgr_8EA0_wrh) */
float* BallPath_MeanVelocity(float* out, const gdBallPredictData* path) {
    auto& ring = const_cast<gdBallPredictData*>(path)->m_queue.m_ring;
    const int32_t count = ring.m_count / 2;
    float x = 0.0f;
    float z = 0.0f;
    for (int32_t i = 0; i < count; ++i) {
        x += ring.At(i).m_velocity.x;
        z += ring.At(i).m_velocity.z;
    }
    if (count > 0) {
        const float scale = 1.0f / static_cast<float>(count);
        x *= scale;
        z *= scale;
    }
    out[0] = x;
    out[1] = z;
    return out;
}

// ── Bounces on the table ────────────────────────────────────────────────────

/** gdBallPredictData::FindNextBounce @ 0x821D93F0 | size: 0xC8 (was ballPredict_93F0_2hr) */
int32_t gdBallPredictData::FindNextBounce(int32_t first) {
    return NextBounce(m_queue.m_ring, first);
}

/** The side is compared with +0x40 of the match data. Part of the two callers below. */
void gdBallPredictData::AddBounce(int32_t index) {
    const pongLerpEntry& sample = m_queue.m_ring.At(index);
    pongPredictedBounce& bounce = m_bounces[m_bounceCount++];
    bounce.m_time = sample.m_time;
    bounce.m_isServerSide = g_pGameData->m_unk40[0] == (sample.m_position.z > 0.0f ? 1 : 0);
}

/** gdBallPredictData::CollectBounces @ 0x821D90B8 | size: 0x108 (was ballPredict_90B8_fw) */
void gdBallPredictData::CollectBounces() {
    m_bounceCount = 0;
    for (int32_t i = FindNextBounce(0); i >= 0; i = FindNextBounce(i))
        AddBounce(i);
    m_hasBounces = 1;
}

/** gdBallPredictData::CollectNewBounces @ 0x821D92E8 | size: 0x108 (was ballPredict_92E8_fw) */
void gdBallPredictData::CollectNewBounces(int32_t sampleCount) {
    if (!m_hasBounces)
        return;
    int32_t first = m_queue.m_ring.m_count - sampleCount;
    if (first < 0)
        first = 0;
    for (int32_t i = FindNextBounce(first); i >= 0; i = FindNextBounce(i))
        AddBounce(i);
}

/** gdBallPredictData::CountExpiredBounces @ 0x821D91C0 | size: 0x78 (was gdBallPredictData_91C0_p46) */
void gdBallPredictData::CountExpiredBounces(int32_t* outServerSide, int32_t* outOtherSide) {
    *outOtherSide = 0;
    *outServerSide = 0;
    for (int32_t i = 0; i < m_bounceCount; ++i) {
        if (MatchTime() >= m_bounces[i].m_time)
            ++*(m_bounces[i].m_isServerSide ? outServerSide : outOtherSide);
    }
}

/** gdBallPredictData::LogBounces @ 0x821D9238 | size: 0xAC (was atSingleton_9238_h) */
void gdBallPredictData::LogBounces() {
    int32_t serverSide = 0;
    int32_t otherSide = 0;
    for (int32_t i = 0; i < m_bounceCount; ++i)
        ++(m_bounces[i].m_isServerSide ? serverSide : otherSide);
    nop_8240E6D0("num table bounces accumulated <%d,%d>", serverSide, otherSide);
    CountExpiredBounces(&serverSide, &otherSide);
    nop_8240E6D0("num table bounces expired <%d,%d>", serverSide, otherSide);
}

// ── Fudging ─────────────────────────────────────────────────────────────────

/**
 * BallFudge_MovePositions @ 0x82288C68 | size: 0x4A8 (was gdBallPredictData_8C68)
 *
 * The offset grows from nothing at the last bounce to all of it at `index`.
 * The velocities follow from the new positions. What comes after `index` is
 * dropped, and `contact` receives the changed sample.
 */
void BallFudge_MovePositions(pongLerpEntry* contact, const vec3* position, int32_t index,
                             int32_t queue) {
    gdBallPredictData* path = Path(queue);
    auto& ring = path->m_queue.m_ring;
    if (index < 1 || !ring.At(index).IsHittable()) {
        nop_8240E6D0("Not fudging ball position because %s (idx==%d)",
                     index < 1 ? "lastIdx<1" : "sample is not hittable", index);
        return;
    }

    const vec3& target = ring.At(index).m_position;
    const vec3 offset = { position->x - target.x, position->y - target.y, position->z - target.z };
    const int32_t bounce = path->FindBounceAtOrBefore(index);
    const float endTime   = ring.At(index).m_time;
    const float startTime = ring.At(bounce).m_time;
    for (int32_t i = bounce + 1; i <= index; ++i) {
        pongLerpEntry& sample = ring.At(i);
        const float t = i == index ? 1.0f : (sample.m_time - startTime) / (endTime - startTime);
        sample.m_position.x += offset.x * t;
        sample.m_position.y += offset.y * t;
        sample.m_position.z += offset.z * t;
        if (i > 0) {
            const pongLerpEntry& previous = ring.At(i - 1);
            const float rate = 1.0f / (sample.m_time - previous.m_time);
            sample.m_velocity.x = (sample.m_position.x - previous.m_position.x) * rate;
            sample.m_velocity.y = (sample.m_position.y - previous.m_position.y) * rate;
            sample.m_velocity.z = (sample.m_position.z - previous.m_position.z) * rate;
        }
        if (i == index) {
            contact->m_unk08           = sample.m_unk08;
            contact->m_unk09           = sample.m_unk09;
            contact->m_position        = sample.m_position;
            contact->m_velocity        = sample.m_velocity;
            contact->m_angularVelocity = sample.m_angularVelocity;
        }
    }
    path->TruncateAfter(index);
}

/**
 * BallFudge_MoveTimes @ 0x82289110 | size: 0x4B0 (was gdBallPredictData_9110)
 *
 * With `wholeFrames` the contact is first moved to a whole number of frames
 * from now. The times between the last bounce and `index` are stretched.
 */
void BallFudge_MoveTimes(pongLerpEntry* contact, int32_t index, bool wholeFrames, int32_t queue) {
    const float now = MatchTime();
    const float contactTime = contact->m_time;
    float remaining = contactTime - now;
    if (wholeFrames) {
        const int32_t rate = static_cast<int32_t>(FieldAt<float>(g_pShell, 0x208) + 0.5f);
        const float frame = 1.0f / static_cast<float>(rate);
        const float frames = remaining / frame;
        const int32_t rounded = static_cast<int32_t>(frames < 0.0f ? frames - 0.5f : frames + 0.5f);
        remaining = static_cast<float>(rounded) * frame;
    }

    gdBallPredictData* path = Path(queue);
    auto& ring = path->m_queue.m_ring;
    if (index < 1 || !ring.At(index).IsHittable()) {
        nop_8240E6D0("Not fudging ball timestamps because %s (idx==%d)",
                     index < 1 ? "lastIdx<1" : "sample is not hittable", index);
        return;
    }
    if (std::fabs(ring.At(index).m_time - contactTime) > 1e-6f)
        nop_8240E6D0("Samples don't quite match!");

    const int32_t bounce = path->FindBounceAtOrBefore(index);
    const float startTime = ring.At(bounce).m_time;
    const float endTime   = ring.At(index).m_time;
    const float newTime   = now + remaining;
    for (int32_t i = bounce + 1; i <= index; ++i) {
        float& time = ring.At(i).m_time;
        const float t = i == index ? 1.0f : (time - startTime) / (endTime - startTime);
        time = (newTime - startTime) * t + startTime;
    }
    contact->m_time = newTime;
    path->m_fudgeTime = newTime;
}

/** BallFudge_Copy @ 0x822895C0 | size: 0x174 (was gdBallPredictData_95C0) */
void BallFudge_Copy(int32_t from, int32_t to) {
    gdBallPredictData* source = Path(from);
    gdBallPredictData* target = Path(to);
    auto& ring = source->m_queue.m_ring;
    if (!(source->m_fudgeTime > 0.0f) || ring.m_count <= 2 || target->m_queue.m_ring.m_count <= 2)
        return;

    // The last sample is the one AppendRest has added.
    pongLerpEntry contact;
    contact.CopyFrom(ring.At(ring.m_count - 2));
    int32_t index = -1;
    target->FindNearestHittableSample(&contact, &index);
    if (index > 0) {
        const vec3 position = contact.m_position;
        BallFudge_MovePositions(&contact, &position, index, to);
        BallFudge_MoveTimes(&contact, index, false, to);
        target->AppendRest();
    }
}

/** netPlayerHitRecord::MergeHit @ 0x82282A50 | size: 0x200 (was gdBallPredictData_2A50_g) */
bool netPlayerHitRecord::MergeHit(float mergeTime, const netBallHitData& hit, bool isBlended) {
    auto* const state = static_cast<pongLerpCorrection*>(g_pBallPredictManager);
    // The hit that the corrected path was made from.
    const auto& known = *reinterpret_cast<const netBallHitData*>(Path(1)->m_hit + 0x10);
    if (known.UpdateCount() == hit.UpdateCount() || netBallHitData_IsEqual(&hit, &known)) {
        return false;
    }

    const bool wasLocked = m_isLockingEnabled && m_isLocked;
    if (m_isLockingEnabled) {
        m_isLocked = false;
    } else {
        nop_8240E6D0("Cannot Lock when Unlock is not enabled");
    }
    m_hit = hit;
    if (wasLocked) {
        if (m_isLockingEnabled) {
            m_isLocked = true;
        } else {
            nop_8240E6D0("Cannot Lock when Lock is not enabled");
        }
    }

    const float hitTime = lbl_82606574;
    GuestPtr<gdReplayMgr>(g_pReplayMgr)->PurgeReplaySampleBallAfterTime(hitTime);

    // The path that was shown so far is what the new one is faded in from.
    std::swap(state->m_pTarget, state->m_pCorrected);
    auto& ring = Path(0)->m_queue.m_ring;
    if (ring.m_count > 1) {
        state->m_duration  = mergeTime;
        state->m_rate      = 1.0f / mergeTime;
        state->m_startTime = ring.At(1).m_time;
    } else {
        state->m_duration  = 0.0f;
        state->m_rate      = 0.0f;
        state->m_startTime = 0.0f;
    }

    const bool isLaunched = reinterpret_cast<pongShot*>(this)->Launch(hitTime, true, false, false);
    BallFudge_Copy(0, 1);
    BallPath_Advance(1, true);
    if (isBlended) {
        pongLerpQueue_BlendToTarget(g_pBallPredictManager);
    }
    return isLaunched;
}

/**
 * SwingPlan::FudgeBall @ 0x820D6B90 | size: 0x18C (was gdBallPredictData_6B90)
 *
 * Moves the ball so that it touches the racket of this plan: its centre comes
 * to lie one radius off the face that is turned to the net.
 */
void SwingPlan::FudgeBall() {
    if (!pongPlayer_IsLocoStateReady(this)) {
        nop_8240E6D0("DoBallFudge - skipping");
        return;
    }
    vec3 normal = m_matrix[2];
    const vec3& origin = m_matrix[3];
    if (std::signbit(origin.z) == std::signbit(normal.z))
        normal = { -normal.x, -normal.y, -normal.z };
    const float distance = BallRadius() + kRacketThickness;
    const vec3 position = { origin.x + normal.x * distance, origin.y + normal.y * distance,
                            origin.z + normal.z * distance };

    int32_t index = -1;
    if (!Path(1)->FindNearestHittableSample(&m_snapshot, &index)) {
        nop_8240E6D0("Not fudging position/time because we could not find a suitable index");
        return;
    }
    BallFudge_MovePositions(&m_snapshot, &position, index, 1);
    BallFudge_MoveTimes(&m_snapshot, index, true, 1);
    gdBallPredictData* path = Path(1);
    if (path->m_queue.m_ring.m_count != decltype(path->m_queue.m_ring)::kCapacity)
        path->AppendRest();
    BallFudge_Copy(1, 0);
}

/** pcrSwingSolver::FudgeBall @ 0x820D95E0 | size: 0x150 (was gdBallPredictData_95E0). Keeps the contact for the replay too. */
void pcrSwingSolver::FudgeBall() {
    m_plan.FudgeBall();
    if (!pongPlayer_IsLocoStateReady(&m_plan))
        return;
    auto* replay = GuestPtr<pongReplayBuffers>(g_pReplayMgr);
    if (FieldAt<uint32_t>(replay, kReplayIsPlaying) != 0
        || replay->m_fudgeCount >= pongReplayBuffers::kMaxFudges)
        return;
    pongReplayFudge& record = replay->m_fudges[replay->m_fudgeCount++];
    // The original tests the snapshot's time again and would read a null snapshot.
    record.m_time = m_plan.m_snapshot.m_time;
    for (int i = 0; i < 4; ++i)
        record.m_matrix[i] = m_plan.m_matrix[i];
    record.m_ballPosition = m_plan.m_snapshot.m_position;
}

// ── gdBallPredictManager ────────────────────────────────────────────────────

static uint32_t CreatePath() {
    return AddressOf(static_cast<gdBallPredictData*>(::operator new(sizeof(gdBallPredictData)))->Construct());
}

/** gdBallPredictManager::gdBallPredictManager @ 0x821D30A8 | size: 0x11C (was pongNetMessageHolder_30A8_h) */
pongLerpCorrection* BallPath_Construct(pongLerpCorrection* state) {
    FieldAt<uint32_t>(state, 0) = 0x8203DF30;
    state->m_duration = state->m_rate = state->m_startTime = 0.0f;
    state->m_serverSideBounces = 0;
    state->m_sampleTime = 0.0f;
    state->m_otherSideBounces = 0;
    for (int i = 0; i < 2; ++i) {
        (&state->m_pTarget)[i] = CreatePath();
        (&state->m_pTargetCopies[0])[i * 2] = CreatePath();
        (&state->m_pTargetCopies[0])[i * 2 + 1] = CreatePath();
    }
    return state;
}

static void DeletePath(uint32_t address) {
    if (address == 0)
        return;
    gdBallPredictData* const path = GuestPtr<gdBallPredictData>(address);
    rage::ReleaseSingleton(path->m_hit);
    if (path->m_pFlags != 0)
        delete[] GuestPtr<uint32_t>(path->m_pFlags);
    path->m_pFlags = 0;
    rage_free(path);
}

/** gdBallPredictManager::~gdBallPredictManager @ 0x821D3218 | size: 0x174 (was atSingleton_3218_g) */
void BallPath_Destruct(pongLerpCorrection* state) {
    FieldAt<uint32_t>(state, 0) = 0x8203DF30;
    for (int i = 0; i < 2; ++i) {
        DeletePath((&state->m_pTarget)[i]);
        DeletePath((&state->m_pTargetCopies[0])[i * 2]);
        DeletePath((&state->m_pTargetCopies[0])[i * 2 + 1]);
    }
    FieldAt<uint32_t>(state, 0) = 0x820276C4;
}

/** The deleting destructor. @ 0x821D31C8 | size: 0x50 (was gdBallPredictManager_vfn_0) */
pongLerpCorrection* BallPath_DeletingDestructor(pongLerpCorrection* state, int32_t flags) {
    BallPath_Destruct(state);
    if (flags & 1)
        rage_free(state);
    return state;
}

/** BallPath_GetNext @ 0x821D36F8 | size: 0x168 (was pongLerpQueue_36F8_g) */
void BallPath_GetNext(pongLerpCorrection* state, pongLerpEntry* outSample) {
    const bool isFading = pongLerpQueue_CheckTimeWindow(state);
    const pongLerpEntry& corrected = GuestPtr<gdBallPredictData>(state->m_pCorrected)->m_queue.m_ring.At(1);
    if (!isFading) {
        outSample->CopyFrom(corrected);
        return;
    }
    const pongLerpEntry& target = GuestPtr<gdBallPredictData>(state->m_pTarget)->m_queue.m_ring.At(1);
    outSample->Blend((corrected.m_time - state->m_startTime) * state->m_rate, target, corrected);
}

/** BallPath_CopyForFrame @ 0x821D3E10 | size: 0x64 (was rage_3E10) */
void BallPath_CopyForFrame(pongLerpCorrection* state) {
    GuestPtr<gdBallPredictData>(state->m_pCorrectedCopies[g_phFrameIndex])
        ->CopyFrom(*GuestPtr<gdBallPredictData>(state->m_pCorrected));
    GuestPtr<gdBallPredictData>(state->m_pTargetCopies[g_phFrameIndex])
        ->CopyFrom(*GuestPtr<gdBallPredictData>(state->m_pTarget));
}
