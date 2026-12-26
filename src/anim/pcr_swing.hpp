/**
 * pcr_swing.hpp - the swings of a creature and how one of them is chosen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The pcr* classes are read from XML; the field names are the ones they
 * register with the reader. SwingPlan has no name in the original. Pointers are
 * native, offsets are those of the original 32-bit layout.
 */
#pragma once

#include "anim/clip_player.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/data/xml_enum_types.hpp"
#include "game/data/xml_tree.hpp"
#include "game/pong_lerp_queue.hpp"
#include "pcr_anim_blenders.hpp"
#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/dat_base.hpp"

#include <cstddef>
#include <cstdint>

struct EmotePath;

/**
 * Where the ball is hit, XML "HitZone". The names are those of pongBallHitData::xmlNodeStructHitZone. The original also
 * has a list of texts for them in the same order, "Push" to "Soft Mid" and "NumZones" for 19 (0x825C5E00), that no code
 * reads.
 */
enum HitZone : int32_t {
    HIT_ZONE_PUSH = 0,
    HIT_ZONE_FH,            // 1
    HIT_ZONE_FH_LUNGE,      // 2
    HIT_ZONE_FH_LUNGE_FAR,  // 3
    HIT_ZONE_FH_SLAM,       // 4
    HIT_ZONE_FH_SCOOP,      // 5
    HIT_ZONE_FH_OTT,        // 6
    HIT_ZONE_FH_SOT,        // 7
    HIT_ZONE_FH_JIT,        // 8
    HIT_ZONE_BH,            // 9, and so on in the same order
    HIT_ZONE_BH_LUNGE,      // 10
    HIT_ZONE_BH_LUNGE_FAR,  // 11
    HIT_ZONE_BH_SLAM,       // 12
    HIT_ZONE_BH_SCOOP,      // 13
    HIT_ZONE_BH_OTT,        // 14
    HIT_ZONE_BH_SOT,        // 15
    HIT_ZONE_BH_JIT,        // 16
    HIT_ZONE_LAST = 18,
    HIT_ZONE_NONE = 19,            // not given in the file
};

// ── Data read from XML ──────────────────────────────────────────────────────

/** Up to three clips and where they lead (vtable @ 0x82028A84). */
struct pcrSwingBlend : rage::xmlNodeStruct {
    crAnimation* m_clips[3];           // +0x10  XML Anim0..Anim2
    float     m_weights[3];         // +0x1C  XML W0..W2
    uint8_t   m_paddingAfterWeights[8];  // +0x28
    vec3      m_contactPoint;           // +0x30  XML ContactPoint, relative to the creature
    vec3      m_contactNormal;          // +0x40  XML ContactNormal
    vec3      m_postHitPaddleVel;  // +0x50  XML PostHitPaddleVel
    vec3      m_totalMoverTrans;  // +0x60  XML TotalMoverTrans

    pcrSwingBlend() { Clear(); }
    explicit pcrSwingBlend(const rage::ResourceMap& map);  // @ 0x820DC428
    ~pcrSwingBlend() override = default;          // [0]  @ 0x820DB990
    /** Copies the clips and the vectors, not the place among the nodes. */
    pcrSwingBlend& operator=(const pcrSwingBlend& other);

    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820DC280
    void AddValues() override;               // [21] @ 0x820DC2C8
    const char* GetTypeName() const override;     // [22] @ 0x820DC270

    void Clear();                                 // @ 0x820DB9F0
    int CountClips() const;                       // @ 0x820DBA60
    /** Weight of one clip relative to all clips up to and including it. @ 0x820DBB48 */
    float GetRelativeWeight(int index) const;
    /** The clip with the largest weight, nullptr if there is none. @ 0x820DBAA0 */
    crAnimation* GetHeaviestClip() const;
    /** Blended movement between two phases, which may be in either order. @ 0x820DBBF8 */
    vec3 GetMotion(float fromPhase, float toPhase) const;
    /**
     * Blends the poses of all clips into frame, with the movement between two
     * phases in its mover dofs. scratch holds one clip at a time. False if a
     * clip has no mover. @ 0x820DBDF0
     */
    bool Sample(float fromPhase, float toPhase, crAnimFrame* frame, crAnimFrame* scratch) const;
    /** Appends the weights and the four vectors, not the clips. @ 0x820DC198 */
    void WriteTo(rage::datBitBuffer* buffer) const;
};

