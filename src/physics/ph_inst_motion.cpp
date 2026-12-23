/**
 * ph_inst_motion.cpp — rage::phInst: construction and destruction, and how an
 * instance moves.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An instance that is not active has no collider and stands still.
 */

#include "ph_level.hpp"
#include "ph_collider.hpp"
#include "ph_contact_solver.hpp"
#include "ph_world.hpp"

extern "C" void pongCreatureInst_Cleanup(void* instance);  // @ 0x822C8FD0, destructor of phInst
extern "C" void rage_free(void* block);                    // @ 0x820C00C0
void snListNode_Init(void* reference);  // @ 0x82121B00, relocates one pointer; leaves it alone outside a resource
void phBound_GetWorldCG(const void* bound, const phMat44* matrix, phVec4* outCG);  // @ 0x8228D250

namespace rage {

namespace {

const uint32_t kInstVtable = 0x8205991C;
const uint32_t kInstSize = 0x50;

/** The part of phInst that every instance has. */
struct phInstLayout {
    uint32_t m_pVtable;     // +0x00
    uint32_t m_pArchetype;  // +0x04
    uint16_t m_levelIndex;  // +0x08  0xFFFF outside a level
    uint16_t m_unk0A;       // +0x0A
    uint32_t m_unk0C;       // +0x0C
    phMat44  m_matrix;      // +0x10
};
static_assert(sizeof(phInstLayout) == kInstSize, "phInstLayout");

phCollider* ColliderOf(const phInstLayout* instance) {
    return static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(instance->m_levelIndex);
}

} // namespace

/** phInst_Construct (ke_8F70) @ 0x822C8F70 | size: 0x60 — the matrix is left as it is */
void* phInst_Construct(void* object) {
    phInstLayout* instance = static_cast<phInstLayout*>(object);
    instance->m_pVtable = kInstVtable;
    snListNode_Init(&instance->m_pArchetype);
    instance->m_pArchetype = 0;
    instance->m_levelIndex = kInvalidLevelIndex;
    instance->m_unk0A = 0;
    return instance;
}

/**
 * phInst_Destroy (phInst_vfn_0) @ 0x82346400 | size: 0xD0 | slot 0
 *
 * Bit 1 of `flags` stands for an array with its count 16 bytes before it, bit 0
 * for freeing the memory.
 */
void* phInst_Destroy(void* object, uint32_t flags) {
    if ((flags & 2) == 0) {
        pongCreatureInst_Cleanup(object);
        if ((flags & 1) != 0) {
            rage_free(object);
        }
        return object;
    }
    uint8_t* instances = static_cast<uint8_t*>(object);
    uint8_t* block = instances - 0x10;
    for (int32_t i = FieldAt<int32_t>(block, 0) - 1; i >= 0; i--) {
        pongCreatureInst_Cleanup(instances + i * kInstSize);
    }
    if ((flags & 1) != 0) {
        rage_free(block);
    }
    return block;
}

/** phInst_GetPointVelocity (pongCreatureInst_vfn_6) @ 0x822C9108 | size: 0xF4 | slot 6 */
void phInst_GetPointVelocity(void* object, const phVec4* point, phVec4* outVelocity) {
    const phInstLayout* instance = static_cast<const phInstLayout*>(object);
    phGuestVCall<4>(object, outVelocity);
    alignas(16) phVec4 angVelocity;
    phGuestVCall<5>(object, &angVelocity);
    if (phAnyNonZero3(angVelocity)) {
        const phVec4 fromTurning = phCross3(angVelocity, *point - instance->m_matrix.row[3]);
        outVelocity->x += fromTurning.x;
        outVelocity->y += fromTurning.y;
        outVelocity->z += fromTurning.z;
    }
}

/** phInst_GetMotion (pongCreatureInst_9238) @ 0x822C9238 | size: 0xA0 — of the centre of gravity; only for active instances */
void phInst_GetMotion(void* object, phVec4* outCentre, phVec4* outVelocity, phVec4* outAngVelocity) {
    const phInstLayout* instance = static_cast<const phInstLayout*>(object);
    const phCollider* collider = ColliderOf(instance);
    phBound_GetWorldCG(phLevel_GetBound(phGuestPtr<const phInst>(collider->m_pInstance)), &instance->m_matrix, outCentre);
    *outVelocity = collider->m_velocity;
    *outAngVelocity = collider->m_angVelocity;
}

/**
 * phInst_SetMotion (pongCreatureInst_9330) @ 0x822C9330 | size: 0xEC
 *
 * Makes the instance, which must be active, turn with `angVelocity` while its
 * point at `centre` moves with `velocity`.
 */
void phInst_SetMotion(void* object, const phVec4* centre, const phVec4* velocity, const phVec4* angVelocity) {
    const phInstLayout* instance = static_cast<const phInstLayout*>(object);
    phCollider* collider = ColliderOf(instance);
    alignas(16) const phVec4 ownVelocity = phCross3(*angVelocity, instance->m_matrix.row[3] - *centre) + *velocity;
    phGuestVCall<40>(collider, &ownVelocity);
    phGuestVCall<42>(collider, angVelocity);
}

} // namespace rage
