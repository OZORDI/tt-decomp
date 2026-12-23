/**
 * ph_inst_motion.cpp — rage::phInst: construction and destruction, and how an
 * instance moves.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An instance that is not active has no collider and stands still.
 */

#include "ph_inst.hpp"
#include "ph_level.hpp"
#include "ph_collider.hpp"
#include "ph_contact_solver.hpp"
#include "ph_world.hpp"

extern "C" float g_hitVectorFlip[4];  // @ 0x82606750  zero
extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1  references are only counted when this is set
void snListNode_Init(void* reference);  // @ 0x82121B00, relocates one pointer; leaves it alone outside a resource
void phBound_GetWorldCG(const void* bound, const phMat44* matrix, phVec4* outCG);  // @ 0x8228D250

namespace rage {

namespace {

phCollider* ColliderOf(const phInst* instance) {
    return static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(instance->m_levelIndex);
}

const phVec4& Zero() {
    return *reinterpret_cast<const phVec4*>(g_hitVectorFlip);
}

} // namespace

/** phInst::phInst (ke_8F70) @ 0x822C8F70 | size: 0x60 — the matrix is left as it is */
phInst::phInst() {
    snListNode_Init(&m_pArchetype);
    m_pArchetype = 0;
    m_levelIndex = kInvalidLevelIndex;
    m_unk0A = 0;
}

phInst::phInst(const ResourceMap& /*map*/) {
    snListNode_Init(&m_pArchetype);
}

/** phInst::~phInst (pongCreatureInst_Cleanup) @ 0x822C8FD0 | size: 0x5C */
phInst::~phInst() {
    if (m_pArchetype != 0) {
        Archetype()->Release(true);
    }
    m_pArchetype = 0;
}

/** phInst::SetArchetype @ 0x822C9030 (was pongCreatureInst_9030_g) | size: 0x70 */
void phInst::SetArchetype(phArchetype* archetype) {
    if (archetype != nullptr && g_phBoundRefCounting != 0) {
        archetype->m_refCount++;
    }
    if (m_pArchetype != 0) {
        Archetype()->Release(true);
    }
    m_pArchetype = AddressOf(archetype);
}

/** phInst::GetVelocity @ 0x822C90F8 | size: 0x10 | slots 4 and 5 */
void phInst::GetVelocity(phVec4* out) {
    *out = {0.0f, 0.0f, 0.0f, 0.0f};
}

void phInst::GetAngVelocity(phVec4* out) {
    *out = {0.0f, 0.0f, 0.0f, 0.0f};
}

/** phInst::GetPointVelocity (pongCreatureInst_vfn_6) @ 0x822C9108 | size: 0xF4 | slot 6 */
void phInst::GetPointVelocity(const phVec4* point, phVec4* out, int32_t /*part*/) {
    GetVelocity(out);
    alignas(16) phVec4 angVelocity;
    GetAngVelocity(&angVelocity);
    if (phAnyNonZero3(angVelocity)) {
        const phVec4 fromTurning = phCross3(angVelocity, *point - m_matrix.row[3]);
        out->x += fromTurning.x;
        out->y += fromTurning.y;
        out->z += fromTurning.z;
    }
}

/** phInst::ApplyImpulseAtOrigin (pongCreatureInst_vfn_9) @ 0x822C90B0 | size: 0x1C | slot 9 */
void phInst::ApplyImpulseAtOrigin(const phVec4* impulse) {
    ApplyImpulse(impulse, &m_matrix.row[3], 0, nullptr);
}

/** phInst::ApplyImpulse (pongCreatureInst_vfn_10) @ 0x822C90A0 | size: 0x10 | slot 10 */
void phInst::ApplyImpulse(const phVec4* impulse, const phVec4* position, int32_t part, const phVec4* /*push*/) {
    OnImpulse(impulse, position, part);
}

/** phInst::ApplyForce @ 0x822C90D0 | size: 0x10 | slot 11 */
void phInst::ApplyForce(const phVec4* force, const phVec4* position, int32_t part) {
    OnForce(force, position, part);
}

/** phInst::ApplyImpulseWithoutPush (pongCreatureInst_vfn_14) @ 0x822C90E0 | size: 0x14 | slot 14 */
void phInst::ApplyImpulseWithoutPush(const phVec4* impulse, const phVec4* position, int32_t part) {
    ApplyImpulse(impulse, position, part, nullptr);
}

/** phInst::GetInvMassMatrix (pongCreatureInst_vfn_31) @ 0x822C9200 | size: 0x38 | slot 31 */
void phInst::GetInvMassMatrix(phMat44* out, const phVec4* /*point*/, const phVec4* /*impulsePoint*/, int32_t /*part*/,
                              int32_t /*impulsePart*/, const phVec4* /*axis*/) {
    for (phVec4& row : out->row) {
        row = Zero();
    }
}

/** phInst::GetMotion (pongCreatureInst_9238) @ 0x822C9238 | size: 0xA0 — of the centre of gravity; only for active instances */
void phInst::GetMotion(phVec4* outCentre, phVec4* outVelocity, phVec4* outAngVelocity) const {
    const phCollider* collider = ColliderOf(this);
    phBound_GetWorldCG(phGuestPtr<const phInst>(collider->m_pInstance)->Bound(), &m_matrix, outCentre);
    *outVelocity = collider->m_velocity;
    *outAngVelocity = collider->m_angVelocity;
}

/**
 * phInst::SetMotion (pongCreatureInst_9330) @ 0x822C9330 | size: 0xEC
 *
 * Makes the instance, which must be active, turn with `angVelocity` while its
 * point at `centre` moves with `velocity`.
 */
void phInst::SetMotion(const phVec4* centre, const phVec4* velocity, const phVec4* angVelocity) {
    phCollider* collider = ColliderOf(this);
    alignas(16) const phVec4 ownVelocity = phCross3(*angVelocity, m_matrix.row[3] - *centre) + *velocity;
    collider->SetVelocity(&ownVelocity);
    collider->SetAngVelocity(angVelocity);
}

// ── phInstBreakable ─────────────────────────────────────────────────────────

/** phInstBreakable::CountChildBounds (pongCreatureInst_vfn_37) @ 0x822C92D8 | size: 0x40 | slot 37 */
int32_t phInstBreakable::CountChildBounds() const {
    const auto* const bound = static_cast<const phBoundCompositeLayout*>(Bound());
    int32_t count = 0;
    for (int32_t i = 0; i < bound->m_childCount; i++) {
        if (phGuestPtr<const uint32_t>(bound->m_pChildren)[i] != 0) {
            count++;
        }
    }
    return count;
}

/** phInstBreakable::GetChildMatrix (pongCreatureInst_vfn_38) @ 0x822C9318 | size: 0x18 | slot 38 */
phMat44* phInstBreakable::GetChildMatrix(int32_t index) const {
    return phGuestPtr<phMat44>(static_cast<const phBoundCompositeLayout*>(Bound())->m_pChildMatrices) + index;
}

} // namespace rage
