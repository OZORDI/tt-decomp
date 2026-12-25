/**
 * ik_solver_simple.cpp - points the end of the spine or the head at a target
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The turn that the end bone needs is divided evenly among the bones of the
 * chain. Each one keeps to its limits, so the result can fall short.
 */

#include "ik_solver.hpp"

#include "ik_math.hpp"
#include "rage/rage_allocator.h"
#include "xam/xe_buffers.h"

#include <math.h>

namespace rage {

using namespace ik;

/**
 * How FindTurn rounds its products. The original has it inline three times, and the compiler ordered the terms anew
 * each time: for the spine at 0x82138700, for the neck at 0x82139498 and for the head at 0x82139CB4.
 */
struct TurnOrders {
    ProductOrder m_toRotation;
    ProductOrder m_turn;
};

namespace {

constexpr TurnOrders kSpineOrders = {
    {TermOrder::kWOwnCross, TermOrder::kWCrossOwn, TermOrder::kWCrossOwn},
    {TermOrder::kWOwnCross, TermOrder::kWCrossOwn, TermOrder::kWCrossOwn}};
constexpr TurnOrders kNeckOrders = {
    {TermOrder::kOwnWCross, TermOrder::kWCrossOwn, TermOrder::kWCrossOwn},
    {TermOrder::kOwnCrossW, TermOrder::kOwnWCross, TermOrder::kCrossWOwn}};
constexpr TurnOrders kHeadOrders = {
    {TermOrder::kCrossOwnW, TermOrder::kOwnWCross, TermOrder::kOwnCrossW},
    {TermOrder::kCrossWOwn, TermOrder::kWCrossOwn, TermOrder::kWOwnCross}};
constexpr ProductOrder kTiltOrder = {TermOrder::kWOwnCross, TermOrder::kOwnCrossW, TermOrder::kOwnCrossW};

const float kMinWeight = 0.001f;
const float kFullWeight = 0.999f;

/** Rounded after every step, unlike phDot3. */
inline float DotInSteps(const phVec4& a, const phVec4& b) {
    return RoundedProduct(a.x, b.x) + a.y * b.y + a.z * b.z;
}

/** The inverse of a rotation and translation. */
phMat44 Inverse(const phMat44& m) {
    phMat44 inverse;
    inverse.row[0] = {m.row[0].x, m.row[1].x, m.row[2].x, 0.0f};
    inverse.row[1] = {m.row[0].y, m.row[1].y, m.row[2].y, 0.0f};
    inverse.row[2] = {m.row[0].z, m.row[1].z, m.row[2].z, 0.0f};
    inverse.row[3] = {-DotInSteps(m.row[3], m.row[0]), -DotInSteps(m.row[3], m.row[1]), -DotInSteps(m.row[3], m.row[2]),
                      0.0f};
    return inverse;
}

phVec4 Normalized(const phVec4& quat) {
    const float lengthSq = RoundedProduct(quat.z, quat.z) + quat.x * quat.x + quat.y * quat.y + quat.w * quat.w;
    return quat * (lengthSq == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSq));
}

/** Factor for a turn so that it stays within the top speed. */
float SpeedScale(float maxSpeed, float angle, float timeStep) {
    const float maxAngle = maxSpeed * timeStep;
    return maxAngle > 0.0f && angle > maxAngle ? maxAngle / angle : 1.0f;
}

}  // namespace

// ── Chains of bones ─────────────────────────────────────────────────────────

crIKSolverSimple::~crIKSolverSimple() {
    if (m_matrixCapacity != 0) {
        rage_free(m_lastMatrices);
    }
}

/** Keeps the pose from before. If there is no solution of the last frame, this is taken for it. */
void crIKSolverSimple::SaveMatrices(const AnimSkeleton* skeleton, const Chain& chain, phMat44* saved) {
    for (int i = 0; i < chain.m_count; i++) {
        ReadLocal(skeleton, chain.GetBone(i), &saved[i]);
        if (!m_hasLastMatrices) {
            m_lastMatrices[i] = saved[i];
        }
    }
    m_hasLastMatrices = true;
}

/**
 * The turn that the end bone needs, in its own space. A rotation of the target
 * comes first; a position is reached by a turn about the up axis and, if there
 * is a `tilt`, one towards the height of the target. Without a position and a
 * rotation the turn stays as it is.
 */
