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

#include <cmath>
#include <cstring>
#include <initializer_list>

using namespace pongGuest;

extern uint8_t g_unk8260648C;                          // @ 0x8260648C  zero in the image
extern "C" const float g_identityMatrix[16];           // @ 0x825CB800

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

/** pongLerpEntry::CopyFrom @ 0x820D6E58 | size: 0x84 */
void pongLerpEntry::CopyFrom(const pongLerpEntry& source) {
    m_time     = source.m_time;
    m_unk04    = source.m_unk04;
    m_unk08    = source.m_unk08;
    m_unk09    = source.m_unk09;
    m_unk0A    = source.m_unk0A;
    m_position = source.m_position;
    m_velocity = source.m_velocity;
    m_angularVelocity = source.m_angularVelocity;
    for (int i = 0; i < 4; ++i)
        m_rotation[i] = source.m_rotation[i];
}

namespace {

// The two flags of a snapshot as they are sent.
enum SnapshotBits : uint8_t { kSnapshotUnk09 = 1 << 0, kSnapshotUnk0A = 1 << 1 };

void AppendVector(rage::netBitBuffer* buffer, const vec3& vector) {
    buffer->AppendFloat(vector.x);
    buffer->AppendFloat(vector.y);
    buffer->AppendFloat(vector.z);
}

}  // namespace

/** pongLerpEntry::ReadFrom @ 0x821D6F40 | size: 0xD0 (was SinglesNetworkClient_6F40) */
void pongLerpEntry::ReadFrom(rage::netBitBuffer* buffer) {
    buffer->ReadFloat(&m_time);
    buffer->ReadFloat(&m_unk04);
    uint8_t bits = 0;
    buffer->ReadU8(&bits, 8);
    ReadVector3FromNetwork(buffer, &m_position);
    ReadVector3FromNetwork(buffer, &m_velocity);
    ReadVector3FromNetwork(buffer, &m_angularVelocity);
    buffer->ReadBytes(m_rotation, sizeof(m_rotation));
    m_unk08 = 0;
    m_unk09 = (bits & kSnapshotUnk09) != 0;
    m_unk0A = (bits & kSnapshotUnk0A) != 0;
}

/** pongLerpEntry::WriteTo @ 0x821D7010 | size: 0xE8 (was SinglesNetworkClient_7010_g) */
void pongLerpEntry::WriteTo(rage::netBitBuffer* buffer) const {
    uint8_t bits = 0;
    if (m_unk09 != 0) {
        bits |= kSnapshotUnk09;
    }
    if (m_unk0A != 0) {
        bits |= kSnapshotUnk0A;
    }
    buffer->AppendFloat(m_time);
    buffer->AppendFloat(m_unk04);
    buffer->AppendUnsigned(bits, 8);
    AppendVector(buffer, m_position);
    AppendVector(buffer, m_velocity);
    AppendVector(buffer, m_angularVelocity);
    buffer->AppendBytes(m_rotation, sizeof(m_rotation));
}

/**
 * pongLerpEntry::Blend @ 0x821D72C0 | size: 0x1A0
 *
 * The velocities and two of the bytes come from the first entry. The
 * byte at +0x0A stays set only if it is set, and the one at +0x08 clear, in
 * both entries.
 */
void pongLerpEntry::Blend(float t, const pongLerpEntry& first, const pongLerpEntry& second) {
    m_time          = Mix(first.m_time, second.m_time, t);
    m_unk04         = Mix(first.m_unk04, second.m_unk04, t);
    m_position.x    = Mix(first.m_position.x, second.m_position.x, t);
    m_position.y    = Mix(first.m_position.y, second.m_position.y, t);
    m_position.z    = Mix(first.m_position.z, second.m_position.z, t);
    m_position._pad = Mix(first.m_position._pad, second.m_position._pad, t);
    m_velocity = first.m_velocity;
    m_angularVelocity = first.m_angularVelocity;
    m_unk08 = first.m_unk08;
    m_unk09 = first.m_unk09;
    m_unk0A = first.m_unk0A && !first.m_unk08 && second.m_unk0A && !second.m_unk08;
    BlendRotation(m_rotation, t, first.m_rotation, second.m_rotation);
}

/**
 * pongLerpEntry::BlendKeepHeight @ 0x821D7460 | size: 0x150
 *
 * The byte at +0x0A depends on the first entry only.
 */
