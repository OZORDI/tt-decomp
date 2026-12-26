/**
 * ik_solver.hpp - turns the bones of a body part so that it reaches a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The spine and the head share a turn among their bones (ik_solver_simple.cpp).
 * Arms and legs have two bones and a hinge between them (ik_solver_limb.cpp).
 *
 * Class names come from the type information of the image, the others are inferred.
 */
#pragma once

#include "ik_parts.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"

#include <cstdint>

namespace rage {

/** Where a body part should go. */
struct crIKTarget {
    enum Flags : uint16_t {
        kHasRotation = 1 << 1,
        kHasPosition = 1 << 2,
    };

    phVec4   m_position;             // +0x00  in world space, as is all of this
    phVec4   m_tipPosition;          // +0x10  legs: for the ball of the foot
    phVec4   m_rotation;             // +0x20  quaternion
    float    m_weight;               // +0x30  0 leaves the pose alone, 1 replaces it
    float    m_reservedAfterWeight;  // +0x34  purpose unknown
    float    m_tipPhase;             // +0x38  legs: 0 to 1, how far the foot rolls over the ball
    uint16_t m_flags;                // +0x3C
    uint8_t  m_result;               // +0x3E  crIKSolverGleicherLimb::Result
    uint8_t  m_paddingAfterResult;   // +0x3F
};

/** [vtable @ 0x82033C70] */
class crIKSolverBase : public rage::datBase {
public:
    enum Kind : uint32_t {
        kSimpleSpine   = 0,
        kSimpleHead    = 1,
        kGleicherLimb  = 2,
        kIterativeLimb = 3,
    };

    /** Restores the solver behind a pointer that can be a part of a resource. @ 0x82136330 */
    static void Place(crIKSolverBase*& solver);

    ~crIKSolverBase() override {}                                                   // [0]
    virtual bool Init(const AnimSkeleton* skeleton, const crIKPart* part) = 0;       // [1]
    virtual void Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
                       float timeStep) = 0;                                         // [2]

    uint32_t m_kind;              // +0x04  Kind
    bool     m_hasLimits;         // +0x08  keeps joints within the limits of the skeleton
    bool     m_hasPlainMatrices;  // +0x09  the skeleton has no extra joint rotations
    alignas(16) QuatPose m_effector;  // +0x10  what is placed at the target, relative to the end bone

protected:
    // The original has these inline.
    void CheckSkeleton(const AnimSkeleton* skeleton);
    /** Only with m_hasPlainMatrices: the matrix that the skeleton itself uses. */
    static phMat44& OwnLocal(const AnimSkeleton* skeleton, const crBoneData* bone) {
        return *reinterpret_cast<phMat44*>(skeleton->m_localBones[bone->m_index].m_matrix);
    }
    /** The matrix of the skeleton itself, or, with extra joint rotations, one that is made in `space`. */
    const phMat44& FindLocal(const AnimSkeleton* skeleton, const crBoneData* bone, phMat44* space) const;
    const phMat44& FindWorld(const AnimSkeleton* skeleton, const crBoneData* bone, phMat44* space) const;
    void ReadLocal(const AnimSkeleton* skeleton, const crBoneData* bone, phMat44* matrix) const;
    void SetLocal(AnimSkeleton* skeleton, const crBoneData* bone, const phMat44& matrix) const;
    phMat44 GetWorld(const AnimSkeleton* skeleton, const crBoneData* bone) const;
};

inline void crIKSolverBase::CheckSkeleton(const AnimSkeleton* skeleton) {
    m_hasPlainMatrices = (skeleton->m_data->m_flags & crSkeletonData::kPlainLocalMatrices) != 0;
}

inline const phMat44& crIKSolverBase::FindLocal(const AnimSkeleton* skeleton, const crBoneData* bone,
                                                phMat44* space) const {
    if (m_hasPlainMatrices) {
        return OwnLocal(skeleton, bone);
    }
    AnimSkeleton_GetLocalMatrix(skeleton, bone, &space->row[0].x);
    return *space;
}

