/**
 * pong_lerp_queue.cpp — Timed snapshots and the functions that blend them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/pong_lerp_queue.hpp"

#include "anim/pcr_swing.hpp"
#include "game/match/match_timing.hpp"
#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_network_io.hpp"
#include "game/player/pong_player_internal.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/rounded_product.hpp"
#include "rage/misc/rage_cm_types.hpp"

#include <cmath>
#include <cstring>
#include <initializer_list>

using namespace pongGuest;

extern uint8_t g_isReplayInterpolationDisabled;        // @ 0x8260648C  zero in the image

namespace {

float Mix(float a, float b, float t) {
    return __builtin_fmaf(b - a, t, a);
}

// Blends along the shorter arc.
void BlendRotation(float* out, float t, const float* a, const float* b) {
    float from[4] = { a[0], a[1], a[2], a[3] };
    const float dot = b[1] * a[1] + b[2] * a[2] + b[3] * a[3] + b[0] * a[0];
    if (dot < 0.0f) {
        for (float& component : from)
            component = -component;
    }
    Quat_Slerp(out, t, from, b);
}

}  // namespace

/** gdBallPredictSample::CopyFrom @ 0x820D6E58 | size: 0x84 */
void gdBallPredictSample::CopyFrom(const gdBallPredictSample& source) {
    m_time     = source.m_time;
    m_simulationTime = source.m_simulationTime;
    m_isTableBounce = source.m_isTableBounce;
    m_isNetHit = source.m_isNetHit;
    m_isInReach = source.m_isInReach;
    m_position = source.m_position;
    m_velocity = source.m_velocity;
    m_angularVelocity = source.m_angularVelocity;
    for (int i = 0; i < 4; ++i)
        m_rotation[i] = source.m_rotation[i];
}

namespace {

// The two flags of a snapshot as they are sent.
enum SnapshotBits : uint8_t { kSnapshotIsNetHit = 1 << 0, kSnapshotIsInReach = 1 << 1 };

void AppendVector(rage::netBitBuffer* buffer, const vec3& vector) {
    buffer->AppendFloat(vector.x);
    buffer->AppendFloat(vector.y);
    buffer->AppendFloat(vector.z);
}

}  // namespace

/** gdBallPredictSample::ReadFrom @ 0x821D6F40 | size: 0xD0 (was SinglesNetworkClient_6F40) */
void gdBallPredictSample::ReadFrom(rage::netBitBuffer* buffer) {
    buffer->ReadFloat(&m_time);
    buffer->ReadFloat(&m_simulationTime);
    uint8_t bits = 0;
    buffer->ReadU8(&bits, 8);
    ReadVector3FromNetwork(buffer, &m_position);
    ReadVector3FromNetwork(buffer, &m_velocity);
    ReadVector3FromNetwork(buffer, &m_angularVelocity);
    buffer->ReadBytes(m_rotation, sizeof(m_rotation));
    m_isTableBounce = 0;
    m_isNetHit = (bits & kSnapshotIsNetHit) != 0;
    m_isInReach = (bits & kSnapshotIsInReach) != 0;
}

/** gdBallPredictSample::WriteTo @ 0x821D7010 | size: 0xE8 (was SinglesNetworkClient_7010_g) */
void gdBallPredictSample::WriteTo(rage::netBitBuffer* buffer) const {
    uint8_t bits = 0;
    if (m_isNetHit != 0) {
        bits |= kSnapshotIsNetHit;
    }
    if (m_isInReach != 0) {
        bits |= kSnapshotIsInReach;
    }
    buffer->AppendFloat(m_time);
    buffer->AppendFloat(m_simulationTime);
    buffer->AppendUnsigned(bits, 8);
    AppendVector(buffer, m_position);
    AppendVector(buffer, m_velocity);
    AppendVector(buffer, m_angularVelocity);
    buffer->AppendBytes(m_rotation, sizeof(m_rotation));
}

/**
 * gdBallPredictSample::Blend @ 0x821D72C0 | size: 0x1A0
 *
 * The velocities and two of the bytes come from the first entry. The
 * byte at +0x0A stays set only if it is set, and the one at +0x08 clear, in
 * both entries.
 */
