/**
 * ph_joint_3dof.cpp — rage::phJoint3Dof, a ball joint between two links: frames,
 * angles, limits and drive. See ph_joint_3dof_solver.cpp for the rest.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The comments give the slot of each method in the vtable at 0x820331EC.
 */

#include <cmath>

#include "ph_physics.hpp"
#include "rage/math/rounded_product.hpp"

extern "C" float g_phRangeFactor;  // @ 0x825C5834  1.2

namespace rage {

namespace {

const float kNoLimit = 3.40282347e+38f;  // @ 0x82079AD8, FLT_MAX
const float kSoftLimitFactor = 0.12f;    // @ 0x8202D188
const float kMinResponse = 1.0e-12f;     // @ 0x82079C58
const float kPi = 3.14159265f;           // @ 0x82079B30
const float kTwoPi = 6.28318531f;        // @ 0x8202C02C

inline phVec4 ColumnX(const phMat44& m) {
    return {m.row[0].x, m.row[1].x, m.row[2].x, 0.0f};
}

inline phVec4 ColumnY(const phMat44& m) {
    return {m.row[0].y, m.row[1].y, m.row[2].y, 0.0f};
}

inline phVec4 ColumnZ(const phMat44& m) {
    return {m.row[0].z, m.row[1].z, m.row[2].z, 0.0f};
}

inline phVec4 Negated(const phVec4& v) {
    return phSplat(0.0f) - v;
}

/** Dot product in scalar steps: y first, then z and x are added with one rounding each. */
inline float Dot3Scalar(const phVec4& a, const phVec4& b) {
    return a.x * b.x + (a.z * b.z + RoundedProduct(a.y, b.y));
}

/** Speed of the child relative to the parent about `axis`. */
inline float RelativeSpeed(const phJoint3Dof& joint, const phVec4& axis) {
    return phDot3(axis, joint.Child()->m_angVelocity) - phDot3(axis, joint.Parent()->m_angVelocity);
}

/** Turns the links against each other. */
inline void AddAngularImpulse(const phJoint3Dof& joint, const phVec4& impulse) {
    joint.Child()->m_impulse.m_angular = joint.Child()->m_impulse.m_angular + impulse;
    joint.Parent()->m_impulse.m_angular = joint.Parent()->m_impulse.m_angular + Negated(impulse);
}

} // namespace

// ── Set-up ──────────────────────────────────────────────────────────────────

/**
 * phJoint3Dof::SetFrames @ 0x82251388 | size: 0x28C
 * Joins two links at a world point, with the joint axes given in world space.
 */
void phJoint3Dof::SetFrames(const phVec4* point, const phVec4* third, const phVec4* first, const phVec4* second,
                            phArticulatedLink* parent, phArticulatedLink* child) {
    m_pParent = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(parent));
    m_pChild = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(child));
    alignas(16) const phMat44 frame = {{{first->x, second->x, third->x, 0.0f},
                            {first->y, second->y, third->y, 0.0f},
                            {first->z, second->z, third->z, 0.0f},
                            {0.0f, 0.0f, 0.0f, 0.0f}}};
    m_frames.Set(*point, frame, parent->m_matrix, child->m_matrix);
    m_swingResponse = kNoLimit;
    m_twistResponse = kNoLimit;
}

/**
 * phJoint3Dof::SetFramesAndLimits (phJoint_12A8_fw) @ 0x822512A8 | size: 0xDC
 * A twist limit of FLT_MAX means none. The soft limits are the same as the hard ones.
 */
void phJoint3Dof::SetFramesAndLimits(const phVec4* point, const phVec4* third, phArticulatedLink* parent,
                                     phArticulatedLink* child, const phVec4* first, float swingLimitY,
                                     float swingLimitX, float twistLimit) {
    alignas(16) const phVec4 second = phCross3(*third, *first);
    SetFrames(point, third, first, &second, parent, child);
    m_swingLimitY = m_softSwingLimitY = swingLimitY;
    m_swingLimitX = m_softSwingLimitX = swingLimitX;
    m_twistLimit = m_softTwistLimit = twistLimit;
    m_hasOvalSwingLimit = swingLimitY != swingLimitX;
    m_hasTwistLimit = twistLimit != kNoLimit;
}

/**
 * phJoint3Dof::SetAxis @ 0x82251200 | size: 0x64 | slot 13
 * As SetFrames with only the third axis given.
 */
