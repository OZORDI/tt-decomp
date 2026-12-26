/**
 * anim_frame.hpp - animation clips, sampled frames and skeletons
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A clip (rage::crAnimation) stores tracks. Sampling it at a time writes a
 * frame (rage::crAnimFrame), which is a sorted list of degrees of freedom
 * ("dofs", rage::crAnimDof). Applying the frame's dofs to a skeleton gives
 * local bone matrices, which are then multiplied down the hierarchy.
 *
 * Offsets in comments are those of the original 32-bit layout. Pointers are
 * native, so these structs are not a byte image of guest memory.
 */
#pragma once

#include <cstdint>
#include <cstring>

#include "anim_dof.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/resource_pointer.hpp"

struct QuatPose;

namespace rage {
struct ResourceMap;
class fiBaseTokenizer;
}
struct fiStream;

/** The dofs of a frame, which owns them; an atArray of owning pointers in the original. */
struct AnimDofList {
    crAnimDof** m_elements = nullptr;  // +0x00
    uint16_t  m_count = 0;           // +0x04
    uint16_t  m_capacity = 0;        // +0x06  0 when m_elements is not owned

    crAnimDof*& operator[](int index) { return m_elements[index]; }
    crAnimDof* operator[](int index) const { return m_elements[index]; }

    /** Allocates a new list of empty pointers; the count stays. @ 0x8224DDE8 */
    void Allocate(int capacity);
    /** Adds an element and returns it. A full list first grows by growBy. @ 0x8224DE98 */
    crAnimDof*& Append(uint16_t growBy);
};

namespace rage {

/** rage::crAnimFrame (vtable @ 0x8204FCBC). Dofs are sorted by (type, id). */
struct crAnimFrame {
    crAnimFrame() = default;
    crAnimFrame(const crAnimFrame& other);                    // @ 0x8224AA68
    crAnimFrame& operator=(const crAnimFrame&) = delete;
    /** For an object that was loaded as a resource. */
    explicit crAnimFrame(const rage::ResourceMap& map);     // @ 0x8224AB00

    virtual ~crAnimFrame();                                 // [0] @ 0x822E1020 (body 0x8224ABD8)
    /** A new dof without a type and an id; nullptr for an unknown kind. */
    virtual crAnimDof* CreateDof(int kind);                 // [1] @ 0x8224C0F8
    virtual void DeleteDof(crAnimDof* dof);                 // [2] @ 0x8224C100

    uint32_t    m_reservedBeforeDofs = 0;  // +0x04  purpose unknown
    AnimDofList m_dofs;       // +0x08
};

/** rage::crAnimation (vtable @ 0x8204FCB0). Tracks are sorted by (type, id). */
struct crAnimation : rage::datBase {
    enum Flags : uint32_t {
        kLoops    = 1 << 0,
        kHasMover = 1 << 4,  // dofs 5 and 6 hold the root motion
        kFileHadExtra = 1 << 5,  // the frames of the old file had one more number, kFileFrameHasExtra
    };

    /** Leaves the fourth lane of the displacement alone. Expanded in its callers, for example in fragDrawable::AddAnimation. */
    crAnimation() { m_displacement.m_lanes[0] = m_displacement.m_lanes[1] = m_displacement.m_lanes[2] = 0.0f; }
    crAnimation(const crAnimation&) = delete;
    /** For an object that was loaded as a resource. @ 0x822484B8 */
    explicit crAnimation(const rage::ResourceMap& map);
    crAnimation& operator=(const crAnimation&) = delete;
    ~crAnimation() override;                       // [0] @ 0x82248438
    void Clear();                               // @ 0x82248720

    void CopyFrom(const crAnimation* other);       // @ 0x82248588

    /** Reads an "anim" file. The last argument is not used. @ 0x82249708 */
    bool Load(const char* name, int openFlag, bool ignoredFlag);
    void Serialize(AnimArchive& archive);       // @ 0x822490A0

