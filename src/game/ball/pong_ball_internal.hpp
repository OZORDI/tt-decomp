/**
 * pong_ball_internal.hpp — physics objects used by the ball code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Overlays of the engine's instance and impact list with the fields
 * the ball code needs. ph_physics.hpp declares the same classes for
 * src/physics. Pointers are 32-bit guest addresses.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/player/pong_player_internal.hpp"
#include "physics/ph_collider.hpp"
#include "physics/ph_material_mgr.hpp"
#include "physics/ph_world.hpp"
#include "pong_ball.hpp"

/** rage::phInst */
struct pongPhysInst {
    uint32_t m_pVtable;            // +0x00
    uint32_t m_pArchetype;         // +0x04
    uint16_t m_levelIndex;         // +0x08
    uint8_t  _pad0A[6];            // +0x0A
    vec3     m_matrix[4];          // +0x10

    uint32_t Bound() const {
        return rage::phInst_GetArchetype(this)->m_pBound;
    }
};

/** The same vector as the game's type. */
inline const vec3& AsVec3(const phVec4& v) {
    return reinterpret_cast<const vec3&>(v);
}

/** One contact between the two objects of a pongImpactList. */
struct pongImpact {
    int32_t  m_materialSource;     // +0x00  see pongImpactList::GetMaterial
    int32_t  m_element[2];         // +0x04
    int32_t  m_part[2];            // +0x0C
    uint8_t  _pad14[0x0C];         // +0x14
    vec3     m_contactPoint[2];    // +0x20  one for each object
    vec3     m_normal;             // +0x40
    uint8_t  _pad50[4];            // +0x50
    float    m_friction;           // +0x54  products of the two materials' values
    float    m_restitution;        // +0x58  at most 1
    uint8_t  _pad5C[4];            // +0x5C
    vec3     m_impulse;            // +0x60
    uint8_t  _pad70[0x20];         // +0x70
    vec3     m_relativeVelocity;   // +0x90
    uint32_t m_pInstance[2];       // +0xA0
    uint8_t  _padA8[8];            // +0xA8
};
static_assert(sizeof(pongImpact) == 0xB0, "pongImpact size");

/** Contacts of two objects and what they are; colliders are 0 when fixed. */
struct pongImpactList {
    int32_t    m_count;            // +0x0000
    uint32_t   m_unk0004;          // +0x0004
    uint8_t    m_unk0008;          // +0x0008
    uint8_t    _pad0009[7];        // +0x0009
    pongImpact m_impacts[96];      // +0x0010
    uint32_t   m_pInstanceMatrix[2];  // +0x4210
    uint8_t    _pad4218[8];        // +0x4218
    vec3       m_matrix[2][4];     // +0x4220
    uint32_t   m_pBound[2];        // +0x42A0
    uint32_t   m_pCollider[2];     // +0x42A8
    uint32_t   m_pInstance[2];     // +0x42B0  0 if each impact has its own

    void Clear();                                                  // @ 0x82294330
    void ReplaceWithCollider(rage::phCollider* collider, const void* instance);  // @ 0x822CD500
    const rage::phMaterial* GetMaterial(int32_t impactIndex, bool first);            // @ 0x822CD730
    void ComputeMaterialsAndVelocities();                          // @ 0x822CDA60
    void ComputeRelativeVelocity(pongImpact* impact);              // @ 0x822CDB30

    void SetCollider(int side, rage::phCollider* collider);
    void SetInstance(int side, pongPhysInst* instance);
};
static_assert(offsetof(pongImpactList, m_pInstanceMatrix) == 0x4210, "pongImpactList layout");
static_assert(sizeof(pongImpactList) == 0x42B8, "pongImpactList size");

// The first argument of these four is a pongImpactList that they do not read;
// they fill the global one.
void pongImpactList_SetTwoColliders(void* unused, rage::phCollider* a, rage::phCollider* b);   // @ 0x822CD228
void pongImpactList_SetColliderAndInstance(void* unused, rage::phCollider* collider,
                                           pongPhysInst* instance);                             // @ 0x822CD3C0
void pongImpactList_SetFirstInstance(void* unused, pongPhysInst* instance);                     // @ 0x822CD5F0
void pongImpactList_SetSecondInstance(void* unused, pongPhysInst* instance);                    // @ 0x822CD690

// ── rage::phSimulator and its level ──────────────────────────────────────

/** phLevelState of an instance. */
inline uint32_t LevelState(uint16_t levelIndex) {
    return rage::phLevel_Current()->State(levelIndex);
}
/** Collider of an active instance, else null. */
inline rage::phCollider* ActiveCollider(const rage::phSimulator* simulator, uint16_t levelIndex) {
    return simulator->GetCollider(levelIndex);
}
inline rage::phCollider* ActiveCollider(uint16_t levelIndex) {
    return ActiveCollider(rage::phSimulator_Current(), levelIndex);
}

bool phSimulator_ActivateFor(void* context, pongPhysInst* instance);                            // @ 0x822D5400

/** Radius of the ball's bound, 0 without a ball. */
inline float BallRadius() {
    const pongBallInstance* const ball =
        *g_gameBallStatePtr;
    return ball != nullptr ? pongGuest::FieldAt<float>(pongGuest::ReadGuestPtr<void>(
                                 pongGuest::GuestPtr<void>(ball->m_pArchetype), 0x0C), 0x08) : 0.0f;
}
/** Y of the ball's middle when it lies on the table. */
inline float BallRestHeight() {
    return BallRadius() + TableDims()->m_surfaceY;
}