void phJoint3Dof::SetAxis(const phVec4* point, const phVec4* axis, phArticulatedLink* parent,
                          phArticulatedLink* child) {
    alignas(16) phVec4 first = phSplat(0.0f), second;  // w of `first` is not set in the original and has no effect
    Vector_GetPerpendicularPair(axis, &first, &second);
    SetFrames(point, axis, &first, &second, parent, child);
}

/** phJoint3Dof::SetLimits @ 0x82251268 | size: 0x40 | slot 14 — a twist limit of FLT_MAX means none */
void phJoint3Dof::SetLimits(float swingLimit, float twistLimit) {
    m_swingLimitY = m_softSwingLimitY = m_swingLimitX = m_softSwingLimitX = swingLimit;
    m_twistLimit = m_softTwistLimit = twistLimit;
    m_hasOvalSwingLimit = 0;
    m_hasTwistLimit = twistLimit != kNoLimit;
}

/** phJoint3Dof::ClearMotions @ 0x82255340 | size: 0x74 | slot 17 */
void phJoint3Dof::ClearMotions() {
    m_swingSpeed = 0.0f;
    m_twistSpeed = 0.0f;
    m_motionToParent = phZeroMotion();
    m_motionToChild = phZeroMotion();
    m_velocityProduct = phZeroMotion();
}

// ── Position and angles ─────────────────────────────────────────────────────

/** phJoint3Dof::PlaceChild @ 0x822551C8 | size: 0x150 | slot 0 — moves the child so that the anchors coincide */
void phJoint3Dof::PlaceChild() {
    const phArticulatedLink* parent = Parent();
    phArticulatedLink* child = Child();
    const phVec4 anchor = phToLocal(parent->m_matrix, m_frames.m_parentAnchor) + parent->m_matrix.row[3];
    alignas(16) const phVec4 childArm = phToLocal(child->m_matrix, m_frames.m_childAnchor);
    child->m_matrix.row[3] = anchor - childArm;
    child->UpdateMotion();  // with the old velocity
    child->m_velocity = phCross3(parent->m_angVelocity, anchor - parent->m_matrix.row[3]) + parent->m_velocity -
                        phCross3(child->m_angVelocity, childArm);
}

/** phJoint3Dof::GetWorldAnchor @ 0x82126EA0 | slot 2, the same code as that of phJoint1Dof */
void phJoint3Dof::GetWorldAnchor(phVec4* out) const {
    *out = phToLocal(Child()->m_matrix, m_frames.m_childAnchor) + Child()->m_matrix.row[3];
}

/**
 * phJoint3Dof::UpdateAxes @ 0x82251618 | size: 0x2A4
 * Recomputes the world frame, the swing angle and the three axes. Returns the angle.
 */
float phJoint3Dof::UpdateAxes() {
    m_worldFrame = Parent()->m_matrix;
    Matrix_MultiplyColumns(&m_worldFrame, &m_frames.m_parentFrame);

    // w of the third axes is not set in the original; it only reaches w of the stored axes.
    alignas(16) const phVec4 parentThird = ColumnZ(m_worldFrame);
    alignas(16) const phVec4 childThird = phToLocal(Child()->m_matrix, ColumnZ(m_frames.m_childFrame));

    m_swingAxis = phCross3(parentThird, childThird);
    const float sineSq = phDot3(m_swingAxis, m_swingAxis);
    float sumLength = 0.0f;
    if (sineSq == 0.0f) {
        m_swingAngle = 0.0f;
        Vector_GetPerpendicular(&parentThird, &m_swingAxis);
    } else {
        const float sine = sqrtf(sineSq);
        m_swingAxis = phDivide3(m_swingAxis, sine);
        m_swingAngle = atan2f(sine, phDot3(parentThird, childThird));
        m_twistAxis = parentThird + childThird;
        sumLength = phLengthFromSquare(phDot3(m_twistAxis, m_twistAxis));
    }

    if (sumLength == 0.0f) {
        // Parallel or exactly opposite.
        m_twistAxis = parentThird;
        m_twistAxisScale = 1.0f;
    } else {
        m_twistAxisScale = 2.0f / sumLength;
        m_twistAxis = m_twistAxis * (m_twistAxisScale * 0.5f);
    }
    m_sideAxis = phCross3(m_twistAxis, m_swingAxis);  // sic: UpdateAxesAndTwist has the opposite sign
    return m_swingAngle;
}

