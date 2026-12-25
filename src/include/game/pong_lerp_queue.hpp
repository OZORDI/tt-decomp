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
#include "game/network/pong_network_helpers.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/net_callback.hpp"

struct AnimClip;
namespace rage { struct netBitBuffer; }

/** Snapshot of a moving object at one time. */
struct gdBallPredictSample {
    float   m_time;            // +0x00
    float   m_simulationTime;  // +0x04  blended like the time
    uint8_t m_isTableBounce;   // +0x08  the ball bounces on the table
    uint8_t m_isNetHit;        // +0x09
    uint8_t m_isInReach;       // +0x0A
    uint8_t m_padding[5];      // +0x0B
    vec3    m_position;        // +0x10
    vec3    m_velocity;        // +0x20  pongBallInstance slot 4 returns it to the collider
    vec3    m_angularVelocity; // +0x30  as above, slot 5
    float   m_rotation[4];     // +0x40  quaternion

    /** Everything but the padding; the rotation becomes the identity. */
    void Clear() {
        m_time = m_simulationTime = 0.0f;
        m_isTableBounce = m_isNetHit = m_isInReach = 0;
        m_position = m_velocity = m_angularVelocity = {};
        m_rotation[0] = m_rotation[1] = m_rotation[2] = 0.0f;
        m_rotation[3] = 1.0f;
    }

    /** Named by the log string 'sample is not hittable'. */
    bool IsHittable() const { return m_isInReach != 0 && m_isTableBounce == 0; }

    /** Copies everything except padding. @ 0x820D6E58 */
    void CopyFrom(const gdBallPredictSample& source);

    /** Neither m_timeSinceHit nor padding is sent; reading clears m_timeSinceHit. @ 0x821D6F40 */
    void ReadFrom(rage::netBitBuffer* buffer);
    void WriteTo(rage::netBitBuffer* buffer) const;    // @ 0x821D7010

    /** Blends time, position and rotation of two entries. @ 0x821D72C0 */
    void Blend(float t, const gdBallPredictSample& first, const gdBallPredictSample& second);

    /** As Blend, but Y stays that of the first entry. @ 0x821D7460 */
    void BlendKeepHeight(float t, const gdBallPredictSample& first, const gdBallPredictSample& second);
};
static_assert(sizeof(gdBallPredictSample) == 0x50, "gdBallPredictSample size");

/** Smaller snapshot with two vectors, see replayBallSample_Interpolate. */
struct replayBallSample {
    float   m_time = 0.0f;     // +0x00
    float   m_simulationTime = 0.0f;  // +0x04
    uint8_t m_padding[8];      // +0x08
    vec3    m_position;        // +0x10
    vec3    m_angularVelocity; // +0x20  taken from the end, not blended

    /** Expanded inline in the original. The fourth lanes of the vectors keep what the memory had. */
    replayBallSample() {
        m_position.x = m_position.y = m_position.z = 0.0f;
        m_angularVelocity.x = m_angularVelocity.y = m_angularVelocity.z = 0.0f;
    }

    /** Copies everything except padding. */
    void CopyFrom(const replayBallSample& source) {
        m_time    = source.m_time;
        m_simulationTime = source.m_simulationTime;
        m_position = source.m_position;
        m_angularVelocity = source.m_angularVelocity;
    }
};
static_assert(sizeof(replayBallSample) == 0x30, "replayBallSample size");

/** The motion of the net at one time. */
struct replayNetSample {
    float m_time = 0.0f;       // +0x00
    float m_strength = 0.0f;   // +0x04
    float m_timeSinceHit = 0.0f;  // +0x08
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
using replayBallRing = pongRing<replayBallSample, 900>;
using replayNetRing  = pongRing<replayNetSample, 900>;
using replayCrowdRing   = pongRing<replayCrowdSample, 900>;
static_assert(offsetof(replayBallRing, m_writeIndex) == 0xA8C0, "point ring layout");
static_assert(offsetof(replayNetRing, m_writeIndex) == 0x2A30, "word ring layout");

/** The last 120 snapshots in order of time. */
struct pongLerpQueue {
    pongRing<gdBallPredictSample, 120> m_ring;  // +0x0000
    uint8_t       m_padding[4];           // +0x258C
    gdBallPredictSample m_sample;         // +0x2590  result of the last Sample

    /** Finds the entries around a time. False when the queue is empty. @ 0x821D96A0 */
    bool FindNeighborIndices(float time, int32_t* outFirst, int32_t* outSecond, float* outT);