// TODO: the old names go when pong_player_recovery.cpp uses the class.
using ClipStack = pcrSwingBlend;
inline vec3* ClipStack_GetMotion(vec3* outMotion, const ClipStack* clips, float fromPhase, float toPhase) {
    *outMotion = clips->GetMotion(fromPhase, toPhase);
    return outMotion;
}

/** One clip of a swing set (vtable @ 0x8202E9AC). */
struct pcrSwingData : rage::xmlNodeStruct {
    crAnimation* m_clip;               // +0x10  XML AnimName
    uint8_t   m_paddingAfterClip[0x0C];  // +0x14
    float     m_reachX;             // +0x20  X that the clip reaches, see pcrSwingSolver::IsSetUsable

    pcrSwingData() = default;
    explicit pcrSwingData(const rage::ResourceMap& map) { rage::Relocate(m_clip, map); }
    ~pcrSwingData() override;                     // [0]  @ 0x820EB718
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820EB448
    void AddValues() override;               // [21] @ 0x820EB490
    const char* GetTypeName() const override;     // [22] @ 0x820EB438
};

/** The swing without a ball (vtable @ 0x8202EAF4). */
struct pcrJunkSwingData : pcrSwingData {
    uint8_t m_reservedAfterReach[0x0C];  // +0x24  purpose unknown
    int32_t m_anticipationFrame;    // +0x30  XML AnticipationFrame
    int32_t m_contactFrame;         // +0x34  XML ContactFrame
    int32_t m_blendOutFrame;        // +0x38  XML BlendOutFrame

    /** Phase of the clip at a frame, 0 for a clip without length. */
    float GetPhase(int32_t frame) const {
        const float duration = m_clip->m_duration;
        return duration > 0.0f ? static_cast<float>(frame) * (1.0f / 30.0f) / duration : 0.0f;
    }

    pcrJunkSwingData() = default;
    explicit pcrJunkSwingData(const rage::ResourceMap& map);  // @ 0x820EB888
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820EB788
    void AddValues() override;               // [21] @ 0x820EB7E0
    const char* GetTypeName() const override;     // [22] @ 0x820EB778
};

/** All blends that the clips of a swing set allow (vtable @ 0x8202E514). */
struct pcrSwingSpace : rage::xmlNodeStruct {
    atArray<void*>*           m_reservedList;  // +0x10  purpose unknown
    atArray<crAnimation*>        m_clips;       // +0x14  XML AnimList
    atArray<pcrSwingBlend*>   m_blends;      // +0x1C
    int32_t  m_mixedCount;                   // +0x24  blends of fewer than three clips
    float    m_maxDistBehind;            // +0x28  XML MaxDistBehind
    float    m_maxDistInFront;           // +0x2C  XML MaxDistInFront
    vec3     m_lower;                        // +0x30  box around the contact points
    vec3     m_upper;                        // +0x40

    explicit pcrSwingSpace(const rage::ResourceMap& map);  // @ 0x820E9F98
    ~pcrSwingSpace() override;                    // [0]  @ 0x820E9808
    void PostLoadChildren() override;             // [3]  @ 0x820E9D78
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820E9CA0
    void AddValues() override;               // [21] @ 0x820E9CE8
    const char* GetTypeName() const override;     // [22] @ 0x820E9C90

    /** Copies the blend whose contact point is nearest to a point. @ 0x820E9AB8 */
    bool FindForPoint(const vec3* point, SwingPlan* plan, float* outDistanceSquared,
                      const vec3* areaLower, const vec3* areaUpper, bool avoidTable) const;

    /** The same for a path that starts at a point. @ 0x820E9890 */
    bool FindForPath(const vec3* start, const vec3* path, SwingPlan* plan,
                     float* outDistanceSquared, const vec3* areaLower,
                     const vec3* areaUpper, bool avoidTable) const;
};