/**
 * phJoint3Dof::UpdateAxesAndTwist (phBoundCapsule_18C0_g) @ 0x822518C0 | size: 0x518
 *
 * As UpdateAxes, and finds the twist: the angle about the parent's third axis from its first
 * axis to that of the child after undoing the swing.
 */
void phJoint3Dof::UpdateAxesAndTwist() {
    m_worldFrame = Parent()->m_matrix;
    Matrix_MultiplyColumns(&m_worldFrame, &m_frames.m_parentFrame);
    alignas(16) const phVec4 parentThird = ColumnZ(m_worldFrame);
    alignas(16) const phVec4 childThird = phToLocal(Child()->m_matrix, ColumnZ(m_frames.m_childFrame));

    m_swingAxis = phCross3(parentThird, childThird);
    const float sineSq = phDot3(m_swingAxis, m_swingAxis);
    if (sineSq == 0.0f) {
        m_swingAngle = 0.0f;
        Vector_GetPerpendicular(&parentThird, &m_swingAxis);
        m_twistAxis = parentThird;
        m_twistAxisScale = 1.0f;
        m_sideAxis = phCross3(m_swingAxis, parentThird);
        alignas(16) const phVec4 childFirst = phToLocal(Child()->m_matrix, ColumnX(m_frames.m_childFrame));
        m_twistAngle =
            atan2f(Dot3Scalar(childFirst, ColumnY(m_worldFrame)), Dot3Scalar(childFirst, ColumnX(m_worldFrame)));
        return;
    }

    const float sine = sqrtf(sineSq);
    m_swingAxis = phDivide3(m_swingAxis, sine);
    m_swingAngle = atan2f(sine, phDot3(parentThird, childThird));
    m_twistAxis = parentThird + childThird;
    const float sumLength = phLengthFromSquare(phDot3(m_twistAxis, m_twistAxis));
    m_twistAxisScale = sumLength;
    if (sumLength == 0.0f) {
        m_twistAxis = parentThird;
        m_twistAxisScale = 1.0f;
        m_twistAngle = 0.0f;
        m_sideAxis = phCross3(m_swingAxis, parentThird);
        return;
    }
    m_twistAxisScale = 2.0f / sumLength;
    m_twistAxis = m_twistAxis * (m_twistAxisScale * 0.5f);
    m_sideAxis = phCross3(m_swingAxis, m_twistAxis);

    alignas(16) const phVec4 childFirst = phToLocal(Child()->m_matrix, ColumnX(m_frames.m_childFrame));
    const float alongTwist = phDot3(m_twistAxis, childFirst);
    const float alongSide = phDot3(m_sideAxis, childFirst);
    const float c = cosf(m_swingAngle);
    const float s = sinf(m_swingAngle);
    const float twistChange = alongSide * s + alongTwist * c - alongTwist;
    const float sideChange = alongSide * c - alongTwist * s - alongSide;
    alignas(16) const phVec4 first = phAddScaled(phAddScaled(childFirst, m_twistAxis, twistChange), m_sideAxis, sideChange);
    const float x = phDot3(first, ColumnX(m_worldFrame));
    m_twistAngle = atan2f(phDot3(first, ColumnY(m_worldFrame)), x);
}

// ── Limits ──────────────────────────────────────────────────────────────────

/**
 * phJoint3Dof::UpdateSwingLimit (1DD8) @ 0x82251DD8 | size: 0x1D0
 *
 * Returns whether the swing has reached the soft limit in its present direction. If so, sets the
 * active swing limits and m_swingSpeed.
 */
bool phJoint3Dof::UpdateSwingLimit() {
    if (m_hasOvalSwingLimit == 0) {
        if (!(m_swingAngle - m_softSwingLimitY >= 0.0f)) {
            return false;
        }
        m_activeSwingLimit = m_swingLimitY;
        m_activeSoftSwingLimit = m_softSwingLimitY;
    } else {
        const float y = phDot3(m_swingAxis, ColumnY(m_worldFrame));
        const float x = phDot3(m_swingAxis, ColumnX(m_worldFrame));
        float partY = y / m_softSwingLimitY;
        float partX = x / m_softSwingLimitX;
        const float softSq = (partX * partX + partY * partY) * m_swingAngle * m_swingAngle;
        if (softSq < 1.0f) {
            return false;
        }
        m_activeSoftSwingLimit = m_swingAngle / sqrtf(softSq);
        partY = y / m_swingLimitY;
        partX = x / m_swingLimitX;
        m_activeSwingLimit = m_swingAngle / sqrtf((partX * partX + partY * partY) * m_swingAngle * m_swingAngle);
    }
    m_swingSpeed = RelativeSpeed(*this, m_swingAxis);
    return true;
}