inline void crIKSolverBase::ReadLocal(const AnimSkeleton* skeleton, const crBoneData* bone, phMat44* matrix) const {
    if (m_hasPlainMatrices) {
        *matrix = OwnLocal(skeleton, bone);
    } else {
        AnimSkeleton_GetLocalMatrix(skeleton, bone, &matrix->row[0].x);
    }
}

inline void crIKSolverBase::SetLocal(AnimSkeleton* skeleton, const crBoneData* bone, const phMat44& matrix) const {
    if (m_hasPlainMatrices) {
        OwnLocal(skeleton, bone) = matrix;
    } else {
        AnimSkeleton_SetLocalMatrix(skeleton, bone, &matrix.row[0].x);
    }
}

inline const phMat44& crIKSolverBase::FindWorld(const AnimSkeleton* skeleton, const crBoneData* bone,
                                                phMat44* space) const {
    if (m_hasPlainMatrices) {
        return *reinterpret_cast<const phMat44*>(skeleton->m_boneMatrices[bone->m_index]);
    }
    AnimSkeleton_GetBoneMatrix(skeleton, bone, &space->row[0].x);
    return *space;
}

inline phMat44 crIKSolverBase::GetWorld(const AnimSkeleton* skeleton, const crBoneData* bone) const {
    alignas(16) phMat44 space;
    return FindWorld(skeleton, bone, &space);
}

/** Common to the spine and the head. Not a class of the original. */
class crIKSolverSimple : public crIKSolverBase {
public:
    crIKSolverSimple() = default;
    explicit crIKSolverSimple(const ResourceMap& map);
    ~crIKSolverSimple() override;

    phMat44* m_lastMatrices;     // +0x30  local matrices of the last frame, one for each bone
    uint16_t m_matrixCount;      // +0x34  named by its place in front of the capacity, as in atArray
    uint16_t m_matrixCapacity;   // +0x36
    bool     m_hasLastMatrices;  // +0x38

protected:
    /** The bones that share the turn. */
    struct Chain {
        const crIKPart*   m_part;
        const ResourcePointer<crBoneData>* m_bones;  // null to ask the part
        int               m_count;
        float             m_maxSpeed;
        phVec4            m_forward;
        phVec4            m_up;

        const crBoneData* GetBone(int index) const {
            if (m_bones != nullptr) {
                return m_bones[index];
            }
            return m_part->GetBone(index + 1);
        }
    };

    void SaveMatrices(const AnimSkeleton* skeleton, const Chain& chain, phMat44* saved);
    void FindTurn(const AnimSkeleton* skeleton, const Chain& chain, const crIKTarget* target, phVec4* turn,
                  phVec4* tilt, const struct TurnOrders& orders) const;
    float TurnBone(AnimSkeleton* skeleton, const crBoneData* bone, const phMat44& turnMatrix, const phMat44& last) const;
    void Finish(AnimSkeleton* skeleton, const Chain& chain, const phMat44* saved, float speedScale, float weight);
};

/** [vtable @ 0x82033C84] */
class crIKSolverSimpleSpine : public crIKSolverSimple {
public:
    using crIKSolverSimple::crIKSolverSimple;
    ~crIKSolverSimpleSpine() override {}                                             // [0] @ 0x82137EE8
    bool Init(const AnimSkeleton* skeleton, const crIKPart* part) override;           // [1] @ 0x821381A0
    void Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
               float timeStep) override;                                             // [2] @ 0x82138238
};

/** [vtable @ 0x82033C98] */
class crIKSolverSimpleHead : public crIKSolverSimple {
public:
    using crIKSolverSimple::crIKSolverSimple;
    ~crIKSolverSimpleHead() override {}                                              // [0] @ 0x82137F60
    bool Init(const AnimSkeleton* skeleton, const crIKPart* part) override;           // [1] @ 0x82138F40
    void Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
               float timeStep) override;                                             // [2] @ 0x82138FD8
};

/** Common to both kinds of limb solver. */
class crIKSolverLimbBase : public crIKSolverBase {
public:
    enum Result : uint8_t {
        kSolved = 0,
        kFailed = 5,
    };

    /** Limits of the x, y, z Euler angles. */
    struct Limits {
        phVec4 m_upperLow, m_upperHigh;
        phVec4 m_lowerLow, m_lowerHigh;
        phVec4 m_appendageLow, m_appendageHigh;
    };