    // These add tracks for all dofs of some frames, whose number has to be
    // m_frameCount. They return false if not all dofs got one.
    /** The frames may have different dofs. @ 0x82249A18 */
    bool SetFrames(const atArray<crAnimFrame*>& frames, float tolerance);
    /** For frames with the same list of dofs. @ 0x82249EF8 */
    bool SetEqualFrames(const atArray<crAnimFrame*>& frames, float tolerance);

    uint32_t                  m_flags = 0;          // +0x04
    uint16_t                  m_refCount = 1;       // +0x08
    uint16_t                  m_frameCount = 0;     // +0x0A
    float                     m_duration = 0.0f;    // +0x0C
    AnimChannelLanes          m_displacement;       // +0x10  how far the mover gets
    char*                     m_name = nullptr;     // +0x20  owned
    /**
     * rage::ResourceOwner<AnimTrack>::ResourceOwner @ 0x8224A6D0
     * atArray<rage::ResourceOwner<AnimTrack>>::Create @ 0x8224A510
     * Append with a growth: 0x8224A5A8
     */
    atArray<rage::ResourceOwner<AnimTrack>> m_tracks;  // +0x24
    uint32_t                  m_reservedAfterTracks = 0;  // +0x2C  purpose unknown

private:
    /** The rest of a file that stores whole frames. @ 0x82249248 */
    bool ReadFrames(fiStream* stream);
    /** Fails if there is a track for the same dof already. @ 0x8224A438 */
    bool AddTrack(AnimTrack* track);
};

}  // namespace rage

using rage::crAnimFrame;
using rage::crAnimation;

/** Which values of a bone an animation may set. The single bits are not known. */
enum AnimBoneDofFlags : uint32_t {
    kBoneRotates = 0x00F,
    kBoneMoves   = 0x380,
};

/** Static description of one bone; 192 bytes each in the original. */
struct crBoneData {
    /** Axes about which the bone turns. Inferred: the limits below only count for these. */
    enum Flags : uint32_t {
        kTurnsFreely = 1 << 0,  // about all three
        kTurnsAboutX = 1 << 1,
        kTurnsAboutY = 1 << 2,
        kTurnsAboutZ = 1 << 3,
        // There is a limit for the axis. A bone does not turn about it if both limits are the same.
        kLimitsX     = 1 << 4,
        kLimitsY     = 1 << 5,
        kLimitsZ     = 1 << 6,
        kIsVisible   = 1 << 19,
    };

    crBoneData();  // @ 0x8214D620

    /** Read the bone with its children from a file of that version. Names from their debug texts. @ 0x8214D6E8 */
    bool Load_v100(rage::fiBaseTokenizer* tokenizer, crBoneData** nextBone, int* nextIndex);
    bool Load_v101(rage::fiBaseTokenizer* tokenizer, crBoneData** nextBone, int* nextIndex);  // @ 0x8214DAA0
    /** The name follows the other two. @ 0x8214DFE0 */
    bool Load_v104(rage::fiBaseTokenizer* tokenizer, crBoneData** nextBone, int* nextIndex);

    const char* m_name;                // +0x00
    uint32_t    m_flags;               // +0x04  also AnimBoneDofFlags
    crBoneData*   m_nextSibling;         // +0x08
    crBoneData*   m_firstChild;          // +0x0C
    crBoneData*   m_parent;              // +0x10
    uint16_t    m_index;               // +0x14
    uint16_t    m_id;                  // +0x16  the bone's number in animation files
    uint16_t    m_mirrorIndex;         // +0x18  of the same bone on the other side of the body
    uint8_t     m_translationAxisCount;  // +0x1A  axes along which it moves
    uint8_t     m_rotationAxisCount;   // +0x1B
    uint8_t     m_scaleAxisCount;      // +0x1C
    float       m_restTranslation[4];  // +0x20
    float       m_restEulers[4];       // +0x30
    float       m_restScale[4];        // +0x40
    float       m_restPosition[4];     // +0x50  used as the skinning origin
    float       m_preEulers[4];        // +0x60
    float       m_postEulers[4];       // +0x70
    float       m_lowTranslation[4];   // +0x80  limits of the translation
    float       m_highTranslation[4];  // +0x90
    float       m_lowEulers[4];        // +0xA0  limits of the rotation
    float       m_highEulers[4];       // +0xB0
};

