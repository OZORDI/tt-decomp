/**
 * ph_collider.hpp — rage::phCollider, the moving state of an active instance.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * The slot number of each method is its index in the vtable at 0x82059C3C.
 * Calls that the original makes through the vtable still go through it. Slots
 * without a method here do nothing or return a constant: 3, 12, 17, 44 to 65, 67, 68.
 */
#pragma once

#include <stdint.h>

#include "ph_bound_layout.hpp"

namespace rage {

struct phCollider {
    uint32_t m_pVtable;          // +0x000
    uint8_t  _pad004[0x0C];      // +0x004
    uint32_t m_pInstance;        // +0x010  phInst
    uint8_t  _pad014[0x0C];      // +0x014
    phMat44  m_lastMatrix;       // +0x020
    uint32_t m_pSleep;           // +0x060  phSleep, may be null
    float    m_mass;             // +0x064
    float    m_invMass;          // +0x068
    uint8_t  _pad06C[4];         // +0x06C
    phVec4   m_angInertia;       // +0x070  about the axes of m_matrix
    phVec4   m_invAngInertia;    // +0x080
    float    m_maxSpeed;         // +0x090
    float    m_maxAngSpeed;      // +0x094
    uint8_t  _pad098[8];         // +0x098
    phMat44  m_matrix;           // +0x0A0  row 3 is the centre of mass
    phVec4   m_velocity;         // +0x0E0
    phVec4   m_angVelocity;      // +0x0F0
    phVec4   m_momentum;         // +0x100
    phVec4   m_angMomentum;      // +0x110
    phVec4   m_force;            // +0x120
    phVec4   m_torque;           // +0x130
    phVec4   m_impulse;          // +0x140
    phVec4   m_angImpulse;       // +0x150
    phVec4   m_push;             // +0x160  displacement
    phVec4   m_turn;             // +0x170  rotation, axis times angle
    phVec4   m_lastPush;         // +0x180
    phVec4   m_lastTurn;         // +0x190
    phVec4   m_totalPush;        // +0x1A0  sum of m_push and m_lastPush
    float    m_maxPushSq;        // +0x1B0  largest push passed to ApplyImpulse
    uint32_t m_pMaxPushInstance; // +0x1B4  instance it came from, -1 without a collider
    uint32_t m_pLastMaxPushInstance;  // +0x1B8  m_pMaxPushInstance of the step before
    uint8_t  m_isNearlyStill;    // +0x1BC  see UpdateNearlyStill
    uint8_t  _pad1BD[3];         // +0x1BD
    int32_t  m_stepsSinceOrthonormalize;  // +0x1C0
    uint8_t  _pad1C4[0x0C];      // +0x1C4

    phCollider* Construct();                                                   // @ 0x822CA808
    void   Init(void* instance, void* sleep);                                  // @ 0x822CA958
    void   SetMass(float mass, const phVec4* angInertia);                      // @ 0x822CAB70