void crIKSolverSimple::FindTurn(const AnimSkeleton* skeleton, const Chain& chain, const crIKTarget* target,
                                phVec4* turn, phVec4* tilt, const TurnOrders& orders) const {
    const phMat44 toBone = Inverse(GetWorld(skeleton, chain.m_part->GetEndBone()));
    const float* const effectorRotation = m_effector.m_rotation;
    const bool hasRotation = (target->m_flags & crIKTarget::kHasRotation) != 0;

    alignas(16) phVec4 toRotation = kIdentityQuat;
    if (hasRotation) {
        alignas(16) phVec4 wanted;
        Quat_MultiplyConjugate(&wanted.x, &target->m_rotation.x, effectorRotation);
        if (wanted.w < 0.0f) {
            wanted = -wanted;
        }
        toRotation = Product(QuatOf(toBone), wanted, orders.m_toRotation);
    }
    if ((target->m_flags & crIKTarget::kHasPosition) == 0) {
        if (hasRotation) {
            *turn = toRotation;
        }
        return;
    }

    const phVec4 effectorOffset = *reinterpret_cast<const phVec4*>(m_effector.m_translation);
    alignas(16) const phVec4 offset = phTransformPoint(toBone, target->m_position) - effectorOffset;
    alignas(16) phVec4 direction = offset;
    Quat_RotateVectorInverse(effectorRotation, &offset.x, &direction.x);

    alignas(16) phVec4 forward = chain.m_forward;
    alignas(16) phVec4 up = chain.m_up;
    if (hasRotation) {
        forward = Rotate(toRotation, forward);
        up = Rotate(toRotation, up);
    }

    alignas(16) const phVec4 level = phSubtractScaled(direction, up, phDot3(up, direction));
    Quat_FromTwoDirectionsAbout(&turn->x, &forward.x, &level.x, &up.x);
    if (tilt != nullptr) {
        Quat_FromTwoDirections(&tilt->x, &level.x, &direction.x);
        *turn = Product(*tilt, *turn, kTiltOrder);
    }
    if (hasRotation) {
        *turn = Product(*turn, toRotation, orders.m_turn);
    }
}

/** Turns one bone within its limits. Returns by how much it differs from the last frame. */
float crIKSolverSimple::TurnBone(AnimSkeleton* skeleton, const crBoneData* bone, const phMat44& turnMatrix,
                                 const phMat44& last) const {
    alignas(16) phMat44 space;
    phMat44& local = m_hasPlainMatrices ? OwnLocal(skeleton, bone) : space;
    if (!m_hasPlainMatrices) {
        AnimSkeleton_GetLocalMatrix(skeleton, bone, Floats(local));
    }
    Matrix_PreMultiplyRotation(Floats(local), Floats(turnMatrix));
    if (m_hasLimits) {
        alignas(16) phVec4 eulers;
        alignas(16) phVec4 lastEulers;
        Matrix_GetEulersXYZ(Floats(local), &eulers.x);
        Matrix_GetEulersXYZ(Floats(last), &lastEulers.x);
        Eulers_Clamp(&eulers.x, bone->m_lowEulers, bone->m_highEulers, &lastEulers.x);
        Matrix_FromEulersXYZ(&local, &eulers);
    }
    if (!m_hasPlainMatrices) {
        AnimSkeleton_SetLocalMatrix(skeleton, bone, Floats(local));
    }

    alignas(16) const phVec4 lastRotation = QuatOf(last);
    alignas(16) const phVec4 rotation = QuatOf(local);
    return Quat_AngleBetween(&lastRotation.x, &rotation.x);
}

/** Slows the turn down, keeps the result for the next frame and blends it with the pose from before. */
void crIKSolverSimple::Finish(AnimSkeleton* skeleton, const Chain& chain, const phMat44* saved, float speedScale,
                              float weight) {
    for (int i = 0; i < chain.m_count; i++) {
        const crBoneData* bone = chain.GetBone(i);
        alignas(16) phMat44 space;
        phMat44& local = m_hasPlainMatrices ? OwnLocal(skeleton, bone) : space;
        if (!m_hasPlainMatrices) {
            AnimSkeleton_GetLocalMatrixInline(skeleton, bone, Floats(local));
        }
        if (speedScale < kFullWeight) {
            Matrix_Interpolate(Floats(local), Floats(m_lastMatrices[i]), Floats(local), speedScale);
        }
        m_lastMatrices[i] = local;
        if (weight < kFullWeight) {
            Matrix_Interpolate(Floats(local), Floats(saved[i]), Floats(local), weight);
        }
        if (!m_hasPlainMatrices) {
            AnimSkeleton_SetLocalMatrixInline(skeleton, bone, Floats(local));
        }
    }
    AnimSkeleton_CalcBoneMatrices(skeleton);
}

// ── Spine ───────────────────────────────────────────────────────────────────