/** Maps a bone id from an animation file to an index into the skeleton. */
struct AnimBoneId {
    uint16_t m_id;     // +0x00
    uint16_t m_index;  // +0x02
};

struct crSkeletonData {
    enum Flags : uint32_t {
        kRootTranslationOnly = 1 << 0,  // translation dofs move the root bone only
        kHasBoneIds          = 1 << 1,  // m_boneIds is filled in
        kHasJointFrames      = 1 << 2,  // some bone has extra rotations
        kPlainLocalMatrices  = 1 << 3,  // local matrices need no extra joint rotations
    };

    crSkeletonData()
        : m_bones(nullptr), m_parentIndices(nullptr), m_jointFrames(nullptr), m_boneCount(0),
          m_translationAxisCount(0), m_rotationAxisCount(0), m_scaleAxisCount(0), m_flags(0), m_boneIds(nullptr),
          m_boneIdCount(0), m_boneIdCapacity(0), m_refCount(1), m_reservedAfterRefCount(0) {}
    /** For an object that was loaded as a resource. @ 0x8214B370 */
    explicit crSkeletonData(const rage::ResourceMap& map);

    /** Null if it fails. Name from its debug text. @ 0x8214B4E8 */
    static crSkeletonData* AllocateAndLoad(const char* name, fiStream* openStream);

    crBoneData*         m_bones;               // +0x00
    const int32_t*    m_parentIndices;       // +0x04
    const float     (*m_jointFrames)[16];    // +0x08  optional, one matrix per bone
    uint16_t          m_boneCount;           // +0x0C
    uint16_t          m_translationAxisCount;  // +0x0E  of all bones together
    uint16_t          m_rotationAxisCount;   // +0x10
    uint16_t          m_scaleAxisCount;      // +0x12
    uint32_t          m_flags;               // +0x14
    const AnimBoneId* m_boneIds;             // +0x18  sorted by id
    uint16_t          m_boneIdCount;         // +0x1C
    uint16_t          m_boneIdCapacity;      // +0x1E  0 when m_boneIds is not owned
    uint16_t          m_refCount;            // +0x20
    uint16_t          m_reservedAfterRefCount;  // +0x22  purpose unknown
};

struct AnimSkeleton;

/** Local pose of one bone; 80 bytes each in the original. */
struct AnimLocalBone {
    float         m_matrix[16];  // +0x00
    AnimSkeleton* m_skeleton;    // +0x40  the one it is part of
    uint32_t      m_boneIndex;   // +0x44
    uint32_t      m_dofFlags;    // +0x48  crBoneData::m_flags
    uint32_t      m_reservedAfterDofFlags;  // +0x4C  purpose unknown, only cleared
};

/** Optional replacement for the rest pose of the bones. */
struct AnimSkinOrigins {
    const float (*m_offsets)[4];  // +0x00  instead of crBoneData::m_restTranslation
    const float (*m_origins)[4];  // +0x04  instead of crBoneData::m_restPosition
};

struct AnimSkeleton {
    AnimSkeleton() = default;
    /** For an object that was loaded as a resource. @ 0x8214C388 */
    explicit AnimSkeleton(const rage::ResourceMap& map);

    uint32_t               m_reservedAtStart;  // +0x00  purpose unknown
    crSkeletonData*      m_data;           // +0x04
    const float*           m_rootTransform;  // +0x08  optional world matrix
    AnimLocalBone*         m_localBones;     // +0x0C
    int32_t                m_boneCount;      // +0x10
    float                (*m_boneMatrices)[16];  // +0x14  model or world space
    struct PoseSlot {
        // An array of them is deleted by the function that physics/cloth.cpp calls mfResource_Free.
        ~PoseSlot() {
            if (m_capacity != 0) {
                operator delete(m_matrices);
            }
        }

