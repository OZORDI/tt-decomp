/**
 * ik_solver_limb.cpp - places a hand or a foot at a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A limb is an upper bone, a lower bone and the appendage at its end. Between
 * them a skeleton can have roll bones, which only take a part of the twist, and
 * bones that do not belong to the limb. For the solution all of these are
 * folded into the local matrices of the three bones.
 */

#include "ik_solver.hpp"

#include "ik_math.hpp"
#include "rage/debug_log.h"
#include "rage/math/refined_estimate.hpp"
#include "rage/misc/rage_cm_types.hpp"

#include <math.h>

void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);  // @ 0x820C40A8
void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);               // 3x3 only @ 0x820C3BC8

namespace rage {

using namespace ik;

namespace {

const float kMinWeight = 0.001f;
const float kFullWeight = 0.999f;
const float kPi = 3.14159274f;
const float kMinHingeAngle = 0.785398185f;  // 45 degrees

// How each quaternion product of the original is rounded: AimFoot at 0x8213AD2C (with a rotation of the target) and
// 0x8213ADB4, Solve at 0x8213AFB4, the Gleicher solver at 0x8213C154 and 0x8213C21C, the iterative one at 0x8213C80C,
// 0x8213C8EC and 0x8213C9E4, both at the end for the appendage.
constexpr ProductOrder kGivenFootOrder = {TermOrder::kCrossWOwn, TermOrder::kOwnCrossW, TermOrder::kCrossOwnW};
constexpr ProductOrder kFootOrder = {TermOrder::kOwnCrossW, TermOrder::kOwnWCross, TermOrder::kOwnWCross};
constexpr ProductOrder kToJointOrder = {TermOrder::kWOwnCross, TermOrder::kCrossWOwn, TermOrder::kWCrossOwn};
constexpr ProductOrder kHingeOrder = {TermOrder::kCrossOwnW, TermOrder::kCrossWOwn, TermOrder::kWCrossOwn};
constexpr ProductOrder kReachOrder = {TermOrder::kCrossWOwn, TermOrder::kOwnCrossW, TermOrder::kCrossOwnW};
constexpr ProductOrder kBendStepOrder = {TermOrder::kWCrossOwn, TermOrder::kCrossWOwn, TermOrder::kOwnWCross};
constexpr ProductOrder kReachStepOrder = {TermOrder::kOwnCrossW, TermOrder::kWOwnCross, TermOrder::kCrossOwnW};
constexpr ProductOrder kTwistStepOrder = {TermOrder::kOwnCrossW, TermOrder::kCrossOwnW, TermOrder::kCrossOwnW};
constexpr ProductOrder kAppendageOrder = {TermOrder::kOwnCrossW, TermOrder::kOwnCrossW, TermOrder::kOwnCrossW};

/** Moves a twist about the axis from one bone to the one that comes after or before it. `twist` is only space. */
void MoveTwist(phMat44* from, phMat44* to, const phVec4& axis, float angle, phMat44* twist) {
    Matrix_FromUnitAxisAngle(twist, &axis.x, angle);
    Matrix_PreMultiplyRotation(Floats(*to), Floats(*twist));
    Matrix_FromUnitAxisAngle(twist, &axis.x, -angle);
    Matrix_PreMultiplyRotation(Floats(*from), Floats(*twist));
}

float TwistOf(const phVec4& quat, const phVec4& axis) {
    return Quat_GetTwist(&quat.x, &axis.x);
}

bool IsUnitQuat(const phVec4& q) {
    const float lengthSq = RoundedProduct(q.x, q.x) + q.z * q.z + q.y * q.y + q.w * q.w;
    return lengthSq >= 0.998001039f && lengthSq <= 1.00200105f;
}

/** Splits an offset into two of the same direction, in the ratio of the old lengths. */
void SplitOffset(const phVec4& offset, phVec4* first, phVec4* second) {
    const float firstLength = RefinedLength(phDot3(*first, *first));
    const float secondLength = RefinedLength(phDot3(*second, *second));
    const float sum = secondLength + firstLength;
    const float scale = RefinedReciprocal(sum);
    const phVec4 scales = {scale, scale, scale, RefinedReciprocalFourthLane(sum)};
    *first = phScale(offset * firstLength, scales);
    *second = phScale(offset * secondLength, scales);
}

/** The local matrices of the bones that lie between two bones of a limb. */
class BonesBetween {
public:
    /** Adds them to the local matrix of `bone`, which is then relative to `ancestor`. */
    template <class FindLocal>
    void Fold(const crBoneData* bone, const crBoneData* ancestor, phMat44* local, const FindLocal& findLocal) {
        m_isEmpty = bone->m_parent == ancestor;
        if (m_isEmpty) {
            return;
        }
        m_product = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 0}}};
        for (const crBoneData* between = bone->m_parent; between != ancestor; between = between->m_parent) {
            alignas(16) phMat44 space;
            Matrix_PostMultiply(&m_product, const_cast<phMat44*>(&findLocal(between, &space)));
        }
        Matrix_PostMultiply(local, &m_product);
    }

    void Unfold(phMat44* local) const {
        if (!m_isEmpty) {
            alignas(16) phMat44 inverse = m_product;
            Matrix_Invert(Floats(inverse), Floats(m_product));
            Matrix_PostMultiply(local, &inverse);
        }
    }

