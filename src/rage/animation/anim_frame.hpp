/**
 * anim_frame.hpp - animation clips, sampled frames and skeletons
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A clip (rage::crAnimation) stores channels. Sampling it at a time writes a
 * frame (rage::crAnimFrame), which is a sorted list of degrees of freedom
 * ("dofs", rage::crAnimDof). Applying the frame's dofs to a skeleton gives
 * local bone matrices, which are then multiplied down the hierarchy.
 *
 * Offsets in comments are those of the original 32-bit layout. Pointers are
 * native, so these structs are not a byte image of guest memory.
 */
#pragma once

#include <cstdint>

#include "anim_dof.hpp"

struct QuatPose;

/** rage::crAnimFrame (vtable @ 0x8204FCBC). Dofs are sorted by (type, id). */
struct AnimFrame {
    void**    m_vtable;    // +0x00
    uint32_t  m_unk04;     // +0x04
    AnimDof** m_dofs;      // +0x08
    uint16_t  m_dofCount;  // +0x0C
    uint16_t  m_dofCapacity;  // +0x0E  0 when m_dofs is not owned
};

/** rage::crAnimation (vtable @ 0x8204FCB0). Channels are sorted by (type, id). */
struct AnimClip {
    enum Flags : uint32_t {
        kLoops    = 1 << 0,
        kHasMover = 1 << 4,  // dofs 5 and 6 hold the root motion
    };

    void**        m_vtable;        // +0x00
    uint32_t      m_flags;         // +0x04
    uint16_t      m_unk08;         // +0x08
    uint16_t      m_frameCount;    // +0x0A
    float         m_duration;      // +0x0C
    uint8_t       m_pad10[0x10];   // +0x10
    const char*   m_name;          // +0x20
    AnimChannel** m_channels;      // +0x24
    uint16_t      m_channelCount;  // +0x28
};

/** Static description of one bone; 192 bytes each in the original. */
struct AnimBone {
    /** Axes about which the bone turns. Inferred: the limits below only count for these. */
    enum Flags : uint32_t {
        kTurnsAboutX = 1 << 1,
        kTurnsAboutY = 1 << 2,
        kTurnsAboutZ = 1 << 3,
    };

    const char* m_name;                // +0x00
    uint32_t    m_flags;               // +0x04
    AnimBone*   m_nextSibling;         // +0x08
    AnimBone*   m_firstChild;          // +0x0C
    AnimBone*   m_parent;              // +0x10
    uint16_t    m_index;               // +0x14
    uint16_t    m_id;                  // +0x16  as in AnimBoneId
    uint8_t     m_pad18[8];            // +0x18
    float       m_restTranslation[4];  // +0x20
    float       m_restEulers[4];       // +0x30
    uint8_t     m_pad40[0x10];         // +0x40
    float       m_restPosition[4];     // +0x50  used as the skinning origin
    float       m_preEulers[4];        // +0x60
    float       m_postEulers[4];       // +0x70
    uint8_t     m_pad80[0x20];         // +0x80
    float       m_lowEulers[4];        // +0xA0  limits of the rotation
    float       m_highEulers[4];       // +0xB0
};

/** Maps a bone id from an animation file to an index into the skeleton. */
struct AnimBoneId {
    uint16_t m_id;     // +0x00
    uint16_t m_index;  // +0x02
};

struct AnimSkeletonData {
    enum Flags : uint32_t {
        kRootTranslationOnly = 1 << 0,  // translation dofs move the root bone only
        kHasBoneIds          = 1 << 1,  // m_boneIds is filled in
        kPlainLocalMatrices  = 1 << 3,  // local matrices need no extra joint rotations
    };

    AnimBone*         m_bones;               // +0x00
    const int32_t*    m_parentIndices;       // +0x04
    const float     (*m_jointFrames)[16];    // +0x08  optional, one matrix per bone
    uint16_t          m_boneCount;           // +0x0C
    uint32_t          m_unk10;               // +0x10
    uint32_t          m_flags;               // +0x14
    const AnimBoneId* m_boneIds;             // +0x18  sorted by id
    uint16_t          m_boneIdCount;         // +0x1C
};

struct AnimSkeleton;

/** Local pose of one bone; 80 bytes each in the original. */
struct AnimLocalBone {
    float         m_matrix[16];  // +0x00
    AnimSkeleton* m_skeleton;    // +0x40  the one it is part of
    uint32_t      m_boneIndex;   // +0x44
    uint32_t      m_unk48[2];    // +0x48
};

/** Optional replacement for AnimBone::m_restPosition when skinning. */
struct AnimSkinOrigins {
    uint32_t     m_unk00;        // +0x00
    const float (*m_origins)[4]; // +0x04
};