    /** Local rotations of the three bones that matter, as quaternions. */
    struct Rotations {
        phVec4 m_upper;
        phVec4 m_lower;
        phVec4 m_appendage;
    };

    struct Offsets {
        phVec4 m_toLower;      // from the upper to the lower bone
        phVec4 m_toAppendage;  // from the lower bone to the appendage
    };

    bool Init(const AnimSkeleton* skeleton, const crIKPart* part) override;           // [1] @ 0x8213A4D8
    void Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
               float timeStep) override;                                             // [2] @ 0x8213A570

    /** The target is in the space of the upper bone's parent, with the upper bone at the origin. */
    virtual uint8_t SolveRotations(const crIKTarget* target, Rotations* rotations, Offsets* offsets,
                                   const Limits* limits, const phVec4* bendAxis) = 0;  // [3]

    /** The same for local matrices, with twists moved to and from the roll bones. @ 0x8213B870 */
    uint8_t SolveMatrices(const crIKLimb* limb, const crIKTarget* target, phMat44* upper, phMat44* upperRoll,
                          phMat44* lower, phMat44* lowerRoll, phMat44* appendage, phMat44* tip);

private:
    void AimFoot(const AnimSkeleton* skeleton, const crIKLimb* limb, const phVec4& tipOffset, crIKTarget* target) const;
};

/** Finds the hinge from the distance of the target. [vtable @ 0x82033CAC] */
class crIKSolverGleicherLimb : public crIKSolverLimbBase {
public:
    uint8_t SolveRotations(const crIKTarget* target, Rotations* rotations, Offsets* offsets, const Limits* limits,
                           const phVec4* bendAxis) override;                         // [3] @ 0x8213BFA0

    float m_softAngle;   // +0x30  from here on the hinge opens slower
    float m_maxStretch;  // +0x34  how much longer the bones may get, as a factor
};

/** Comes closer to the target step by step. [vtable @ 0x82033CC4] */
class crIKSolverIterativeLimb : public crIKSolverLimbBase {
public:
    crIKSolverIterativeLimb();  // @ 0x8213C650
    bool Init(const AnimSkeleton* skeleton, const crIKPart* part) override;           // [1] @ 0x8213C538
    uint8_t SolveRotations(const crIKTarget* target, Rotations* rotations, Offsets* offsets, const Limits* limits,
                           const phVec4* bendAxis) override;                         // [3] @ 0x8213C700

    int       m_stepCount;                    // +0x30  10
    float     m_reservedAngle;                // +0x34  5 degrees, not read by the solver; purpose unknown
    float     m_maxStepAngle;                 // +0x38  15 degrees
    float     m_startBlend;                   // +0x3C  where to start between the last solution and the pose
    float     m_resultBlend;                  // +0x40  how far to go from the last solution to the new one
    uint32_t  m_reservedAfterResultBlend[7];  // +0x44  purpose unknown
    Rotations m_lastRotations;                // +0x60
};

/** The solvers of a creature; the class is not known. */
struct crIKSolverSet {
    struct alignas(16) Element {
        ~Element() { delete m_solver; }  // in the array delete, 0x820C8620

        crIKTarget      m_target;       // +0x00
        crIKSolverBase* m_solver;       // +0x40
        uint8_t         m_paddingAfterSolver[0x0C];  // +0x44
    };

    /** For an object in a resource file. In 0x820C8778, which also relocates the pointer to it. */
    explicit crIKSolverSet(const ResourceMap& map) : m_elements(map) {
        RelocateOrClear(m_skeleton);
        RelocateOrClear(m_body);
        for (int i = 0; i < m_elements.GetCount(); ++i) {
            crIKSolverBase::Place(m_elements[i].m_solver);
        }
    }

    ~crIKSolverSet() { m_elements.Reset(); }

    AnimSkeleton*    m_skeleton;  // +0x00
    crIKBodyBase*    m_body;      // +0x04
    atArray<Element> m_elements;  // +0x08  in the order of crIKBodyBase::GetPart
};

}  // namespace rage