void gdBallPredictSample::Blend(float t, const gdBallPredictSample& first, const gdBallPredictSample& second) {
    m_time          = Mix(first.m_time, second.m_time, t);
    m_simulationTime = Mix(first.m_simulationTime, second.m_simulationTime, t);
    m_position.x    = Mix(first.m_position.x, second.m_position.x, t);
    m_position.y    = Mix(first.m_position.y, second.m_position.y, t);
    m_position.z    = Mix(first.m_position.z, second.m_position.z, t);
    m_position.w = Mix(first.m_position.w, second.m_position.w, t);
    m_velocity = first.m_velocity;
    m_angularVelocity = first.m_angularVelocity;
    m_isTableBounce = first.m_isTableBounce;
    m_isNetHit = first.m_isNetHit;
    m_isInReach = first.m_isInReach && !first.m_isTableBounce && second.m_isInReach && !second.m_isTableBounce;
    BlendRotation(m_rotation, t, first.m_rotation, second.m_rotation);
}

/**
 * gdBallPredictSample::BlendKeepHeight @ 0x821D7460 | size: 0x150
 *
 * The byte at +0x0A depends on the first entry only.
 */
void gdBallPredictSample::BlendKeepHeight(float t, const gdBallPredictSample& first,
                                          const gdBallPredictSample& second) {
    m_time       = Mix(first.m_time, second.m_time, t);
    m_simulationTime = Mix(first.m_simulationTime, second.m_simulationTime, t);
    m_position.x = Mix(first.m_position.x, second.m_position.x, t);
    m_position.y = first.m_position.y;
    m_position.z = Mix(first.m_position.z, second.m_position.z, t);
    m_velocity = first.m_velocity;
    m_angularVelocity = first.m_angularVelocity;
    m_isTableBounce = first.m_isTableBounce;
    m_isNetHit = first.m_isNetHit;
    m_isInReach = first.m_isInReach && !first.m_isTableBounce;
    BlendRotation(m_rotation, t, first.m_rotation, second.m_rotation);
}

namespace {

/**
 * Indices count from the oldest entry. A time outside the queue gives the
 * first or last pair with a fraction of 0 or 1. If no pair fits, which needs
 * unordered times, the outputs keep their values and the result is still true.
 */
template <typename Ring>
bool FindNeighbors(Ring& ring, float time, int32_t* outFirst, int32_t* outSecond, float* outT) {
    const int32_t count = ring.m_count;
    if (count == 0) {
        rage_DebugLog("pongLerpQueue::FindNeighborIndices - queue is empty!");
        return false;
    }
    if (count < 2) {
        rage_DebugLog("Lerp Queue GetCount<2");
        *outFirst  = 0;
        *outSecond = 0;
        *outT      = 0.0f;
        return true;
    }
    if (time < ring.At(0).m_time) {
        rage_DebugLog("Lerp Queue t<GetMinT()");
        *outFirst  = 0;
        *outSecond = 1;
        *outT      = 0.0f;
        return true;
    }
    if (time > ring.At(count - 1).m_time) {
        rage_DebugLog("Lerp Queue t>GetMaxT()");
        *outFirst  = count - 2;
        *outSecond = count - 1;
        *outT      = 1.0f;
        return true;
    }

    for (int32_t i = 0; i < count - 1; ++i) {
        const float start = ring.At(i).m_time;
        const float end   = ring.At(i + 1).m_time;
        if (start <= time && end >= time) {
            const float span = end - start;
            *outT      = span > 0.0f ? (time - start) / span : 1.0f;
            *outFirst  = i;
            *outSecond = i + 1;
            break;
        }
    }
    return true;
}

}  // namespace

/** pongLerpQueue::FindNeighborIndices @ 0x821D96A0 | size: 0x2FC */
bool pongLerpQueue::FindNeighborIndices(float time, int32_t* outFirst, int32_t* outSecond,
                                        float* outT) {
    return FindNeighbors(m_ring, time, outFirst, outSecond, outT);
}