struct AnimSkeleton {
    uint32_t               m_unk00;          // +0x00
    AnimSkeletonData*      m_data;           // +0x04
    const float*           m_rootTransform;  // +0x08  optional world matrix
    AnimLocalBone*         m_localBones;     // +0x0C
    uint32_t               m_unk10;          // +0x10
    float                (*m_boneMatrices)[16];  // +0x14  model or world space
    struct PoseSlot {
        float (*m_matrices)[16];             // +0x00
        uint32_t m_unk04;                    // +0x04
    }*                     m_poseSlots;      // +0x18
    uint16_t               m_poseCount;      // +0x1C
    uint16_t               m_poseCapacity;   // +0x1E
    uint16_t               m_unk20;          // +0x20
    uint16_t               m_currentPose;    // +0x22  index into m_poseSlots
    const AnimSkinOrigins* m_skinOrigins;    // +0x24  optional
};

// ── Frames (anim_frame.cpp) ─────────────────────────────────────────────────
// The int parameter of the functions below is passed as 0 by every caller and
// not read; the dofs always have id 0.

/** Binary search for a dof; nullptr when absent. @ 0x8224BEF8 */
AnimDof* AnimFrame_FindDof(const AnimFrame* frame, uint8_t type, uint16_t id);

/** Stores a pose in a translation dof and a rotation dof, both with id 0. @ 0x8224C418 */
bool AnimFrame_SetPose(const AnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int unused, const QuatPose* pose);

/** Reads the same pair of dofs as rotation plus translation. @ 0x8224C358 */
bool AnimFrame_GetPose(const AnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                       int unused, QuatPose* pose);

/** Reads the same pair of dofs as a matrix. @ 0x8224C4A8 */
bool AnimFrame_GetMatrix(const AnimFrame* frame, uint8_t translationType, uint8_t rotationType,
                         int unused, float* matrix);

/** Sets the root rotation (type 1, id 0). @ 0x820DEEC8 */
bool AnimFrame_SetRootRotation(const AnimFrame* frame, int unused, const float* quat);

/** Sets the root translation (type 0, id 0). @ 0x820D3398 */
bool AnimFrame_SetRootTranslation(const AnimFrame* frame, int unused, const float* translation);

/** Copies out the root translation (type 0, id 0). @ 0x820CB800 */
bool AnimFrame_GetRootTranslation(const AnimFrame* frame, int unused, float* translation);

/** True when the frame has both a type 5 and a type 6 dof with id 0. @ 0x822E09A0 */
bool AnimFrame_HasMoverDofs(const AnimFrame* frame);

/** Matrix from the type 5 and 6 dofs, or from the root when those are absent. @ 0x822E0A30 */
float* AnimFrame_GetMoverMatrix(float* matrix, const AnimFrame* frame);

/** Deletes the dofs of a frame and frees their array. @ 0x8224AC28 */
void AnimFrame_Clear(AnimFrame* frame);

/** Destroys a frame through its virtual destructor; nullptr is allowed. */
void AnimFrame_Delete(AnimFrame* frame);

// ── Blending (anim_blend.cpp) ───────────────────────────────────────────────

/** Combines one dof with the matching dof of another frame. The last argument is always 0. */
using AnimDofBlendFn = void (*)(AnimDof* dof, AnimDof* other, float weight, int unused);

/**
 * Decides whether a dof takes part in a blend and may set its weight, which
 * is 1.0 on entry.
 */
using AnimDofFilterFn = bool (*)(void* filterObject, uint8_t type, uint16_t id,
                                 const void* filterData, float* outWeight);

/** rage::crAnimWeightSet (vtable @ 0x8204FD14): one blend weight per bone. */
struct AnimWeightSet {
    uint8_t      m_pad00[0x10];  // +0x00
    const float* m_weights;      // +0x10
};

/** Data for AnimFilter_BoneWeight. */
struct AnimBoneWeightFilter {
    const AnimSkeletonData* m_skeleton;   // +0x00
    const AnimWeightSet*    m_weightSet;  // +0x04
};

/** Data for AnimFilter_BoneSlotWeight. */
struct AnimBoneSlotWeightFilter {
    const AnimSkeletonData* m_skeleton;     // +0x00
    const int32_t*          m_slotOfBone;   // +0x04  negative = bone not blended
    uint32_t                m_unk08;        // +0x08
    const float*            m_slotWeights;  // +0x0C
};

/** Data for AnimFilter_BoneRange. Negative limits and null pointers switch a test off. */
struct AnimBoneRangeFilter {
    const AnimSkeletonData* m_skeleton;    // +0x00
    const AnimWeightSet*    m_weightSet;   // +0x04
    int32_t                 m_firstBone;   // +0x08
    int32_t                 m_lastBone;    // +0x0C
    int32_t                 m_boneCount;   // +0x10  entries in m_bones
    const uint16_t*         m_bones;       // +0x14  sorted list of allowed bones
};

