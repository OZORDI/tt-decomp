/**
 * ph_articulated_collider.hpp — rage::phArticulatedCollider, a collider for a
 * chain of links connected by joints.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * The slot number of each method is its index in the vtable at 0x8204FD74.
 * Slots 10, 11, 21, 24 and 27 are those of phCollider. Slots 5, 8 and 23 are
 * not decompiled; 16, 26, 44, 45, 65, 67 and 68 are empty.
 */
#pragma once

#include <stdint.h>

#include "ph_articulated_body.hpp"
#include "ph_collider.hpp"

namespace rage {

/** Array that the collider owns if its capacity is not 0. */
template <class T> struct phGuestArray {
    uint32_t m_pData;     // +0x0
    uint16_t m_count;     // +0x4
    uint16_t m_capacity;  // +0x6

    T& operator[](int index) const { return phGuestPtr<T>(m_pData)[index]; }
};

/**
 * `component` is a part of the instance's composite bound; `index` is a degree
 * of freedom, counted over all joints.
 */
struct phArticulatedCollider : phCollider {
    uint32_t             m_pBody;             // +0x1D0  phArticulatedBody
    uint8_t              m_dofsAreValid;      // +0x1D4  set by UpdateDofs, for one step
    uint8_t              _pad1D5[3];          // +0x1D5
    int32_t              m_dofCount;          // +0x1D8
    phGuestArray<int32_t> m_dofJoint;         // +0x1DC  for each degree of freedom
    phGuestArray<int32_t> m_dofIndex;         // +0x1E4  within the joint
    phGuestArray<float>  m_dofRange;          // +0x1EC  see phArticulatedBody::GetJointLimits
    phGuestArray<float>  m_dofMaxOffset;      // +0x1F4
    phGuestArray<float>  m_dofValue;          // +0x1FC
    int32_t              m_componentLink[64]; // +0x204
    phGuestArray<int32_t> m_selfCollisionA;   // +0x304  pairs of components that can hit each other, ended by -1
    phGuestArray<int32_t> m_selfCollisionB;   // +0x30C
    uint8_t              m_hasSelfCollision;  // +0x314
    uint8_t              _pad315[3];          // +0x315

    phArticulatedBody* Body() const { return phGuestPtr<phArticulatedBody>(m_pBody); }

    phArticulatedCollider* Construct();                                            // @ 0x8224E430