/** replayBallRing_FindNeighborIndices @ 0x821CFB60 | size: 0x304 (was pongLerpQueue_FindNeighborIndices_FB60) */
bool replayBallRing_FindNeighborIndices(replayBallRing* ring, float time, int32_t* outFirst,
                                        int32_t* outSecond, float* outT) {
    return FindNeighbors(*ring, time, outFirst, outSecond, outT);
}

/** replayNetRing_FindNeighborIndices @ 0x821CF698 | size: 0x2FC (was pongLerpQueue_FindNeighborIndices) */
bool replayNetRing_FindNeighborIndices(replayNetRing* ring, float time, int32_t* outFirst,
                                       int32_t* outSecond, float* outT) {
    return FindNeighbors(*ring, time, outFirst, outSecond, outT);
}

/** replayCrowd_FindNeighborIndices @ 0x821CFE68 | size: 0x2FC (was pongLerpQueue_FindNeighborIndices_FE68) */
bool replayCrowd_FindNeighborIndices(replayCrowdRing* ring, float time, int32_t* outFirst,
                                     int32_t* outSecond, float* outT) {
    return FindNeighbors(*ring, time, outFirst, outSecond, outT);
}

/** pongLerpQueue::pongLerpQueue @ 0x821D7668 | size: 0xE8 (was pongNetMessageHolder_7668_2hr) */
pongLerpQueue::pongLerpQueue() {
    for (gdBallPredictSample& entry : m_ring.m_entries)
        entry.Clear();
    m_ring.m_count = 0;
    m_ring.m_readIndex = 0;
    m_ring.m_writeIndex = 0;
    m_sample.Clear();
}

/** pongLerpQueue::SampleTo @ 0x821D95A8 | size: 0xF8 (was pongLerpQueue_95A8) */
void pongLerpQueue::SampleTo(float time, gdBallPredictSample* outSample) {
    int32_t first = -1;
    int32_t second = -1;
    float fraction = 0.0f;
    if (!FindNeighborIndices(time, &first, &second, &fraction))
        return;
    outSample->Blend(fraction, m_ring.At(first), m_ring.At(second));
}

/** pongLerpQueue::RemoveAt @ 0x821D99A0 | size: 0x134 (was gdBallPredictData_99A0_2hr). Closes the gap that the entry leaves. */
void pongLerpQueue::RemoveAt(int32_t index) {
    for (int32_t i = index + 1; i < m_ring.m_count; ++i)
        m_ring.At(i - 1).CopyFrom(m_ring.At(i));
    --m_ring.m_count;
    m_ring.m_writeIndex = m_ring.m_writeIndex == 0 ? m_ring.kCapacity - 1 : m_ring.m_writeIndex - 1;
}

/**
 * pongLerpQueue::Sample @ 0x821D94B8 | size: 0xF0
 *
 * Returns m_sample, which keeps its previous contents if the queue is empty.
 */
gdBallPredictSample* pongLerpQueue::Sample(float time) {
    int32_t first = -1, second = -1;
    float t = 0.0f;
    if (FindNeighborIndices(time, &first, &second, &t))
        m_sample.Blend(t, m_ring.At(first), m_ring.At(second));
    return &m_sample;
}

/**
 * SwingPlan_UpdateInTime @ 0x820D6EE0 | size: 0x68 (was pongLerpQueue_UpdateFlags)
 *
 * Sets flag bit 1 while the snapshot lies more than minimumTime ahead of the
 * match clock and more than one frame is left until the start; else clears it.
 */
void SwingPlan_UpdateInTime(SwingPlan* state, float minimumTime) {
    const float timeLeft = state->m_snapshot.m_time - g_pongMatchTiming->m_time;
    if (timeLeft > minimumTime && state->m_timeUntilStart > g_cm_frameTime)
        state->m_flags |= 0x02;
    else
        state->m_flags &= 0xFD;
}

/**
 * gdBallPredictManager_IsCorrecting @ 0x821D3390 | size: 0x7C (was pongLerpQueue_CheckTimeWindow)
 *
 * Whether the second oldest snapshot to correct is still within the duration.
 */