/**
 * phJoint3Dof::GetLimits (1FA8) @ 0x82251FA8 | size: 0x114
 *
 * Updates the limits (slot 3) and returns whether any acts. Angles past a limit are positive
 * beyond an upper one; `outTwistSide` is 1, -1 or 0.
 */
bool phJoint3Dof::GetLimits(uint8_t* outSwingActive, float* outPastSwing, float* outPastSoftSwing,
                            phVec4* outSwingAxis, float* outSwingSpeed, uint8_t* outTwistActive,
                            int32_t* outTwistSide, float* outPastTwist, float* outPastSoftTwist,
                            phVec4* outTwistAxis, float* outTwistSpeed) {
    const int count = CountActiveLimits();
    *outSwingAxis = m_swingAxis;
    *outSwingActive = m_swingLimitActive;
    *outTwistAxis = m_twistAxis;
    if (m_swingLimitActive != 0) {
        *outSwingSpeed = m_swingSpeed;
        *outPastSwing = m_swingAngle - m_activeSwingLimit;
        *outPastSoftSwing = m_swingAngle - m_activeSoftSwingLimit;
    }
    *outTwistActive = m_twistLimitActive;
    if (m_twistLimitActive != 0) {
        *outPastTwist = m_twistAngle - m_activeTwistLimit;
        *outPastSoftTwist = m_twistAngle - m_activeSoftTwistLimit;
        *outTwistSide = m_activeSoftTwistLimit < 0.0f ? -1 : 1;
        *outTwistSpeed = m_twistSpeed;
    } else {
        *outTwistSide = 0;
    }
    return count > 0;
}

/**
 * phJoint3Dof::CountActiveLimits @ 0x822520C0 | size: 0x220 | slot 3
 *
 * Updates angles and limits. A swing limit counts as two, because it also holds the
 * motion along the limit, a twist limit as one.
 */
int phJoint3Dof::CountActiveLimits() {
    if (m_hasTwistLimit == 0) {
        if (NeedsTwist()) {
            UpdateAxesAndTwist();
            m_swingLimitActive = UpdateSwingLimit();
            m_twistSpeed = RelativeSpeed(*this, m_twistAxis) * m_twistAxisScale;
        } else {
            UpdateAxes();
            m_swingLimitActive = UpdateSwingLimit();
        }
        m_twistLimitActive = 0;
        return m_swingLimitActive != 0 ? 2 : 0;
    }

    UpdateAxesAndTwist();
    m_swingLimitActive = UpdateSwingLimit();
    const int swingCount = m_swingLimitActive != 0 ? 2 : 0;
    m_twistSpeed = RelativeSpeed(*this, m_twistAxis) * m_twistAxisScale;
    if (m_twistAngle - m_softTwistLimit >= 0.0f) {
        m_activeTwistLimit = m_twistLimit;
        m_activeSoftTwistLimit = m_softTwistLimit;
        m_twistLimitActive = 1;
        return swingCount + 1;
    }
    if (m_softTwistLimit + m_twistAngle <= 0.0f) {
        m_activeSoftTwistLimit = -m_softTwistLimit;
        m_activeTwistLimit = -m_twistLimit;
        m_twistLimitActive = 1;
        return swingCount + 1;
    }
    m_twistLimitActive = 0;
    return swingCount;
}

/**
 * phJoint3Dof::GetLimitState @ 0x822522E0 | size: 0x15C | slot 4
 *
 * For the limits counted by slot 3, with signs such that they are upper ones. Turns m_sideAxis so that
 * the speed about it is positive.
 */