private:
    alignas(16) phMat44 m_product;
    bool m_isEmpty = true;
};

}  // namespace

// ── Both solvers ────────────────────────────────────────────────────────────

/** crIKSolverLimbBase::Init @ 0x8213A4D8 | size: 0x98 */
bool crIKSolverLimbBase::Init(const AnimSkeleton* skeleton, const crIKPart* part) {
    if (part->GetType() != crIKPart::kArm && part->GetType() != crIKPart::kLeg) {
        rage_DebugLog("Gleicher limb solver only works with arms and legs\n");
        return false;
    }
    CheckSkeleton(skeleton);
    return true;
}

/**
 * Turns the ankle so that the ball of the foot points to its own target, most of
 * all in the middle of the phase, and moves the ankle so that the ball is there
 * from the middle on. Inline in Solve in the original.
 */
void crIKSolverLimbBase::AimFoot(const AnimSkeleton* skeleton, const crIKLimb* limb, const phVec4& tipOffset,
                             crIKTarget* target) const {
    alignas(16) const phVec4 toTip = target->m_tipPosition - target->m_position;
    alignas(16) phMat44 space;
    alignas(16) const phVec4 footRotation = QuatOf(FindWorld(skeleton, limb->m_bones[crIKLimb::kAppendage], &space));

    const bool hasRotation = (target->m_flags & crIKTarget::kHasRotation) != 0;
    alignas(16) const phVec4 base = hasRotation ? target->m_rotation : footRotation;
    alignas(16) const phVec4 tipDirection = Rotate(base, tipOffset);
    const phVec4 turn = TurnBetween(tipDirection, toTip);
    alignas(16) phVec4 rotation =
        hasRotation ? Product(base, turn, kGivenFootOrder) : Product(base, turn, kFootOrder);
    const float share = 1.0f - fabsf(target->m_tipPhase - 0.5f) * 2.0f;
    Quat_SlerpShort(&rotation.x, share, &footRotation.x, &rotation.x);
    target->m_rotation = rotation;
    target->m_flags |= crIKTarget::kHasRotation;

    const phVec4 tip = Rotate(rotation, tipOffset) + target->m_position;
    const float pull = target->m_tipPhase * 2.0f;
    target->m_position = target->m_position + (target->m_tipPosition - tip) * phSelect(1.0f - pull, pull, 1.0f);
    target->m_flags |= crIKTarget::kHasPosition;
}