bool gdBallPredictManager_IsCorrecting(const gdBallPredictManager* correction) {
    auto& ring = correction->GetCorrectedPath()->m_queue.m_ring;
    if (ring.m_count <= 1)
        return false;
    return ring.At(1).m_time - correction->m_startTime < correction->m_duration;
}

/**
 * gdBallPredictManager_BlendToTarget @ 0x821D3410 (was pongLerpQueue_3410_g) | size: 0x2E4
 *
 * Blends the snapshots of the corrected queue, from the second on, with those
 * of the target queue. The weight of the target starts at 1 and falls with
 * the age of the snapshot. The target entry with the same index is used if its
 * time matches; otherwise the target queue is sampled. Afterwards the
 * correction is cleared.
 */
void gdBallPredictManager_BlendToTarget(gdBallPredictManager* correction) {
    if (!gdBallPredictManager_IsCorrecting(correction))
        return;

    auto& corrected = correction->GetCorrectedPath()->m_queue;
    auto& target    = correction->GetTargetPath()->m_queue;

    const int32_t count = corrected.m_ring.m_count;
    for (int32_t i = 1; i < count; ++i) {
        gdBallPredictSample& entry = corrected.m_ring.At(i);
        const float age = entry.m_time - correction->m_startTime;
        if (!(age < correction->m_duration))
            break;

        gdBallPredictSample sampled;
        const gdBallPredictSample* other = &target.m_ring.At(i);
        if (entry.m_time != other->m_time) {
            sampled.CopyFrom(*target.Sample(entry.m_time));
            other = &sampled;
        }

        gdBallPredictSample blended = {};
        blended.BlendKeepHeight(-__builtin_fmaf(correction->m_rate, age, -1.0f), entry, *other);
        entry.CopyFrom(blended);
    }

    correction->m_duration  = 0.0f;
    correction->m_rate      = 0.0f;
    correction->m_startTime = 0.0f;
}

/**
 * replayBallSample_CopyNearer @ 0x821CB3A0 | size: 0x78 (was pongLerpQueue_InterpolateLinear)
 *
 * Picks one end: start for t below 0.5, otherwise end.
 */
void replayBallSample_CopyNearer(replayBallSample* result, float t, const replayBallSample* start,
                                 const replayBallSample* end) {
    result->CopyFrom(t < 0.5f ? *start : *end);  // @ 0x8202D10C
}

/**
 * replayBallSample_Interpolate @ 0x821CB048 | size: 0xD8 (was pongLerpQueue_InterpolateSmooth)
 *
 * Blends the time and the first vector and takes the second from the end. The
 * float at +0x04 is 0 unless it is positive at both ends. A global byte
 * switches to replayBallSample_CopyNearer.
 */
void replayBallSample_Interpolate(replayBallSample* result, float t, const replayBallSample* start,
                                  const replayBallSample* end) {
    if (g_isReplayInterpolationDisabled) {
        replayBallSample_CopyNearer(result, t, start, end);
        return;
    }

    const vec3 from = start->m_position, to = end->m_position;
    result->m_time    = Mix(start->m_time, end->m_time, t);
    result->m_position = {
        from.x + rage::RoundedProduct(to.x - from.x, t),
        from.y + rage::RoundedProduct(to.y - from.y, t),
        from.z + rage::RoundedProduct(to.z - from.z, t),
        from.w + rage::RoundedProduct(to.w - from.w, t),
    };
    result->m_angularVelocity = end->m_angularVelocity;

    if (start->m_simulationTime > 0.0f && end->m_simulationTime > 0.0f)
        result->m_simulationTime = Mix(start->m_simulationTime, end->m_simulationTime, t);
    else
        result->m_simulationTime = 0.0f;
}

/**
 * replayBallSample_InterpolateWithBounce @ 0x821CB120 | size: 0x280 (was pongLerpQueue_B120_h)
 *
 * As replayBallSample_Interpolate, but the ball leaves the start with a speed. When it bounces there, off the
 * table or a paddle, that is the speed after it. Otherwise it changes from the speed before it to that after it.
 */
