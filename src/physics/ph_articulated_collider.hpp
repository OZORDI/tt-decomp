/**
 * ph_articulated_collider.hpp — rage::phArticulatedCollider, a collider for a
 * chain of links connected by joints.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * Slots 10, 11, 21, 24, 27, 45, 65, 67 and 68 are those of phCollider.
 */
#pragma once

#include <stdint.h>

#include "ph_articulated_body.hpp"
#include "platform/layout.h"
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
 * rage::phArticulatedCollider [vtable @ 0x8204FD74]
 *
 * `component` is a part of the instance's composite bound; `index` is a degree
 * of freedom, counted over all joints.
 */
struct phArticulatedCollider : phCollider {
    uint32_t             m_pBody;             // +0x1D0  phArticulatedBody
    uint8_t              m_dofsAreValid;      // +0x1D4  set by UpdateDofs, for one step
    uint8_t              m_paddingAfterDofsAreValid[3];  // +0x1D5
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
    uint8_t              m_paddingAfterHasSelfCollision[3];  // +0x315
    uint8_t              m_paddingAtEnd[8];   // +0x318  to a multiple of 16, the alignment of the vectors

    phArticulatedBody* Body() const { return phGuestPtr<phArticulatedBody>(m_pBody); }

    phArticulatedCollider();                                                       // @ 0x8224E430
    /** Adds a pair of parts that can hit each other. Name from its debug text. Inlined in the original. */
    void SetPartsCanCollide(int partA, int partB);

