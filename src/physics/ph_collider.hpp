/**
 * ph_collider.hpp — rage::phCollider, the moving state of an active instance.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * The number of each virtual function is its slot in the vtable. Those marked
 * "shared" do nothing or return 0 in this class. `component` is a part of the
 * instance's composite bound; `index` is a degree of freedom, counted over all
 * joints. Both matter to phArticulatedCollider only.
 */
#pragma once

#include <stdint.h>

#include "ph_bound_layout.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {

/** rage::phCollider [vtable @ 0x82059C3C] */
struct phCollider {
    uint8_t  m_paddingAtStart[0x0C];  // +0x004
    uint32_t m_pInstance;        // +0x010  phInst
    uint8_t  m_paddingAfterInstance[0x0C];  // +0x014
    phMat44  m_lastMatrix;       // +0x020
    uint32_t m_pSleep;           // +0x060  phSleep, may be null
    float    m_mass;             // +0x064
    float    m_invMass;          // +0x068
    uint8_t  m_paddingAfterInvMass[4];  // +0x06C
    phVec4   m_angInertia;       // +0x070  about the axes of m_matrix
    phVec4   m_invAngInertia;    // +0x080
    float    m_maxSpeed;         // +0x090
    float    m_maxAngSpeed;      // +0x094
    uint8_t  m_paddingAfterMaxAngSpeed[8];  // +0x098
    phMat44  m_matrix;           // +0x0A0  row 3 is the center of mass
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
    uint8_t  m_paddingAfterIsNearlyStill[3];  // +0x1BD
    int32_t  m_stepsSinceOrthonormalize;  // +0x1C0
    uint8_t  m_paddingAfterStepCount[0x0C];  // +0x1C4

    phCollider();                                                              // @ 0x822CA808
    /** For a collider in a resource. @ 0x822CD1B0 */
    explicit phCollider(const ResourceMap& map);
    virtual ~phCollider();                                                          // [0]  @ 0x822C1998

    void Init(void* instance, void* sleep);                                    // @ 0x822CA958
    void SetMass(float mass, const phVec4* angInertia);                        // @ 0x822CAB70