/** Swings of one kind and when they may be used (vtable @ 0x8202E914). */
struct pcrSwingSet : rage::xmlNodeStruct {
    class xmlNodeStructSpecialty;

    ConstString m_name;                // +0x10  XML Name
    uint8_t  m_reservedAfterName[4];   // +0x14  purpose unknown
    int32_t  m_anticipationFrame;      // +0x18  XML AnticipationFrame
    int32_t  m_contactFrame;           // +0x1C  XML ContactFrame
    float    m_contactFrameTolPct;     // +0x20  XML ContactFrameTolPct, at most 0.99
    int32_t  m_blendOutFrameDelta;     // +0x24  XML BlendOutFrameDelta
    int32_t  m_blendEndFrameDelta;     // +0x28  XML BlendEndFrameDelta
    float    m_maxStartToContactTime;  // +0x2C  XML MaxStartToContactTime
    float    m_farMaxStartToContactTime;  // +0x30  XML FarMaxStartToContactTime
    uint8_t  m_paddingAfterStartTimes[0x0C];  // +0x34
    vec3     m_devColor;               // +0x40  XML DevColor
    uint8_t  m_bReverseNormal;         // +0x50  XML ReverseNormal
    uint8_t  m_bOrderTriStrip;         // +0x51  XML OrderTriStrip
    uint8_t  m_bShortAndLow;           // +0x52  the name starts with "ShortAndLow"
    uint8_t  m_bForwardLunge;          // +0x53  the name starts with "ForwardLunge"
    int32_t  m_isSpecialty;              // +0x54  XML IsSpecialty, see MatchesSpecialty
    uint8_t  m_bDisableIfSpecialtyCheckFails;  // +0x58  XML DisableIfSpecialtyCheckFails
    uint8_t  m_bAllowFallbackFromITZ;  // +0x59  XML AllowFallbackFromITZ
    uint8_t  m_bAllowFallbackFromSoft;  // +0x5A  XML AllowFallbackFromSoft
    uint8_t  m_paddingAfterFallbacks;  // +0x5B
    atArray<pcrSwingData*> m_swings;  // +0x5C
    int32_t  m_hitZone;                // +0x64  XML HitZone
    int32_t  m_activationCategory;     // +0x68  XML ActivationCategory
    int32_t  m_entryPose;              // +0x6C  XML EntryPose
    pcrSwingSpace* m_space;            // +0x70

    explicit pcrSwingSet(const rage::ResourceMap& map);  // @ 0x820EB210
    ~pcrSwingSet() override;                      // [0]  @ 0x820EA1B8
    void PostLoadChildren() override;             // [3]  @ 0x820EA4D0
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820EA248
    void AddValues() override;               // [21] @ 0x820EA290
    const char* GetTypeName() const override;     // [22] @ 0x820EA238

    void SetHitZoneFromName();                             // @ 0x820EA7B0
    /** True when all clips lead out of an area. @ 0x820EAED8 */
    bool LeavesArea(const vec3* lower, const vec3* upper) const;
    bool IsNotOverTable() const;                           // @ 0x820EAFF0
    /** Whether the special case the set is made for is the one asked for. @ 0x820EB020 */
    bool MatchesSpecialty(const uint32_t* swingFlags) const;
};
XML_ENUM_FIELD_TYPE(pcrSwingSet::xmlNodeStructSpecialty, g_specialtyFieldType, 4);  // @ 0x825CA00C, vtable @ 0x8202E978

/** Condition under which a miss clip is used (vtable @ 0x8202EF54). */
struct pcrSwingMissRange : rage::xmlNodeStruct {
    enum Type : int32_t { kSphere, kHeading };
    int32_t m_type;                  // +0x10  tells the class of an object in a resource

    ~pcrSwingMissRange() override;                         // [0]  @ 0x820EC2F8, used by both subclasses
    void AddValues() override {}                           // [21]
    virtual void Prepare(const vec3* creatureMatrix) = 0;  // [23]
    virtual bool Contains(const gdBallPredictSample* ball, float* outScore) const = 0;  // [24]
};

