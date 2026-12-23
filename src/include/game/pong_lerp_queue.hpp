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

struct AnimClip;
namespace rage { struct netBitBuffer; }

/** Snapshot of a moving object at one time. */
struct pongLerpEntry {
    float   m_time;            // +0x00
    float   m_unk04;           // +0x04  blended like the time
    uint8_t m_unk08;           // +0x08  the ball bounces on the table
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

    /** Named by the log string 'sample is not hittable'. */
    bool IsHittable() const { return m_unk0A != 0 && m_unk08 == 0; }

    /** Copies everything except padding. @ 0x820D6E58 */
    void CopyFrom(const pongLerpEntry& source);

    /** Neither m_unk08 nor padding is sent; reading clears m_unk08. @ 0x821D6F40 */
    void ReadFrom(rage::netBitBuffer* buffer);
    void WriteTo(rage::netBitBuffer* buffer) const;    // @ 0x821D7010

    /** Blends time, position and rotation of two entries. @ 0x821D72C0 */
    void Blend(float t, const pongLerpEntry& first, const pongLerpEntry& second);

    /** As Blend, but Y stays that of the first entry. @ 0x821D7460 */
    void BlendKeepHeight(float t, const pongLerpEntry& first, const pongLerpEntry& second);
};
static_assert(sizeof(pongLerpEntry) == 0x50, "pongLerpEntry size");

/** Smaller snapshot with two vectors, see pongLerpQueue_InterpolateSmooth. */
struct pongLerpPoint {
    float   m_time = 0.0f;     // +0x00
    float   m_unk04 = 0.0f;    // +0x04
    uint8_t _pad08[8];         // +0x08
    vec3    m_blended = {};    // +0x10
    vec3    m_stepped = {};    // +0x20  taken from one end, never blended

    /** Copies everything except padding. */
    void CopyFrom(const pongLerpPoint& source) {
        m_time    = source.m_time;
        m_unk04   = source.m_unk04;
        m_blended = source.m_blended;
        m_stepped = source.m_stepped;
    }
};
static_assert(sizeof(pongLerpPoint) == 0x30, "pongLerpPoint size");

/** A motion of the net, or of something that is not identified. */
struct pongLerpWords {
    float m_time = 0.0f;       // +0x00
    float m_strength = 0.0f;   // +0x04
    float m_unk08 = 0.0f;      // +0x08
};

/** What a spectator does: one clip that fades into another. */
struct replayCrowdSample {
    struct ClipTime {
        const AnimClip* m_pClip = nullptr;    // +0x00
        float           m_phase = 0.0f;       // +0x04  0 to 1
    };

    float    m_time = 0.0f;    // +0x00
    ClipTime m_clip;           // +0x04
    ClipTime m_nextClip;       // +0x0C  the clip is null if there is none
    float    m_weight;         // +0x14  of the next clip
};

/** Ring buffer. The oldest entry sits one place after m_readIndex. */
template <typename Entry, int Capacity>
struct pongRing {
    static constexpr int kCapacity = Capacity;

    Entry   m_entries[Capacity];
    int32_t m_writeIndex = 0;  // place of the newest entry
    int32_t m_readIndex = 0;
    int32_t m_count = 0;

    Entry& At(int32_t index) {
        return m_entries[(m_readIndex + 1 + index) % Capacity];
    }
    const Entry& At(int32_t index) const {
        return m_entries[(m_readIndex + 1 + index) % Capacity];
    }

    /** Drops the oldest entry. */
    void PopFront() {
        --m_count;
        if (++m_readIndex == Capacity)
            m_readIndex = 0;
    }

    void Clear() { m_writeIndex = m_readIndex = m_count = 0; }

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
using replayCrowdRing   = pongRing<replayCrowdSample, 900>;
static_assert(offsetof(pongLerpPointRing, m_writeIndex) == 0xA8C0, "point ring layout");
static_assert(offsetof(pongLerpWordRing, m_writeIndex) == 0x2A30, "word ring layout");

/** The last 120 snapshots in order of time. */
struct pongLerpQueue {
    pongRing<pongLerpEntry, 120> m_ring;  // +0x0000
    uint8_t       _pad258C[4];            // +0x258C
    pongLerpEntry m_sample;               // +0x2590  result of the last Sample

    /** Finds the entries around a time. False when the queue is empty. @ 0x821D96A0 */
    bool FindNeighborIndices(float time, int32_t* outFirst, int32_t* outSecond, float* outT);

    pongLerpQueue* Construct();                                    // @ 0x821D7668
    pongLerpQueue* CopySamples(const pongLerpQueue& other);        // @ 0x821D4110  not m_sample
    void RemoveAt(int32_t index);                                  // @ 0x821D99A0

    /** Blends the entries around a time into `outSample`, unless the queue is empty. @ 0x821D95A8 */
    void SampleTo(float time, pongLerpEntry* outSample);