    pongLerpQueue();                                               // @ 0x821D7668
    pongLerpQueue* CopySamples(const pongLerpQueue& other);        // @ 0x821D4110  not m_sample
    void RemoveAt(int32_t index);                                  // @ 0x821D99A0

    /** Blends the entries around a time into `outSample`, unless the queue is empty. @ 0x821D95A8 */
    void SampleTo(float time, gdBallPredictSample* outSample);

    /** Blends the entries around a time into m_sample. @ 0x821D94B8 */
    gdBallPredictSample* Sample(float time);
};
static_assert(offsetof(pongLerpQueue, m_sample) == 0x2590, "pongLerpQueue layout");

/** Bounce on the table in the predicted path. */
struct pongPredictedBounce {
    float   m_time;              // +0x00
    uint8_t m_isServerSide;      // +0x04  see gdBallPredictData::AddBounce
    uint8_t m_padding[3];        // +0x05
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
    uint8_t       m_hasRest;     // +0x2600  the last sample repeats the one before it, see AppendRest
    uint8_t       m_paddingAfterRest[3];  // +0x2601
    float         m_fudgeTime;   // +0x2604  contact time set by Fudge*, -1 for none
    /** The kOutcome flags of the shot and when they are decided, see ballPredict_FindOutcome. */
    pongnet_misc::TimedBitSet m_outcome;  // +0x2608
    uint8_t       m_paddingBeforeHit[0xC];  // +0x2614
    uint8_t       m_hit[0x170];  // +0x2620  pongBallHitData
    pongPredictedBounce m_bounces[kMaxBounces];  // +0x2790
    int32_t       m_bounceCount; // +0x27E0
    uint8_t       m_hasBounces;  // +0x27E4  m_bounces has been filled
    uint8_t       m_paddingAfterBounces[3];  // +0x27E5
    netCallback   m_onSampleExpired;  // +0x27E8  called with the oldest sample when it leaves the queue
    uint8_t       m_paddingAtEnd[8];  // +0x27F8

    gdBallPredictData();                                           // @ 0x821D75B0
    ~gdBallPredictData();                                          // expanded inline
    gdBallPredictData(const gdBallPredictData&) = delete;
    gdBallPredictData& operator=(const gdBallPredictData&) = delete;

    uint32_t& Outcome() { return m_outcome.m_pWords[0]; }
    uint32_t  Outcome() const { return m_outcome.m_pWords[0]; }

    gdBallPredictData* CopyFrom(const gdBallPredictData& other);   // @ 0x821D3E78
    void Reset(const char* caller);                                // @ 0x821D7750
    int  RemoveExpiredSamples(bool record);                        // @ 0x821D7840

    /** Drops the samples after `index` and their bounces; returns their number. @ 0x821D7AB8 */
    int  TruncateAfter(int32_t index);
    void PushSample(const gdBallPredictSample& sample);            // @ 0x821D7C10
    void AppendRest();                                             // @ 0x821D7C88

    bool HasHitSinceLastFrame();                                   // @ 0x821D7D90
    /** The sample nearest to a plane the ball moves against. @ 0x821D7FD8 */
    gdBallPredictSample* FindNearestToPlane(const vec3* point, const vec3* normal, bool onlyHittable,
                                            int32_t* outIndex);
    /** @ 0x821D8298 (was gdBallPredictData_FindNearestHittableSample) */
    gdBallPredictSample* FindNearestHittableSample(const gdBallPredictSample* sample, int32_t* outIndex);
    int32_t FindBounceOnSide(bool negativeZ, int32_t first);       // @ 0x821D8440
    int32_t FindFirstNetHit(int32_t first);                        // @ 0x821D8538 (was FindFirstUnk09)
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
static_assert(offsetof(gdBallPredictData, m_outcome) == 0x2608, "gdBallPredictData layout");
static_assert(sizeof(void*) != 4 || offsetof(gdBallPredictData, m_hit) == 0x2620, "gdBallPredictData layout");
static_assert(sizeof(void*) != 4 || offsetof(gdBallPredictData, m_onSampleExpired) == 0x27E8, "gdBallPredictData layout");
static_assert(sizeof(void*) != 4 || sizeof(gdBallPredictData) == 0x2800, "gdBallPredictData size");

/** Mean X and Z velocity of the first half of the samples. `out` is the hidden result pointer. @ 0x821D8EA0 */
float* gdBallPredictData_GetMeanVelocity(float* out, const gdBallPredictData* path);

/** True if the ball touches an edge of the table in this sample. @ 0x821D70F8 */
bool gdBallPredictSample_IsAtTableEdge(const gdBallPredictSample* sample);

/** The swing's contact, kept for the replay. */
struct pongReplayFudge {
    /** Expanded inline in the original. The matrix is the identity. */
    pongReplayFudge();