void replayBallSample_InterpolateWithBounce(replayBallSample* result, float t, const replayBallSample* previous,
                                            const replayBallSample* start, const replayBallSample* end) {
    if (g_isReplayInterpolationDisabled) {
        replayBallSample_CopyNearer(result, t, start, end);
        return;
    }

    // The value at +0x04 seems to be a better time, but not every point has it.
    const auto getSeconds = [](const replayBallSample* from, const replayBallSample* to) {
        return from->m_simulationTime > 0.0f && to->m_simulationTime > 0.0f ? to->m_simulationTime - from->m_simulationTime : to->m_time - from->m_time;
    };
    const auto combine = [](const vec3& a, const vec3& b, auto operation) {
        return vec3{operation(a.x, b.x), operation(a.y, b.y), operation(a.z, b.z), operation(a.w, b.w)};
    };

    result->m_time = Mix(start->m_time, end->m_time, t);
    result->m_simulationTime = start->m_simulationTime > 0.0f && end->m_simulationTime > 0.0f ? Mix(start->m_simulationTime, end->m_simulationTime, t) : 0.0f;
    const float secondsBefore = getSeconds(previous, start);
    const float secondsAfter = getSeconds(start, end);
    if (!(secondsBefore > 0.0f) || !(secondsAfter > 0.0f)) {
        replayBallSample_Interpolate(result, t, start, end);
        return;
    }
    const float elapsed = getSeconds(start, result);

    const auto getSpeed = [&](const replayBallSample* from, const replayBallSample* to, float seconds) {
        const float scale = 1.0f / seconds;
        return combine(from->m_position, to->m_position, [=](float a, float b) { return (b - a) * scale; });
    };
    const auto mix = [=](float a, float b) { return std::fma(b - a, t, a); };
    const vec3 before = getSpeed(previous, start, secondsBefore);
    const vec3 after = getSpeed(start, end, secondsAfter);
    vec3 speed;
    if ((before.y < 0.0f && after.y >= 0.0f) || (before.z < 0.0f && after.z >= 0.0f) ||
        (before.z >= 0.0f && after.z < 0.0f)) {
        speed = after;
        result->m_angularVelocity = end->m_angularVelocity;
    } else {
        speed = combine(before, after, mix);
        result->m_angularVelocity = combine(start->m_angularVelocity, end->m_angularVelocity, mix);
    }
    result->m_position = combine(start->m_position, speed, [=](float position, float v) {
        return rage::RoundedProduct(v, elapsed) + position;
    });
}

/**
 * pcrSwingSet_GetContactToleranceFrames @ 0x820EAE60 | size: 0x74 (was pongLerpQueue_CalculateFrameOffset)
 *
 * Frames of the clip that the fraction at +0x20 stands for, from 0 to one
 * less than their number.
 */
int pcrSwingSet_GetContactToleranceFrames(const pcrSwingSet* clip) {
    float scale = 1.0f / (1.0f - clip->m_contactFrameTolPct);
    if (scale < 1.0f)
        scale = 1.0f;

    const int32_t frames = clip->m_contactFrame;
    const int32_t offset = frames - static_cast<int32_t>(static_cast<float>(frames) / scale);
    if (offset < 0)
        return 0;
    return offset > frames - 1 ? frames - 1 : offset;
}

/** replayNetRing_Push @ 0x821CF998 | size: 0x74 (was pongLerpQueue_PushEntry) */
bool replayNetRing_Push(replayNetRing* ring, const replayNetSample* entry) {
    replayNetSample* slot = ring->PushSlot();
    if (!slot)
        return false;
    *slot = *entry;
    return true;
}

/** replayBallRing_Push @ 0x821CF1F8 | size: 0x9C (was pongLerpQueue_PushFullEntry) */
bool replayBallRing_Push(replayBallRing* ring, const replayBallSample* entry) {
    replayBallSample* slot = ring->PushSlot();
    if (!slot)
        return false;
    slot->CopyFrom(*entry);
    return true;
}