    /** Blends the entries around a time into m_sample. @ 0x821D94B8 */
    pongLerpEntry* Sample(float time);
};
static_assert(offsetof(pongLerpQueue, m_sample) == 0x2590, "pongLerpQueue layout");

/** Bounce on the table in the predicted path. */
struct pongPredictedBounce {
    float   m_time;              // +0x00
    uint8_t m_isServerSide;      // +0x04  see gdBallPredictData::AddBounce
    uint8_t _pad05[3];           // +0x05
};

/** Record that is called with the oldest sample when it leaves the queue, as netCallback in guest words. */
struct pongSampleCallback {
    uint32_t m_pObject;          // +0x00
    uint32_t m_pFunction;        // +0x04
    uint32_t m_pArgument;        // +0x08
    uint32_t m_kind;             // +0x0C  0 for none
};

/** The path the ball is going to take. The name is from log strings. */
struct gdBallPredictData {
    static constexpr int kMaxBounces = 10;

    static constexpr uint32_t kOutcomeKnown      = 0x01;
    static constexpr uint32_t kOutcomeFault      = 0x02;  // the player who hit the ball loses the point
    static constexpr uint32_t kOutcomeTwoBounces = 0x04;  // on the other side
    static constexpr uint32_t kOutcomeNet        = 0x08;  // the ball stays on the hitter's side of the net
    static constexpr uint32_t kOutcomeShort      = 0x10;  // falls below the table's height close to it

    vec3          m_initialAngularVelocity;  // +0x0000  after the hit; named by a log string
    vec3          m_initialVelocity;         // +0x0010
    pongLerpQueue m_queue;       // +0x0020
    uint8_t       m_unk2600;     // +0x2600  the last sample repeats the one before it, see AppendRest
    uint8_t       _pad2601[3];   // +0x2601
    float         m_fudgeTime;   // +0x2604  contact time set by Fudge*, -1 for none
    uint32_t      m_pFlags;      // +0x2608  TimedBitSet with the kOutcome flags of the shot, see BallPath_FindOutcome
    uint16_t      m_flagWordCount;   // +0x260C
    uint16_t      m_flagCount;   // +0x260E
    float         m_outcomeTime; // +0x2610  when the outcome is decided
    uint8_t       _pad2614[0xC]; // +0x2614
    uint8_t       m_hit[0x170];  // +0x2620  pongBallHitData
    pongPredictedBounce m_bounces[kMaxBounces];  // +0x2790
    int32_t       m_bounceCount; // +0x27E0
    uint8_t       m_hasBounces;  // +0x27E4  m_bounces has been filled
    uint8_t       _pad27E5[3];   // +0x27E5
    pongSampleCallback m_onSampleExpired;  // +0x27E8
    uint8_t       _pad27F8[8];   // +0x27F8

    gdBallPredictData* Construct();                                // @ 0x821D75B0
    gdBallPredictData* CopyFrom(const gdBallPredictData& other);   // @ 0x821D3E78
    void Reset(const char* caller);                                // @ 0x821D7750
    int  RemoveExpiredSamples(bool record);                        // @ 0x821D7840

    /** Drops the samples after `index` and their bounces; returns their number. @ 0x821D7AB8 */
    int  TruncateAfter(int32_t index);
    void PushSample(const pongLerpEntry& sample);                  // @ 0x821D7C10
    void AppendRest();                                             // @ 0x821D7C88

    bool HasHitSinceLastFrame();                                   // @ 0x821D7D90
    /** The sample nearest to a plane the ball moves against. @ 0x821D7FD8 */
    pongLerpEntry* FindNearestToPlane(const vec3* point, const vec3* normal, bool onlyHittable,
                                      int32_t* outIndex);
    /** @ 0x821D8298 (was gdBallPredictData_FindNearestHittableSample) */
    pongLerpEntry* FindNearestHittableSample(const pongLerpEntry* sample, int32_t* outIndex);
    int32_t FindBounceOnSide(bool negativeZ, int32_t first);       // @ 0x821D8440
    int32_t FindFirstUnk09(int32_t first);                         // @ 0x821D8538
    int32_t FindSideChange(int32_t first);                         // @ 0x821D85D8
    int32_t FindTableEdge(int32_t first, vec3* outPosition, vec3* outVelocity);  // @ 0x821D86F8
    int32_t FindLeavingTable(int32_t first);                       // @ 0x821D87E8
    int32_t FindBounceAtOrBefore(int32_t index);                   // @ 0x821D8920
    bool    MayStillReachSide(bool negativeZ);                     // @ 0x821D8AD0
    bool    GetNextVelocity(vec3* outVelocity, vec3* outAngularVelocity);     // @ 0x821D8C70
    bool    GetCurrentVelocity(vec3* outVelocity, vec3* outAngularVelocity);  // @ 0x821D8D88