    ~phArticulatedCollider() override;                                              // [0]  @ 0x8224E580
    void Reset() override;                                                        // [1]  @ 0x8224E6D8
    void Freeze() override;                                                       // [2]  @ 0x8224E720
    void ClearLinkVelocities() override;                                          // [3]  @ 0x8224E1D0
    void ClearAccumulators() override;                                            // [4]  @ 0x8224E7A0
    void Update(float timeStep) override;                                         // [5]  @ 0x8224E7C8
    void Move(float timeStep) override;                                           // [6]  @ 0x8224EA28
    void SyncWithInstance() override;                                             // [7]  @ 0x8224EA70
    void ApplyForces(float timeStep) override;                                    // [8]  @ 0x8224EC58
    void ApplyImpulses() override;                                                // [9]  @ 0x8224EBC8
    float GetMotionPerLink(float timeStep) override;                               // [12] @ 0x8224FF70
    void GetInertiaMatrix(phMat44* out, int component) const override;            // [13] @ 0x822500E8
    void GetInvInertiaMatrix(phMat44* out, int component) const override;         // [14] @ 0x82250170
    void GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB, int componentA,
                          int componentB, const phVec4* direction) const override;  // [15] @ 0x822501F8
    float GetDofResponse(int index) override;                                      // [17] @ 0x822505B0
    void GetPointVelocity(const phVec4* point, phVec4* out, int component) const override;  // [18] @ 0x82250288
    phVec4 GetPointForceVelocity(const phVec4* point, float timeStep, int component) const override;  // [19] @ 0x82250370
    phVec4 GetForceAngVelocity(float timeStep, int component) const override;       // [20] @ 0x82250440
    void GetInvInertiaCrossMatrix(phMat44* /*out*/, const phVec4* /*point*/) const override {}  // [16] shared
    void ApplyLevelGravity() override;                                            // [22] @ 0x8224F220
    void ApplyDamping(float timeStep) override;                                   // [23] @ 0x8224F228
    void AccumulateTurn(const phVec4* turn) override;                             // [25] @ 0x8224FD50
    void ApplyAngAcceleration(const phVec4* /*acceleration*/) override {}         // [26] shared
    void ApplyAngAccelerationX(float acceleration) override;                      // [28] @ 0x8224FDA8
    void ApplyAngAccelerationZ(float acceleration) override;                      // [29] @ 0x8224FE40
    void ApplyAngAccelerationY(float acceleration) override;                      // [30] @ 0x8224FED8
    void ApplyForce(const phVec4* force, const phVec4* point, int component) override;  // [31] @ 0x8224FA98
    void ApplyForceAtCenter(const phVec4* force) override;                        // [32] @ 0x8224FB90
    void ApplyTorque(const phVec4* torque) override;                              // [33] @ 0x8224FD30
    void ApplyImpulse(const phVec4* impulse, const phVec4* point, int component, const phVec4* push,
                        const phCollider* other) override;                          // [34] @ 0x8224F990
    void ApplyImpulseAtCenter(const phVec4* impulse) override;                    // [35] @ 0x8224FC60
    void ApplyPush(float scale, const phVec4* push, const phVec4* point, int component) override;  // [36] @ 0x8224EFA0
    void ApplyTurn(float scale, const phVec4* turn, int component) override;      // [37] @ 0x8224EFC8
    void ApplyAngImpulse(const phVec4* angImpulse, int component) override;       // [38] @ 0x8224EFE0
    void GetTotalImpulse(float timeStep, phVec4* out) const override;             // [39] @ 0x822504A8
    void SetVelocity(const phVec4* velocity) override;                            // [40] @ 0x8224F870
    void SetMomentum(const phVec4* momentum) override;                            // [41] @ 0x8224F8C8
    void SetAngVelocity(const phVec4* angVelocity) override;                      // [42] @ 0x8224F910
    void SetAngMomentum(const phVec4* angMomentum) override;                      // [43] @ 0x8224F948
    bool IsArticulated() const override { return true; }                          // [44] shared
    int GetDofCount() const override;                                            // [46] @ 0x8224E248
    int UpdateDofs() override;                                                   // [47] @ 0x82250528
    void GetPointResponse(int component, const phVec4* point, phVec4* out) const override;  // [48] @ 0x82250620
    void GetAngResponse(int component, phVec4* out) const override;               // [49] @ 0x82250710
    float GetLimitResponse(int index) override;                                    // [50] @ 0x82250578
    void UpdateLimitResponse(int index) override;                                 // [51] @ 0x822505E8
    void UpdateResponse(int component, const phVec4* point) override;             // [52] @ 0x82250818
    void UpdateAngResponse(int component) override;                               // [53] @ 0x82250870
    void GetAngResponseMatrix(int component, phMat44* out) const override;        // [54] @ 0x82250770
    void GetLimitResponses(int index, phVec4* out) override;                      // [55] @ 0x822508A8
    float GetDofValue(int index) const override;                                   // [56] @ 0x8224E250
    float GetDofCorrection(int index) const override;                              // [57] @ 0x822508E0
    void ApplyLimitImpulse(int index, float impulse) override;                    // [58] @ 0x82250910
    void ApplyJointLimits(float timeStep) override;                               // [59] @ 0x8224F218
    float GetDofRange(int index) const override;                                   // [60] @ 0x8224E260
    float GetDofMaxOffset(int index) const override;                               // [61] @ 0x8224E270
    float GetLimitSpeed(int index) const override;                                 // [62] @ 0x8224E280
    void SaveVelocities() override;                                               // [63] @ 0x8224E2D8
    void UpdateWithPush(float timeStep) override;                                 // [64] @ 0x8224F040

    void OrthonormalizeMatrix() override;                                         // [66] @ 0x82250948

    virtual void GetCrossResponseMatrix(int link, const phVec4* point, int otherLink, const phVec4* otherPoint,
                                phMat44* out) const;                                // [69] @ 0x82250090
    virtual void GetPointResponseMatrix(int link, const phVec4* point, phMat44* out) const;  // [70] @ 0x82250050
    void CollideWithItself();
    void MoveToRoot();                          // @ 0x8224F0E0
    int LinkOfComponent(int component) const;  // @ 0x8224E668

private:
    phArticulatedLink* ComponentLink(int component) const { return Body()->Link(LinkOfComponent(component)); }
    phJoint* DofJoint(int index) const { return Body()->Joint(m_dofJoint[index]); }
};
TT_ASSERT_SIZE(phArticulatedCollider, 0x320);

} // namespace rage