/** crIKSolverLimbBase::Solve @ 0x8213A570 | size: 0x1300 */
void crIKSolverLimbBase::Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
                           float /*timeStep*/) {
    if (target->m_weight < kMinWeight) {
        return;
    }
    const crIKLimb* limb = static_cast<const crIKLimb*>(part);
    const crBoneData* const joint = limb->m_bones[crIKLimb::kJoint];
    const crBoneData* const upperBone = limb->m_bones[crIKLimb::kUpper];
    const crBoneData* const upperRollBone = limb->m_bones[crIKLimb::kUpperRoll];
    const crBoneData* const lowerBone = limb->m_bones[crIKLimb::kLower];
    const crBoneData* const lowerRollBone = limb->m_bones[crIKLimb::kLowerRoll];
    const crBoneData* const appendageBone = limb->m_bones[crIKLimb::kAppendage];
    const crBoneData* const tipBone = limb->m_bones[crIKLimb::kTip];
    const crBoneData* const upperEnd = upperRollBone ? upperRollBone : upperBone;
    const crBoneData* const lowerEnd = lowerRollBone ? lowerRollBone : lowerBone;

    alignas(16) crIKTarget goal = *target;

    // In the order of the original. Entries of missing bones stay unused.
    const crBoneData* const bones[6] = {upperBone, upperRollBone, lowerBone, lowerRollBone, appendageBone, tipBone};
    alignas(16) phMat44 pose[6];
    alignas(16) phMat44 saved[6];
    phMat44& upper = pose[0];
    phMat44& upperRoll = pose[1];
    phMat44& lower = pose[2];
    phMat44& lowerRoll = pose[3];
    phMat44& appendage = pose[4];
    phMat44& tip = pose[5];
    for (int i = 0; i < 6; i++) {
        if (bones[i] != nullptr) {
            ReadLocal(skeleton, bones[i], &pose[i]);
            saved[i] = pose[i];
        }
    }
    const phMat44 jointWorld = GetWorld(skeleton, joint);

    // Where the end of the appendage should be, instead of the effector.
    const phVec4 effectorOffset = *reinterpret_cast<const phVec4*>(m_effector.m_translation);
    if (phAnyNonZero3(effectorOffset)) {
        const phVec4 offset = phTransformPoint(GetWorld(skeleton, appendageBone), effectorOffset);
        goal.m_position = goal.m_position - offset;
        goal.m_tipPosition = goal.m_tipPosition - offset;
        goal.m_flags |= crIKTarget::kHasPosition;
    }
    if ((goal.m_flags & crIKTarget::kHasRotation) != 0 && m_effector.m_rotation[3] != 1.0f) {
        alignas(16) phVec4 rotation;
        Quat_MultiplyConjugate(&rotation.x, &goal.m_rotation.x, m_effector.m_rotation);
        goal.m_rotation = rotation;
        goal.m_flags |= crIKTarget::kHasRotation;
    }
    if (tipBone != nullptr) {
        if (goal.m_tipPhase > 0.001f) {
            AimFoot(skeleton, limb, tip.row[3], &goal);
        } else {
            goal.m_flags &= ~crIKTarget::kHasRotation;
        }
    }

    // Into the space of the joint. The position of the upper bone is read as it is, without extra joint rotations.
    const phMat44& upperWorld = *reinterpret_cast<const phMat44*>(skeleton->m_boneMatrices[upperBone->m_index]);
    alignas(16) const phVec4 toJoint = Conjugate(QuatOf(jointWorld));
    goal.m_position = Rotate(toJoint, goal.m_position - upperWorld.row[3]);
    goal.m_flags |= crIKTarget::kHasPosition;
    if ((goal.m_flags & crIKTarget::kHasRotation) != 0) {
        goal.m_rotation = Product(toJoint, goal.m_rotation, kToJointOrder);
        goal.m_flags |= crIKTarget::kHasRotation;
    }

    const auto findLocal = [&](const crBoneData* bone, phMat44* space) -> const phMat44& {
        return FindLocal(skeleton, bone, space);
    };
    BonesBetween beforeUpperRoll;
    BonesBetween beforeLowerRoll;
    BonesBetween beforeLower;
    BonesBetween beforeAppendage;
    if (upperRollBone != nullptr) {
        beforeUpperRoll.Fold(upperRollBone, upperBone, &upperRoll, findLocal);
    }
    if (lowerRollBone != nullptr) {
        beforeLowerRoll.Fold(lowerRollBone, lowerBone, &lowerRoll, findLocal);
    }
    beforeLower.Fold(lowerBone, upperEnd, &lower, findLocal);
    beforeAppendage.Fold(appendageBone, lowerEnd, &appendage, findLocal);

    goal.m_result = SolveMatrices(limb, &goal, &upper, &upperRoll, &lower, &lowerRoll, &appendage, &tip);
    if (goal.m_result == kFailed) {
        return;
    }

    beforeUpperRoll.Unfold(&upperRoll);
    beforeLowerRoll.Unfold(&lowerRoll);
    beforeLower.Unfold(&lower);
    beforeAppendage.Unfold(&appendage);

    for (int i = 0; i < 6; i++) {
        if (bones[i] != nullptr && goal.m_weight < kFullWeight) {
            Matrix_Interpolate(Floats(pose[i]), Floats(saved[i]), Floats(pose[i]), goal.m_weight);
        }
    }
    for (int i = 0; i < 6; i++) {
        if (bones[i] != nullptr) {
            SetLocal(skeleton, bones[i], pose[i]);
        }
    }
    AnimSkeleton_CalcMatricesBelow(upperBone, skeleton->m_boneMatrices[joint->m_index], skeleton->m_localBones);
}