    void    CollectBounces();                                      // @ 0x821D90B8
    void    CountExpiredBounces(int32_t* outServerSide, int32_t* outOtherSide);  // @ 0x821D91C0
    void    LogBounces();                                          // @ 0x821D9238
    /** Adds the bounces among the last `sampleCount` samples. @ 0x821D92E8 */
    void    CollectNewBounces(int32_t sampleCount);
    int32_t FindNextBounce(int32_t first);                         // @ 0x821D93F0

private:
    void    AddBounce(int32_t index);
};
static_assert(offsetof(gdBallPredictData, m_pFlags) == 0x2608, "gdBallPredictData layout");
static_assert(offsetof(gdBallPredictData, m_hit) == 0x2620, "gdBallPredictData layout");
static_assert(offsetof(gdBallPredictData, m_onSampleExpired) == 0x27E8, "gdBallPredictData layout");

/** Mean X and Z velocity of the first half of the samples. `out` is the hidden result pointer. @ 0x821D8EA0 */
float* BallPath_MeanVelocity(float* out, const gdBallPredictData* path);

/** True if the ball touches an edge of the table in this sample. @ 0x821D70F8 */
bool pongLerpEntry_IsAtTableEdge(const pongLerpEntry* sample);

/** The swing's contact, kept for the replay. */
struct pongReplayFudge {
    float   m_time = 0.0f;       // +0x00
    uint8_t _pad04[0xC];         // +0x04
    vec3    m_unk10 = {};        // +0x10
    vec3    m_unk20 = {};        // +0x20
    /** Place of the creature. */
    vec3    m_matrix[4] = {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}};  // +0x30
    vec3    m_ballPosition = {}; // +0x70
};
static_assert(sizeof(pongReplayFudge) == 0x80, "pongReplayFudge size");

/** Beginning of the replay manager (@ 0x8271A2EC). */
struct pongReplayBuffers {
    static constexpr int kMaxFudges = 128;

    uint8_t           _pad00[0x10];
    pongReplayFudge   m_fudges[kMaxFudges];  // +0x0010
    int32_t           m_fudgeCount;          // +0x4010
    uint8_t           _pad4014[0xC];         // +0x4014
    pongLerpPointRing m_ballPoints;          // +0x4020
};
static_assert(offsetof(pongReplayBuffers, m_ballPoints) == 0x4020, "pongReplayBuffers layout");

/** Records a point of the ball's path, dropping the oldest when full. @ 0x821CD0F8 */
void pongReplay_RecordBallPoint(pongReplayBuffers* replay, const pongLerpPoint* point);

/** Moves the path so that it meets `position` at the sample `index`. @ 0x82288C68 */
void BallFudge_MovePositions(pongLerpEntry* contact, const vec3* position, int32_t index, int32_t queue);
/** Stretches the times so that the sample `index` comes when `contact` does. @ 0x82289110 */
void BallFudge_MoveTimes(pongLerpEntry* contact, int32_t index, bool wholeFrames, int32_t queue);
/** Gives the path `to` the contact of the path `from`. @ 0x822895C0 */
void BallFudge_Copy(int32_t from, int32_t to);

/** Fades the snapshots of one queue over to those of another. */
struct pongLerpCorrection {
    uint8_t  _pad00[4];        // +0x00
    float    m_duration;       // +0x04
    float    m_rate;           // +0x08  weight lost per second
    float    m_startTime;      // +0x0C
    uint32_t m_pTarget;        // +0x10  gdBallPredictData that is faded to
    uint32_t m_pCorrected;     // +0x14  gdBallPredictData that is changed
    uint32_t m_pTargetCopies[2];     // +0x18  for each frame of the renderer
    uint32_t m_pCorrectedCopies[2];  // +0x20
    float    m_sampleTime;     // +0x28  time between two samples, changed by the pace of the game
    int32_t  m_serverSideBounces;  // +0x2C  bounces that were seen, see CountExpiredBounces
    int32_t  m_otherSideBounces;   // +0x30
};