        float (*m_matrices)[16] = nullptr;   // +0x00
        uint16_t m_count = 0;                // +0x04
        uint16_t m_capacity = 0;             // +0x06
    }*                     m_poseSlots;      // +0x18
    uint16_t               m_poseCount;      // +0x1C
    uint16_t               m_poseCapacity;   // +0x1E
    uint16_t               m_reservedBeforeCurrentPose;  // +0x20  purpose unknown, only cleared
    uint16_t               m_currentPose;    // +0x22  index into m_poseSlots
    const AnimSkinOrigins* m_skinOrigins;    // +0x24  optional
};

// ── Frames (anim_frame.cpp) ─────────────────────────────────────────────────
// The int parameter of the functions below is passed as 0 by every caller and
// not read; the dofs always have id 0.

/** Binary search for a dof; nullptr when absent. @ 0x8224BEF8 */
crAnimDof* AnimFrame_FindDof(const crAnimFrame* frame, uint8_t type, uint16_t id);

/** Stores a pose in a translation dof and a rotation dof, both with id 0. @ 0x8224C418 */
bool AnimFrame_SetPose(const crAnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int unused, const QuatPose* pose);

/** Reads the same pair of dofs as rotation plus translation. @ 0x8224C358 */
bool AnimFrame_GetPose(const crAnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int unused, QuatPose* pose);

/** Reads the same pair of dofs as a matrix. @ 0x8224C4A8 */
bool AnimFrame_GetMatrix(const crAnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                         int unused, float* matrix);

/** Sets the root rotation (type 1, id 0). @ 0x820DEEC8 */
bool AnimFrame_SetRootRotation(const crAnimFrame* frame, int unused, const float* quat);

/** Sets the root translation (type 0, id 0). @ 0x820D3398 */
bool AnimFrame_SetRootTranslation(const crAnimFrame* frame, int unused, const float* translation);

/** Copies out the root translation (type 0, id 0). @ 0x820CB800 */
bool AnimFrame_GetRootTranslation(const crAnimFrame* frame, int unused, float* translation);

/** True when the frame has both a type 5 and a type 6 dof with id 0. @ 0x822E09A0 */
bool AnimFrame_HasMoverDofs(const crAnimFrame* frame);

/** Matrix from the type 5 and 6 dofs, or from the root when those are absent. @ 0x822E0A30 */
float* AnimFrame_GetMoverMatrix(float* matrix, const crAnimFrame* frame);

/** Deletes the dofs of a frame and frees their array. @ 0x8224AC28 */
void AnimFrame_Clear(crAnimFrame* frame);

/**
 * Moves the root, and with it the mover if the frame has one, so that the
 * root gets this pose. @ 0x822E0AE8
 */
void AnimFrame_SetMatrix(crAnimFrame* frame, const float* matrix);

/**
 * Sets the mover, or the root in a frame without one. With moveRoot the root
 * keeps its place relative to the mover. @ 0x822E0BD0
 */
void AnimFrame_SetMoverMatrix(crAnimFrame* frame, const float* matrix, bool moveRoot);

// ── Choice of dofs (anim_frame_dofs.cpp) ────────────────────────────────────
// Each of the Init functions first deletes the dofs that the frame has. The
// values of new dofs are not set.

/** The dofs of another frame. @ 0x8224ACA0 */
void AnimFrame_InitFromFrame(crAnimFrame* frame, const crAnimFrame* other);

/** The dofs of every bone that has some, and the two of the mover. @ 0x8224AD60 */
void AnimFrame_InitFromSkeleton(crAnimFrame* frame, const crSkeletonData* skeleton);

/** Only the two dofs of the mover. @ 0x8224B1C8 */
void AnimFrame_InitMover(crAnimFrame* frame);

/** Two given dofs. @ 0x8224B308 */
void AnimFrame_InitPair(crAnimFrame* frame, int unused, const uint8_t* types, const uint16_t* ids,
                        const uint8_t* kinds);

/** One dof for every track of a clip. @ 0x8224B3F8 */
void AnimFrame_InitFromClip(crAnimFrame* frame, const crAnimation* clip);