/** crIKSolverLimbBase::SolveMatrices @ 0x8213B870 | size: 0x72C */
uint8_t crIKSolverLimbBase::SolveMatrices(const crIKLimb* limb, const crIKTarget* target, phMat44* upper,
                                      phMat44* upperRoll, phMat44* lower, phMat44* lowerRoll, phMat44* appendage,
                                      phMat44* /*tip*/) {
    const crBoneData* const upperRollBone = limb->m_bones[crIKLimb::kUpperRoll];
    const crBoneData* const lowerRollBone = limb->m_bones[crIKLimb::kLowerRoll];
    const phVec4& rollAxis = limb->m_rollAxis;

    // The bones take the whole twist while the limb is solved.
    alignas(16) phMat44 twist;
    if (upperRollBone != nullptr) {
        alignas(16) const phVec4 roll = QuatOf(*upperRoll);
        MoveTwist(upperRoll, upper, rollAxis, TwistOf(roll, rollAxis), &twist);
    }
    if (lowerRollBone != nullptr) {
        alignas(16) const phVec4 roll = QuatOf(*lowerRoll);
        MoveTwist(lowerRoll, lower, rollAxis, TwistOf(roll, rollAxis), &twist);
    }

    alignas(16) Rotations rotations;
    Quat_FromMatrix(&rotations.m_upper.x, Floats(*upper));
    Quat_FromMatrix(&rotations.m_lower.x, Floats(*lower));
    Quat_FromMatrix(&rotations.m_appendage.x, Floats(*appendage));

    alignas(16) Limits limits;
    if (m_hasLimits) {
        const ResourcePointer<crBoneData>* bones = limb->m_bones;
        const auto vector = [](const float* values) { return *reinterpret_cast<const phVec4*>(values); };
        limits = {vector(bones[crIKLimb::kUpper]->m_lowEulers),     vector(bones[crIKLimb::kUpper]->m_highEulers),
                  vector(bones[crIKLimb::kLower]->m_lowEulers),     vector(bones[crIKLimb::kLower]->m_highEulers),
                  vector(bones[crIKLimb::kAppendage]->m_lowEulers), vector(bones[crIKLimb::kAppendage]->m_highEulers)};
        if (upperRollBone != nullptr) {
            limits.m_upperLow = limits.m_upperLow + vector(upperRollBone->m_lowEulers);
            limits.m_upperHigh = limits.m_upperHigh + vector(upperRollBone->m_highEulers);
        }
        if (lowerRollBone != nullptr) {
            limits.m_lowerLow = limits.m_lowerLow + vector(lowerRollBone->m_lowEulers);
            limits.m_lowerHigh = limits.m_lowerHigh + vector(lowerRollBone->m_highEulers);
        }
    }

    alignas(16) Offsets offsets = {lower->row[3], appendage->row[3]};
    if (upperRollBone != nullptr) {
        offsets.m_toLower = offsets.m_toLower + upperRoll->row[3];
    }
    if (lowerRollBone != nullptr) {
        offsets.m_toAppendage = offsets.m_toAppendage + lowerRoll->row[3];
    }

    const float oldAppendageTwist = TwistOf(rotations.m_appendage, rollAxis);
    const uint8_t result = SolveRotations(target, &rotations, &offsets, &limits, &limb->m_bendAxis);
    if (result == kFailed) {
        return result;
    }
    if (!IsUnitQuat(rotations.m_upper) || !IsUnitQuat(rotations.m_lower) || !IsUnitQuat(rotations.m_appendage)) {
        return kFailed;
    }
    Quat_ToMatrix(Floats(*upper), &rotations.m_upper.x);
    Quat_ToMatrix(Floats(*lower), &rotations.m_lower.x);
    Quat_ToMatrix(Floats(*appendage), &rotations.m_appendage.x);

    if (upperRollBone != nullptr) {
        MoveTwist(upper, upperRoll, rollAxis, limb->m_upperRollShare * TwistOf(rotations.m_upper, rollAxis), &twist);
    }
    if (limb->m_bones[crIKLimb::kLower] != nullptr) {
        const float newTwist = TwistOf(rotations.m_appendage, rollAxis) - oldAppendageTwist;
        const float angle = newTwist * limb->m_appendageShare;
        Matrix_FromUnitAxisAngle(&twist, &rollAxis.x, angle);
        Matrix_PreMultiplyRotation(Floats(*lower), Floats(twist));
        Quat_FromMatrix(&rotations.m_lower.x, Floats(*lower));
        Matrix_FromUnitAxisAngle(&twist, &rollAxis.x, -angle);
        Matrix_MultiplyColumns(appendage, &twist);
        if (m_hasLimits) {
            alignas(16) phVec4 eulers;
            Matrix_GetEulersXYZ(Floats(*appendage), &eulers.x);
            eulers.x = Angle_ClampToRange(eulers.x, limits.m_appendageLow.x, limits.m_appendageHigh.x);
            eulers.y = Angle_ClampToRange(eulers.y, limits.m_appendageLow.y, limits.m_appendageHigh.y);
            eulers.z = Angle_ClampToRange(eulers.z, limits.m_appendageLow.z, limits.m_appendageHigh.z);
            Matrix_FromEulersXYZ(appendage, &eulers);
        }
    }
    if (lowerRollBone != nullptr) {
        MoveTwist(lower, lowerRoll, rollAxis, limb->m_lowerRollShare * TwistOf(rotations.m_lower, rollAxis), &twist);
    }

    if (upperRollBone != nullptr) {
        SplitOffset(offsets.m_toLower, &lower->row[3], &upperRoll->row[3]);
    } else {
        lower->row[3] = offsets.m_toLower;
    }
    if (lowerRollBone != nullptr) {
        // The original takes the offset of the lower bone here, not m_toAppendage.
        SplitOffset(offsets.m_toLower, &appendage->row[3], &lowerRoll->row[3]);
    } else {
        appendage->row[3] = offsets.m_toAppendage;
    }
    return result;
}