/** crIKSolverSimpleSpine::Init @ 0x821381A0 | size: 0x94 — other parts than a spine pass if they have a list of bones */
bool crIKSolverSimpleSpine::Init(const AnimSkeleton* skeleton, const crIKPart* part) {
    CheckSkeleton(skeleton);
    const crIKSpine* spine = static_cast<const crIKSpine*>(part);
    if (part->GetType() != crIKPart::kSpine && spine->m_spineBones.m_count < 1) {
        return false;
    }
    Allocate64ByteElementBuffer(reinterpret_cast<XeBuffer*>(&m_lastMatrices), spine->m_spineBones.m_count);
    return true;
}

/** crIKSolverSimpleSpine::Solve @ 0x82138238 | size: 0xD08 */
void crIKSolverSimpleSpine::Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
                                  float timeStep) {
    if (target->m_weight < kMinWeight) {
        m_hasLastMatrices = false;
        return;
    }
    const crIKSpine* spine = static_cast<const crIKSpine*>(part);
    const int count = spine->m_spineBones.m_count;
    const Chain chain = {spine, spine->m_spineBones.m_bones, count, spine->m_maxSpeed, spine->m_forward, spine->m_up};

    phMat44* const saved = static_cast<phMat44*>(__builtin_alloca(count * sizeof(phMat44)));
    SaveMatrices(skeleton, chain, saved);

    alignas(16) phVec4 turn = kIdentityQuat;
    FindTurn(skeleton, chain, target, &turn, nullptr, kSpineOrders);
    Quat_ScaleAngle(&turn.x, 1.0f / static_cast<float>(count));
    turn = Normalized(turn);
    alignas(16) phMat44 turnMatrix;
    Quat_ToMatrix(Floats(turnMatrix), &turn.x);

    float angle = 0.0f;
    for (int i = 0; i < count; i++) {
        angle += TurnBone(skeleton, chain.GetBone(i), turnMatrix, m_lastMatrices[i]);
    }
    Finish(skeleton, chain, saved, SpeedScale(spine->m_maxSpeed, angle, timeStep), target->m_weight);
}

// ── Head ────────────────────────────────────────────────────────────────────

/** crIKSolverSimpleHead::Init @ 0x82138F40 | size: 0x94 */
bool crIKSolverSimpleHead::Init(const AnimSkeleton* skeleton, const crIKPart* part) {
    CheckSkeleton(skeleton);
    const crIKHead* head = static_cast<const crIKHead*>(part);
    if (part->GetType() != crIKPart::kHead || head->m_neckBones.m_count < 1) {
        return false;
    }
    Allocate64ByteElementBuffer(reinterpret_cast<XeBuffer*>(&m_lastMatrices), head->m_neckBones.m_count + 1);
    return true;
}

/**
 * crIKSolverSimpleHead::Solve @ 0x82138FD8 | size: 0x1500
 *
 * The neck takes its share first. Then the turn is worked out again, and the
 * head makes up for all that is left.
 */
void crIKSolverSimpleHead::Solve(AnimSkeleton* skeleton, const crIKPart* part, const crIKTarget* target,
                                 float timeStep) {
    if (target->m_weight < kMinWeight) {
        m_hasLastMatrices = false;
        return;
    }
    const crIKHead* head = static_cast<const crIKHead*>(part);
    const int neckCount = head->m_neckBones.m_count;
    const Chain chain = {head, nullptr, neckCount + 1, head->m_maxSpeed, head->m_forward, head->m_up};

    phMat44* const saved = static_cast<phMat44*>(__builtin_alloca(chain.m_count * sizeof(phMat44)));
    SaveMatrices(skeleton, chain, saved);

    alignas(16) phVec4 turn = kIdentityQuat;
    alignas(16) phVec4 tilt = kIdentityQuat;
    FindTurn(skeleton, chain, target, &turn, &tilt, kNeckOrders);
    Quat_ScaleAngle(&turn.x, 1.0f / (static_cast<float>(neckCount) + 1.0f));
    turn = Normalized(turn);
    alignas(16) phMat44 turnMatrix;
    Quat_ToMatrix(Floats(turnMatrix), &turn.x);

    float angle = 0.0f;
    for (int i = 0; i < neckCount; i++) {
        angle += TurnBone(skeleton, chain.GetBone(i), turnMatrix, m_lastMatrices[i]);
    }
    AnimSkeleton_CalcBoneMatrices(skeleton);

    FindTurn(skeleton, chain, target, &turn, &tilt, kHeadOrders);
    Quat_ToMatrixInline(Floats(turnMatrix), &turn.x);
    angle += TurnBone(skeleton, head->m_headBone, turnMatrix, m_lastMatrices[neckCount]);
    Finish(skeleton, chain, saved, SpeedScale(head->m_maxSpeed, angle, timeStep), target->m_weight);
}

}  // namespace rage