/** The ball lies in a direction and at a distance (vtable @ 0x8202F034). */
struct pcrSwingMissRangeHeading : pcrSwingMissRange {
    float m_minAngle;                // +0x14  XML MinAngle
    float m_maxAngle;                // +0x18  XML MaxAngle
    float m_minDist;             // +0x1C  XML MinDist
    float m_maxDist;             // +0x20  XML MaxDist
    uint8_t m_paddingAfterMaxDistance[0x0C];  // +0x24
    vec3  m_creatureMatrix[4];       // +0x30  set by Prepare, as are the next two
    float m_minDistanceSquared;      // +0x70
    float m_maxDistanceSquared;      // +0x74

    bool IsType(uint32_t typeId) const override;           // [20] @ 0x820EC4E0
    void AddValues() override;                        // [21] @ 0x820EC528
    const char* GetTypeName() const override;              // [22] @ 0x820E7CA8
    void Prepare(const vec3* creatureMatrix) override;     // [23] @ 0x820EC358
    bool Contains(const gdBallPredictSample* ball, float* outScore) const override;  // [24] @ 0x820EC3B0
};

/** The ball lies in a sphere (vtable @ 0x8202EFC4). */
struct pcrSwingMissRangeSphere : pcrSwingMissRange {
    uint8_t m_paddingBeforeCenter[0x0C];  // +0x14
    vec3    m_center;                // +0x20  XML Center
    float   m_radius;                // +0x30  XML Radius
    uint8_t m_paddingAfterRadius[0x0C];  // +0x34
    vec3    m_worldCenter;           // +0x40  set by Prepare, as is the next one
    float   m_radiusSquared;         // +0x50

    bool IsType(uint32_t typeId) const override;           // [20] @ 0x820EC248
    void AddValues() override;                        // [21] @ 0x820EC290
    const char* GetTypeName() const override;              // [22] @ 0x820E7C98
    void Prepare(const vec3* creatureMatrix) override;     // [23] @ 0x820EC158
    bool Contains(const gdBallPredictSample* ball, float* outScore) const override;  // [24] @ 0x820EC1F8
};

/** A clip for a ball that is out of reach (vtable @ 0x8202E3FC). */
struct pcrSwingMissData : rage::xmlNodeStruct {
    crAnimation*  m_clip;               // +0x10  XML AnimName
    EmotePath* m_path;               // +0x14  points on the ground that the clip passes
    float      m_minStartPosX;          // +0x18  XML MinStartPosX
    float      m_maxStartPosX;          // +0x1C  XML MaxStartPosX
    int32_t    m_contactFrame;       // +0x20  XML ContactFrame
    int32_t    m_maxFramesBefore;    // +0x24  XML MaxFramesBefore
    int32_t    m_maxFramesAfter;     // +0x28  XML MaxFramesAfter
    int32_t    m_maxSamplesFromEnd;  // +0x2C  XML MaxSamplesFromEnd
    int32_t    m_hitZone;            // +0x30  XML HitZone
    int32_t    m_activationCategory;  // +0x34  XML ActivationCategory
    atArray<pcrSwingMissRange*> m_ranges;  // +0x38

    explicit pcrSwingMissData(const rage::ResourceMap& map);  // @ 0x820E8490
    ~pcrSwingMissData() override;                 // [0]  @ 0x820E7CB8
    void PostLoadChildren() override;             // [3]  @ 0x820E83F8
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820E8268
    void AddValues() override;               // [21] @ 0x820E82B0
    const char* GetTypeName() const override;     // [22] @ 0x820E8258

    /** Plans the clip if a later position of the ball fits it. @ 0x820E7D30 */
    bool TryPlan(const vec3* creatureMatrix, SwingPlan* plan, int32_t playerIndex);
    /** True from a place where the clip may not start. @ 0x820E7FE0 */
    bool IsStartBlocked(const vec3* creatureMatrix) const;
    void FillPlan(SwingPlan* plan, const gdBallPredictSample* ball, float score) const;  // @ 0x820E80C0
};

/** All miss clips (vtable @ 0x8202E2CC). */
struct pcrSwingMissSet : rage::xmlNodeStruct {
    atArray<pcrSwingMissData*> m_misses;  // +0x10