namespace {

// Of the rings with points and of those with three words.
bool Push(replayBallRing* ring, const replayBallSample* point) { return replayBallRing_Push(ring, point); }
bool Push(replayNetRing* ring, const replayNetSample* entry) { return replayNetRing_Push(ring, entry); }
void Copy(replayBallSample* to, const replayBallSample& from) { to->CopyFrom(from); }
void Copy(replayNetSample* to, const replayNetSample& from) { *to = from; }
void InsertAt(replayBallRing* ring, int32_t index, const replayBallSample* point) {
    replayBallRing_InsertAt(ring, index, point);
}
void InsertAt(replayNetRing* ring, int32_t index, const replayNetSample* entry) {
    replayNetRing_InsertAt(ring, index, entry);
}
bool FindIndices(replayBallRing* ring, float time, int32_t* outFirst, int32_t* outSecond, float* outT) {
    return replayBallRing_FindNeighborIndices(ring, time, outFirst, outSecond, outT);
}
bool FindIndices(replayNetRing* ring, float time, int32_t* outFirst, int32_t* outSecond, float* outT) {
    return replayNetRing_FindNeighborIndices(ring, time, outFirst, outSecond, outT);
}

/**
 * The newest entry is pushed once more to make room. If the ring is full it is
 * lost instead.
 */
template <typename Entry, int Capacity>
void MakeRoomAndInsert(pongRing<Entry, Capacity>* ring, int32_t index, const Entry* entry) {
    Push(ring, &ring->At(ring->m_count - 1));
    for (int32_t i = ring->m_count - 2; i > index; --i)
        Copy(&ring->At(i), ring->At(i - 1));
    Copy(&ring->At(index), *entry);
}

/** Keeps the entries in order of time; a new one comes after those of the same time. */
template <typename Entry, int Capacity>
void InsertByTime(pongRing<Entry, Capacity>* ring, const Entry* entry) {
    const int32_t count = ring->m_count;
    const float time = entry->m_time;
    if (count == 0 || time > ring->At(count - 1).m_time) {
        Push(ring, entry);
        return;
    }
    if (count == 1) {
        if (time >= ring->At(0).m_time)
            Push(ring, entry);
        else
            InsertAt(ring, 0, entry);
        return;
    }

    int32_t first;
    int32_t index = -1;
    float fraction;
    FindIndices(ring, time, &first, &index, &fraction);
    while (index < count && time == ring->At(index).m_time)
        ++index;
    if (index == count)
        Push(ring, entry);
    else
        InsertAt(ring, index, entry);
}

}  // namespace

/** replayBallRing_InsertAt @ 0x821CF298 | size: 0x400 (was pongLerpQueue_F298_2h) */
void replayBallRing_InsertAt(replayBallRing* ring, int32_t index, const replayBallSample* point) {
    MakeRoomAndInsert(ring, index, point);
}

/** replayBallRing_InsertByTime @ 0x821CE780 | size: 0x18C (was pongLerpQueue_E780) */
void replayBallRing_InsertByTime(replayBallRing* ring, const replayBallSample* point) {
    InsertByTime(ring, point);
}

/** replayNetRing_InsertAt @ 0x821CFA10 | size: 0x14C (was pongLerpQueue_FA10_2h) */
void replayNetRing_InsertAt(replayNetRing* ring, int32_t index, const replayNetSample* entry) {
    MakeRoomAndInsert(ring, index, entry);
}

/** replayNetRing_InsertByTime @ 0x821CEBA0 | size: 0x17C (was pongLerpQueue_EBA0) */
void replayNetRing_InsertByTime(replayNetRing* ring, const replayNetSample* entry) {
    InsertByTime(ring, entry);
}

// The fourth component of the vectors is not set.
pongReplayFudge::pongReplayFudge() : m_time(0.0f) {
    for (vec3* vector : {&m_reservedAfterTime, &m_reservedBeforeMatrix, &m_ballPosition}) {
        vector->x = 0.0f;
        vector->y = 0.0f;
        vector->z = 0.0f;
    }
    std::memcpy(m_matrix, &g_identityMatrix, sizeof(m_matrix));
}
