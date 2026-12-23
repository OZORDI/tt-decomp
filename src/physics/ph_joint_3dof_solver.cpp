/**
 * ph_joint_3dof_solver.cpp — rage::phJoint3Dof: what a ball joint passes from one link
 * to the other.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * About the anchor, with the inertia [upper; cross lower] of one side, only the turn t that brings the moment
 * to 0 is lost: t = m_*TurnPerAngular * w + m_*TurnPerLinear * v. Stiffness adds to the
 * angular inertia and so makes the turn smaller.
 */

#include <cmath>

#include "ph_physics.hpp"

namespace rage {

namespace {

inline void AddToDiagonal(phMat44* m, float value) {
    m->row[0].x += value;
    m->row[1].y += value;
    m->row[2].z += value;
}

inline void ClearRows3(phMat44* m) {
    for (int i = 0; i < 3; i++) {
        m->row[i] = phSplat(0.0f);
    }
}

/** out = m - out, axis rows only. */
inline void SubtractFrom3(phMat44* out, const phMat44& m) {
    for (int i = 0; i < 3; i++) {
        out->row[i] = phSplat(0.0f) - out->row[i] + m.row[i];
    }
}

/** Sets the two matrices of one side from the inertia at the anchor. */
inline void UpdateTurns(const phSpatialMatrix& inertia, float stiffness, phMat44* perLinear, phMat44* perAngular) {
    *perLinear = inertia.m_lower;
    AddToDiagonal(perLinear, stiffness);
    phMatrix33_InvertSymmetric(perLinear, perAngular);
    *perLinear = *perAngular;
    Matrix_MultiplyColumns(perAngular, &inertia.m_lower);
    Matrix_MultiplyColumns(perLinear, &inertia.m_cross);
}

/** Inertia that remains when the turn is free or against the joint's stiffness. */
inline void GetPassedInertia(phJoint3Dof* joint, const phSpatialMatrix& inertia, const phMat44& perLinear,
                             const phMat44& perAngular, phSpatialMatrix* out) {
    if (phGuestVCall<33, bool>(joint)) {
        // No moment passes: only the mass seen at the anchor is left.
        out->m_upper = perLinear;
        alignas(16) const phMat44 turns = out->m_upper;
        phTransposeRotation(&out->m_upper, inertia.m_cross);
        Matrix_MultiplyColumns(&out->m_upper, &turns);
        SubtractFrom3(&out->m_upper, inertia.m_upper);
        joint->MoveInertiaFromAnchor(out);
        return;
    }

    alignas(16) phSpatialMatrix passed;
    phTransposeRotation(&passed.m_upper, inertia.m_cross);
    Matrix_MultiplyColumns(&passed.m_upper, &perLinear);
    SubtractFrom3(&passed.m_upper, inertia.m_upper);
    passed.m_lower = inertia.m_lower;
    Matrix_MultiplyColumns(&passed.m_lower, &perAngular);
    SubtractFrom3(&passed.m_lower, inertia.m_lower);
    passed.m_cross = inertia.m_lower;
    Matrix_MultiplyColumns(&passed.m_cross, &perLinear);
    SubtractFrom3(&passed.m_cross, inertia.m_cross);
    alignas(16) const phVec4 toOrigin = phSplat(0.0f) - joint->m_anchor;
    passed.GetTranslated(out, &toOrigin);
}

inline void PassForce(const phVec4& anchor, const phMat44& perLinear, const phMat44& perAngular,
                      const phLinkForce* in, phLinkForce* out) {
    alignas(16) phVec4 moment = in->m_angular;
    phAdd3(&moment, phCross3(in->m_linear, anchor));
    out->m_angular = phSplat(0.0f) - phToWorld(perAngular, moment) + moment;
    out->m_linear = phSplat(0.0f) - phToWorld(perLinear, moment) + in->m_linear;
    phAdd3(&out->m_angular, phCross3(anchor, out->m_linear));
}

inline void PassMotion(const phVec4& anchor, const phMat44& perLinear, const phMat44& perAngular,
                       const phSpatialVector* in, phSpatialVector* out) {
    out->m_linear = in->m_linear;
    phAdd3(&out->m_linear, phCross3(in->m_angular, anchor));
    const phVec4 turn = phToLocal(perLinear, out->m_linear) + phToLocal(perAngular, in->m_angular);
    out->m_angular = phSplat(0.0f) - turn + in->m_angular;
    phAdd3(&out->m_linear, phCross3(anchor, out->m_angular));
}

/** Lets virtual slot `Slot` write to a local and adds that to `inOut`. */
template <int Slot, class Vector> inline void AddSlotResult(phJoint3Dof* joint, const Vector* in, Vector* inOut) {
    Vector passed;
    phGuestVCall<Slot>(joint, in, &passed);
    *inOut = *inOut + passed;
}

} // namespace

// ── Inertia ─────────────────────────────────────────────────────────────────

/** phJoint3Dof::UpdateChildFactor @ 0x822539A8 | size: 0x20C | slot 20 — m_anchor and what follows from the child */
void phJoint3Dof::UpdateChildFactor() {
    m_anchor = m_frames.m_childAnchor;
    m_anchor = phToLocal(Child()->m_matrix, m_anchor);
    m_anchor = m_anchor + Child()->m_matrix.row[3];
    m_childInertia.GetTranslated(&m_childInertiaAtAnchor, &m_anchor);
    if (phGuestVCall<32, bool>(this)) {
        ClearRows3(&m_childTurnPerAngular);
        ClearRows3(&m_childTurnPerLinear);
        return;
    }

    const phMat44& angular = m_childInertiaAtAnchor.m_lower;
    const float trace = angular.row[2].z + angular.row[1].y + angular.row[0].x;
    m_stiffnessInertia = m_stiffness / (1.0f - m_stiffness) * trace * 0.333333343f;  // @ 0x825C806C
    UpdateTurns(m_childInertiaAtAnchor, m_stiffnessInertia, &m_childTurnPerLinear, &m_childTurnPerAngular);
}

/** phJoint3Dof::UpdateParentFactor @ 0x82253BB8 | size: 0x180 | slot 19 — after slot 20 */
void phJoint3Dof::UpdateParentFactor() {
    m_parentInertia.GetTranslated(&m_parentInertiaAtAnchor, &m_anchor);
    if (phGuestVCall<32, bool>(this)) {
        ClearRows3(&m_parentTurnPerAngular);
        ClearRows3(&m_parentTurnPerLinear);
        return;
    }
    UpdateTurns(m_parentInertiaAtAnchor, m_stiffnessInertia, &m_parentTurnPerLinear, &m_parentTurnPerAngular);
}

/** phJoint3Dof::GetInertiaForParent @ 0x82253D38 | size: 0x414 | slot 21 */
void phJoint3Dof::GetInertiaForParent(phSpatialMatrix* out) {
    GetPassedInertia(this, m_childInertiaAtAnchor, m_childTurnPerLinear, m_childTurnPerAngular, out);
}

/** phJoint3Dof::GetInertiaForChild @ 0x82254150 | size: 0x414 | slot 22 */
void phJoint3Dof::GetInertiaForChild(phSpatialMatrix* out) {
    GetPassedInertia(this, m_parentInertiaAtAnchor, m_parentTurnPerLinear, m_parentTurnPerAngular, out);
}

/** phJoint3Dof::MoveInertiaFromAnchor (4800) @ 0x82254800 | size: 0x154 — sets m_cross and m_lower from m_upper */
void phJoint3Dof::MoveInertiaFromAnchor(phSpatialMatrix* inOut) const {
    const phVec4& p = m_anchor;
    phMat44& lower = inOut->m_lower;  // w stays
    lower.row[0].x = 0.0f, lower.row[0].y = -p.z, lower.row[0].z = p.y;
    lower.row[1].x = p.z, lower.row[1].y = 0.0f, lower.row[1].z = -p.x;
    lower.row[2].x = -p.y, lower.row[2].y = p.x, lower.row[2].z = 0.0f;

    inOut->m_cross = lower;
    Matrix_MultiplyColumns(&inOut->m_cross, &inOut->m_upper);
    alignas(16) const phMat44 arm = lower;
    phMatrix33_Multiply(&lower.row[0].x, &inOut->m_cross.row[0].x, &arm.row[0].x);
    for (int i = 0; i < 3; i++) {
        lower.row[i] = phSplat(0.0f) - lower.row[i];
    }
}

// ── Passing forces and motions ──────────────────────────────────────────────

/** phJoint3Dof::PassForceToParent @ 0x82254958 | size: 0x1E4 | slot 24 */
void phJoint3Dof::PassForceToParent(const phLinkForce* in, phLinkForce* out) const {
    PassForce(m_anchor, m_childTurnPerLinear, m_childTurnPerAngular, in, out);
}

/** phJoint3Dof::PassForceToChild @ 0x82254B40 | size: 0x1E4 | slot 23 */
void phJoint3Dof::PassForceToChild(const phLinkForce* in, phLinkForce* out) const {
    PassForce(m_anchor, m_parentTurnPerLinear, m_parentTurnPerAngular, in, out);
}

/** phJoint3Dof::AddForceToParent @ 0x82254D28 | size: 0x68 | slot 25 — adds the result of slot 24 */
void phJoint3Dof::AddForceToParent(const phLinkForce* in, phLinkForce* inOut) {
    AddSlotResult<24>(this, in, inOut);
}

/** phJoint3Dof::AddForceToChild @ 0x82254D90 | size: 0x68 | slot 26 — adds the result of slot 23 */
void phJoint3Dof::AddForceToChild(const phLinkForce* in, phLinkForce* inOut) {
    AddSlotResult<23>(this, in, inOut);
}

/** phJoint3Dof::PassMotionToChild @ 0x82254DF8 | size: 0x180 | slot 28 */
void phJoint3Dof::PassMotionToChild(const phSpatialVector* in, phSpatialVector* out) const {
    PassMotion(m_anchor, m_childTurnPerLinear, m_childTurnPerAngular, in, out);
}

/** phJoint3Dof::PassMotionToParent @ 0x82254F78 | size: 0x180 | slot 27 */
void phJoint3Dof::PassMotionToParent(const phSpatialVector* in, phSpatialVector* out) const {
    PassMotion(m_anchor, m_parentTurnPerLinear, m_parentTurnPerAngular, in, out);
}

/** phJoint3Dof::AddMotionToChild @ 0x822550F8 | size: 0x68 | slot 29 — adds the result of slot 28 */
void phJoint3Dof::AddMotionToChild(const phSpatialVector* in, phSpatialVector* inOut) {
    AddSlotResult<28>(this, in, inOut);
}

/** phJoint3Dof::AddMotionToParent @ 0x82255160 | size: 0x68 | slot 30 — adds the result of slot 27 */
void phJoint3Dof::AddMotionToParent(const phSpatialVector* in, phSpatialVector* inOut) {
    AddSlotResult<27>(this, in, inOut);
}

/** phJoint3Dof::UpdateResponses @ 0x82253920 | size: 0x88 | slot 31 */
void phJoint3Dof::UpdateResponses() {
    UpdateAxes();
    m_twistResponse = m_twistAxisScale * GetAxisResponse(&m_twistAxis);
    const float swing = GetAxisResponse(&m_swingAxis);
    const float side = GetAxisResponse(&m_sideAxis);
    m_swingResponse = sqrtf((side * side + swing * swing) * 0.5f);  // @ 0x8202D10C
}

} // namespace rage