    explicit pcrSwingMissSet(const rage::ResourceMap& map);  // @ 0x820E7B10
    ~pcrSwingMissSet() override;                  // [0]  @ 0x820E79A8
    void PostLoadChildren() override;             // [3]  @ 0x820E7A78
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820E7A30
    void AddValues() override {}             // [21]
    const char* GetTypeName() const override;     // [22] @ 0x820E7A20
};

/** A clip for a swing that is broken off (vtable @ 0x8202EA64). */
struct pcrSwingAbortData : rage::xmlNodeStruct {
    class xmlNodeStructApproxHitZone;

    crAnimation* m_clip;                // +0x10  XML AnimName
    int32_t   m_anticipationFrame;   // +0x14  XML AnticipationFrame
    int32_t   m_anticipationFrameTolerance;  // +0x18  XML AnticipationFrameTolerance
    int32_t   m_approxHitZone;       // +0x1C  XML ApproxHitZone, see pcrSwingAbortSet::ClassifyBall

    explicit pcrSwingAbortData(const rage::ResourceMap& map) { rage::Relocate(m_clip, map); }
    ~pcrSwingAbortData() override;                // [0]  @ 0x820EB4B0
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820EB520
    void AddValues() override;               // [21] @ 0x820EB568
    const char* GetTypeName() const override;     // [22] @ 0x820EB510
};
XML_ENUM_FIELD_TYPE(pcrSwingAbortData::xmlNodeStructApproxHitZone, g_approxHitZoneFieldType, 6);  // @ 0x825CA010, vtable @ 0x8202EAC8

/** All clips for swings that are broken off (vtable @ 0x8202E484). */
struct pcrSwingAbortSet : rage::xmlNodeStruct {
    atArray<pcrSwingAbortData*> m_aborts;  // +0x10
    float m_autoMoveWidth;           // +0x18  XML AutoMoveWidth
    float m_midRangeWidth;           // +0x1C  XML MidRangeWidth

    explicit pcrSwingAbortSet(const rage::ResourceMap& map);  // @ 0x820E9648
    ~pcrSwingAbortSet() override;                 // [0]  @ 0x820E8F70
    void PostLoadChildren() override;             // [3]  @ 0x820E95B0
    bool IsType(uint32_t typeId) const override;  // [20] @ 0x820E94F8
    void AddValues() override;               // [21] @ 0x820E9540
    const char* GetTypeName() const override;     // [22] @ 0x820E94E8

    bool TryPlan(const vec3* creatureMatrix, SwingPlan* plan) const;       // @ 0x820E8FE8
    /** Zone and time of the ball while it may still be let go. @ 0x820E90C8 */
    bool FindZone(const vec3* creatureMatrix, int32_t* outZone, float* outTime) const;
    /** Approximate hit zone, 0 to 5, for a ball position. @ 0x820E91E0 */
    int32_t ClassifyBall(const vec3* creatureMatrix, const vec3* ballPosition) const;
    void FillPlan(SwingPlan* plan, const pcrSwingAbortData* data, float time) const;  // @ 0x820E9330
};

// ── Choosing a swing ────────────────────────────────────────────────────────

/** The clips chosen for a swing, the ball they are to meet and the frames. */
struct SwingPlan {
    enum Flags : uint8_t {
        kNear     = 1 << 0,   // the distance is below the limit of the zone
        kInTime   = 1 << 1,  // set by SwingPlan_UpdateInTime
        kMiss     = 1 << 2,  // a pcrSwingMissData
        kAbort    = 1 << 3,  // a pcrSwingAbortData
        kSpecialty = 1 << 4,  // the set matches the specialty asked for
    };

    pcrSwingBlend m_clips;           // +0x000
    uint8_t       m_reservedAfterClips[0x10];  // +0x070  purpose unknown
    gdBallPredictSample m_snapshot;  // +0x080  the ball at contact; time 0 when there is none
    vec3          m_contactPosition;  // +0x0D0
    vec3          m_matrix[4];       // +0x0E0  place of the creature, written by pcrSwingSolver::Select
    float         m_timeUntilStart;  // +0x120
    float         m_score;           // +0x124  distance squared; less is better
    float         m_elapsedTime;     // +0x128
    float         m_startDelay;      // +0x12C
    int16_t       m_anticipationFrame;  // +0x130
    int16_t       m_contactFrame;    // +0x132
    int16_t       m_blendOutFrame;   // +0x134
    int16_t       m_blendEndFrame;   // +0x136
    uint8_t       m_flags;           // +0x138
    uint8_t       m_hitZone;         // +0x139
    uint8_t       m_entryPose;       // +0x13A
    uint8_t       m_paddingAfterEntryPose[5];  // +0x13B

