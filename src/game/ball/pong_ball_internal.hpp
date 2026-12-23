/**
 * pong_ball_internal.hpp — physics objects used by the ball code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Overlays of the engine's instance, collider and impact list with the fields
 * the ball code needs. ph_physics.hpp declares the same classes for
 * src/physics. Pointers are 32-bit guest addresses.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "game/player/pong_player_internal.hpp"
#include "physics/ph_material_mgr.hpp"
#include "pong_ball.hpp"

/** rage::phInst */
struct pongPhysInst {
    uint32_t m_pVtable;            // +0x00
    uint32_t m_pArchetype;         // +0x04
    uint16_t m_levelIndex;         // +0x08
    uint8_t  _pad0A[6];            // +0x0A
    vec3     m_matrix[4];          // +0x10

    uint32_t Bound() const {
        return pongGuest::FieldAt<uint32_t>(pongGuest::GuestPtr<void>(m_pArchetype), 0x0C);
    }
};

/** rage::phCollider, the moving state of an active instance */
struct pongPhysCollider {
    uint32_t m_pVtable;            // +0x000
    uint8_t  _pad004[0x0C];        // +0x004
    uint32_t m_pInstance;          // +0x010
    uint8_t  _pad014[0x0C];        // +0x014
    vec3     m_matrix[4];          // +0x020
    uint32_t m_pSleep;             // +0x060
    float    m_unk064;             // +0x064  from the archetype, as the next three
    float    m_unk068;             // +0x068
    uint8_t  _pad06C[4];           // +0x06C
    vec3     m_unk070;             // +0x070
    vec3     m_unk080;             // +0x080
    float    m_maxSpeed;           // +0x090
    float    m_maxAngularSpeed;    // +0x094
    uint8_t  _pad098[0x48];        // +0x098
    vec3     m_velocity;           // +0x0E0
    vec3     m_angularVelocity;    // +0x0F0
    vec3     m_unk100;             // +0x100  scaled together with the velocity
    vec3     m_unk110;             // +0x110  scaled together with the angular velocity
    uint8_t  _pad120[0xB0];        // +0x120

    void Reset();                  // @ 0x822CA9B8
    void SyncWithInstance();       // @ 0x822CAA88
    void ClampVelocity();          // @ 0x822CAE18
    void ClampAngularVelocity();   // @ 0x822CAEA8
};
static_assert(sizeof(pongPhysCollider) == 0x1D0, "pongPhysCollider size");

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
    void ReplaceWithCollider(pongPhysCollider* collider, const void* instance);  // @ 0x822CD500
    const rage::phMaterial* GetMaterial(int32_t impactIndex, bool first);            // @ 0x822CD730
    void ComputeMaterialsAndVelocities();                          // @ 0x822CDA60
    void ComputeRelativeVelocity(pongImpact* impact);              // @ 0x822CDB30

    void SetCollider(int side, pongPhysCollider* collider);
    void SetInstance(int side, pongPhysInst* instance);
};
static_assert(offsetof(pongImpactList, m_pInstanceMatrix) == 0x4210, "pongImpactList layout");
static_assert(sizeof(pongImpactList) == 0x42B8, "pongImpactList size");

// The first argument of these four is a pongImpactList that they do not read;
// they fill the global one.
void pongImpactList_SetTwoColliders(void* unused, pongPhysCollider* a, pongPhysCollider* b);   // @ 0x822CD228
void pongImpactList_SetColliderAndInstance(void* unused, pongPhysCollider* collider,
                                           pongPhysInst* instance);                             // @ 0x822CD3C0
void pongImpactList_SetFirstInstance(void* unused, pongPhysInst* instance);                     // @ 0x822CD5F0
void pongImpactList_SetSecondInstance(void* unused, pongPhysInst* instance);                    // @ 0x822CD690

// ── rage::phSimulator and its level ──────────────────────────────────────
extern void* g_phSimulatorPtr;            // @ 0x825F5BD0
extern uint32_t g_pPhLevel;               // @ 0x826065E4  guest address of the physics level

enum : uint8_t {
    PH_STATE_ACTIVE   = 0,  // the instance has a collider
    PH_STATE_INACTIVE = 1,  // it gets one when hit
};

/** Low three bits of the level's state byte for an instance. */
inline uint8_t LevelState(const void* level, uint16_t levelIndex) {
    return pongGuest::ReadGuestPtr<uint8_t>(level, 0x1C)[levelIndex] & 7;
}
/** Collider of an active instance, else null. */
inline pongPhysCollider* ActiveCollider(void* level, uint16_t levelIndex) {
    if (LevelState(level, levelIndex) != PH_STATE_ACTIVE)
        return nullptr;
    return pongGuest::CallVirtual<pongPhysCollider*>(level, 4, static_cast<uint32_t>(levelIndex));
}

void* phSimulator_FindEntry(void* simulator, uint32_t levelIndex);                              // @ 0x822C1C60
pongPhysCollider* phSimulator_HitInstance(void* simulator, void* hitContext, pongPhysInst* instance);  // @ 0x822C3B80
bool phSimulator_ActivateFor(void* context, pongPhysInst* instance);                            // @ 0x822D5400
pongPhysCollider* phSimulator_ActivateInst(void* simulator, uint16_t levelIndex, int unused,
                                           int hitContext, int unk1, int unk2);                  // @ 0x822C4980

/** Radius of the ball's bound, 0 without a ball. */
inline float BallRadius() {
    const pongBallInstance* const ball =
        pongGuest::ReadGuestPtr<pongBallInstance>(pongGuest::GuestPtr<void>(g_gameBallStatePtr), 0);
    return ball != nullptr ? pongGuest::FieldAt<float>(pongGuest::ReadGuestPtr<void>(
                                 pongGuest::GuestPtr<void>(ball->m_pArchetype), 0x0C), 0x08) : 0.0f;
}
/** Y of the ball's middle when it lies on the table. */
inline float BallRestHeight() {
    return BallRadius() + TableDims()->m_surfaceY;
}