    float   m_time;              // +0x00
    uint8_t m_padding[0xC];      // +0x04
    vec3    m_reservedAfterTime;  // +0x10  purpose unknown
    vec3    m_reservedBeforeMatrix;  // +0x20  purpose unknown
    vec3    m_matrix[4];         // +0x30  place of the creature
    vec3    m_ballPosition;      // +0x70
};
static_assert(sizeof(pongReplayFudge) == 0x80, "pongReplayFudge size");

/** Moves the path so that it meets `position` at the sample `index`. @ 0x82288C68 */
void BallFudge_MovePositions(gdBallPredictSample* contact, const vec3* position, int32_t index, int32_t queue);
/** Stretches the times so that the sample `index` comes when `contact` does. @ 0x82289110 */
void BallFudge_MoveTimes(gdBallPredictSample* contact, int32_t index, bool wholeFrames, int32_t queue);
/** Gives the path `to` the contact of the path `from`. @ 0x822895C0 */
void BallFudge_Copy(int32_t from, int32_t to);

/** Owns the paths of the ball and fades the snapshots of one over to those of another. The object is an
    atSingleton<gdBallPredictManager> [vtable @ 0x8203CE7C] in the original; that of this class is 0x8203DF30. */
class gdBallPredictManager : public rage::datBase {
public:
    /** The `queue` of the functions below. */
    enum PathIndex : int32_t {
        kTargetPath = 0,       // is faded to
        kCorrectedPath = 1,    // is changed; the ball follows it
        kPathCount = 2,
    };

    gdBallPredictManager();                // @ 0x821D30A8
    ~gdBallPredictManager() override;      // [0] @ 0x821D3218, deleting form 0x821D31C8
                                           // and, for atSingleton<gdBallPredictManager>, 0x821CA530

    /** The path that the ball is led to. */
    gdBallPredictData* GetTargetPath() const { return m_pPaths[kTargetPath]; }
    gdBallPredictData* GetCorrectedPath() const { return m_pPaths[kCorrectedPath]; }