    virtual void Reset();                                                           // [1]  @ 0x822CABE0
    virtual void Freeze();                                                          // [2]  @ 0x822CAD28
    virtual void ClearLinkVelocities() {}                                           // [3]  shared
    virtual void ClearAccumulators();                                               // [4]  @ 0x822CAD78
    virtual void Update(float timeStep);                                            // [5]  @ 0x822CAF38
    virtual void Move(float timeStep);                                              // [6]  @ 0x822CB070
    virtual void SyncWithInstance();                                                // [7]  @ 0x822CB740
    virtual void ApplyForces(float timeStep);                                       // [8]  @ 0x822CB3B8
    virtual void ApplyImpulses();                                                   // [9]  @ 0x822CB450
    virtual void ApplyPushAndTurn();                                                // [10] @ 0x822CB250
    virtual void MoveInstance();                                                    // [11] @ 0x822CB360
    virtual float GetMotionPerLink(float /*timeStep*/) { return 0.0f; }             // [12] shared
    virtual void GetInertiaMatrix(phMat44* out, int component) const;               // [13] @ 0x822CB8B0
    virtual void GetInvInertiaMatrix(phMat44* out, int component) const;            // [14] @ 0x822CB988
    virtual void GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB, int componentA,
                                  int componentB, const phVec4* direction) const;   // [15] @ 0x822CBA30
    virtual void GetInvInertiaCrossMatrix(phMat44* out, const phVec4* point) const;  // [16] @ 0x822CB998
    virtual float GetDofResponse(int /*index*/) { return 0.0f; }                    // [17] shared
    virtual void GetPointVelocity(const phVec4* point, phVec4* out, int component) const;  // [18] @ 0x822CBC68
    virtual phVec4 GetPointForceVelocity(const phVec4* point, float timeStep, int component) const;  // [19] @ 0x822CBCB8
    virtual phVec4 GetForceAngVelocity(float timeStep, int component) const;        // [20] @ 0x822CBE38
    virtual void GetPointAcceleration(const phVec4* point, phVec4* out) const;      // [21] @ 0x822CBF30
    virtual void ApplyLevelGravity();                                               // [22] @ 0x822CC080
    virtual void ApplyDamping(float timeStep);                                      // [23] @ 0x822CC128
    /** The point and the component are not used by any class. */
    virtual void AccumulatePush(const phVec4* push, const phVec4* point, int component);  // [24] @ 0x822CC700
    virtual void AccumulateTurn(const phVec4* turn);                                // [25] @ 0x822CC708
    virtual void ApplyAngAcceleration(const phVec4* acceleration);                  // [26] @ 0x822CC7B8
    virtual void ApplyGravity(float gravity);                                       // [27] @ 0x8224FD58
    virtual void ApplyAngAccelerationX(float acceleration);                         // [28] @ 0x822CC710
    virtual void ApplyAngAccelerationZ(float acceleration);                         // [29] @ 0x822CC748
    virtual void ApplyAngAccelerationY(float acceleration);                         // [30] @ 0x822CC780
    virtual void ApplyForce(const phVec4* force, const phVec4* point, int component);  // [31] @ 0x822CCC48
    virtual void ApplyForceAtCenter(const phVec4* force);                           // [32] @ 0x822CCCB0
    virtual void ApplyTorque(const phVec4* torque);                                 // [33] @ 0x822CCCC8
    virtual void ApplyImpulse(const phVec4* impulse, const phVec4* point, int component, const phVec4* push,
                              const phCollider* other);                             // [34] @ 0x822CC880
    virtual void ApplyImpulseAtCenter(const phVec4* impulse);                       // [35] @ 0x822CCB88
    virtual void ApplyPush(float scale, const phVec4* push, const phVec4* point, int component);  // [36] @ 0x822CC978
    virtual void ApplyTurn(float scale, const phVec4* turn, int component);         // [37] @ 0x822CCAB0
    virtual void ApplyAngImpulse(const phVec4* angImpulse, int component);          // [38] @ 0x822CCBA0
    virtual void GetTotalImpulse(float timeStep, phVec4* out) const;                // [39] @ 0x822CA7D8
    virtual void SetVelocity(const phVec4* velocity);                               // [40] @ 0x822CCCE0
    virtual void SetMomentum(const phVec4* momentum);                               // [41] @ 0x822CCD18
    virtual void SetAngVelocity(const phVec4* angVelocity);                         // [42] @ 0x822CCD28
    virtual void SetAngMomentum(const phVec4* angMomentum);                         // [43] @ 0x822CCDE0
    virtual bool IsArticulated() const { return false; }                            // [44] shared
    virtual bool IsConstrained() const { return false; }                            // [45] shared
    virtual int GetDofCount() const { return 0; }                                   // [46] shared
    /** Returns the count. */
    virtual int UpdateDofs() { return 0; }                                          // [47] shared
    virtual void GetPointResponse(int /*component*/, const phVec4* /*point*/, phVec4* /*out*/) const {}  // [48] shared
    virtual void GetAngResponse(int /*component*/, phVec4* /*out*/) const {}        // [49] shared
    virtual float GetLimitResponse(int /*index*/) { return 0.0f; }                  // [50] shared
    virtual void UpdateLimitResponse(int /*index*/) {}                              // [51] shared
    virtual void UpdateResponse(int /*component*/, const phVec4* /*point*/) {}      // [52] shared
    virtual void UpdateAngResponse(int /*component*/) {}                            // [53] shared
    virtual void GetAngResponseMatrix(int /*component*/, phMat44* /*out*/) const {}  // [54] shared
    virtual void GetLimitResponses(int /*index*/, phVec4* /*out*/) {}               // [55] shared
    virtual float GetDofValue(int /*index*/) const { return 0.0f; }                 // [56] shared
    virtual float GetDofCorrection(int /*index*/) const { return 0.0f; }            // [57] shared
    virtual void ApplyLimitImpulse(int /*index*/, float /*impulse*/) {}             // [58] shared
    virtual void ApplyJointLimits(float /*timeStep*/) {}                            // [59] shared
    virtual float GetDofRange(int /*index*/) const { return 0.0f; }                 // [60] shared
    virtual float GetDofMaxOffset(int /*index*/) const { return 0.0f; }             // [61] shared
    virtual float GetLimitSpeed(int /*index*/) const { return 0.0f; }               // [62] shared
    virtual void SaveVelocities() {}                                                // [63] shared
    virtual void UpdateWithPush(float /*timeStep*/) {}                              // [64] shared
    /** Called by Rotate after the matrix has changed. No class has code for it. */
    /** Empty in the game; named after its only caller, Rotate, which has turned the matrix then. */
    virtual void OnRotated() {}                                                     // [65] shared
    virtual void OrthonormalizeMatrix();                                            // [66] @ 0x822CCFA0
    virtual void ConstrainVelocity() {}                                             // [67] shared
    virtual void ConstrainAngVelocity() {}                                          // [68] shared

    /** Takes over the mass of the instance's archetype, and its place and motion. */
    void ResetFromInstance();                                                  // @ 0x822CA9B8
    /** Takes over the instance's velocities (its slots 4 and 5) and last matrix (slot 2). */
    void TakeInstanceMotion();                                                 // @ 0x822CAA88
    void ClampVelocity();                                                      // @ 0x822CAE18
    void ClampAngVelocity();                                                   // @ 0x822CAEA8
    void Rotate(const phVec4* turn);                                           // @ 0x822CB0E0
    void UpdateNearlyStill(float timeStep);                                    // @ 0x822CB520
    void ApplyImpulseNow(const phVec4* impulse, const phVec4* point);          // @ 0x822CCBB8
    void GetLastMatrixFor(phMat44* out, const phCollider* other) const;        // @ 0x822CCF38
    void UpdateVelocityFromMomentum();                                         // @ 0x822CCDF0
    void UpdateAngVelocityFromMomentum();                                      // @ 0x822CCE58
    void CopyMatrixToInstance() const;                                         // @ 0x822CB680
};
PH_CHECK_OFFSET32(phCollider, m_pSleep, 0x60);
PH_CHECK_OFFSET32(phCollider, m_matrix, 0xA0);
PH_CHECK_OFFSET32(phCollider, m_push, 0x160);
PH_CHECK_OFFSET32(phCollider, m_maxPushSq, 0x1B0);
static_assert(sizeof(void*) != 4 || sizeof(phCollider) == 0x1D0, "phCollider");

} // namespace rage