/** Flags of the frames in a file. */
enum AnimFileFrameFlags : uint32_t {
    kFileFrameHasMover  = 0x80,        // the last rotation belongs to the mover, which also has a translation
    kFileFrameHasExtra  = 0x80000000,  // one more number at the end, which is not used
};

/**
 * Adds the dofs of one frame of a file: a translation of the root and a
 * rotation of every bone, as Euler angles. @ 0x8224B4F8
 */
void AnimFrame_Read(crAnimFrame* frame, fiStream* stream, int valueCount, uint32_t flags);

/** Adds a dof with id 0. Returns false when the frame has it already. @ 0x8224BD18 */
bool AnimFrame_AddDof(crAnimFrame* frame, uint8_t type, uint16_t unused, int kind);

/** Puts a dof in its place in the list. Returns false when there is one like it. @ 0x8224BD98 */
bool AnimFrame_InsertDof(crAnimFrame* frame, crAnimDof* dof);

/** Sorts the dofs and deletes the later one of two that are alike. @ 0x8224BF98 */
void AnimFrame_SortDofs(crAnimFrame* frame, bool unused);

// ── Blending (anim_blend.cpp) ───────────────────────────────────────────────

/** Combines one dof with the matching dof of another frame. The last argument is always 0. */
using AnimDofBlendFn = void (*)(crAnimDof* dof, crAnimDof* other, float weight, int unused);

/**
 * Decides whether a dof takes part in a blend and may set its weight, which
 * is 1.0 on entry.
 */
using AnimDofFilterFn = bool (*)(void* filterObject, uint8_t type, uint16_t id,
                                 const void* filterData, float* outWeight);

namespace rage {

/** rage::crAnimWeightSet (vtable @ 0x8204FD14): one blend weight per bone. */
struct crAnimWeightSet : rage::datBase {
    /** For an object that was loaded as a resource; part of 0x822480B0. */
    explicit crAnimWeightSet(const rage::ResourceMap& map);
    crAnimWeightSet(const crAnimWeightSet&) = delete;
    crAnimWeightSet& operator=(const crAnimWeightSet&) = delete;
    ~crAnimWeightSet() override;  // [0] @ 0x8224D3D8

    char*    m_name;     // +0x04  owned; that it is the name is a guess
    uint32_t m_reservedAfterName;    // +0x08  purpose unknown
    uint32_t m_reservedBeforeWeights;  // +0x0C  cleared with the weights, purpose unknown
    float*   m_weights;  // +0x10  owned
    uint32_t m_reservedAfterWeights;  // +0x14  purpose unknown, only cleared
};

}  // namespace rage

using rage::crAnimWeightSet;

/** Data for AnimFilter_BoneWeight. Owns the weights. */
struct AnimBoneWeightFilter {
    /** For an object that was loaded as a resource. @ 0x822480B0 */
    explicit AnimBoneWeightFilter(const rage::ResourceMap& map);
    AnimBoneWeightFilter(const AnimBoneWeightFilter&) = delete;
    AnimBoneWeightFilter& operator=(const AnimBoneWeightFilter&) = delete;
    ~AnimBoneWeightFilter() { delete m_weightSet; }  // @ 0x820C18B8, which frees the filter too

    const crSkeletonData* m_skeleton;   // +0x00
    crAnimWeightSet*          m_weightSet;  // +0x04
};

/** A frame with the filter it is blended with; owns the filter. The original name is not known. */
struct FilteredAnimFrame {
    FilteredAnimFrame() = default;
    explicit FilteredAnimFrame(const rage::ResourceMap& map);  // @ 0x820EB690
    ~FilteredAnimFrame() { delete m_filter; }                  // @ 0x820EB628

    crAnimFrame             m_dofs;              // +0x00
    AnimBoneWeightFilter* m_filter = nullptr;  // +0x10
};

/** Data for AnimFilter_BoneSlotWeight. */
struct AnimBoneSlotWeightFilter {
    const crSkeletonData* m_skeleton;     // +0x00
    const int32_t*          m_slotOfBone;   // +0x04  negative = bone not blended
    uint32_t                m_reservedAfterSlotOfBone;  // +0x08  purpose unknown
    const float*            m_slotWeights;  // +0x0C
};