void pongLerpEntry::BlendKeepHeight(float t, const pongLerpEntry& first,
                                    const pongLerpEntry& second) {
    m_time       = Mix(first.m_time, second.m_time, t);
    m_unk04      = Mix(first.m_unk04, second.m_unk04, t);
    m_position.x = Mix(first.m_position.x, second.m_position.x, t);
    m_position.y = first.m_position.y;
    m_position.z = Mix(first.m_position.z, second.m_position.z, t);
    m_velocity = first.m_velocity;
    m_angularVelocity = first.m_angularVelocity;
    m_unk08 = first.m_unk08;
    m_unk09 = first.m_unk09;
    m_unk0A = first.m_unk0A && !first.m_unk08;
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
        nop_8240E6D0("pongLerpQueue::FindNeighborIndices - queue is empty!");
        return false;
    }
    if (count < 2) {
        nop_8240E6D0("Lerp Queue GetCount<2");
        *outFirst  = 0;
        *outSecond = 0;
        *outT      = 0.0f;
        return true;
    }
    if (time < ring.At(0).m_time) {
        nop_8240E6D0("Lerp Queue t<GetMinT()");
        *outFirst  = 0;
        *outSecond = 1;
        *outT      = 0.0f;
        return true;
    }
    if (time > ring.At(count - 1).m_time) {
        nop_8240E6D0("Lerp Queue t>GetMaxT()");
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

/** pongLerpPoint_FindNeighborIndices @ 0x821CFB60 | size: 0x304 (was pongLerpQueue_FindNeighborIndices_FB60) */
bool pongLerpPoint_FindNeighborIndices(pongLerpPointRing* ring, float time, int32_t* outFirst,
                                       int32_t* outSecond, float* outT) {
    return FindNeighbors(*ring, time, outFirst, outSecond, outT);
}

/** pongLerpWords_FindNeighborIndices @ 0x821CF698 | size: 0x2FC (was pongLerpQueue_FindNeighborIndices) */
bool pongLerpWords_FindNeighborIndices(pongLerpWordRing* ring, float time, int32_t* outFirst,
                                       int32_t* outSecond, float* outT) {
    return FindNeighbors(*ring, time, outFirst, outSecond, outT);
}

/** replayCrowd_FindNeighborIndices @ 0x821CFE68 | size: 0x2FC (was pongLerpQueue_FindNeighborIndices_FE68) */
bool replayCrowd_FindNeighborIndices(replayCrowdRing* ring, float time, int32_t* outFirst,
                                     int32_t* outSecond, float* outT) {
    return FindNeighbors(*ring, time, outFirst, outSecond, outT);
}

/** pongLerpQueue::Construct @ 0x821D7668 | size: 0xE8 (was pongNetMessageHolder_7668_2hr) */
pongLerpQueue* pongLerpQueue::Construct() {
    for (pongLerpEntry& entry : m_ring.m_entries)
        entry.Clear();
    m_ring.m_count = 0;
    m_ring.m_readIndex = 0;
    m_ring.m_writeIndex = 0;
    m_sample.Clear();
    return this;
}

/** pongLerpQueue::SampleTo @ 0x821D95A8 | size: 0xF8 (was pongLerpQueue_95A8) */
void pongLerpQueue::SampleTo(float time, pongLerpEntry* outSample) {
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
pongLerpEntry* pongLerpQueue::Sample(float time) {
    int32_t first = -1, second = -1;
    float t = 0.0f;
    if (FindNeighborIndices(time, &first, &second, &t))
        m_sample.Blend(t, m_ring.At(first), m_ring.At(second));
    return &m_sample;
}

/**
 * pongLerpQueue_UpdateFlags @ 0x820D6EE0 | size: 0x68
 *
 * Sets flag bit 1 while the snapshot lies more than minimumTime ahead of the
 * match clock and more than one frame is left until the start; else clears it.
 */
void pongLerpQueue_UpdateFlags(SwingPlan* state, float minimumTime) {
    const float timeLeft = state->m_snapshot.m_time - static_cast<const pongMatchTiming*>(g_pongMatchTiming)->m_time;
    if (timeLeft > minimumTime && state->m_timeUntilStart > g_cm_frameTime)
        state->m_flags |= 0x02;
    else
        state->m_flags &= 0xFD;
}

/**
 * pongLerpQueue_CheckTimeWindow @ 0x821D3390 | size: 0x7C
 *
 * Whether the second oldest snapshot to correct is still within the duration.
 */
bool pongLerpQueue_CheckTimeWindow(const pongLerpCorrection* correction) {
    auto& ring = GuestPtr<gdBallPredictData>(correction->m_pCorrected)->m_queue.m_ring;
    if (ring.m_count <= 1)
        return false;
    return ring.At(1).m_time - correction->m_startTime < correction->m_duration;
}

/**
 * pongLerpQueue_BlendToTarget @ 0x821D3410 (was pongLerpQueue_3410_g) | size: 0x2E4
 *
 * Blends the snapshots of the corrected queue, from the second on, with those
 * of the target queue. The weight of the target starts at 1 and falls with
 * the age of the snapshot. The target entry with the same index is used if its
 * time matches; otherwise the target queue is sampled. Afterwards the
 * correction is cleared.
 */
void pongLerpQueue_BlendToTarget(void* object) {
    pongLerpCorrection* correction = static_cast<pongLerpCorrection*>(object);
    if (!pongLerpQueue_CheckTimeWindow(correction))
        return;

    auto& corrected = GuestPtr<gdBallPredictData>(correction->m_pCorrected)->m_queue;
    auto& target    = GuestPtr<gdBallPredictData>(correction->m_pTarget)->m_queue;

    const int32_t count = corrected.m_ring.m_count;
    for (int32_t i = 1; i < count; ++i) {
        pongLerpEntry& entry = corrected.m_ring.At(i);
        const float age = entry.m_time - correction->m_startTime;
        if (!(age < correction->m_duration))
            break;

        pongLerpEntry sampled;
        const pongLerpEntry* other = &target.m_ring.At(i);
        if (entry.m_time != other->m_time) {
            sampled.CopyFrom(*target.Sample(entry.m_time));
            other = &sampled;
        }

        pongLerpEntry blended = {};
        blended.BlendKeepHeight(-__builtin_fmaf(correction->m_rate, age, -1.0f), entry, *other);
        entry.CopyFrom(blended);
    }

    correction->m_duration  = 0.0f;
    correction->m_rate      = 0.0f;
    correction->m_startTime = 0.0f;
}

/**
 * pongLerpQueue_InterpolateLinear @ 0x821CB3A0 | size: 0x78
 *
 * Despite the name this picks one end: start for t below 0.5, otherwise end.
 */
void pongLerpQueue_InterpolateLinear(pongLerpPoint* result, float t, const pongLerpPoint* start,
                                     const pongLerpPoint* end) {
    result->CopyFrom(t < 0.5f ? *start : *end);  // @ 0x8202D10C
}

/**
 * pongLerpQueue_InterpolateSmooth @ 0x821CB048 | size: 0xD8
 *
 * Blends the time and the first vector and takes the second from the end. The
 * float at +0x04 is 0 unless it is positive at both ends. A global byte
 * switches to pongLerpQueue_InterpolateLinear.
 */
void pongLerpQueue_InterpolateSmooth(pongLerpPoint* result, float t, const pongLerpPoint* start,
                                     const pongLerpPoint* end) {
    if (g_unk8260648C) {
        pongLerpQueue_InterpolateLinear(result, t, start, end);
        return;
    }

    const vec3 from = start->m_blended, to = end->m_blended;
    result->m_time    = Mix(start->m_time, end->m_time, t);
    result->m_blended = {
        from.x + (to.x - from.x) * t,
        from.y + (to.y - from.y) * t,
        from.z + (to.z - from.z) * t,
        from._pad + (to._pad - from._pad) * t,
    };
    result->m_stepped = end->m_stepped;

    if (start->m_unk04 > 0.0f && end->m_unk04 > 0.0f)
        result->m_unk04 = Mix(start->m_unk04, end->m_unk04, t);
    else
        result->m_unk04 = 0.0f;
}

/**
 * pongLerpPoint_InterpolateWithBounce @ 0x821CB120 | size: 0x280 (was pongLerpQueue_B120_h)
 *
 * As pongLerpQueue_InterpolateSmooth, but the ball leaves the start with a speed. When it bounces there, off the
 * table or a paddle, that is the speed after it. Otherwise it changes from the speed before it to that after it.
 */
void pongLerpPoint_InterpolateWithBounce(pongLerpPoint* result, float t, const pongLerpPoint* previous,
                                         const pongLerpPoint* start, const pongLerpPoint* end) {
    if (g_unk8260648C) {
        pongLerpQueue_InterpolateLinear(result, t, start, end);
        return;
    }

    // The value at +0x04 seems to be a better time, but not every point has it.
    const auto getSeconds = [](const pongLerpPoint* from, const pongLerpPoint* to) {
        return from->m_unk04 > 0.0f && to->m_unk04 > 0.0f ? to->m_unk04 - from->m_unk04 : to->m_time - from->m_time;
    };
    const auto combine = [](const vec3& a, const vec3& b, auto operation) {
        return vec3{operation(a.x, b.x), operation(a.y, b.y), operation(a.z, b.z), operation(a._pad, b._pad)};
    };

    result->m_time = Mix(start->m_time, end->m_time, t);
    result->m_unk04 = start->m_unk04 > 0.0f && end->m_unk04 > 0.0f ? Mix(start->m_unk04, end->m_unk04, t) : 0.0f;
    const float secondsBefore = getSeconds(previous, start);
    const float secondsAfter = getSeconds(start, end);
    if (!(secondsBefore > 0.0f) || !(secondsAfter > 0.0f)) {
        pongLerpQueue_InterpolateSmooth(result, t, start, end);
        return;
    }
    const float elapsed = getSeconds(start, result);

    const auto getSpeed = [&](const pongLerpPoint* from, const pongLerpPoint* to, float seconds) {
        const float scale = 1.0f / seconds;
        return combine(from->m_blended, to->m_blended, [=](float a, float b) { return (b - a) * scale; });
    };
    const auto mix = [=](float a, float b) { return std::fma(b - a, t, a); };
    const vec3 before = getSpeed(previous, start, secondsBefore);
    const vec3 after = getSpeed(start, end, secondsAfter);
    vec3 speed;
    if ((before.y < 0.0f && after.y >= 0.0f) || (before.z < 0.0f && after.z >= 0.0f) ||
        (before.z >= 0.0f && after.z < 0.0f)) {
        speed = after;
        result->m_stepped = end->m_stepped;
    } else {
        speed = combine(before, after, mix);
        result->m_stepped = combine(start->m_stepped, end->m_stepped, mix);
    }
    result->m_blended = combine(start->m_blended, speed, [=](float position, float v) {
        const float step = v * elapsed;
        return step + position;
    });
}

/**
 * pongLerpQueue_CalculateFrameOffset @ 0x820EAE60 | size: 0x74
 *
 * Frames of the clip that the fraction at +0x20 stands for, from 0 to one
 * less than their number.
 */
int pongLerpQueue_CalculateFrameOffset(const pcrSwingSet* clip) {
    float scale = 1.0f / (1.0f - clip->m_contactFrameTolPct);
    if (scale < 1.0f)
        scale = 1.0f;

    const int32_t frames = clip->m_contactFrame;
    const int32_t offset = frames - static_cast<int32_t>(static_cast<float>(frames) / scale);
    if (offset < 0)
        return 0;
    return offset > frames - 1 ? frames - 1 : offset;
}

/** pongLerpQueue_PushEntry @ 0x821CF998 | size: 0x74 */
bool pongLerpQueue_PushEntry(pongLerpWordRing* ring, const pongLerpWords* entry) {
    pongLerpWords* slot = ring->PushSlot();
    if (!slot)
        return false;
    *slot = *entry;
    return true;
}

/** pongLerpQueue_PushFullEntry @ 0x821CF1F8 | size: 0x9C */
bool pongLerpQueue_PushFullEntry(pongLerpPointRing* ring, const pongLerpPoint* entry) {
    pongLerpPoint* slot = ring->PushSlot();
    if (!slot)
        return false;
    slot->CopyFrom(*entry);
    return true;
}

namespace {

// Of the rings with points and of those with three words.
bool Push(pongLerpPointRing* ring, const pongLerpPoint* point) { return pongLerpQueue_PushFullEntry(ring, point); }
bool Push(pongLerpWordRing* ring, const pongLerpWords* entry) { return pongLerpQueue_PushEntry(ring, entry); }
void Copy(pongLerpPoint* to, const pongLerpPoint& from) { to->CopyFrom(from); }
void Copy(pongLerpWords* to, const pongLerpWords& from) { *to = from; }
void InsertAt(pongLerpPointRing* ring, int32_t index, const pongLerpPoint* point) {
    pongLerpPoint_InsertAt(ring, index, point);
}
void InsertAt(pongLerpWordRing* ring, int32_t index, const pongLerpWords* entry) {
    pongLerpWords_InsertAt(ring, index, entry);
}
bool FindIndices(pongLerpPointRing* ring, float time, int32_t* outFirst, int32_t* outSecond, float* outT) {
    return pongLerpPoint_FindNeighborIndices(ring, time, outFirst, outSecond, outT);
}
bool FindIndices(pongLerpWordRing* ring, float time, int32_t* outFirst, int32_t* outSecond, float* outT) {
    return pongLerpWords_FindNeighborIndices(ring, time, outFirst, outSecond, outT);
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

/** pongLerpPoint_InsertAt @ 0x821CF298 | size: 0x400 (was pongLerpQueue_F298_2h) */
void pongLerpPoint_InsertAt(pongLerpPointRing* ring, int32_t index, const pongLerpPoint* point) {
    MakeRoomAndInsert(ring, index, point);
}

/** pongLerpPoint_InsertByTime @ 0x821CE780 | size: 0x18C (was pongLerpQueue_E780) */
void pongLerpPoint_InsertByTime(pongLerpPointRing* ring, const pongLerpPoint* point) {
    InsertByTime(ring, point);
}

/** pongLerpWords_InsertAt @ 0x821CFA10 | size: 0x14C (was pongLerpQueue_FA10_2h) */
void pongLerpWords_InsertAt(pongLerpWordRing* ring, int32_t index, const pongLerpWords* entry) {
    MakeRoomAndInsert(ring, index, entry);
}

/** pongLerpWords_InsertByTime @ 0x821CEBA0 | size: 0x17C (was pongLerpQueue_EBA0) */
void pongLerpWords_InsertByTime(pongLerpWordRing* ring, const pongLerpWords* entry) {
    InsertByTime(ring, entry);
}

/**
 * pongLerpQueue_ProcessLargeUpdate @ 0x820D8898 | size: 0x2F8
 *
 * Stores a snapshot in the state, lays the clip's frame window so that it
 * meets the snapshot's time after `delay` seconds, and updates the flags. If
 * the state is then not ready and +0x6C of the clip is not 1, the window is
 * laid again from the time of the state's own object at +0x10.
 */
void pongLerpQueue_ProcessLargeUpdate(const pcrSwingSolver* owner, SwingPlan* state,
                                      const pcrSwingSet* clip,
                                      const pongLerpEntry* snapshot, float delay,
                                      float compareLeft, float compareRight) {
    static constexpr float kFrameRate      = 30.0f;        // @ 0x82079BBC
    static constexpr float kFrameTime      = 1.0f / 30.0f; // @ 0x82079BB8
    static constexpr float kScoreThreshold = 2.7f;         // @ 0x825C9CBC

    const auto frameOf = [](float seconds) {
        return static_cast<int32_t>(__builtin_fmaf(seconds, kFrameRate, 1.0f));
    };
    const auto clipFrame = [&] {
        return frameOf(clip->m_swings.m_data[0]->m_clip->m_duration);
    };
    const auto layWindow = [&](int32_t unk134) {
        const int16_t frames = static_cast<int16_t>(clip->m_contactFrame);
        const int32_t start  = frames - pongLerpQueue_CalculateFrameOffset(clip);
        state->m_anticipationFrame = static_cast<int16_t>(clip->m_anticipationFrame);
        state->m_contactFrame = frames;
        state->m_blendOutFrame = static_cast<int16_t>(unk134);
        state->m_blendEndFrame = static_cast<int16_t>(clipFrame() + clip->m_blendEndFrameDelta - 1);
        state->m_unk12C = delay;

        const float timeLeft = state->m_snapshot.m_time - static_cast<const pongMatchTiming*>(g_pongMatchTiming)->m_time;
        state->m_timeUntilStart =
            -__builtin_fmaf(static_cast<float>(start), kFrameTime, -timeLeft) - delay;
    };

    state->m_snapshot.CopyFrom(*snapshot);
    state->m_contactPosition = snapshot->m_position;
    layWindow(static_cast<int32_t>(clip->m_blendOutFrameDelta) + clipFrame() - 1);

    const float score = g_inputScoreByPlayer[owner->m_playerIndex];
    pongLerpQueue_UpdateFlags(state, std::fabs(score) < kScoreThreshold ? clip->m_maxStartToContactTime
                                                                        : clip->m_farMaxStartToContactTime);
    state->m_hitZone = static_cast<uint8_t>(clip->m_hitZone);
    if (compareLeft < compareRight)
        state->m_flags |= 0x01;
    else
        state->m_flags &= 0xFE;
    state->m_score = compareLeft;

    if (pongPlayer_IsLocoStateReady(state) || clip->m_entryPose == 1) {
        state->m_entryPose = static_cast<uint8_t>(clip->m_entryPose);
        return;
    }

    layWindow(frameOf(state->m_clips.m_clips[0]->m_duration) - 10);
    state->m_entryPose = 1;
}

// The fourth component of the vectors is not set.
pongReplayFudge::pongReplayFudge() : m_time(0.0f) {
    for (vec3* vector : {&m_unk10, &m_unk20, &m_ballPosition}) {
        vector->x = 0.0f;
        vector->y = 0.0f;
        vector->z = 0.0f;
    }
    std::memcpy(m_matrix, g_identityMatrix, sizeof(m_matrix));
}