// ── Gleicher ────────────────────────────────────────────────────────────────

/**
 * crIKSolverGleicherLimb::SolveRotations @ 0x8213BFA0 | size: 0x47C
 *
 * The law of cosines gives the angle of the hinge. Then the upper bone turns the
 * whole limb towards the target, and what is still missing is made up by
 * stretching the bones.
 */
uint8_t crIKSolverGleicherLimb::SolveRotations(const crIKTarget* target, Rotations* rotations, Offsets* offsets,
                                               const Limits* limits, const phVec4* bendAxis) {
    phVec4& upper = rotations->m_upper;
    phVec4& lower = rotations->m_lower;

    alignas(16) const phVec4 position = target->m_position;
    alignas(16) const phVec4 toTarget = Unrotate(upper, position);
    alignas(16) const phVec4 toLower = offsets->m_toLower;
    alignas(16) phVec4 toAppendage = Rotate(lower, offsets->m_toAppendage);

    const float upperSq = phDot3(toLower, toLower);
    const float lowerSq = phDot3(toAppendage, toAppendage);
    const float targetSq = phDot3(toTarget, toTarget);
    const float upperLength = static_cast<float>(sqrt(static_cast<double>(upperSq)));
    const float lowerLength = static_cast<float>(sqrt(static_cast<double>(lowerSq)));
    const float distance = static_cast<float>(sqrt(static_cast<double>(targetSq)));

    // Between the bones: pi for a straight limb.
    float angle;
    if (distance >= lowerLength + upperLength) {
        angle = kPi;
    } else if (distance <= upperLength - lowerLength) {
        angle = kMinHingeAngle;
    } else {
        const float cosine = (lowerSq + upperSq - targetSq) / (lowerLength * upperLength * 2.0f);
        angle = static_cast<float>(acos(static_cast<double>(cosine)));
        angle = angle >= kMinHingeAngle ? angle : kMinHingeAngle;
        angle = angle >= kPi ? kPi : angle;
    }

    const float oldAngle = kPi - cmAngleBetween(reinterpret_cast<const cmVec4&>(toLower),
                                                reinterpret_cast<const cmVec4&>(toAppendage));
    if (angle > m_softAngle) {
        angle = Angle_SoftenChange(m_softAngle, oldAngle, angle - oldAngle) + oldAngle;
    }

    alignas(16) phVec4 turn;
    Quat_FromAxisAngle(&turn.x, &bendAxis->x, angle - oldAngle);
    lower = Product(turn, lower, kHingeOrder);
    if (m_hasLimits) {
        Quat_ClampEulers(&lower.x, &limits->m_lowerLow.x, &limits->m_lowerHigh.x);
    }

    Quat_RotateVector(&lower.x, &offsets->m_toAppendage.x, &toAppendage.x);
    alignas(16) const phVec4 reach = toLower + toAppendage;
    Quat_FromTwoDirections(&turn.x, &reach.x, &toTarget.x);
    upper = Product(upper, turn, kReachOrder);
    if (m_hasLimits) {
        Quat_ClampEulers(&upper.x, &limits->m_upperLow.x, &limits->m_upperHigh.x);
    }

    const float ratioSq = targetSq / phDot3(reach, reach);
    const float ratio = static_cast<float>(sqrt(static_cast<double>(ratioSq)));
    const float stretch = phSelect(ratio - m_maxStretch, m_maxStretch, ratio);
    offsets->m_toLower = offsets->m_toLower * stretch;
    offsets->m_toAppendage = offsets->m_toAppendage * stretch;

    if ((target->m_flags & crIKTarget::kHasRotation) != 0) {
        phVec4& appendage = rotations->m_appendage;
        Quat_Multiply(&appendage.x, &upper.x, &lower.x);
        appendage = Product(Conjugate(appendage), target->m_rotation, kAppendageOrder);
    }
    return kSolved;
}

