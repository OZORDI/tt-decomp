/**
 * pong_lerp_queue.hpp — Timed snapshots and the functions that blend them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only pongLerpQueue is a name from the original (a log string). The other
 * type names describe what the functions do with the data. Pointers inside
 * these objects are 32-bit guest addresses.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/player/pong_player.hpp"

/** Snapshot of a moving object at one time. */
struct pongLerpEntry {
    float   m_time;            // +0x00
    float   m_unk04;           // +0x04  blended like the time
    uint8_t m_unk08;           // +0x08
    uint8_t m_unk09;           // +0x09
    uint8_t m_unk0A;           // +0x0A
    uint8_t _pad0B[5];         // +0x0B
    vec3    m_position;        // +0x10
    vec3    m_velocity;        // +0x20  pongBallInstance slot 4 returns it to the collider
    vec3    m_angularVelocity; // +0x30  as above, slot 5
    float   m_rotation[4];     // +0x40  quaternion

    /** Everything but the padding; the rotation becomes the identity. */
    void Clear() {
        m_time = m_unk04 = 0.0f;
        m_unk08 = m_unk09 = m_unk0A = 0;
        m_position = m_velocity = m_angularVelocity = {};
        m_rotation[0] = m_rotation[1] = m_rotation[2] = 0.0f;
        m_rotation[3] = 1.0f;
    }

    /** Copies everything except padding. @ 0x820D6E58 */
    void CopyFrom(const pongLerpEntry& source);

    /** Blends time, position and rotation of two entries. @ 0x821D72C0 */
    void Blend(float t, const pongLerpEntry& first, const pongLerpEntry& second);

    /** As Blend, but Y stays that of the first entry. @ 0x821D7460 */
    void BlendKeepHeight(float t, const pongLerpEntry& first, const pongLerpEntry& second);
};
static_assert(sizeof(pongLerpEntry) == 0x50, "pongLerpEntry size");

/** Smaller snapshot with two vectors, see pongLerpQueue_InterpolateSmooth. */
struct pongLerpPoint {
    float   m_time;            // +0x00
    float   m_unk04;           // +0x04
    uint8_t _pad08[8];         // +0x08
    vec3    m_blended;         // +0x10
    vec3    m_stepped;         // +0x20  taken from one end, never blended

    /** Copies everything except padding. */
    void CopyFrom(const pongLerpPoint& source) {
        m_time    = source.m_time;
        m_unk04   = source.m_unk04;
        m_blended = source.m_blended;
        m_stepped = source.m_stepped;
    }
};
static_assert(sizeof(pongLerpPoint) == 0x30, "pongLerpPoint size");

/** Three words; their meaning is not established. */
struct pongLerpWords {
    uint32_t m_unk00[3];       // +0x00
};

/** Ring buffer. The oldest entry sits one place after m_readIndex. */
template <typename Entry, int Capacity>
struct pongRing {
    static constexpr int kCapacity = Capacity;

    Entry   m_entries[Capacity];
    int32_t m_writeIndex;      // place of the newest entry
    int32_t m_readIndex;
    int32_t m_count;

    Entry& At(int32_t index) {
        return m_entries[(m_readIndex + 1 + index) % Capacity];
    }

    /** Place for a new newest entry, null when the ring is full. */
    Entry* PushSlot() {
        if (m_count == Capacity)
            return nullptr;
        if (++m_writeIndex == Capacity)
            m_writeIndex = 0;
        ++m_count;
        return &m_entries[m_writeIndex];
    }
};
using pongLerpPointRing = pongRing<pongLerpPoint, 900>;
using pongLerpWordRing  = pongRing<pongLerpWords, 900>;
static_assert(offsetof(pongLerpPointRing, m_writeIndex) == 0xA8C0, "point ring layout");
static_assert(offsetof(pongLerpWordRing, m_writeIndex) == 0x2A30, "word ring layout");

/** The last 120 snapshots in order of time. */
struct pongLerpQueue {
    pongRing<pongLerpEntry, 120> m_ring;  // +0x0000
    uint8_t       _pad258C[4];            // +0x258C
    pongLerpEntry m_sample;               // +0x2590  result of the last Sample

    /** Finds the entries around a time. False when the queue is empty. @ 0x821D96A0 */
    bool FindNeighborIndices(float time, int32_t* outFirst, int32_t* outSecond, float* outT);

    /** Blends the entries around a time into m_sample. @ 0x821D94B8 */
    pongLerpEntry* Sample(float time);
};
static_assert(offsetof(pongLerpQueue, m_sample) == 0x2590, "pongLerpQueue layout");

/** Object with a queue at +0x20; what else it holds is not established. */
struct pongLerpQueueOwner {
    uint8_t       _pad00[0x20];  // +0x0000
    pongLerpQueue m_queue;       // +0x0020
    uint8_t       _pad2600[8];   // +0x2600
    uint32_t      m_pFlags;      // +0x2608  word of flags, tested by the swing selection
    uint8_t       _pad260C[4];   // +0x260C
    float         m_unk2610;     // +0x2610  a time
};
static_assert(offsetof(pongLerpQueueOwner, m_pFlags) == 0x2608, "pongLerpQueueOwner layout");

/** Fades the snapshots of one queue over to those of another. */
struct pongLerpCorrection {
    uint8_t  _pad00[4];        // +0x00
    float    m_duration;       // +0x04
    float    m_rate;           // +0x08  weight lost per second
    float    m_startTime;      // +0x0C
    uint32_t m_pTarget;        // +0x10  pongLerpQueueOwner that is faded to
    uint32_t m_pCorrected;     // +0x14  pongLerpQueueOwner that is changed
};

struct SwingPlan;    // anim/pcr_swing.hpp
struct pcrSwingSet;

void pongLerpQueue_UpdateFlags(SwingPlan* state, float minimumTime);     // @ 0x820D6EE0
void pongLerpQueue_ProcessCamera(void* object, float minimumValue);            // @ 0x82167110
bool pongLerpQueue_CheckTimeWindow(const pongLerpCorrection* correction);      // @ 0x821D3390
void pongLerpQueue_3410_g(void* correction);                                   // @ 0x821D3410
void pongLerpQueue_InterpolateLinear(pongLerpPoint* result, float t,
                                     const pongLerpPoint* start,
                                     const pongLerpPoint* end);                // @ 0x821CB3A0
void pongLerpQueue_InterpolateSmooth(pongLerpPoint* result, float t,
                                     const pongLerpPoint* start,
                                     const pongLerpPoint* end);                // @ 0x821CB048
int  pongLerpQueue_CalculateFrameOffset(const pcrSwingSet* clip);           // @ 0x820EAE60
bool pongLerpQueue_PushEntry(pongLerpWordRing* ring, const pongLerpWords* entry);      // @ 0x821CF998
bool pongLerpQueue_PushFullEntry(pongLerpPointRing* ring, const pongLerpPoint* entry); // @ 0x821CF1F8
void pongLerpQueue_ProcessLargeUpdate(const pongPlayer* owner, SwingPlan* state,
                                      const pcrSwingSet* clip,
                                      const pongLerpEntry* snapshot, float delay,
                                      float compareLeft, float compareRight);  // @ 0x820D8898