void phJoint3Dof::GetLimitState(int limit, int32_t* outAxis, float* outAngle, float* outSpeed, float* outLimit,
                                float* outSoftLimit) {
    if (limit == (m_swingLimitActive != 0 ? 2 : 0)) {
        if (m_activeSoftTwistLimit > 0.0f) {
            *outAxis = PH_JOINT_MAX_TWIST;
            *outAngle = m_twistAngle;
            *outSpeed = m_twistSpeed;
            *outLimit = m_activeTwistLimit;
            *outSoftLimit = m_activeSoftTwistLimit;
        } else {
            *outAxis = PH_JOINT_MIN_TWIST;
            *outAngle = -m_twistAngle;
            *outSpeed = -m_twistSpeed;
            *outLimit = -m_activeTwistLimit;
            *outSoftLimit = -m_activeSoftTwistLimit;
        }
    } else if (limit == 0) {
        *outAxis = PH_JOINT_SWING;
        *outAngle = m_swingAngle;
        *outSpeed = m_swingSpeed;
        *outLimit = m_activeSwingLimit;
        *outSoftLimit = m_activeSoftSwingLimit;
    } else {
        *outAxis = PH_JOINT_SIDE;
        *outAngle = 0.0f;
        const float speed = RelativeSpeed(*this, m_sideAxis);
        *outSpeed = speed;
        if (speed < 0.0f) {
            *outSpeed = -speed;
            m_sideAxis = Negated(m_sideAxis);
        }
        *outLimit = 0.0f;
        *outSoftLimit = 0.0f;
    }
}

/** phJoint3Dof::GetResponse @ 0x822526C8 | size: 0xC8 | slot 1 */
float phJoint3Dof::GetResponse(int axis) {
    switch (axis) {
        case PH_JOINT_SWING:
            return GetAxisResponse(&m_swingAxis);
        case PH_JOINT_SIDE:
            return GetAxisResponse(&m_sideAxis);
        case PH_JOINT_MAX_TWIST:
        case PH_JOINT_MIN_TWIST:
            return m_twistAxisScale * GetAxisResponse(&m_twistAxis);
        default:
            return 0.0f;
    }
}

/** phJoint3Dof::UpdateLimitResponse @ 0x82252440 | size: 0xC8 | slot 5 */
void phJoint3Dof::UpdateLimitResponse(phArticulatedBody* body, int joint, int axis) const {
    switch (axis) {
        case PH_JOINT_SWING:
            body->UpdateJointResponse(joint, &m_swingAxis);
            break;
        case PH_JOINT_SIDE:
            body->UpdateJointResponse(joint, &m_sideAxis);
            break;
        case PH_JOINT_MAX_TWIST:
            body->UpdateJointResponse(joint, &m_twistAxis);
            break;
        case PH_JOINT_MIN_TWIST: {
            alignas(16) const phVec4 lower = Negated(m_twistAxis);
            body->UpdateJointResponse(joint, &lower);
            break;
        }
    }
}

/** phJoint3Dof::GetLimitResponse @ 0x82252508 | size: 0x1C0 | slot 6 — change of speed, after a response update */
float phJoint3Dof::GetLimitResponse(const phArticulatedBody* body, int joint, int axis) const {
    if (static_cast<uint32_t>(axis) > PH_JOINT_MIN_TWIST) {
        return 0.0f;
    }
    const phVec4 change =
        body->Joint(joint)->Child()->Response()->m_angular - body->Joint(joint)->Parent()->Response()->m_angular;
    switch (axis) {
        case PH_JOINT_SWING:
            return phDot3(m_swingAxis, change);
        case PH_JOINT_SIDE:
            return phDot3(m_sideAxis, change);
        case PH_JOINT_MAX_TWIST:
            return m_twistAxisScale * phDot3(m_twistAxis, change);
        default:
            return -(m_twistAxisScale * phDot3(m_twistAxis, change));
    }
}

/** phJoint3Dof::ApplyLimitImpulse @ 0x82252790 | size: 0x194 | slot 7 */
void phJoint3Dof::ApplyLimitImpulse(int axis, float impulse) const {
    switch (axis) {
        case PH_JOINT_SWING:
            AddAngularImpulse(*this, m_swingAxis * impulse);
            break;
        case PH_JOINT_SIDE:
            AddAngularImpulse(*this, m_sideAxis * impulse);
            break;
        case PH_JOINT_MAX_TWIST:
            AddAngularImpulse(*this, m_twistAxis * impulse);
            break;
        case PH_JOINT_MIN_TWIST:
            AddAngularImpulse(*this, m_twistAxis * -impulse);
            break;
    }
}