    float    m_duration = 0.0f;       // +0x04
    float    m_rate = 0.0f;           // +0x08  weight lost per second
    float    m_startTime = 0.0f;      // +0x0C
    gdBallPredictData* m_pPaths[kPathCount];            // +0x10
    gdBallPredictData* m_pFrameCopies[kPathCount][2];   // +0x18  for each frame of the renderer
    float    m_sampleTime = 0.0f;     // +0x28  time between two samples, changed by the pace of the game
    int32_t  m_serverSideBounces = 0; // +0x2C  bounces that were seen, see CountExpiredBounces
    int32_t  m_otherSideBounces = 0;  // +0x30
};
static_assert(sizeof(void*) != 4 || sizeof(gdBallPredictManager) == 0x34, "gdBallPredictManager size");

extern gdBallPredictManager* g_pBallPredictManager;    // @ 0x8271A2F8

// The path of the ball after a hit, pong_ball_path.cpp. `queue` is 0 for the target, 1 for the corrected path.
/** Moves a sample one step on, with bounces on the table and the net. @ 0x82288368 */
void ballPredict_Step(gdBallPredictSample* sample, int32_t queue);
/** Marks the samples from `first` on until the ball comes down. @ 0x821D38E8 */
void gdBallPredictManager_MarkHittable(gdBallPredictManager* state, int32_t unused, int32_t first, int32_t end, int32_t unused2);
void ballPredict_SlowStart(const vec3* paddleVelocity, int32_t unused);  // @ 0x82289738 (was BallPath_SlowStart)
void ballPredict_FindOutcome(int32_t unused);                            // @ 0x82289A08 (was BallPath_FindOutcome)
void ballPredict_FindFault(int32_t unused);                              // @ 0x82289B10 (was BallPath_FindFault)
void ballPredict_FindSecondBounce(int32_t unused);                       // @ 0x82289E90 (was BallPath_FindSecondBounce)
void ballPredict_FindShortBall(int32_t unused, pongnet_misc::TimedBitSet* outcome, int32_t first);  // @ 0x8228A4E8 (was BallPath_FindShortBall)
/** What comes next: 0 nothing, 1 and 2 a bounce on the positive or negative side, 3 a fall. @ 0x8228A688 */
void ballPredict_Extrapolate(gdBallPredictSample* sample, int32_t* outEvent);
/** Drops the samples that are due and adds as many at the end. @ 0x82287930 */
void ballPredict_Advance(int32_t queue, bool record);
/** The next sample, faded over during a correction. @ 0x821D36F8 */
void gdBallPredictManager_GetNext(gdBallPredictManager* state, gdBallPredictSample* outSample);
void gdBallPredictManager_CopyForFrame(gdBallPredictManager* state);       // @ 0x821D3E10 (was BallPath_CopyForFrame)
/** The sample for a time, faded over during a correction. @ 0x821D3C60 */
void gdBallPredictManager_Sample(gdBallPredictManager* state, float time, gdBallPredictSample* outSample);
void ballPredict_UpdateBall();                                           // @ 0x822870C8 (was BallPath_UpdateBall)
bool IsFiniteVector(const vec3* vector);                                 // @ 0x82280358

struct SwingPlan;    // anim/pcr_swing.hpp
struct pcrSwingSet;

void SwingPlan_UpdateInTime(SwingPlan* state, float minimumTime);        // @ 0x820D6EE0 (was pongLerpQueue_UpdateFlags)
bool gdBallPredictManager_IsCorrecting(const gdBallPredictManager* correction);  // @ 0x821D3390 (was pongLerpQueue_CheckTimeWindow)
void gdBallPredictManager_BlendToTarget(gdBallPredictManager* correction);       // @ 0x821D3410 (was pongLerpQueue_3410_g)
void replayBallSample_CopyNearer(replayBallSample* result, float t,
                                 const replayBallSample* start,
                                 const replayBallSample* end);             // @ 0x821CB3A0
void replayBallSample_Interpolate(replayBallSample* result, float t,
                                  const replayBallSample* start,
                                  const replayBallSample* end);             // @ 0x821CB048
/** As the last one, but with the bounce that may happen at `start`. @ 0x821CB120 */
void replayBallSample_InterpolateWithBounce(replayBallSample* result, float t, const replayBallSample* previous,
                                            const replayBallSample* start, const replayBallSample* end);
int  pcrSwingSet_GetContactToleranceFrames(const pcrSwingSet* clip);        // @ 0x820EAE60 (was pongLerpQueue_CalculateFrameOffset)
bool replayNetRing_FindNeighborIndices(replayNetRing* ring, float time, int32_t* outFirst,
                                       int32_t* outSecond, float* outT);       // @ 0x821CF698
void replayNetRing_InsertAt(replayNetRing* ring, int32_t index, const replayNetSample* entry);   // @ 0x821CFA10 (was pongLerpWords_InsertAt)
void replayNetRing_InsertByTime(replayNetRing* ring, const replayNetSample* entry);    // @ 0x821CEBA0 (was pongLerpWords_InsertByTime)
bool replayCrowd_FindNeighborIndices(replayCrowdRing* ring, float time, int32_t* outFirst,
                                     int32_t* outSecond, float* outT);         // @ 0x821CFE68
bool replayNetRing_Push(replayNetRing* ring, const replayNetSample* entry);            // @ 0x821CF998 (was pongLerpQueue_PushEntry)
bool replayBallRing_Push(replayBallRing* ring, const replayBallSample* entry); // @ 0x821CF1F8 (was pongLerpQueue_PushFullEntry)
/** Finds the points around a time, as pongLerpQueue::FindNeighborIndices. @ 0x821CFB60 */
bool replayBallRing_FindNeighborIndices(replayBallRing* ring, float time, int32_t* outFirst,
                                        int32_t* outSecond, float* outT);
void replayBallRing_InsertAt(replayBallRing* ring, int32_t index, const replayBallSample* point);  // @ 0x821CF298 (was pongLerpPoint_InsertAt)
void replayBallRing_RemoveAt(replayBallRing* ring, int32_t index);             // @ 0x821CE910 (was pongLerpPoint_RemoveAt)
void replayBallRing_InsertByTime(replayBallRing* ring, const replayBallSample* point);  // @ 0x821CE780 (was pongLerpPoint_InsertByTime)
