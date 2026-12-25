/**
 * ik_parts.hpp - which bones the inverse kinematics of a body works on
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A body has parts (spine, head, arms and legs), and each part lists its bones.
 * A bone finder looks them up in a skeleton. The solvers that move the bones
 * are in ik_solver.hpp.
 *
 * Class names come from the type information of the image, those of Init from
 * its messages. The other names are inferred. The constructors for objects in a
 * resource file are in ik_resource.cpp.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/resource_pointer.hpp"

#include <cstdint>

namespace rage {

/** Array of bones (atArray). */
struct crIKBoneList {
    ResourcePointer<crBoneData>* m_bones = nullptr;  // +0x00
    uint16_t                   m_count = 0;        // +0x04
    uint16_t                   m_capacity = 0;     // +0x06

    crIKBoneList() = default;
    explicit crIKBoneList(const ResourceMap& map);

    /** Makes room. The count is left alone, and an old block is not freed. @ 0x821379C8 */
    void Allocate(uint16_t capacity);

    void Reset(uint16_t capacity);
    void Add(crBoneData* bone) { m_bones[m_count++] = bone; }
};

// ── Bone finders ────────────────────────────────────────────────────────────

/**
 * Looks up the bones of one part. `query` is the number of the bone within the
 * part, `index` counts the bones of a series such as a neck, and `side` is the
 * letter of an arm or a leg, 0 for other parts. [vtable @ 0x82033BF0]
 */
class crIKBodyBoneFinder {
public:
    virtual ~crIKBodyBoneFinder() {}                                                                 // [0] @ 0x82136568
    virtual int GetBoneCount(const crSkeletonData* skeleton, int query, char side) = 0;             // [1]
    virtual crBoneData* FindBone(const crSkeletonData* skeleton, int query, int index, char side) = 0;  // [2]
};

/** Array of names. */
struct crIKNameList {
    const char** m_names = nullptr;  // +0x00
    uint16_t     m_count = 0;        // +0x04
    uint16_t     m_capacity = 0;     // +0x06
};

/**
 * Finds bones by name (ik_bone_finder.cpp). The name for a query can be
 *
 *     name    all bones name, name1, name2 and so on
 *     name+   only the last one of these
 *     #n      bone n of the skeleton
 *
 * and is put into 13 patterns such as "char_%l_%s", the first match counts.
 * [vtable @ 0x82033C28]
 */
class crIKBodyBoneFinderByName : public crIKBodyBoneFinder {
public:
    static const int kPatternCount = 13;
    static const char* const kPatterns[kPatternCount];  // @ 0x825C939C

    /** The last two are not read: the constructor always takes kPatterns. @ 0x82137200 */
    crIKBodyBoneFinderByName(const char* const* names, int nameCount, const char* const* patterns, int patternCount);
    ~crIKBodyBoneFinderByName() override;                                                                 // [0] @ 0x82136618
    int GetBoneCount(const crSkeletonData* skeleton, int query, char side) override;                     // [1] @ 0x82137748
    crBoneData* FindBone(const crSkeletonData* skeleton, int query, int index, char side) override;        // [2] @ 0x82137838

    /** Looks for a bone with any of the patterns; number 0 stands for none. @ 0x82137570 */
    crBoneData* FindByName(const crSkeletonData* skeleton, const char* name, int number, char side) const;

private:
    /** Splits the name of a query; does not use the finder. @ 0x82137640 */
    void ParseName(const char* text, char* name, bool* isBoneIndex, bool* isLast) const;

    crIKNameList m_names;     // +0x04  for each query, can be null
    crIKNameList m_patterns;  // +0x0C
};

// ── Parts ───────────────────────────────────────────────────────────────────

/** [vtable @ 0x82033C04] */
class crIKPart {
public:
    enum Type {
        kSpine = 0,
        kHead  = 1,
        kArm   = 2,
        kLeg   = 3,
    };

    virtual ~crIKPart() {}                                                               // [0] @ 0x82136520
    virtual int GetType() const = 0;                                                     // [1]
    virtual bool Init(const crSkeletonData* skeleton, crIKBodyBoneFinder* finder) = 0;  // [2]
    virtual int GetBoneCount() const = 0;                                                // [3]
    virtual crBoneData* GetBone(int index) const = 0;                                      // [4]
    virtual crBoneData* GetEndBone() const = 0;                                            // [5]  the one that a solver places
    virtual crBoneData* GetTipBone() const { return nullptr; }                             // [6]  beyond the end bone
};

/** The root, a series of spine bones, the pelvis. [vtable @ 0x820336B0] */
class crIKSpine : public crIKPart {
public:
    crIKSpine() = default;
    explicit crIKSpine(const ResourceMap& map);                                          // @ 0x82136668
    ~crIKSpine() override;                                                               // [0] @ 0x82135A28
    int GetType() const override { return kSpine; }                                      // [1]
    bool Init(const crSkeletonData* skeleton, crIKBodyBoneFinder* finder) override;     // [2] @ 0x821366D0
    int GetBoneCount() const override;                                                   // [3] @ 0x821359E0
    crBoneData* GetBone(int index) const override;                                         // [4] @ 0x82136878
    crBoneData* GetEndBone() const override;                                               // [5] @ 0x821359F0

    ResourcePointer<crBoneData> m_rootBone;                 // +0x04
    crIKBoneList              m_spineBones;               // +0x08
    ResourcePointer<crBoneData> m_pelvisBone;               // +0x10
    float                     m_reservedAfterPelvisBone;  // +0x14  written by pongSkelLookAtDriver, but no solver reads it
    float                     m_maxSpeed;                 // +0x18  radians per second, 0 for no limit
    uint32_t                  m_reservedAfterMaxSpeed;    // +0x1C  purpose unknown
    phVec4                    m_forward;                  // +0x20  direction that is turned to the target
    phVec4                    m_up;                       // +0x30  axis of the first turn
};