/** phJoint3Dof::GetLimitSpeed @ 0x82252928 | size: 0x17C | slot 8 */
void phJoint3Dof::GetLimitSpeed(int axis, float* outSpeed) {
    switch (axis) {
        case PH_JOINT_SWING:
            *outSpeed = RelativeSpeed(*this, m_swingAxis);
            break;
        case PH_JOINT_SIDE:
            *outSpeed = RelativeSpeed(*this, m_sideAxis);
            break;
        case PH_JOINT_MAX_TWIST:
            *outSpeed = m_twistAxisScale * RelativeSpeed(*this, m_twistAxis);
            break;
        case PH_JOINT_MIN_TWIST:
            *outSpeed = -(m_twistAxisScale * RelativeSpeed(*this, m_twistAxis));
            break;
    }
}

/** phJoint3Dof::GetLimitAxis @ 0x82252AA8 | size: 0xC0 | slot 9 */
void phJoint3Dof::GetLimitAxis(int axis, phVec4* outAxis, phVec4* outPosition) const {
    GetWorldAnchor(outPosition);
    switch (axis) {
        case PH_JOINT_SWING:
            *outAxis = m_swingAxis;
            break;
        case PH_JOINT_SIDE:
            *outAxis = m_sideAxis;
            break;
        case PH_JOINT_MAX_TWIST:
            *outAxis = m_twistAxis;
            break;
        case PH_JOINT_MIN_TWIST:
            *outAxis = Negated(m_twistAxis);
            break;
    }
}

/** phJoint3Dof::GetLimitForce @ 0x82252B68 | size: 0xA4 | slot 10 — unit moment about the limit's axis */
void phJoint3Dof::GetLimitForce(int axis, phLinkForce* out) const {
    out->m_linear = phSplat(0.0f);
    switch (axis) {
        case PH_JOINT_SWING:
            out->m_angular = m_swingAxis;
            break;
        case PH_JOINT_SIDE:
            out->m_angular = m_sideAxis;
            break;
        case PH_JOINT_MAX_TWIST:
            out->m_angular = m_twistAxis;
            break;
        case PH_JOINT_MIN_TWIST:
            out->m_angular = Negated(m_twistAxis);
            break;
    }
}

/** phJoint3Dof::GetLimitResponses @ 0x82253358 | size: 0x108 | slot 12 — for the three response axes */
void phJoint3Dof::GetLimitResponses(const phArticulatedBody* body, int joint, int axis, phVec4* out) const {
    switch (axis) {
        case PH_JOINT_SWING:
            body->GetJointResponses(joint, &m_swingAxis, out);
            break;
        case PH_JOINT_SIDE:
            body->GetJointResponses(joint, &m_sideAxis, out);
            break;
        case PH_JOINT_MAX_TWIST:
            body->GetJointResponses(joint, &m_twistAxis, out);
            *out = *out * m_twistAxisScale;
            break;
        case PH_JOINT_MIN_TWIST:
            body->GetJointResponses(joint, &m_twistAxis, out);
            *out = *out * -m_twistAxisScale;
            break;
    }
}

namespace {

/**
 * Wanted change of the speed towards a limit: stops the motion towards it and turns back,
 * softly past the soft limit and strongly past the hard one. Clears `flag` in `active` if nothing is to
 * be done.
 */
float GetLimitCorrection(float speed, float past, float pastSoft, float timeStep, int flag, int* active) {
    const float kRebound = 0.0f;  // @ 0x8202D110  part of the speed that is given back
    float change = rage::RoundedProduct(speed, timeStep);
    float stopped;
    if (speed > 0.0f) {
        stopped = 1.0f;
        change = rage::RoundedProduct(change, kRebound);
        past -= change;
        pastSoft -= change;
    } else {
        stopped = 0.0f;
        past += change;
        pastSoft += change;
    }
    if (pastSoft <= 0.0f) {
        pastSoft = 0.0f;
        if (stopped == 0.0f) {
            *active &= ~flag;
        }
    }
    return -(stopped * speed) - phSelect(past, past, 0.0f) * g_phRangeFactor - pastSoft * kSoftLimitFactor;
}

} // namespace

/**
 * phJoint3Dof::ApplyLimits @ 0x82252C10 | size: 0x748 | slot 11
 *
 * If limits act, applies the impulse that changes the speeds about their axes as wanted. The motion along a
 * swing limit is stopped too. Returns whether a limit acts.
 */