// ── Iterative ───────────────────────────────────────────────────────────────

/** crIKSolverIterativeLimb::Init @ 0x8213C538 | size: 0x114 */
bool crIKSolverIterativeLimb::Init(const AnimSkeleton* skeleton, const crIKPart* part) {
    const bool succeeded = crIKSolverLimbBase::Init(skeleton, part);
    const crIKLimb* limb = static_cast<const crIKLimb*>(part);
    alignas(16) phMat44 space;
    Quat_FromMatrix(&m_lastRotations.m_upper.x, Floats(FindLocal(skeleton, limb->m_bones[crIKLimb::kUpper], &space)));
    Quat_FromMatrix(&m_lastRotations.m_lower.x, Floats(FindLocal(skeleton, limb->m_bones[crIKLimb::kLower], &space)));
    if (limb->m_bones[crIKLimb::kAppendage] != nullptr) {
        Quat_FromMatrix(&m_lastRotations.m_appendage.x,
                        Floats(FindLocal(skeleton, limb->m_bones[crIKLimb::kAppendage], &space)));
    }
    return succeeded;
}

/**
 * crIKSolverIterativeLimb::SolveRotations @ 0x8213C700 | size: 0x4D8
 *
 * Three kinds of step take turns: the lower bone bends towards the target, the
 * upper bone turns the limb towards it, and the upper bone twists so that the
 * hinge is at a right angle to the plane of the limb and the target. The result
 * is blended with that of the last frame.
 */