/** The spine below, a series of neck bones, the head. [vtable @ 0x820336D4] */
class crIKHead : public crIKPart {
public:
    crIKHead() = default;
    explicit crIKHead(const ResourceMap& map);                                           // @ 0x821368C8
    ~crIKHead() override;                                                                // [0] @ 0x82135AA0
    int GetType() const override { return kHead; }                                       // [1]
    bool Init(const crSkeletonData* skeleton, crIKBodyBoneFinder* finder) override;     // [2] @ 0x82136930
    int GetBoneCount() const override { return m_neckBones.m_count + 2; }                // [3] shares 0x821359E0
    crBoneData* GetBone(int index) const override;                                         // [4] @ 0x82136AD8
    crBoneData* GetEndBone() const override { return m_headBone; }                         // [5]

    ResourcePointer<crBoneData> m_spineBone;              // +0x04
    crIKBoneList              m_neckBones;              // +0x08
    ResourcePointer<crBoneData> m_headBone;               // +0x10
    float                     m_reservedAfterHeadBone;  // +0x14  see crIKSpine
    float                     m_maxSpeed;               // +0x18  radians per second, 0 for no limit
    uint32_t                  m_reservedAfterMaxSpeed;  // +0x1C  purpose unknown
    phVec4                    m_forward;                // +0x20  direction that is turned to the target
    phVec4                    m_up;                     // +0x30  axis of the first turn
};

/** [vtable @ 0x820336F8] */
class alignas(16) crIKLimb : public crIKPart {
public:
    enum Bone {
        kSpineBone = 0,
        kJoint     = 1,  // clavicle or pelvis
        kUpper     = 2,
        kUpperRoll = 3,  // can be null
        kLower     = 4,
        kLowerRoll = 5,  // can be null
        kAppendage = 6,  // wrist or ankle
        kTip       = 7,  // ball of the foot, can be null
        kBoneCount = 8,
    };

    crIKLimb() = default;
    explicit crIKLimb(const ResourceMap& map);                                           // @ 0x82136B20
    bool Init(const crSkeletonData* skeleton, crIKBodyBoneFinder* finder) override;     // [2] @ 0x82136B98
    int GetBoneCount() const override { return kBoneCount; }                             // [3]
    crBoneData* GetBone(int index) const override;                                         // [4] @ 0x82137178
    crBoneData* GetEndBone() const override { return m_bones[kAppendage]; }                // [5] @ 0x82135B18
    crBoneData* GetTipBone() const override { return m_bones[kTip]; }                      // [6] @ 0x82488838
    virtual bool IsArm() const { return false; }                                         // [7]
    virtual bool IsLeg() const { return false; }                                         // [8]

    float                     m_upperRollShare;     // +0x04  how much of the twist of the upper bone its roll bone takes
    float                     m_lowerRollShare;     // +0x08
    float                     m_appendageShare;     // +0x0C  how much of the new twist of the appendage the lower bone takes
    ResourcePointer<crBoneData> m_bones[kBoneCount];  // +0x10
    phVec4                    m_rollAxis;           // +0x30  along the bones
    phVec4                    m_bendAxis;           // +0x40  of the elbow or the knee
    char                      m_side;               // +0x50  'l' or 'r'

private:
    void FindRollAxis();
    void FindBendAxis();
};

/** [vtable @ 0x82033724] */
class crIKArm : public crIKLimb {
public:
    using crIKLimb::crIKLimb;
    int GetType() const override { return kArm; }
    bool IsArm() const override { return true; }
};

/** [vtable @ 0x82033750] */
class crIKLeg : public crIKLimb {
public:
    using crIKLimb::crIKLimb;
    int GetType() const override { return kLeg; }
    bool IsLeg() const override { return true; }
};

// ── Bodies ──────────────────────────────────────────────────────────────────

/** One finder for each part. */
struct crIKFinderList {
    crIKBodyBoneFinder** m_finders = nullptr;  // +0x00
    uint16_t             m_count = 0;          // +0x04
    uint16_t             m_capacity = 0;       // +0x06
};

struct crIKArms {
    crIKArm m_sides[2];
};

struct crIKLegs {
    crIKLeg m_sides[2];
};

/** [vtable @ 0x8203377C] */
class crIKBodyBase {
public:
    crIKBodyBase() = default;
    explicit crIKBodyBase(const ResourceMap& map);    // inlined
    virtual ~crIKBodyBase() {}                                                           // [0] @ 0x82135B20
    virtual bool Init(const crSkeletonData* skeleton, const crIKFinderList& finders);  // [1] @ 0x82135B68
    virtual int GetPartCount() const = 0;                                                // [2]
    virtual crIKPart* GetPart(int index) = 0;                                            // [3]

    ResourcePointer<const crSkeletonData> m_skeleton;  // +0x04
};

/** [vtable @ 0x82033794] */
class crIKBodyHumanoid : public crIKBodyBase {
public:
    crIKBodyHumanoid() = default;
    explicit crIKBodyHumanoid(const ResourceMap& map);         // @ 0x82135DA0
    ~crIKBodyHumanoid() override;                              // [0] @ 0x82135D50
    int GetPartCount() const override { return 6; }            // [2]
    crIKPart* GetPart(int index) override;                     // [3] @ 0x82136248
    virtual bool InitByName(const crSkeletonData* skeleton);  // [4] @ 0x82135EC0

    crIKArms* m_arms;   // +0x08
    crIKLegs* m_legs;   // +0x0C
    crIKSpine m_spine;  // +0x10
    crIKHead  m_head;   // +0x50
};

}  // namespace rage