    void*  ScalarDestructor(uint32_t flags);                                       // [0]  @ 0x8224E580
    void   Reset();                                                                // [1]  @ 0x8224E6D8
    void   Freeze();                                                               // [2]  @ 0x8224E720
    void   ClearLinkVelocities();                                                  // [3]  @ 0x8224E1D0
    void   ClearAccumulators();                                                    // [4]  @ 0x8224E7A0
    void   Update(float timeStep);                                                 // [5]  @ 0x8224E7C8
    void   Move(float timeStep);                                                   // [6]  @ 0x8224EA28
    void   SyncWithInstance();                                                     // [7]  @ 0x8224EA70
    void   ApplyForces(float timeStep);                                            // [8]  @ 0x8224EC58
    void   ApplyJointDrives();                                                    // [9]  @ 0x8224EBC8
    float  GetMotionPerLink(float timeStep);                                       // [12] @ 0x8224FF70
    void   GetInertiaMatrix(phMat44* out, int component) const;                    // [13] @ 0x822500E8
    void   GetInvInertiaMatrix(phMat44* out, int component) const;                 // [14] @ 0x82250170
    void   GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB, int componentA,
                            int componentB) const;                                 // [15] @ 0x822501F8
    float  GetDofResponse(int index);                                              // [17] @ 0x822505B0
    void   GetPointVelocity(const phVec4* point, phVec4* out, int component) const;  // [18] @ 0x82250288
    phVec4 GetPointForceVelocity(const phVec4* point, float timeStep, int component) const;  // [19] @ 0x82250370
    phVec4 GetForceAngVelocity(float timeStep, int component) const;               // [20] @ 0x82250440
    void   ApplyLinkGravity();                                                     // [22] @ 0x8224F220
    void   ApplyDamping(float timeStep);                                           // [23] @ 0x8224F228
    void   Turn(const phVec4* turn);                                               // [25] @ 0x8224FD50
    void   ApplyAngAccelerationX(float acceleration);                              // [28] @ 0x8224FDA8
    void   ApplyAngAccelerationZ(float acceleration);                              // [29] @ 0x8224FE40
    void   ApplyAngAccelerationY(float acceleration);                              // [30] @ 0x8224FED8
    void   ApplyForce(const phVec4* force, const phVec4* point, int component);    // [31] @ 0x8224FA98
    void   ApplyForceAtCenter(const phVec4* force);                                // [32] @ 0x8224FB90
    void   ApplyTorque(const phVec4* torque);                                      // [33] @ 0x8224FD30
    void   ApplyImpulse(const phVec4* impulse, const phVec4* point, int component, const phVec4* push);  // [34] @ 0x8224F990
    void   ApplyImpulseAtCenter(const phVec4* impulse);                            // [35] @ 0x8224FC60
    void   ApplyPush(float scale, const phVec4* push, const phVec4* point, int component);  // [36] @ 0x8224EFA0
    void   ApplyTurn(float scale, const phVec4* turn, int component);              // [37] @ 0x8224EFC8
    void   ApplyAngImpulse(const phVec4* angImpulse, int component);               // [38] @ 0x8224EFE0
    void   GetTotalImpulse(float timeStep, phVec4* out) const;                     // [39] @ 0x822504A8
    void   SetVelocity(const phVec4* velocity);                                    // [40] @ 0x8224F870
    void   SetMomentum(const phVec4* momentum);                                    // [41] @ 0x8224F8C8
    void   SetAngVelocity(const phVec4* angVelocity);                              // [42] @ 0x8224F910
    void   SetAngMomentum(const phVec4* angMomentum);                              // [43] @ 0x8224F948
    int    GetDofCount() const;                                                    // [46] @ 0x8224E248
    void   UpdateDofs();                                                           // [47] @ 0x82250528
    void   GetPointResponse(int component, const phVec4* point, phVec4* out) const;  // [48] @ 0x82250620
    void   GetAngResponse(int component, phVec4* out) const;                       // [49] @ 0x82250710
    float  GetLimitResponse(int index);                                            // [50] @ 0x82250578
    void   UpdateLimitResponse(int index);                                         // [51] @ 0x822505E8
    void   UpdateResponse(int component, const phVec4* point);                     // [52] @ 0x82250818
    void   UpdateAngResponse(int component);                                       // [53] @ 0x82250870
    void   GetAngResponseMatrix(int component, phMat44* out) const;                // [54] @ 0x82250770
    void   GetLimitResponses(int index, phVec4* out);                              // [55] @ 0x822508A8
    float  GetDofValue(int index) const;                                           // [56] @ 0x8224E250
    float  GetDofCorrection(int index) const;                                      // [57] @ 0x822508E0
    void   ApplyLimitImpulse(int index, float impulse);                            // [58] @ 0x82250910
    void   ApplyJointLimits(float timeStep);                                      // [59] @ 0x8224F218
    float  GetDofRange(int index) const;                                           // [60] @ 0x8224E260
    float  GetDofMaxOffset(int index) const;                                       // [61] @ 0x8224E270
    float  GetLimitSpeed(int index) const;                                         // [62] @ 0x8224E280
    void   SaveVelocities();                                                       // [63] @ 0x8224E2D8
    void   UpdateWithPush(float timeStep);                                         // [64] @ 0x8224F040

    void   OrthonormalizeMatrix();                                                 // [66] @ 0x82250948

    void GetPointResponseMatrix(int link, const phVec4* point, phMat44* out) const;  // @ 0x82250050
    void GetCrossResponseMatrix(int link, const phVec4* point, int otherLink, const phVec4* otherPoint,
                                phMat44* out) const;  // @ 0x82250090
    void CollideWithItself();
    void MoveToRoot();                          // @ 0x8224F0E0
    int  LinkOfComponent(int component) const;  // @ 0x8224E668

private:
    phArticulatedLink* ComponentLink(int component) const { return Body()->Link(LinkOfComponent(component)); }
    void* DofJoint(int index) const { return Body()->Joint(m_dofJoint[index]); }
};
static_assert(sizeof(phArticulatedCollider) == 0x318, "phArticulatedCollider");

} // namespace rage