bool phJoint3Dof::ApplyLimits(float timeStep) {
    const int kTwist = 1;
    const int kSwing = 2;
    phVec4 swingAxis, twistAxis;
    float pastSwing = 0.0f, pastSoftSwing = 0.0f, swingSpeed = 0.0f;
    float pastTwist = 0.0f, pastSoftTwist = 0.0f, twistSpeed = 0.0f;
    int32_t twistSide = 0;
    int active;
    if (!NeedsTwist()) {
        UpdateAxes();
        if (!UpdateSwingLimit()) {
            return false;
        }
        swingAxis = m_swingAxis;
        twistAxis = m_twistAxis;
        // Sic: the original sets the twist flag here, so that a joint with only a
        // swing limit and no drive gets an impulse of 0 and its limit has no effect.
        active = kTwist;
    } else {
        uint8_t swingActive, twistActive;
        if (!GetLimits(&swingActive, &pastSwing, &pastSoftSwing, &swingAxis, &swingSpeed, &twistActive, &twistSide,
                       &pastTwist, &pastSoftTwist, &twistAxis, &twistSpeed)) {
            return false;
        }
        active = (swingActive != 0 ? kSwing : 0) + (twistActive != 0 ? kTwist : 0);
        if (active == 0) {
            return false;
        }
    }

    alignas(16) phVec4 sideAxis = phSplat(0.0f);
    float sideSpeed = 0.0f;
    float swingChange = 0.0f;
    if ((active & kSwing) != 0) {
        sideAxis = phCross3(swingAxis, twistAxis);
        sideSpeed = RelativeSpeed(*this, sideAxis);
        swingChange = GetLimitCorrection(swingSpeed, pastSwing, pastSoftSwing, timeStep, kSwing, &active);
    }
    float twistChange = 0.0f;
    if ((active & kTwist) != 0) {
        if (twistSide == -1) {
            twistAxis = Negated(twistAxis);
            pastTwist = -pastTwist;
            pastSoftTwist = -pastSoftTwist;
            twistSpeed = -twistSpeed;
        }
        twistChange =
            GetLimitCorrection(twistSpeed, pastTwist, pastSoftTwist, timeStep, kTwist, &active) / m_twistAxisScale;
    }

    alignas(16) phVec4 impulse = phSplat(0.0f);
    if (active == kTwist) {
        impulse = twistAxis * (1.0f / GetAxisResponse(&twistAxis) * twistChange);
    } else if (active == kSwing) {
        alignas(16) phVec4 response;
        GetAxisResponseVector(&swingAxis, &response);
        const float swingPerSwing = phDot3(swingAxis, response);
        const float sidePerSwing = phDot3(sideAxis, response);
        GetAxisResponseVector(&sideAxis, &response);
        const float swingPerSide = phDot3(swingAxis, response);
        const float sidePerSide = phDot3(sideAxis, response);
        const float inverse = 1.0f / (sidePerSide * swingPerSwing - rage::RoundedProduct(swingPerSide, sidePerSwing));
        const float aboutSide = (swingPerSwing * -sideSpeed - rage::RoundedProduct(sidePerSwing, swingChange)) * inverse;
        const float aboutSwing = (sidePerSide * swingChange - rage::RoundedProduct(swingPerSide, -sideSpeed)) * inverse;
        impulse = phAddScaled(swingAxis * aboutSwing, sideAxis, aboutSide);
    } else if (active == (kSwing | kTwist)) {
        const phVec4* axes[3] = {&swingAxis, &sideAxis, &twistAxis};
        alignas(16) phMat44 matrix;  // w and row 3 are not set in the original
        for (int column = 0; column < 3; column++) {
            alignas(16) phVec4 response;
            GetAxisResponseVector(axes[column], &response);
            for (int row = 0; row < 3; row++) {
                (&matrix.row[row].x)[column] = phDot3(*axes[row], response);
            }
        }
        alignas(16) const phVec4 wanted = {swingChange, -sideSpeed, twistChange, 0.0f};
        alignas(16) phVec4 amounts;
        phMatrix33_SolveRows(&matrix, &wanted, &amounts);
        impulse = phAddScaled(phAddScaled(swingAxis * amounts.x, sideAxis, amounts.y), twistAxis, amounts.z);
    }
    AddAngularImpulse(*this, impulse);
    return true;
}

// ── Drive ───────────────────────────────────────────────────────────────────

/**
 * phJoint3Dof::ApplyDrive @ 0x82253460 | size: 0x320 | slot 18
 *
 * Torque towards the target angles and speeds. Updates the axes, angles and speeds.
 */