    SwingPlan();                                  // @ 0x820D69F8
    void Clear();                                 // @ 0x820D6D48
    void CopyFrom(const SwingPlan& source);       // @ 0x820D7358
    /** Reads everything but the clips. @ 0x820D74F8 */
    void ReadFrom(rage::datBitBuffer* buffer);
    /** Appends everything but the clips. @ 0x820D7688 */
    void WriteTo(rage::datBitBuffer* buffer) const;
    bool HasSnapshot() const;                     // @ 0x820D6D20
    void DoBallFudge();                           // @ 0x820D6B90, pong_ball_predict.cpp; name from its debug text
    /** True if this plan is to replace another. @ 0x820D6F48 */
    bool IsBetterThan(const SwingPlan* other) const;
};

/** Chooses among the swings of one kind (vtable @ 0x82028964). */
struct pcrSwingSolver : rage::datBase {
    ConstString m_reservedTextAtStart;  // +0x004  purpose unknown
    ConstString m_reservedTextBeforeTree;  // +0x008  purpose unknown
    XmlTree   m_tree;                // +0x00C  empty after loading from a resource
    xmlNode*  m_root;                // +0x01C  the parent of all sets
    SwingPlan m_plan;                // +0x020
    atArray<pcrSwingSet*>        m_sets;       // +0x160
    atArray<pcrSwingMissSet*>    m_missSets;   // +0x168  tried when no set fits
    atArray<pcrSwingAbortSet*>   m_abortSets;  // +0x170  used instead while the ball flags 0 and 1 are set
    uint8_t   m_isItz;               // +0x178  accept every set whose activation category fits
    uint8_t   m_isSoftShot;          // +0x179
    uint8_t   m_paddingAfterSoftShot[6];  // +0x17A
    vec3      m_targetPosition;      // +0x180  the creature, written by pongBlender::SetSwingTarget
    int32_t   m_playerIndex;         // +0x190
    uint8_t   m_reservedAfterPlayerIndex;  // +0x194  has to be set for m_startPhase; purpose unknown
    uint8_t   m_reservedBeforeStartPhaseFlag[15];  // +0x195  purpose unknown
    uint8_t   m_reservedStartPhaseFlag;  // +0x1A4  has to be set for m_startPhase; purpose unknown
    uint8_t   m_paddingAfterStartPhaseFlag[3];  // +0x1A5
    float     m_startPhase;          // +0x1A8  contact frame as a fraction of the clip
    uint8_t   m_reservedAfterStartPhase[0x14];  // +0x1AC  purpose unknown
    SwingPlan m_reservedPlans[2];    // +0x1C0  purpose unknown

    explicit pcrSwingSolver(const rage::ResourceMap& map);  // @ 0x820D9E70
    ~pcrSwingSolver() override;                              // [0] @ 0x820D7E68
    /** Makes the sets the children of m_root. @ 0x820D9C70 */
    void LinkSets();

    /** Chooses a plan for the ball. False if nothing fits. @ 0x820D7F40 */
    bool Select(const uint32_t* swingFlags, float strength, bool fromITZ, bool fromSoft);
    bool IsSetUsable(const uint32_t* swingFlags, const pcrSwingSet* set,
                     bool fromITZ, bool fromSoft) const;                   // @ 0x820D97E0
    /** The place of the creature is passed too but not read. */
    bool PlanWithSet(const pcrSwingSet* set, float strength, const vec3* toCreature,
                     const vec3* creature, SwingPlan* plan);                     // @ 0x820D83C8
    /** Gives a blend its times, the ball sample it is for and its rating. @ 0x820D8898 */
    void FinishPlan(SwingPlan* plan, const pcrSwingSet* set, const gdBallPredictSample* sample, float strength,
                    float distanceSquared, float limit) const;
    /** The part of the court where the player may stand, seen from the creature. @ 0x820D8B90 */
    void GetPlayerArea(const vec3* toCreature, vec3* outLower, vec3* outUpper) const;
    void FudgeBall();                                     // @ 0x820D95E0, pong_ball_predict.cpp
    int  CollectSamples(const pcrSwingSet* set, gdBallPredictSample* outSamples,
                        int capacity);                                     // @ 0x820D8D08
};