/** Data for AnimFilter_BoneRange. Negative limits and null pointers switch a test off. */
struct AnimBoneRangeFilter {
    const crSkeletonData* m_skeleton;    // +0x00
    const crAnimWeightSet*    m_weightSet;   // +0x04
    int32_t                 m_firstBone;   // +0x08
    int32_t                 m_lastBone;    // +0x0C
    int32_t                 m_boneCount;   // +0x10  entries in m_bones
    const uint16_t*         m_bones;       // +0x14  sorted list of allowed bones
};

/**
 * Blends every dof that both frames have, other into frame. filter may be
 * nullptr. The last argument is always 0 and not read. @ 0x8224B800
 */
void AnimFrame_Blend(crAnimFrame* frame, const crAnimFrame* other, void* filterObject,
                     AnimDofFilterFn filter, const void* filterData, float weight,
                     AnimDofBlendFn blend, int unused);

/** Blend function that takes over the other value. @ 0x82378450 */
void AnimDof_CopyCallback(crAnimDof* dof, crAnimDof* other, float weight, int unused);

/** Usual blend function: calls crAnimDof::BlendTo. @ 0x8224BB98 */
void AnimDof_BlendCallback(crAnimDof* dof, crAnimDof* other, float weight, int unused);

/**
 * Copies the other dof. @ 0x82378450
 * The linker gave the same address to every function that only calls slot 6
 * of its first argument.
 */
void AnimDof_CopyCallback(crAnimDof* dof, crAnimDof* other, float weight, int unused);

/**
 * Blends any number of frames into this one. When the weights are less than
 * 1 together, the frame's own pose gets the rest. The parameters without a
 * name are not read: the original was compiled for no filter and
 * AnimDof_BlendCallback. @ 0x8224BA28
 */
void AnimFrame_BlendMany(crAnimFrame* frame, const atArray<crAnimFrame*>& others, AnimDofFilterFn,
                         const void*, const atArray<float>& weights, int, AnimDofBlendFn, int);

/** Function for AnimFrame_VisitDofs. */
using AnimDofVisitFn = void (*)(crAnimDof* dof, float weight, void* data);

/**
 * Calls a function for every dof that a filter lets through, or for all
 * without a filter. The function always gets the weight 0: the original was
 * compiled for that value of the parameter without a name. @ 0x8224B6F0
 */
void AnimFrame_VisitDofs(const crAnimFrame* frame, AnimDofFilterFn filter, const void* filterData, float,
                         AnimDofVisitFn visit, void* visitData);

/** Bone dofs only, weighted per bone. @ 0x822481A8 */
bool AnimFilter_BoneWeight(void* filterObject, uint8_t type, uint16_t id,
                           const void* filterData, float* outWeight);
/** Bone dofs only, weighted per group of bones. @ 0x82248250 */
bool AnimFilter_BoneSlotWeight(void* filterObject, uint8_t type, uint16_t id,
                               const void* filterData, float* outWeight);
/** Limits bone dofs to a range or list of bones; other dofs always pass. @ 0x82248308 */
bool AnimFilter_BoneRange(void* filterObject, uint8_t type, uint16_t id,
                          const void* filterData, float* outWeight);

// ── Clips (anim_clip.cpp) ───────────────────────────────────────────────────

/**
 * Samples a clip into every matching dof of a frame. Returns true when each
 * dof had a track. With wholeFrames the time is rounded to a key frame;
 * with resetMissing the unmatched dofs become identity. @ 0x822488E0
 */
bool AnimClip_Sample(const crAnimation* clip, float time, const crAnimFrame* frame,
                     bool wholeFrames, bool resetMissing);

/** Samples one dof; it becomes identity when the clip lacks the track. @ 0x82248828 */
bool AnimClip_SampleDof(const crAnimation* clip, float time, crAnimDof* dof);

/** Binary search for a track; also gives its index or the insertion point. @ 0x8224A390 */
AnimTrack* AnimClip_FindTrack(const crAnimation* clip, uint8_t type, uint16_t id, int32_t* outIndex);