void phJoint3Dof::ApplyDrive() {
    UpdateAxesAndTwist();
    const float swingY = phDot3(m_swingAxis, ColumnY(m_worldFrame));
    const float swingX = phDot3(m_swingAxis, phVec4{-m_worldFrame.row[0].x, -m_worldFrame.row[1].x,
                                                    -m_worldFrame.row[2].x, 0.0f});
    m_swingSpeed = RelativeSpeed(*this, m_swingAxis);
    const float sideSpeed = RelativeSpeed(*this, m_sideAxis) / m_twistAxisScale;
    m_twistSpeed = RelativeSpeed(*this, m_twistAxis) * m_twistAxisScale;

    phVec4 fromAngles = phSplat(0.0f);
    if (DrivesAngle()) {
        alignas(16) phVec4 error = m_targetAngles;
        error.x -= rage::RoundedProduct(m_swingAngle, swingY);
        error.y -= rage::RoundedProduct(m_swingAngle, swingX);
        error.z -= m_twistAngle;
        if (m_hasTwistLimit == 0) {
            if (error.z > kPi) {
                error.z -= kTwoPi;
            } else if (error.z < -kPi) {
                error.z += kTwoPi;
            }
        }
        fromAngles = phScale(error, m_angleGain);
    }
    phVec4 fromSpeeds = phSplat(0.0f);
    if (DrivesSpeed()) {
        alignas(16) phVec4 error = m_targetSpeeds;
        error.x -= swingX * sideSpeed + rage::RoundedProduct(m_swingSpeed, swingY);
        error.y -= m_swingSpeed * swingX - rage::RoundedProduct(swingY, sideSpeed);
        error.z -= m_twistSpeed;
        fromSpeeds = phScale(error, m_speedGain);
    }

    alignas(16) const phVec4 wanted = fromAngles + fromSpeeds;
    alignas(16) phVec4 torque;
    GetDriveTorque(&wanted, swingY, swingX, &torque);
    Child()->m_force.m_angular = Child()->m_force.m_angular + torque;
    Parent()->m_force.m_angular = Parent()->m_force.m_angular + Negated(torque);
}

/**
 * phJoint3Dof::GetDriveTorque (phJoint1Dof_3780_fw) @ 0x82253780 | size: 0x19C
 *
 * World torque for the wanted changes of speed. `swingY` and `swingX` are the components of
 * the swing axis along the drive's first two axes. The torque limits are applied in the drive's axes.
 */
void phJoint3Dof::GetDriveTorque(const phVec4* wanted, float swingY, float swingX, phVec4* out) {
    const float twist = wanted->z / m_twistAxisScale;
    const float swing = wanted->x * swingY + wanted->y * swingX;
    const float side = (wanted->x * swingX - wanted->y * swingY) * m_twistAxisScale;

    const float swingResponse = GetAxisResponse(&m_swingAxis);
    const float swingTorque = swingResponse > kMinResponse ? swing / swingResponse : 0.0f;
    const float sideResponse = GetAxisResponse(&m_sideAxis);
    const float sideTorque = sideResponse > kMinResponse ? side / sideResponse : 0.0f;
    const float twistResponse = GetAxisResponse(&m_twistAxis);
    float torqueZ = twistResponse > kMinResponse ? twist / twistResponse : 0.0f;

    float torqueX = swingTorque * swingY + sideTorque * swingX;
    float torqueY = swingTorque * swingX - sideTorque * swingY;
    torqueX = phSelect(torqueX - m_minDrive.x, torqueX, m_minDrive.x);
    torqueY = phSelect(torqueY - m_minDrive.y, torqueY, m_minDrive.y);
    torqueZ = phSelect(torqueZ - m_minDrive.z, torqueZ, m_minDrive.z);
    torqueX = phSelect(torqueX - m_maxDrive.x, m_maxDrive.x, torqueX);
    torqueY = phSelect(torqueY - m_maxDrive.y, m_maxDrive.y, torqueY);
    torqueZ = phSelect(torqueZ - m_maxDrive.z, m_maxDrive.z, torqueZ);

    *out = m_swingAxis * (torqueX * swingY + torqueY * swingX);
    *out = phAddScaled(*out, m_sideAxis, torqueX * swingX - torqueY * swingY);
    *out = phAddScaled(*out, m_twistAxis, torqueZ);
}

} // namespace rage