uint8_t crIKSolverIterativeLimb::SolveRotations(const crIKTarget* target, Rotations* rotations, Offsets* offsets,
                                                const Limits* limits, const phVec4* bendAxis) {
    phVec4& upper = rotations->m_upper;
    phVec4& lower = rotations->m_lower;
    phVec4& appendage = rotations->m_appendage;
    Rotations& last = m_lastRotations;

    const auto limitStep = [this](phVec4* step) {
        const float angle = Quat_GetAngle(&step->x);
        if (angle > m_maxStepAngle) {
            Quat_ScaleAngle(&step->x, m_maxStepAngle / angle);
        }
    };

    Quat_SlerpShort(&upper.x, m_startBlend, &last.m_upper.x, &upper.x);
    Quat_SlerpShort(&lower.x, m_startBlend, &last.m_lower.x, &lower.x);

    alignas(16) phVec4 toTarget = {};
    alignas(16) phVec4 toAppendage = {};
    alignas(16) phVec4 hinge = {};
    alignas(16) phVec4 steps[3] = {};  // the last one of each kind
    for (int i = 0; i < m_stepCount; i++) {
        Quat_RotateVectorInverse(&upper.x, &target->m_position.x, &toTarget.x);
        Quat_RotateVector(&lower.x, &offsets->m_toAppendage.x, &toAppendage.x);
        phVec4& step = steps[i % 3];
        switch (i % 3) {
            case 0: {
                alignas(16) const phVec4 wanted = toTarget - offsets->m_toLower;
                Quat_FromTwoDirectionsAbout(&step.x, &toAppendage.x, &wanted.x, &bendAxis->x);
                limitStep(&step);
                lower = Product(step, lower, kBendStepOrder);
                if (m_hasLimits) {
                    Quat_ClampEulers(&lower.x, &limits->m_lowerLow.x, &limits->m_lowerHigh.x);
                }
                break;
            }
            case 1: {
                alignas(16) const phVec4 reach = offsets->m_toLower + toAppendage;
                Quat_FromTwoDirections(&step.x, &reach.x, &toTarget.x);
                limitStep(&step);
                upper = Product(upper, step, kReachStepOrder);
                if (m_hasLimits) {
                    Quat_ClampEulers(&upper.x, &limits->m_upperLow.x, &limits->m_upperHigh.x);
                }
                break;
            }
            default: {
                alignas(16) const phVec4 normal =
                    phCross3(toTarget - offsets->m_toLower, offsets->m_toLower + toAppendage);
                Quat_RotateVector(&lower.x, &bendAxis->x, &hinge.x);
                Quat_FromTwoDirections(&step.x, &hinge.x, &normal.x);
                limitStep(&step);
                upper = Product(upper, step, kTwistStepOrder);
                if (m_hasLimits) {
                    Quat_ClampEulers(&upper.x, &limits->m_upperLow.x, &limits->m_upperHigh.x);
                }
                break;
            }
        }
    }

    Quat_SlerpShort(&upper.x, m_resultBlend, &last.m_upper.x, &upper.x);
    Quat_SlerpShort(&lower.x, m_resultBlend, &last.m_lower.x, &lower.x);
    last.m_upper = upper;
    last.m_lower = lower;

    if ((target->m_flags & crIKTarget::kHasRotation) != 0) {
        Quat_Multiply(&appendage.x, &upper.x, &lower.x);
        appendage = Product(Conjugate(appendage), target->m_rotation, kAppendageOrder);
        if (m_hasLimits) {
            Quat_ClampEulers(&appendage.x, &limits->m_appendageLow.x, &limits->m_appendageHigh.x);
        }
        Quat_SlerpShort(&appendage.x, m_resultBlend, &last.m_appendage.x, &appendage.x);
        last.m_appendage = appendage;
    }
    return kSolved;
}

}  // namespace rage