// ── Skeletons (anim_skeleton.cpp) ───────────────────────────────────────────

/** Finds a bone by its name, case sensitive. Null if there is none. @ 0x8214B8D8 */
void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int unused1, unsigned int unused2);

/** Maps an animation bone id to a bone index. @ 0x821D04F0 */
bool AnimSkeletonData_FindBoneIndex(const crSkeletonData* data, uint16_t id, uint16_t* outIndex);

/** The number of a bone in animation files. False for a bone that does not exist. @ 0x8224A9F8 */
bool AnimSkeletonData_GetBoneId(const crSkeletonData* data, uint16_t index, uint16_t* outId);

/** Next bone in depth-first order below root; nullptr at the end. @ 0x820DEF38 */
crBoneData* AnimBone_Next(crBoneData* bone, const crBoneData* root);

/** Walks a bone and everything below it, depth first. */
struct AnimBoneIterator {
    crBoneData* m_root;     // +0x00
    crBoneData* m_current;  // +0x04

    crBoneData* Advance();  // @ 0x820DEFA0
};

/** Applies a dof to a skeleton's local pose; translations may go to any bone. @ 0x8224C128 */
void AnimSkeleton_ApplyDof(crAnimDof* dof, float unused, void* skeleton);

/** Same, but only the root bone takes a translation. @ 0x8224C288 */
void AnimSkeleton_ApplyDofRootOnly(crAnimDof* dof, float unused, void* skeleton);

/** The one of the two above that is right for a skeleton. */
AnimDofVisitFn AnimSkeleton_GetApplyFunction(const AnimSkeleton* skeleton);

/** The other way: sets a dof from the local pose, or to zero if the bone lacks it. @ 0x8224BBA8 */
void AnimSkeleton_ReadDof(crAnimDof* dof, float unused, void* skeleton);

/**
 * Applies the dofs of some bones, with everything below them unless
 * onlyTheseBones is set. Without bones, all dofs are applied. @ 0x8224C550
 */
void AnimSkeleton_ApplyFrameToBones(const crAnimFrame* frame, AnimSkeleton* skeleton, int boneCount,
                                    const int32_t* bones, bool onlyTheseBones);

/** Applies every dof of a frame, picking one of the two functions above. */
void AnimSkeleton_ApplyFrame(AnimSkeleton* skeleton, const crAnimFrame* frame);

/** Gives up a reference and frees the bones with the last one. Returns how many are left. @ 0x82126A90 */
int AnimSkeletonData_Release(crSkeletonData* data);

/** Frees a description whatever its number of users is. Expanded inline in the original. */
void AnimSkeletonData_Delete(crSkeletonData* data);


/** An empty skeleton with memory for a number of bones. @ 0x8214C320 */
void AnimSkeleton_Construct(AnimSkeleton* skeleton, int boneCount, int unused);

/** Allocates the pose of a skeleton that has none. @ 0x8214C530 */
void AnimSkeleton_Allocate(AnimSkeleton* skeleton, int boneCount, int unused);

/** Sets the bones, in their rest pose. @ 0x8214C6D0 */
void AnimSkeleton_Init(AnimSkeleton* skeleton, crSkeletonData* data, const float* rootTransform);

/** Frees what a skeleton owns and clears it. @ 0x8214C788 */
void AnimSkeleton_Release(AnimSkeleton* skeleton);

/** Frees all memory of a skeleton that is part of something else. @ 0x8214C4E0 */
void AnimSkeleton_Destroy(AnimSkeleton* skeleton);

/** Frees a skeleton and everything it owns. @ 0x820C5658 */
void AnimSkeleton_Delete(AnimSkeleton* skeleton);

/** Works out all bone matrices from the local pose. @ 0x8214C8F8 */
void AnimSkeleton_CalcBoneMatrices(void* skeleton);

/** The reverse of AnimSkeleton_CalcBoneMatrices. @ 0x8214CAA0 */
void AnimSkeleton_CalcLocalMatrices(void* skeleton);