// The path of the ball after a hit, pong_ball_path.cpp. `queue` is 0 for the target, 1 for the corrected path.
/** Moves a sample one step on, with bounces on the table and the net. @ 0x82288368 */
void BallPath_Step(pongLerpEntry* sample, int32_t queue);
/** Marks the samples from `first` on until the ball comes down. @ 0x821D38E8 */
void BallPath_MarkHittable(pongLerpCorrection* state, int32_t unused, int32_t first, int32_t end, int32_t unused2);
void BallPath_SlowStart(const vec3* paddleVelocity, int32_t unused);     // @ 0x82289738
void BallPath_FindOutcome(int32_t unused);                               // @ 0x82289A08
void BallPath_FindFault(int32_t unused);                                 // @ 0x82289B10
void BallPath_FindSecondBounce(int32_t unused);                          // @ 0x82289E90
void BallPath_FindShortBall(int32_t unused, uint32_t* outcome, int32_t first);  // @ 0x8228A4E8
/** What comes next: 0 nothing, 1 and 2 a bounce on the positive or negative side, 3 a fall. @ 0x8228A688 */
void BallPath_Extrapolate(pongLerpEntry* sample, int32_t* outEvent);
/** Drops the samples that are due and adds as many at the end. @ 0x82287930 */
void BallPath_Advance(int32_t queue, bool record);
/** The next sample, faded over during a correction. @ 0x821D36F8 */
void BallPath_GetNext(pongLerpCorrection* state, pongLerpEntry* outSample);
void BallPath_CopyForFrame(pongLerpCorrection* state);                   // @ 0x821D3E10
/** Constructor of gdBallPredictManager. @ 0x821D30A8 */
pongLerpCorrection* BallPath_Construct(pongLerpCorrection* state);
/** Destructor of gdBallPredictManager and its deleting form. @ 0x821D3218, 0x821D31C8 (of atSingleton 0x821CA530) */
void BallPath_Destruct(pongLerpCorrection* state);
pongLerpCorrection* BallPath_DeletingDestructor(pongLerpCorrection* state, int32_t flags);
/** The sample for a time, faded over during a correction. @ 0x821D3C60 */
void BallPath_Sample(pongLerpCorrection* state, float time, pongLerpEntry* outSample);
void BallPath_UpdateBall();                                              // @ 0x822870C8
bool IsFiniteVector(const vec3* vector);                                 // @ 0x82280358

struct SwingPlan;    // anim/pcr_swing.hpp
struct pcrSwingSet;

void pongLerpQueue_UpdateFlags(SwingPlan* state, float minimumTime);     // @ 0x820D6EE0
bool pongLerpQueue_CheckTimeWindow(const pongLerpCorrection* correction);      // @ 0x821D3390
void pongLerpQueue_BlendToTarget(void* correction);                            // @ 0x821D3410 (was pongLerpQueue_3410_g)
void pongLerpQueue_InterpolateLinear(pongLerpPoint* result, float t,
                                     const pongLerpPoint* start,
                                     const pongLerpPoint* end);                // @ 0x821CB3A0
void pongLerpQueue_InterpolateSmooth(pongLerpPoint* result, float t,
                                     const pongLerpPoint* start,
                                     const pongLerpPoint* end);                // @ 0x821CB048
/** As the last one, but with the bounce that may happen at `start`. @ 0x821CB120 */
void pongLerpPoint_InterpolateWithBounce(pongLerpPoint* result, float t, const pongLerpPoint* previous,
                                         const pongLerpPoint* start, const pongLerpPoint* end);
int  pongLerpQueue_CalculateFrameOffset(const pcrSwingSet* clip);           // @ 0x820EAE60
bool pongLerpWords_FindNeighborIndices(pongLerpWordRing* ring, float time, int32_t* outFirst,
                                       int32_t* outSecond, float* outT);       // @ 0x821CF698
void pongLerpWords_InsertAt(pongLerpWordRing* ring, int32_t index, const pongLerpWords* entry);  // @ 0x821CFA10
void pongLerpWords_InsertByTime(pongLerpWordRing* ring, const pongLerpWords* entry);   // @ 0x821CEBA0
bool replayCrowd_FindNeighborIndices(replayCrowdRing* ring, float time, int32_t* outFirst,
                                     int32_t* outSecond, float* outT);         // @ 0x821CFE68
bool pongLerpQueue_PushEntry(pongLerpWordRing* ring, const pongLerpWords* entry);      // @ 0x821CF998
bool pongLerpQueue_PushFullEntry(pongLerpPointRing* ring, const pongLerpPoint* entry); // @ 0x821CF1F8
/** Finds the points around a time, as pongLerpQueue::FindNeighborIndices. @ 0x821CFB60 */
bool pongLerpPoint_FindNeighborIndices(pongLerpPointRing* ring, float time, int32_t* outFirst,
                                       int32_t* outSecond, float* outT);
void pongLerpPoint_InsertAt(pongLerpPointRing* ring, int32_t index, const pongLerpPoint* point);  // @ 0x821CF298
void pongLerpPoint_RemoveAt(pongLerpPointRing* ring, int32_t index);           // @ 0x821CE910
void pongLerpPoint_InsertByTime(pongLerpPointRing* ring, const pongLerpPoint* point);  // @ 0x821CE780
void pongLerpQueue_ProcessLargeUpdate(const pongPlayer* owner, SwingPlan* state,
                                      const pcrSwingSet* clip,
                                      const pongLerpEntry* snapshot, float delay,
                                      float compareLeft, float compareRight);  // @ 0x820D8898