    void*  ScalarDestructor(uint32_t flags);                                   // [0]  @ 0x822C1998
    void   Reset();                                                            // [1]  @ 0x822CABE0
    void   Freeze();                                                           // [2]  @ 0x822CAD28
    void   ClearAccumulators();                                                // [4]  @ 0x822CAD78
    void   Update(float timeStep);                                             // [5]  @ 0x822CAF38
    void   Move(float timeStep);                                               // [6]  @ 0x822CB070
    void   SyncWithInstance();                                                 // [7]  @ 0x822CB740
    void   ApplyForces(float timeStep);                                        // [8]  @ 0x822CB3B8
    void   ApplyImpulses();                                                    // [9]  @ 0x822CB450
    void   ApplyPushAndTurn();                                                 // [10] @ 0x822CB250
    void   MoveInstance();                                                     // [11] @ 0x822CB360
    void   GetInertiaMatrix(phMat44* out) const;                               // [13] @ 0x822CB8B0
    void   GetInvInertiaMatrix(phMat44* out) const;                            // [14] @ 0x822CB988
    void   GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB) const;  // [15] @ 0x822CBA30
    void   GetInvInertiaCrossMatrix(phMat44* out, const phVec4* point) const;  // [16] @ 0x822CB998
    void   GetPointVelocity(const phVec4* point, phVec4* out) const;           // [18] @ 0x822CBC68
    phVec4 GetPointForceVelocity(const phVec4* point, float timeStep) const;   // [19] @ 0x822CBCB8
    phVec4 GetForceAngVelocity(float timeStep) const;                          // [20] @ 0x822CBE38
    void   GetPointAcceleration(const phVec4* point, phVec4* out) const;       // [21] @ 0x822CBF30
    void   ApplyLevelGravity();                                                // [22] @ 0x822CC080
    void   ApplyDamping(float timeStep);                                       // [23] @ 0x822CC128
    void   AccumulatePush(const phVec4* push);                                 // [24] @ 0x822CC700
    void   AccumulateTurn(const phVec4* turn);                                 // [25] @ 0x822CC708
    void   ApplyAngAcceleration(const phVec4* acceleration);                   // [26] @ 0x822CC7B8
    void   ApplyGravity(float gravity);                                        // [27] @ 0x8224FD58
    void   ApplyAngAccelerationX(float acceleration);                          // [28] @ 0x822CC710
    void   ApplyAngAccelerationZ(float acceleration);                          // [29] @ 0x822CC748
    void   ApplyAngAccelerationY(float acceleration);                          // [30] @ 0x822CC780
    void   ApplyForce(const phVec4* force, const phVec4* point, int component);  // [31] @ 0x822CCC48
    void   ApplyForceAtCenter(const phVec4* force);                            // [32] @ 0x822CCCB0
    void   ApplyTorque(const phVec4* torque);                                  // [33] @ 0x822CCCC8
    void   ApplyImpulse(const phVec4* impulse, const phVec4* point, int component, phVec4* push,
                        const phCollider* other);                              // [34] @ 0x822CC880
    void   ApplyImpulseAtCenter(const phVec4* impulse);                        // [35] @ 0x822CCB88
    void   ApplyPush(float scale, const phVec4* push, const phVec4* point);    // [36] @ 0x822CC978
    void   ApplyTurn(float scale, const phVec4* turn);                         // [37] @ 0x822CCAB0
    void   ApplyAngImpulse(const phVec4* angImpulse);                          // [38] @ 0x822CCBA0
    void   GetTotalImpulse(float timeStep, phVec4* out) const;                 // [39] @ 0x822CA7D8
    void   SetVelocity(const phVec4* velocity);                                // [40] @ 0x822CCCE0
    void   SetMomentum(const phVec4* momentum);                                // [41] @ 0x822CCD18
    void   SetAngVelocity(const phVec4* angVelocity);                          // [42] @ 0x822CCD28
    void   SetAngMomentum(const phVec4* angMomentum);                          // [43] @ 0x822CCDE0

    void   OrthonormalizeMatrix();                                             // [66] @ 0x822CCFA0

    void Rotate(const phVec4* turn);                                             // @ 0x822CB0E0
    void UpdateNearlyStill(float timeStep);                                      // @ 0x822CB520
    void ApplyImpulseNow(const phVec4* impulse, const phVec4* point);            // @ 0x822CCBB8
    void GetLastMatrixFor(phMat44* out, const phCollider* other) const;          // @ 0x822CCF38
    void UpdateVelocityFromMomentum();        // @ 0x822CCDF0
    void UpdateAngVelocityFromMomentum();     // @ 0x822CCE58
    void CopyMatrixToInstance() const;        // @ 0x822CB680
};
PH_CHECK_OFFSET(phCollider, m_pSleep, 0x60);
PH_CHECK_OFFSET(phCollider, m_matrix, 0xA0);
PH_CHECK_OFFSET(phCollider, m_push, 0x160);
PH_CHECK_OFFSET(phCollider, m_maxPushSq, 0x1B0);
static_assert(sizeof(phCollider) == 0x1D0, "phCollider");

} // namespace rage