/**
 * Place of every ball sample in the creature's space, refreshed once a frame
 * and shared by all solvers. @ 0x82606970
 */
struct SwingBallPath {
    int32_t  m_playerIndex = -1;     // +0x000
    int32_t  m_count = 0;            // +0x004
    int32_t  m_first = -1;           // +0x008  index of the first sample in the ball queue, -1 for none
    uint32_t m_frame = 0;            // +0x00C  frame of the last Refresh
    vec3     m_positions[120];       // +0x010
    uint8_t  m_reservedFlag = 0;     // +0x790  purpose unknown
    float    m_reservedAfterFlag = 0.0f;  // +0x794  purpose unknown
    float    m_reservedBeforeValues = 2.0f;  // +0x798  purpose unknown
    float    m_reservedValues[4] = {};  // +0x79C  purpose unknown
    uint8_t  m_paddingAfterValues[4];  // +0x7AC  the samples are aligned to 16 bytes
    gdBallPredictSample m_reservedSamples[3];  // +0x7B0  cleared once; nothing that uses them has been found

    SwingBallPath();                                                       // @ 0x820E8830
    void Refresh(const vec3* toCreature, int32_t playerIndex);             // @ 0x820E88F8
    /** Finds the samples in a box, or the nearest one; returns their number. @ 0x820E8B50 */
    int FindInBox(const vec3* lower, const vec3* upper, int32_t* outFirst, int32_t* outLast) const;
};
static_assert(offsetof(SwingBallPath, m_reservedSamples) == 0x7B0, "SwingBallPath layout");

/** XML "ActivationCategory": when swings may be used. */
struct pcrActivationCategory {
    class xmlNodeStructCategory;

    /** The conditions of a category. @ 0x820D45A0 */
    static bool IsActive(int32_t playerIndex, int32_t category);
    /** Lists the categories and which of them are active, if g_showsActivationCategories is set. @ 0x820D4DA0 */
    static void DrawDebug();
};
XML_ENUM_FIELD_TYPE(pcrActivationCategory::xmlNodeStructCategory, g_categoryFieldType, 14);  // @ 0x825C9FEC, vtable @ 0x8202875C
/** True when the stick points towards +Z. @ 0x820D4CF8 */
bool IsStickForward(int32_t playerIndex);

// ── The predicted path of the ball ──────────────────────────────────────────

int32_t gdBallPredictData_FindFirstBounced(gdBallPredictData* ball);       // @ 0x821D8990
int32_t gdBallPredictData_FindEndOfBounced(gdBallPredictData* ball, int32_t first);  // @ 0x821D8A30
float   BallPath_TimeOfFirstBounced();                                      // @ 0x820D94F8
int32_t gdBallPredictData_FindNearestIndex(gdBallPredictData* ball, float time);  // @ 0x821D8168
gdBallPredictSample* gdBallPredictData_FindNearestDepth(gdBallPredictData* ball, float depth);  // @ 0x821D7ED8

void  TableBox_Update(const vec3* position);                                // @ 0x820E8CD8
int   Segment_ClosestToOrigin(const vec3* start, const vec3* path, vec3* outPoint);  // @ 0x8223C3B8
vec3* TransformPointInPlace(vec3* point, const vec3* matrix);               // @ 0x820D7DE0

extern vec3 g_kCourtBoxInnerMax;  // @ 0x82607230
extern vec3 g_kCourtBoxInnerMin;  // @ 0x82607240
extern vec3 g_kCourtBoxOuterMax;  // @ 0x82607220
extern vec3 g_kCourtBoxOuterMin;  // @ 0x82607210