/**
 * Blends every dof that both frames have, other into frame. filter may be
 * nullptr. The last argument is always 0 and not read. @ 0x8224B800
 */
void AnimFrame_Blend(AnimFrame* frame, const AnimFrame* other, void* filterObject,
                     AnimDofFilterFn filter, const void* filterData, float weight,
                     AnimDofBlendFn blend, int unused);

/** Blend function that takes over the other value. @ 0x82378450 */
void AnimDof_CopyCallback(AnimDof* dof, AnimDof* other, float weight, int unused);

/** Usual blend function: calls AnimDof::BlendTo. @ 0x8224BB98 */
void AnimDof_BlendCallback(AnimDof* dof, AnimDof* other, float weight, int unused);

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
 * dof had a channel. With wholeFrames the time is rounded to a key frame;
 * with resetMissing the unmatched dofs become identity. @ 0x822488E0
 */
bool AnimClip_Sample(const AnimClip* clip, float time, const AnimFrame* frame,
                     bool wholeFrames, bool resetMissing);

/** Samples one dof; it becomes identity when the clip lacks the channel. @ 0x82248828 */
bool AnimClip_SampleDof(const AnimClip* clip, float time, AnimDof* dof);

/** Binary search for a channel; also gives its index or the insertion point. @ 0x8224A390 */
AnimChannel* AnimClip_FindChannel(const AnimClip* clip, uint8_t type, uint16_t id, int32_t* outIndex);

// ── Skeletons (anim_skeleton.cpp) ───────────────────────────────────────────

/** Maps an animation bone id to a bone index. @ 0x821D04F0 */
bool AnimSkeletonData_FindBoneIndex(const AnimSkeletonData* data, uint16_t id, uint16_t* outIndex);

/** Next bone in depth-first order below root; nullptr at the end. @ 0x820DEF38 */
AnimBone* AnimBone_Next(AnimBone* bone, const AnimBone* root);

/** Walks a bone and everything below it, depth first. */
struct AnimBoneIterator {
    AnimBone* m_root;     // +0x00
    AnimBone* m_current;  // +0x04

    AnimBone* Advance();  // @ 0x820DEFA0
};

/** Applies a dof to a skeleton's local pose; translations may go to any bone. @ 0x8224C128 */
void LocomotionStateAnim_C128_g(void* dof, void* skeleton, float weight);

/** Same, but only the root bone takes a translation. @ 0x8224C288 */
void LocomotionStateAnim_C288_g(void* dof, void* skeleton, float weight);

/** Applies every dof of a frame, picking one of the two functions above. */
void AnimSkeleton_ApplyFrame(AnimSkeleton* skeleton, const AnimFrame* frame);

/** Frees a skeleton and everything it owns. @ 0x820C5658 */
void AnimSkeleton_Delete(AnimSkeleton* skeleton);

/** Works out all bone matrices from the local pose. @ 0x8214C8F8 */
void AnimSkeleton_CalcBoneMatrices(void* skeleton);

/** The reverse of AnimSkeleton_CalcBoneMatrices. @ 0x8214CAA0 */
void AnimSkeleton_CalcLocalMatrices(void* skeleton);

/** Puts every local matrix back to the rest pose. @ 0x8214C880 */
void AnimSkeleton_ResetLocalMatrices(void* skeleton);

/** Bone matrix relative to its parent, joint rotations included. @ 0x82137E68 */
void AnimSkeleton_GetLocalMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix);

/** Opposite of AnimSkeleton_GetLocalMatrix. @ 0x82137D70 */
void AnimSkeleton_SetLocalMatrix(AnimSkeleton* skeleton, const AnimBone* bone, const float* matrix);

/** Current bone matrix; worked out from the local ones if joints have extra rotations. @ 0x82137DF0 */
void AnimSkeleton_GetBoneMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix);

/**
 * Works out the matrices of a bone, of the siblings after it and of everything
 * below them. Without a parent matrix the local ones are copied. @ 0x8214E618
 */
void AnimSkeleton_CalcMatricesBelow(const AnimBone* bone, const float* parentMatrix, AnimLocalBone* localBones);

/** Extra joint rotations from a bone up to the root, as one rotation. @ 0x8214E718 */
void AnimBone_GetJointRotation(const AnimBone* bone, float* matrix);

/** Rest translation in the joint space of the bone's parent. @ 0x8214E8E8 */
void AnimBone_GetRestOffset(const AnimBone* bone, float* offset);

/** Bone matrix in world space, found by walking up the parents. @ 0x8214D480 */
void AnimSkeleton_CalcBoneMatrix(const AnimSkeleton* skeleton, const AnimBone* bone, float* matrix);

/** Writes the skinning matrices (bone matrices minus the rest position). @ 0x8214CD70 */
void AnimSkeleton_GetSkinMatrices(const AnimSkeleton* skeleton, float (*matrices)[16]);