/** Same for a bone and everything below it; the matrix of its parent has to be right. @ 0x8214C9C8 */
void AnimSkeleton_CalcBoneMatricesFrom(AnimSkeleton* skeleton, const crBoneData* bone);

/** The reverse for one bone and those below it: local matrices from the bone matrices. @ 0x8214CC28 */
void AnimSkeleton_CalcLocalMatricesFrom(AnimSkeleton* skeleton, const crBoneData* bone);

/** Local matrix of a bone that gives this matrix with its extra rotations. @ 0x8214D170 */
void AnimSkeleton_SetJointMatrix(AnimSkeleton* skeleton, const crBoneData* bone, const float* matrix);

/** Local matrix of a bone with its extra rotations. @ 0x8214CE88 */
void AnimSkeleton_CalcJointMatrix(const AnimSkeleton* skeleton, const crBoneData* bone, float* matrix);

/** Puts every local matrix back to the rest pose. @ 0x8214C880 */
void AnimSkeleton_ResetLocalMatrices(void* skeleton);

/** Bone matrix relative to its parent, joint rotations included. @ 0x82137E68 */
void AnimSkeleton_GetLocalMatrix(const AnimSkeleton* skeleton, const crBoneData* bone, float* matrix);

/** Opposite of AnimSkeleton_GetLocalMatrix. @ 0x82137D70 */
void AnimSkeleton_SetLocalMatrix(AnimSkeleton* skeleton, const crBoneData* bone, const float* matrix);

// The code of these two, for places where the original has them inline.
inline void AnimSkeleton_GetLocalMatrixInline(const AnimSkeleton* skeleton, const crBoneData* bone, float* matrix) {
    if (skeleton->m_data->m_flags & crSkeletonData::kPlainLocalMatrices) {
        memcpy(matrix, skeleton->m_localBones[bone->m_index].m_matrix, 16 * sizeof(float));
    } else {
        AnimSkeleton_CalcJointMatrix(skeleton, bone, matrix);
    }
}

inline void AnimSkeleton_SetLocalMatrixInline(AnimSkeleton* skeleton, const crBoneData* bone, const float* matrix) {
    if (skeleton->m_data->m_flags & crSkeletonData::kPlainLocalMatrices) {
        memcpy(skeleton->m_localBones[bone->m_index].m_matrix, matrix, 16 * sizeof(float));
    } else {
        AnimSkeleton_SetJointMatrix(skeleton, bone, matrix);
    }
}

/** Current bone matrix; worked out from the local ones if joints have extra rotations. @ 0x82137DF0 */
void AnimSkeleton_GetBoneMatrix(const AnimSkeleton* skeleton, const crBoneData* bone, float* matrix);

/**
 * Works out the matrices of a bone, of the siblings after it and of everything
 * below them. Without a parent matrix the local ones are copied. @ 0x8214E618
 */
void AnimSkeleton_CalcMatricesBelow(const crBoneData* bone, const float* parentMatrix, AnimLocalBone* localBones);

/** Extra joint rotations from a bone up to the root, as one rotation. @ 0x8214E718 */
void AnimBone_GetJointRotation(const crBoneData* bone, float* matrix);

/**
 * Rest translation in the joint space of the bone's parent. The fourth lane gets x of the translation before the
 * change of space. @ 0x8214E8E8
 */
void AnimBone_GetRestOffset(const crBoneData* bone, float* offset);

/** Bone matrix in world space, found by walking up the parents. @ 0x8214D480 */
void AnimSkeleton_CalcBoneMatrix(const AnimSkeleton* skeleton, const crBoneData* bone, float* matrix);

/**
 * Writes the skinning matrices (bone matrices minus the rest position). The fourth lane of the translation is
 * lowered like x. @ 0x8214CD70
 */
void AnimSkeleton_GetSkinMatrices(const AnimSkeleton* skeleton, float (*matrices)[16]);

/** Loads a clip from its file; the last argument is not used. */
void* crAnimation_Construct(const char* name, int openFlag, int ignoredFlag);   // @ 0x82248F98
