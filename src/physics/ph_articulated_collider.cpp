/**
 * ph_articulated_collider.cpp — Existing ph physics implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "ph_physics.hpp"
#include <stddef.h>
#include <math.h>
#include <string.h>

// Dependencies used by this implementation group.

extern const float g_dampingScale;

extern const float g_floatEpsilon;

extern const float g_springScale;

extern uint32_t g_identityVec[];

extern int phArticulatedCollider_E668(rage::phArticulatedCollider* collider, int boneIndex);

extern void phArticulatedCollider_UpdateJointTransforms(void* activeJoints);

extern void phArticulatedCollider_ProcessJoints(void* collider);

extern void phArticulatedCollider_60F8(void* jointData, float recipTimestep, float dampingFactor, float springFactor);

extern void phArticulatedCollider_RebuildJointWeights(void* jointData);

extern void phArticulatedCollider_ProcessColliderState(void* collider);

extern void phArticulatedCollider_ApplyJointDelta(void* jointData, int linkIndex, const float* delta);

extern void phArticulatedCollider_ResetJointLink(void* jointData, int linkIndex);

extern void phArticulatedCollider_5FE0(void* jointData);

extern void phArticulatedCollider_8450(void* jointData);

extern void ph_ApplyAngularVelocity(void* capsule);

extern void phBoundCapsule_ACB0_p45(void* capsule);

extern "C" {
void phCollider_vfn_4(rage::phArticulatedCollider* collider);
}

extern void phJoint_ApplyDelta(void* jointData, int linkIndex, const float* delta, int param);

extern void game_CE58(void* collider);

extern void phCollider_RecalcBounds(void* thisPtr);

namespace rage {

extern void ph_IntegrateJointPositions(void* jointData);

static inline uint32_t ExtractBits(void* obj, int offset, int shift, int mask);

static inline void SetFieldAndDirty(void* obj, int offset, uint32_t value, uint64_t dirtyBit);

static inline void InsertBitsAndDirty40(void* obj, int offset, uint32_t value, int shift, uint32_t mask,
                                        uint64_t dirtyBit);

static inline void InsertBitsAndDirty48(void* obj, int offset, uint32_t value, int shift, uint32_t mask,
                                        uint64_t dirtyBit);

static inline void StoreFloatAndDirty48(void* obj, int offset, float value, uint64_t dirtyBit);

static inline void StoreU32AndDirty40(void* obj, int offset, uint32_t value, uint64_t dirtyBit);

static inline void StoreU32AndDirty48(void* obj, int offset, uint32_t value, uint64_t dirtyBit);

static inline void StoreU8AndDirty40(void* obj, int offset, uint8_t value, uint64_t dirtyBit);

} // namespace rage

extern void phArticulatedCollider_8450(void* jointArray);

extern void phArticulatedCollider_5D58(void* jointArray);

extern void phArticulatedCollider_ResetJointChain(void* jointArray);

extern void phArticulatedCollider_8A30(void* jointArray, float* forceVec);

extern void phArticulatedCollider_8B10(void* jointArray, float* torqueVec);

extern void phArticulatedCollider_ResetForceAccumulators(void* jointArray);

extern void phArticulatedCollider_F0E0(void* collider);

extern void phCollider_CDF0_p39(void* collider);

extern void phCollider_vfn_42(void* collider);

extern int32_t phArticulatedCollider_E668_GetJointIndex(void* thisPtr, int jointParam);

extern void phCollider_vfn_1(void* collider);

extern void phArticulatedCollider_ResetJointChain(void* jointData);

extern void phArticulatedCollider_5D58(void* jointData);

extern void* phArticulatedCollider_CreateJointConstraints(void* jointData, uint32_t boneMap, uint32_t constraintMap,
                                                          uint32_t jointParamA, uint32_t jointParamB,
                                                          uint32_t jointParamC);

namespace rage {

// Forward declarations for external functions

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetActiveJointsPointer (vfn_46) @ 0x8224E248 | size: 0x8
//
// Returns pointer to the active joints data structure.
// This is a simple accessor used by physics simulation to query joint states.
// ─────────────────────────────────────────────────────────────────────────────
void* rage::phArticulatedCollider::GetActiveJointsPointer() {
    return (void*)(uintptr_t)m_pPhysicsData; // +472 (0x1D8)
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DelegateToJointProcessor (vfn_22) @ 0x8224F220 | size: 0x8
//
// Delegates processing to the joint processor function.
// Used during physics update to process all active joints.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DelegateToJointProcessor() {
    phArticulatedCollider_ProcessJoints((void*)(uintptr_t)m_pJointArray); // +464 (0x1D0)
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DelegateToCapsuleHandler (vfn_25) @ 0x8224FD50 | size: 0x8
//
// Delegates to capsule collision handler.
// Used for capsule-based collision detection on articulated bodies.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DelegateToCapsuleHandler() {
    ph_ApplyAngularVelocity((void*)(uintptr_t)m_pJointArray); // +464 (0x1D0)
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DelegateToColliderHandler (vfn_59) @ 0x8224F218 | size: 0x8
//
// Delegates to articulated collider handler.
// Used for complex collision scenarios involving multiple joints.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DelegateToColliderHandler() {
    phArticulatedCollider_ProcessColliderState((void*)(uintptr_t)m_pJointArray); // +464 (0x1D0)
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetJointMass (vfn_56) @ 0x8224E250 | size: 0x10
//
// Returns the mass of a specific joint by index.
// Used during physics simulation to compute forces and torques.
//
// @param jointIndex - Index of the joint to query
// @return Mass value for the specified joint
// ─────────────────────────────────────────────────────────────────────────────
float rage::phArticulatedCollider::GetJointMass(int jointIndex) {
    float* massArray = (float*)(uintptr_t)m_pJointMassArray; // +508 (0x1FC)
    return massArray[jointIndex];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetJointInertia (vfn_60) @ 0x8224E260 | size: 0x10
//
// Returns the rotational inertia of a specific joint by index.
// Used for angular momentum calculations in physics simulation.
//
// @param jointIndex - Index of the joint to query
// @return Inertia value for the specified joint
// ─────────────────────────────────────────────────────────────────────────────
float rage::phArticulatedCollider::GetJointInertia(int jointIndex) {
    float* inertiaArray = (float*)(uintptr_t)m_pJointInertiaArray; // +492 (0x1EC)
    return inertiaArray[jointIndex];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetJointDamping (vfn_61) @ 0x8224E270 | size: 0x10
//
// Returns the damping coefficient of a specific joint by index.
// Used to simulate friction and energy loss in joint movement.
//
// @param jointIndex - Index of the joint to query
// @return Damping coefficient for the specified joint
// ─────────────────────────────────────────────────────────────────────────────
float rage::phArticulatedCollider::GetJointDamping(int jointIndex) {
    float* dampingArray = (float*)(uintptr_t)m_pJointDampingArray; // +500 (0x1F4)
    return dampingArray[jointIndex];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::Update (vfn_4) @ 0x8224E7A0 | size: 0x28
//
// Updates the articulated collider state.
// Calls parent class update, then updates active joints.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::Update() {
    // Call parent class update
    phCollider_vfn_4(this);

    // Update active joints
    phArticulatedCollider_UpdateJointTransforms((void*)(uintptr_t)m_pJointArray); // +464 (0x1D0)
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AddForceToJoint (vfn_33) @ 0x8224FD30 | size: 0x20
//
// Adds a force vector to a specific joint's accumulated forces.
// Used during physics simulation to apply external forces (gravity, collisions).
//
// @param forceVector - 16-byte aligned vector containing force components
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AddForceToJoint(const float* forceVector) {
    // Load the joint data pointer
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)

    // Get the first joint's data (offset +40 from joint data base)
    void* firstJoint = (void*)((char*)jointData + 40);

    // Access the accumulated force vector at offset +352
    float* accumulatedForce = (float*)((char*)firstJoint + 352);

    // Add the input force to the accumulated force (SIMD vector addition)
    accumulatedForce[0] += forceVector[0];
    accumulatedForce[1] += forceVector[1];
    accumulatedForce[2] += forceVector[2];
    accumulatedForce[3] += forceVector[3];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ApplyImpulse (vfn_36) @ 0x8224EFA0 | size: 0x24
//
// Applies an impulse to the articulated collider.
// Delegates to vtable slot 34 with rearranged parameters.
//
// @param param1 - First parameter (moved to r4)
// @param param2 - Second parameter (moved to r5)
// @param param3 - Third parameter (moved to r6)
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ApplyImpulse(void* param1, void* param2, void* param3) {
    // Get vtable and call slot 34 with parameters shuffled and two zeros appended
    void** vtable = *(void***)this;
    typedef void (*ImpulseFunc)(phArticulatedCollider*, void*, void*, void*, int, int);
    ImpulseFunc func = (ImpulseFunc)vtable[34];
    func(this, param1, param2, param3, 0, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ScalarDestructor (vfn_1) @ 0x8224E6D8 | size: 0x48
//
// Scalar deleting destructor override. Calls the base phCollider destructor,
// then resets joint-related state (joint count and active flag), and cleans
// up the joint array and constraint data.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ScalarDestructor() {
    // Call base class scalar destructor
    phCollider_vfn_1((void*)this);

    // Reset joint-related state
    m_pPhysicsData = 0;     // +472 (0x1D8) — joint count / physics data reset
    m_bJointsDirty = false; // +468 (0x1D4)

    // Clean up joint array data
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    phArticulatedCollider_ResetJointChain(jointData);

    // Reset constraint data
    jointData = (void*)(uintptr_t)m_pJointArray;
    phArticulatedCollider_5D58(jointData);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ResetForces (vfn_2) @ 0x8224E720 | size: 0x80
//
// Zeros out four 16-byte SIMD force/torque accumulator vectors at offsets
// +256, +272, +224, +240, then calls the base Update (vfn_4) to apply
// the cleared state, and reinitializes the joint weight/response data.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ResetForces() {
    // Four 16-byte SIMD vector clears.  Each `memset(..., 0, 16)` below
    // corresponds to one `vxor vN,vN,vN; stvx vN,r0,rX` pair in
    // phArticulatedCollider_vfn_2 @ 0x8224E720.  These slots live inside
    // `_pad0x006c[56]`, `_pad0x00a8[72]` and `_pad0x00f8[184]` in the
    // phArticulatedCollider header; the header's scalar `m_fLinearDamping`
    // @+0xF0 and `m_fAngularDamping` @+0xF4 are aliased with the same
    // 16-byte aligned slot that holds the angular-velocity accumulator.
    //
    // FIXME: promote the 4 slots below to named SIMD fields
    //   (m_vLinearVelAccum @+0xE0, m_vAngularVelAccum @+0xF0,
    //    m_vLinearForceAccum @+0x100, m_vAngularForceAccum @+0x110)
    // once the header's `m_fLinearDamping`/`m_fAngularDamping` aliasing is
    // reconciled — that likely means collapsing them into the vector name
    // and exposing damping via accessors that index the same memory.
    // Zero out linear force accumulator at +0x100
    memset((char*)this + 256, 0, 16);

    // Zero out angular force accumulator at +0x110
    memset((char*)this + 272, 0, 16);

    // Zero out linear velocity accumulator at +0xE0
    memset((char*)this + 224, 0, 16);

    // Zero out angular velocity accumulator at +0xF0
    // (aliases header m_fLinearDamping / m_fAngularDamping — see FIXME above).
    memset((char*)this + 240, 0, 16);

    // Apply the cleared state via base class update
    this->Update();

    // Reinitialize joint weight/response data
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    phArticulatedCollider_ResetForceAccumulators(jointData);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ResetActiveJoints (vfn_9) @ 0x8224EBC8 | size: 0x8C
//
// Iterates over all joints (count-1, skipping root) and calls their
// individual reset method (vtable slot 18) if the joint has a valid
// parent reference (field +20 != 0).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ResetActiveJoints() {
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    int32_t jointCount = *(int32_t*)((char*)jointData + 4);

    int32_t numChildJoints = jointCount - 1;
    if (numChildJoints <= 0)
        return;

    // Joint pointers start at offset +168 in the joint data array
    uint32_t* jointPtrs = (uint32_t*)((char*)jointData + 168);

    for (int32_t i = 0; i < numChildJoints; i++) {
        void* joint = (void*)(uintptr_t)jointPtrs[i];

        // Check if joint has a valid parent (field +20)
        uint32_t parentRef = *(uint32_t*)((char*)joint + 20);
        bool hasParent = (parentRef != 0);

        if (hasParent) {
            // Call joint reset via vtable slot 18
            void** vtable = *(void***)joint;
            typedef void (*ResetFunc)(void*);
            ResetFunc resetFn = (ResetFunc)vtable[18];
            resetFn(joint);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ApplyScaledGravity (vfn_27) @ 0x8224FD58 | size: 0x4C
//
// Applies a gravity-like force scaled by the collider's mass (field +100).
// Constructs a force vector {0, mass*scale, 0} and dispatches to the parent
// class ApplyForce (vtable slot 32).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ApplyScaledGravity(float scale) {
    // Load mass from field +0x64.  The recomp for
    // phArticulatedCollider_vfn_27 @ 0x8224FD58 emits `lfs f13,100(r3)`,
    // so this slot is read as an IEEE-754 single-precision float in this
    // context.  The header declares the same offset as `m_pRootTransform`
    // (uint32_t) because other callers consume it as a pointer; the slot is
    // effectively a tagged union of "root-joint transform ptr" and
    // "collider mass".  Read the raw 32-bit word and reinterpret as float
    // instead of renaming the header field.
    float mass = *(const float*)((const char*)this + 0x64);

    // Construct gravity force vector: {0, mass * scale, 0}
    float forceY = mass * scale;

    float forceVec[4];
    forceVec[0] = 0.0f;
    forceVec[1] = forceY;
    forceVec[2] = 0.0f;
    forceVec[3] = 0.0f;

    // Dispatch to parent vtable slot 32 (ApplyForce)
    void** vtable = *(void***)this;
    typedef void (*ApplyForceFunc)(void*, float*);
    ApplyForceFunc applyForce = (ApplyForceFunc)vtable[32];
    applyForce(this, forceVec);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AccumulateScaledForceX (vfn_28) @ 0x8224FDA8 | size: 0x94
//
// Extracts the X-axis column from the root joint's 4x4 transform matrix
// (at offset +144 in the root joint), scales it by the root joint's
// mass (field +128) * scale, and dispatches via vtable slot 33 (AddForce).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateScaledForceX(float scale) {
    void** vtable = *(void***)this;
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)

    // Get root joint pointer (first entry at offset +40)
    void* rootJoint = (void*)(uintptr_t)(*(uint32_t*)((char*)jointData + 40));

    // Load 4x4 matrix at root joint +144 (rows of 16 bytes each)
    float* matRow0 = (float*)((char*)rootJoint + 144);
    float* matRow1 = (float*)((char*)rootJoint + 160);
    float* matRow2 = (float*)((char*)rootJoint + 176);
    float* matRow3 = (float*)((char*)rootJoint + 192);

    // Extract X column: {row0[0], row1[0], row2[0], row3[0]}
    float colX[4];
    colX[0] = matRow0[0];
    colX[1] = matRow1[0];
    colX[2] = matRow2[0];
    colX[3] = matRow3[0];

    // Scale by root joint mass (field +128) * input scale
    float mass = *(float*)((char*)rootJoint + 128);
    float scaledMass = mass * scale;
    colX[0] *= scaledMass;
    colX[1] *= scaledMass;
    colX[2] *= scaledMass;
    colX[3] *= scaledMass;

    // Dispatch to vtable slot 33 (AddForce)
    typedef void (*AddForceFunc)(void*, float*, float*);
    AddForceFunc addForce = (AddForceFunc)vtable[33];
    addForce(this, colX, colX);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AccumulateScaledForceY (vfn_29) @ 0x8224FE40 | size: 0x94
//
// Same as AccumulateScaledForceX but extracts the Y-axis column from the
// root joint's transform matrix and scales by mass at field +136.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateScaledForceY(float scale) {
    void** vtable = *(void***)this;
    void* jointData = (void*)(uintptr_t)m_pJointArray;

    void* rootJoint = (void*)(uintptr_t)(*(uint32_t*)((char*)jointData + 40));

    // Load matrix rows
    float* matRow0 = (float*)((char*)rootJoint + 144);
    float* matRow1 = (float*)((char*)rootJoint + 160);
    float* matRow2 = (float*)((char*)rootJoint + 176);
    float* matRow3 = (float*)((char*)rootJoint + 192);

    // Extract Y column: {row0[1], row1[1], row2[1], row3[1]}
    float colY[4];
    colY[0] = matRow0[1];
    colY[1] = matRow1[1];
    colY[2] = matRow2[1];
    colY[3] = matRow3[1];

    // Scale by mass at field +136
    float mass = *(float*)((char*)rootJoint + 136);
    float scaledMass = mass * scale;
    colY[0] *= scaledMass;
    colY[1] *= scaledMass;
    colY[2] *= scaledMass;
    colY[3] *= scaledMass;

    typedef void (*AddForceFunc)(void*, float*, float*);
    AddForceFunc addForce = (AddForceFunc)vtable[33];
    addForce(this, colY, colY);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AccumulateScaledForceZ (vfn_30) @ 0x8224FED8 | size: 0x94
//
// Same as AccumulateScaledForceX but extracts the Z-axis column from the
// root joint's transform matrix and scales by mass at field +132.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateScaledForceZ(float scale) {
    void** vtable = *(void***)this;
    void* jointData = (void*)(uintptr_t)m_pJointArray;

    void* rootJoint = (void*)(uintptr_t)(*(uint32_t*)((char*)jointData + 40));

    // Load matrix rows
    float* matRow0 = (float*)((char*)rootJoint + 144);
    float* matRow1 = (float*)((char*)rootJoint + 160);
    float* matRow2 = (float*)((char*)rootJoint + 176);
    float* matRow3 = (float*)((char*)rootJoint + 192);

    // Extract Z column from the matrix
    float colZ[4];
    colZ[0] = matRow0[0];
    colZ[1] = matRow1[0];
    colZ[2] = matRow2[0];
    colZ[3] = matRow3[0];

    // Scale by mass at field +132
    float mass = *(float*)((char*)rootJoint + 132);
    float scaledMass = mass * scale;
    colZ[0] *= scaledMass;
    colZ[1] *= scaledMass;
    colZ[2] *= scaledMass;
    colZ[3] *= scaledMass;

    typedef void (*AddForceFunc)(void*, float*, float*);
    AddForceFunc addForce = (AddForceFunc)vtable[33];
    addForce(this, colZ, colZ);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::SaveAndClearJointForces (vfn_63) @ 0x8224E2D8 | size: 0xBC
//
// For each joint in the articulated chain:
// 1. Calls phArticulatedCollider_5FE0 to prepare the joint force state
// 2. Copies the accumulated force vector (+304) to the applied force
//    buffer (+1040) as a backup
// 3. Zeros out four 16-byte vectors at offsets +304, +320, +272, +288
//    (force/torque accumulators) to prepare for the next simulation step
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::SaveAndClearJointForces() {
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)

    // Prepare joint force state
    phArticulatedCollider_5FE0(jointData);

    int32_t jointCount = *(int32_t*)((char*)jointData + 4);
    if (jointCount <= 0)
        return;

    // Joint pointers start at offset +40 in the joint data array
    uint32_t* jointPtrs = (uint32_t*)((char*)jointData + 40);

    for (int32_t i = 0; i < jointCount; i++) {
        void* joint = (void*)(uintptr_t)jointPtrs[i];

        // Copy force accumulator (+304) to applied force buffer (+1040)
        memcpy((char*)joint + 1040, (char*)joint + 304, 16);

        // Copy second vector (+320 to +1056)
        memcpy((char*)joint + 1056, (char*)joint + 320, 16);

        // Zero out force accumulator at +320
        memset((char*)joint + 320, 0, 16);

        // Zero out force accumulator at +304
        memset((char*)joint + 304, 0, 16);

        // Zero out torque accumulator at +272
        memset((char*)joint + 272, 0, 16);

        // Zero out torque accumulator at +288
        memset((char*)joint + 288, 0, 16);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::NormalizeVector (E398_p33) @ 0x8224E398 | size: 0x94
//
// Normalizes a 3-component vector in-place. Computes the magnitude via
// dot product (vmsum3fp128), then divides each component by the magnitude.
// If the squared magnitude is zero or negative, sets the output to a
// default zero vector.
//
// @param src   - Source 3-float vector {x, y, z}
// @param dst   - Destination vector (receives normalized result)
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::NormalizeVector(const float* src, float* dst) {
    // Copy source to destination
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];

    // Compute squared magnitude (dot product with self)
    float sqMag = dst[0] * dst[0] + dst[1] * dst[1] + dst[2] * dst[2];

    if (sqMag > g_floatEpsilon) {
        // Compute reciprocal magnitude
        float mag = sqrtf(sqMag);
        float invMag = 1.0f / mag;

        // Scale each component
        dst[0] *= invMag;
        dst[1] *= invMag;
        dst[2] *= invMag;
        dst[3] *= invMag;
    } else {
        // Zero-length vector: set to default zero vector
        static const float zeroVec[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        memcpy(dst, zeroVec, 16);
    }
}

void rage::phArticulatedCollider::SetTimestep(float timestep) {
    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464 (0x1D0)

    // Prepare joint force state
    phArticulatedCollider_5FE0(jointData);

    // Compute reciprocal timestep
    float recipTimestep = 1.0f / timestep;

    // Derive damping and spring constants from reciprocal timestep
    float dampingFactor = recipTimestep * g_dampingScale;
    float springFactor = recipTimestep * g_springScale;

    // Reconfigure joint solver with new timing constants
    phArticulatedCollider_60F8(jointData, timestep, dampingFactor, springFactor);

    // Reconfigure capsule geometry for new timestep
    ph_IntegrateJointPositions(jointData);

    // Rebuild joint weight/response data
    phArticulatedCollider_RebuildJointWeights(jointData);

    // Recompute joint hierarchy transforms
    phArticulatedCollider_8450(jointData);

    // Recompute joint transform matrices
    phArticulatedCollider_F0E0((void*)this);

    // Reinitialize joint constraints
    phArticulatedCollider_5D58(jointData);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider — Packed Bitfield Accessors (74 functions, ≤32B each)
//
// rage::phArticulatedCollider packs dozens of configuration fields into
// 32-bit words at offsets 0x2CB8-0x2E00 (~11448-11776 from this).
// Each accessor loads a word, extracts specific bits via right-shift + mask,
// and returns the result. The setters write the value back and OR a dirty
// bit into the 64-bit change-tracking mask at this+40.
//
// Field groups (by base offset):
//   +0x2D74 (11636): 3-bit fields packed 11 deep (rotation axes, DOF flags)
//   +0x2D6C (11628): 4-bit fields packed 8 deep (constraint types)
//   +0x2D88 (11656): mixed 3/8-bit fields (solver params)
//   +0x2D7C (11644): 1-bit and 3-bit flags (enable/disable)
//   +0x2D80 (11648): 1-bit flags (active state)
// ─────────────────────────────────────────────────────────────────────────────

// Helper: extract bits from a packed word
static inline uint32_t ExtractBits(void* obj, int offset, int shift, int mask) {
    uint32_t word = *(uint32_t*)((char*)obj + offset);
    return (word >> shift) & mask;
}

// ── Getters from +0x2D88 (11656) ─────────────────────────────────────────
uint32_t rage::phArticulatedCollider::GetSolverParam_0() {
    return ExtractBits(this, 11656 /* m_nJointUpdateFlags */, 0, 0x7);
}

// 3A58 @ 0x82163A58
uint32_t rage::phArticulatedCollider::GetSolverParam_3() {
    return ExtractBits(this, 11656 /* m_nJointUpdateFlags */, 3, 0xFF);
}

// 3A90 @ 0x82163A90
uint32_t rage::phArticulatedCollider::GetSolverParam_11() {
    return ExtractBits(this, 11656 /* m_nJointUpdateFlags */, 11, 0x7);
}

// 3AA0
uint32_t rage::phArticulatedCollider::GetSolverParam_14() {
    return ExtractBits(this, 11656 /* m_nJointUpdateFlags */, 14, 0x7);
}

// 3AB0
uint32_t rage::phArticulatedCollider::GetSolverParam_17() {
    return ExtractBits(this, 11656 /* m_nJointUpdateFlags */, 17, 0x1);
}

// 3AC0

// ── Getters from +0x2D74 (11636) — packed 3-bit rotation fields ──────────
uint32_t rage::phArticulatedCollider::GetRotAxis_0() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 0, 0x7);
}

// 3AD0
uint32_t rage::phArticulatedCollider::GetRotAxis_3() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 3, 0x7);
}

// 3AE0
uint32_t rage::phArticulatedCollider::GetRotAxis_6() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 6, 0x7);
}

// 3AF0
uint32_t rage::phArticulatedCollider::GetRotAxis_9() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 9, 0x7);
}

// 3B00
uint32_t rage::phArticulatedCollider::GetRotAxis_12() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 12, 0x7);
}

// 3B10
uint32_t rage::phArticulatedCollider::GetRotAxis_15() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 15, 0x7);
}

// 3B20
uint32_t rage::phArticulatedCollider::GetRotAxis_18() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 18, 0x7);
}

// 3B30
uint32_t rage::phArticulatedCollider::GetRotAxis_21() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 21, 0x7);
}

// 3B40
uint32_t rage::phArticulatedCollider::GetRotAxis_24() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 24, 0x7);
}

// 3B50
uint32_t rage::phArticulatedCollider::GetRotAxis_27() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 27, 0x7);
}

// 3B60
uint32_t rage::phArticulatedCollider::GetRotAxis_30() {
    return ExtractBits(this, 11636 /* m_nSolverFlags */, 30, 0x3);
}

// 3B70 (2-bit, top of word)

// ── Getters from +0x2D6C (11628) — packed 4-bit constraint types ─────────
uint32_t rage::phArticulatedCollider::GetConstraint_0() {
    return ExtractBits(this, 11628 /* m_nJoints */, 0, 0xF);
}

// 3B80
uint32_t rage::phArticulatedCollider::GetConstraint_4() {
    return ExtractBits(this, 11628 /* m_nJoints */, 4, 0xF);
}

// 3B90
uint32_t rage::phArticulatedCollider::GetConstraint_8() {
    return ExtractBits(this, 11628 /* m_nJoints */, 8, 0xF);
}

// 3BA0
uint32_t rage::phArticulatedCollider::GetConstraint_12() {
    return ExtractBits(this, 11628 /* m_nJoints */, 12, 0xF);
}

// 3BB0
uint32_t rage::phArticulatedCollider::GetConstraint_16() {
    return ExtractBits(this, 11628 /* m_nJoints */, 16, 0xF);
}

// 3BC0
uint32_t rage::phArticulatedCollider::GetConstraint_20() {
    return ExtractBits(this, 11628 /* m_nJoints */, 20, 0xF);
}

// 3BD0
uint32_t rage::phArticulatedCollider::GetConstraint_24() {
    return ExtractBits(this, 11628 /* m_nJoints */, 24, 0xF);
}

// 3BE0
uint32_t rage::phArticulatedCollider::GetConstraint_28() {
    return ExtractBits(this, 11628 /* m_nJoints */, 28, 0xF);
}

// 3BF0

// ── Getters from +0x2D7C (11644) — 1-bit and 3-bit flags ────────────────
uint32_t rage::phArticulatedCollider::GetFlag7C_0() {
    return ExtractBits(this, 11644 /* m_nCollisionFlags */, 0, 0x1);
}

// 3C00
uint32_t rage::phArticulatedCollider::GetFlag7C_1() {
    return ExtractBits(this, 11644 /* m_nCollisionFlags */, 1, 0x7);
}

// 3C10
uint32_t rage::phArticulatedCollider::GetFlag7C_4() {
    return ExtractBits(this, 11644 /* m_nCollisionFlags */, 4, 0x1);
}

// 3C20
uint32_t rage::phArticulatedCollider::GetFlag7C_5() {
    return ExtractBits(this, 11644 /* m_nCollisionFlags */, 5, 0x1);
}

// 3C30

// ── Getters from +0x2D80 (11648) — 1-bit active flags ───────────────────
uint32_t rage::phArticulatedCollider::GetActive_0() {
    return ExtractBits(this, 11648 /* m_nActiveState */, 0, 0x1);
}

// 3C40
uint32_t rage::phArticulatedCollider::GetActive_1() {
    return ExtractBits(this, 11648 /* m_nActiveState */, 1, 0x1);
}

// 3C50
uint32_t rage::phArticulatedCollider::GetActive_2() {
    return ExtractBits(this, 11648 /* m_nActiveState */, 2, 0x1);
}

// 3C60

// ── Indexed bitfield getters (20-28B, stride-24 array) ───────────────────

/**
 * Indexed accessors — compute this + index*24 + base_offset, load word,
 * extract bits. Used for per-bone/per-joint packed data.
 */
uint32_t rage::phArticulatedCollider::GetIndexedField(int index, int shift, int mask) {
    uint32_t word = *(uint32_t*)((char*)this + 1168 + index * 24);
    return (word >> shift) & mask;
}

// Per-element getters (representative subset — 12 functions follow this pattern)
uint32_t rage::phArticulatedCollider::GetBoneField_5B90(int index) {
    return GetIndexedField(index, 0, 0x7);
}

// 5B90
uint32_t rage::phArticulatedCollider::GetBoneField_5BE0(int index) {
    return GetIndexedField(index, 3, 0x7);
}

// 5BE0
uint32_t rage::phArticulatedCollider::GetBoneField_5C30(int index) {
    return GetIndexedField(index, 6, 0x7);
}

// 5C30
uint32_t rage::phArticulatedCollider::GetBoneField_5C88(int index) {
    return GetIndexedField(index, 9, 0x7);
}

// 5C88
uint32_t rage::phArticulatedCollider::GetBoneField_5CE0(int index) {
    return GetIndexedField(index, 12, 0xF);
}

// 5CE0
uint32_t rage::phArticulatedCollider::GetBoneField_5D38(int index) {
    return GetIndexedField(index, 16, 0xF);
}

// 5D38

// ── Dirty-flag setters (32B each) ────────────────────────────────────────

/**
 * phArticulatedCollider dirty-flag setters — store a value to a field,
 * then OR a specific bit into the 64-bit dirty mask at this+40 to mark
 * the change for physics sync.
 */
static inline void SetFieldAndDirty(void* obj, int offset, uint32_t value, uint64_t dirtyBit) {
    *(uint32_t*)((char*)obj + offset) = value;
    uint64_t* dirtyMask = (uint64_t*)((char*)obj + 40);
    *dirtyMask |= dirtyBit;
}

void rage::phArticulatedCollider::SetSolverParam_11636(uint32_t value) { // setter for field at 11636
    SetFieldAndDirty(this, 11636 /* m_nSolverFlags */, value, 1ULL << 50);
}

void rage::phArticulatedCollider::SetConstraint_11628(uint32_t value) {
    SetFieldAndDirty(this, 11628 /* m_nJoints */, value, 1ULL << 51);
}

void rage::phArticulatedCollider::SetFlags_11644(uint32_t value) {
    SetFieldAndDirty(this, 11644 /* m_nCollisionFlags */, value, 1ULL << 52);
}

void rage::phArticulatedCollider::SetActive_11648(uint32_t value) {
    SetFieldAndDirty(this, 11648 /* m_nActiveState */, value, 1ULL << 53);
}

// ── Multi-store setter ──────────────────────────────────────────────────

/**
 * phArticulatedCollider::SetFourConsecutive @ ~20B
 * Stores the same value to 4 consecutive uint32 fields at +12124..+12136.
 */
void rage::phArticulatedCollider::SetFourConsecutive(uint32_t value) { // 4D58
    this->m_vPositionX = value;                                        // +0x2F5C
    this->m_vPositionY = value;                                        // +0x2F60
    this->m_vPositionZ = value;                                        // +0x2F64
    this->m_vPositionW = value;                                        // +0x2F68
}

// ── Float getter with scaling ───────────────────────────────────────────

/**
 * phArticulatedCollider::GetScaledFloat @ 0x82164670 | size: 0x1C
 * Loads float at +11920, multiplies by a constant, returns result.
 */
float rage::phArticulatedCollider::GetScaledFloat() { // 4670
    float rawValue = *(float*)&this->m_vLinearVelX;   // +0x2E90
    static const float kScale = 57.29578f;            // 180/PI (radians to degrees)
    return rawValue * kScale;
}

// ── Indexed bool check ──────────────────────────────────────────────────

/**
 * phArticulatedCollider::IsElementActive @ ~32B
 * Returns true if byte at this[index+176] is non-zero.
 */
bool rage::phArticulatedCollider::IsElementActive(int index) { // E1B0
    return *(uint8_t*)((char*)this + index + 176) != 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider — Additional Packed Bitfield Accessors (50 functions)
//
// This batch covers the remaining small (<=64B) getter/setter pairs for
// packed bitfields in the phArticulatedCollider configuration words.
//
// Patterns found:
//   A) Simple getters (0xc):  load word, extract bits → ExtractBits()
//   B) Insert-field setters (0x28-0x30): read-modify-write bitfield, dirty bit
//   C) Store-and-dirty (0x20-0x28): store value/float, set dirty bit
//   D) Indexed getters (0x14): stride-24 array lookup + extract
//   E) Bool-from-negation (0x18-0x1c): extract, compare to zero
//
// Dirty bits live in two 64-bit masks:
//   this+40 (dirtyMask40) — for fields at offsets 11628-11656
//   this+48 (dirtyMask48) — for fields at offsets 11712-11840
// ─────────────────────────────────────────────────────────────────────────────

// Helper: insert value into bitfield, store back, set dirty bit at this+40
static inline void InsertBitsAndDirty40(void* obj, int offset, uint32_t value, int shift, uint32_t mask,
                                        uint64_t dirtyBit) {
    uint32_t word = *(uint32_t*)((char*)obj + offset);
    word = (word & ~(mask << shift)) | ((value & mask) << shift);
    *(uint32_t*)((char*)obj + offset) = word;
    *(uint64_t*)((char*)obj + 40) /* dirtyMask40 */ |= dirtyBit;
}

// Helper: insert value into bitfield, store back, set dirty bit at this+48
static inline void InsertBitsAndDirty48(void* obj, int offset, uint32_t value, int shift, uint32_t mask,
                                        uint64_t dirtyBit) {
    uint32_t word = *(uint32_t*)((char*)obj + offset);
    word = (word & ~(mask << shift)) | ((value & mask) << shift);
    *(uint32_t*)((char*)obj + offset) = word;
    *(uint64_t*)((char*)obj + 48) /* dirtyMask48 */ |= dirtyBit;
}

// Helper: store float to field, set dirty bit at this+48
static inline void StoreFloatAndDirty48(void* obj, int offset, float value, uint64_t dirtyBit) {
    *(float*)((char*)obj + offset) = value;
    *(uint64_t*)((char*)obj + 48) /* dirtyMask48 */ |= dirtyBit;
}

// Helper: store u32 to field, set dirty bit at this+40
static inline void StoreU32AndDirty40(void* obj, int offset, uint32_t value, uint64_t dirtyBit) {
    *(uint32_t*)((char*)obj + offset) = value;
    *(uint64_t*)((char*)obj + 40) /* dirtyMask40 */ |= dirtyBit;
}

// Helper: store u32 to field, set dirty bit at this+48
static inline void StoreU32AndDirty48(void* obj, int offset, uint32_t value, uint64_t dirtyBit) {
    *(uint32_t*)((char*)obj + offset) = value;
    *(uint64_t*)((char*)obj + 48) /* dirtyMask48 */ |= dirtyBit;
}

// Helper: store u8 to field, set dirty bit at this+40
static inline void StoreU8AndDirty40(void* obj, int offset, uint8_t value, uint64_t dirtyBit) {
    *(uint8_t*)((char*)obj + offset) = value;
    *(uint64_t*)((char*)obj + 40) /* dirtyMask40 */ |= dirtyBit;
}

// ── 1. Simple bitfield getter: +11660 bit 0 (0x1) ──────────── 4DC8 (0xc)
uint32_t rage::phArticulatedCollider::GetSolverFlag_18() {
    return ExtractBits(this, 11660, 0, 0x1);
}

// ── 2. Simple getter: +11704 bits 0-1 (0x3) ────────────────── 5138 (0xc)
uint32_t rage::phArticulatedCollider::GetLimitType_0() {
    return ExtractBits(this, 11704, 0, 0x3);
}

// ── 3. Simple getter: +11776 bit 0 (0x1) ───────────────────── 5170 (0xc)
uint32_t rage::phArticulatedCollider::GetDofFlag_0() {
    return ExtractBits(this, 11776, 0, 0x1);
}

// ── 4. Simple getter: +11656 bit 21 (0x1) ──────────────────── 51A8 (0xc)
// rlwinm r3,r11,11,31,31 → (word >> 21) & 1
uint32_t rage::phArticulatedCollider::GetSolverParam_21() {
    return ExtractBits(this, 11656 /* m_nJointUpdateFlags */, 21, 0x1);
}

// ── 5. Simple getter: +11644 bit 4 (0x1) ───────────────────── 5208 (0xc)
// rlwinm r3,r11,28,31,31 → (word >> 4) & 1
uint32_t rage::phArticulatedCollider::GetFlag7C_4b() {
    return ExtractBits(this, 11644 /* m_nCollisionFlags */, 4, 0x1);
}

// ── 6. Simple getter: +11648 bit 3 (0x1) ───────────────────── 5340 (0xc)
// rlwinm r3,r11,29,31,31 → (word >> 3) & 1
uint32_t rage::phArticulatedCollider::GetActive_3() {
    return ExtractBits(this, 11648 /* m_nActiveState */, 3, 0x1);
}

// ── 7. Simple getter: +11648 bit 2 (0x1) ───────────────────── 5378 (0xc)
// rlwinm r3,r11,30,31,31 → (word >> 2) & 1 (same field as GetActive_2 but separate symbol)
uint32_t rage::phArticulatedCollider::GetActive_2b() {
    return ExtractBits(this, 11648 /* m_nActiveState */, 2, 0x1);
}

// ── 8. Simple getter: +11648 bit 5 (0x1) ───────────────────── 53B0 (0xc)
// rlwinm r3,r11,27,31,31 → (word >> 5) & 1
uint32_t rage::phArticulatedCollider::GetActive_5() {
    return ExtractBits(this, 11648 /* m_nActiveState */, 5, 0x1);
}

// ── 9. Simple getter: +11452 bits 23-29 (0x7F) ─────────────── 5408 (0xc)
// rlwinm r3,r11,9,25,31 → (word >> 23) & 0x7F
uint32_t rage::phArticulatedCollider::GetCBCField_23() {
    return ExtractBits(this, 11452, 23, 0x7F);
}

// ── 10. Byte-indexed getter: this[index+12098] bit 1 ────────── 5598 (0x10)
// lbz + rlwinm r3,r11,31,31,31 → (byte >> 1) & 1
uint32_t rage::phArticulatedCollider::GetIndexedByteFlag_1(int index) {
    uint8_t byte = *(uint8_t*)((char*)this + index + 12098);
    return (byte >> 1) & 0x1;
}

// ── 11. Byte-indexed getter: this[index+12098] bit 0 ────────── 5728 (0x10)
// lbz + clrlwi r3,r11,31 → byte & 1
uint32_t rage::phArticulatedCollider::GetIndexedByteFlag_0(int index) {
    uint8_t byte = *(uint8_t*)((char*)this + index + 12098);
    return byte & 0x1;
}

// ── 12. Byte-indexed getter: this[index+12098] bit 2 ────────── 5818 (0x10)
// lbz + rlwinm r3,r11,30,31,31 → (byte >> 2) & 1
uint32_t rage::phArticulatedCollider::GetIndexedByteFlag_2(int index) {
    uint8_t byte = *(uint8_t*)((char*)this + index + 12098);
    return (byte >> 2) & 0x1;
}

// ── 13. Indexed field setter: +11452 insert 7-bit at bit 23 ── 53F8 (0x10)
// rlwimi r11,r4,23,2,8 → mask 0x3F800000 = 0x7F << 23
void rage::phArticulatedCollider::SetCBCField_23(uint32_t value) {
    uint32_t word = this->m_nActiveComponents; // +0x2CBC
    word = (word & ~(0x7FU << 23)) | ((value & 0x7F) << 23);
    this->m_nActiveComponents = word;
}

// ── 14. Read byte from +11644 ───────────────────────────────── 5240 (0x14)
// lbz + rlwimi (identity copy) + clrlwi → just returns byte at +11644
uint32_t rage::phArticulatedCollider::GetFlag7C_Byte() {
    return *(uint8_t*)&this->m_nCollisionFlags /* +0x2D7C */;
}

// ── 15. Indexed getter: stride-24 array at +1164, bits 23-24 ── 5778 (0x14)
// mulli r11,r4,24; add; lwz 1164; rlwinm r3,r11,9,30,31 → (word >> 23) & 0x3
uint32_t rage::phArticulatedCollider::GetBoneField_5778(int index) {
    uint32_t word = *(uint32_t*)((char*)this + 1164 + index * 24);
    return (word >> 23) & 0x3;
}

// ── 16. Indexed getter: stride-24 at +1172, bit 2 ──────────── 5D90 (0x14)
// lwz 1172; rlwinm r3,r11,30,31,31 → (word >> 2) & 1
uint32_t rage::phArticulatedCollider::GetBoneField_5D90(int index) {
    uint32_t word = *(uint32_t*)((char*)this + 1172 + index * 24);
    return (word >> 2) & 0x1;
}

// ── 17. Indexed negation check: stride-24 at +1156 ─────────── 5DF0 (0x18)
// lwz 1156; not; rlwinm 21,31,31 → (~word >> 11) & 1
uint32_t rage::phArticulatedCollider::GetBoneFieldNeg_5DF0(int index) {
    uint32_t word = *(uint32_t*)((char*)this + 1156 + index * 24);
    return (~word >> 11) & 0x1;
}

// ── 18. Indexed bool: stride-24 at +1172, nonzero low 2 bits ── 5B38 (0x1c)
// lwz 1172; clrlwi 30 → bits 0-1; subfic+subfe → (val != 0) ? -1 : 0
// The subfic/subfe idiom computes -(val != 0), i.e. 0xFFFFFFFF if nonzero
bool rage::phArticulatedCollider::IsBoneFieldNonZero(int index) {
    uint32_t word = *(uint32_t*)((char*)this + 1172 + index * 24);
    return (word & 0x3) != 0;
}

// ── 19. Store float + dirty40 at +11712 ─────────────────────── 50B8 (0x20)
// stfs f0,11712(r3); ld/oris/std at this+40; oris r10,r10,4 → 1<<18
void rage::phArticulatedCollider::SetLimitFloat_11712(float value) {
    *(float*)&this->m_nContactCount = value; // +0x2DC0
    *(uint64_t*)((char*)this + 40) |= (1ULL << 18);
}

// ── 20. Store float + dirty40 at +11708 ─────────────────────── 50E8 (0x20)
// stfs f0,11708(r3); ld/oris/std at this+40; oris r10,r10,8 → 1<<19
void rage::phArticulatedCollider::SetLimitFloat_11708(float value) {
    *(float*)&this->m_pContactList = value; // +0x2DBC
    *(uint64_t*)((char*)this + 40) |= (1ULL << 19);
}

// ── 21. Insert 2 bits at +11704 bit 0 + dirty40 ────────────── 5118 (0x20)
// rlwimi r10,r4,0,30,31 → mask 0x3; oris r10,r10,16 → 0x100000 = 1<<20
void rage::phArticulatedCollider::SetLimitType_0(uint32_t value) {
    InsertBitsAndDirty40(this, 11704, value, 0, 0x3, 1ULL << 20);
}

// ── 22. Store u32 + dirty40 at +11544 ───────────────────────── 51B8 (0x20)
// stw r4,11544(r3); rldicr r12,r12,60 → 1ULL<<60
void rage::phArticulatedCollider::SetField_11544(uint32_t value) {
    StoreU32AndDirty40(this, 11544, value, 1ULL << 60);
}

// ── 23. Store byte + dirty40 at +11650 ──────────────────────── 53C0 (0x20)
// stb r4,11650(r3); rldicr r12,r12,34 → 1ULL<<34
void rage::phArticulatedCollider::SetActiveByte_11650(uint8_t value) {
    StoreU8AndDirty40(this, 11650, value, 1ULL << 34);
}

// ── 24. Store u16 + dirty48 at +11840 ───────────────────────── 4770 (0x24)
// clrlwi r10,r4,16; stw r10,11840(r3); rldicr r12,r12,45 → 1ULL<<45
void rage::phArticulatedCollider::SetDofU16_11840(uint32_t value) {
    StoreU32AndDirty48(this, 11840, value & 0xFFFF, 1ULL << 45);
}

// ── 25. Insert 1 bit at +11636 bit 2 + dirty40 ─────────────── 4170 (0x28)
// rlwimi r10,r4,2,29,29 → (value & 1) << 2; rldicr 37 → 1ULL<<37
void rage::phArticulatedCollider::SetRotAxis_2(uint32_t value) {
    InsertBitsAndDirty40(this, 11636 /* m_nSolverFlags */, value, 2, 0x1, 1ULL << 37);
}

// ── 26. Insert 3 bits at +11636 bits 8-10 + dirty40 ────────── 4288 (0x28)
// rlwimi r10,r4,8,21,23 → (value & 7) << 8; rldicr 37 → 1ULL<<37
void rage::phArticulatedCollider::SetRotAxis_8(uint32_t value) {
    InsertBitsAndDirty40(this, 11636 /* m_nSolverFlags */, value, 8, 0x7, 1ULL << 37);
}

// ── 27. Insert 3 bits at +11636 bits 14-16 + dirty40 ───────── 4350 (0x28)
// rlwimi r10,r4,14,15,17 → (value & 7) << 14; rldicr 37
void rage::phArticulatedCollider::SetRotAxis_14(uint32_t value) {
    InsertBitsAndDirty40(this, 11636 /* m_nSolverFlags */, value, 14, 0x7, 1ULL << 37);
}

// ── 28. Insert 3 bits at +11636 bits 20-22 + dirty40 ───────── 4388 (0x28)
// rlwimi r10,r4,20,9,11 → (value & 7) << 20; rldicr 37
void rage::phArticulatedCollider::SetRotAxis_20(uint32_t value) {
    InsertBitsAndDirty40(this, 11636 /* m_nSolverFlags */, value, 20, 0x7, 1ULL << 37);
}

// ── 29. Insert 3 bits at +11636 bits 26-28 + dirty40 ───────── 4450 (0x28)
// rlwimi r10,r4,26,3,5 → (value & 7) << 26; rldicr 37
void rage::phArticulatedCollider::SetRotAxis_26(uint32_t value) {
    InsertBitsAndDirty40(this, 11636 /* m_nSolverFlags */, value, 26, 0x7, 1ULL << 37);
}

// ── 30. Insert 1 bit at +11656 bit 15 + dirty40 ────────────── 4738 (0x28)
// rlwimi r10,r4,15,16,16 → (value & 1) << 15; rldicr 32 → 1ULL<<32
void rage::phArticulatedCollider::SetSolverParam_15(uint32_t value) {
    InsertBitsAndDirty40(this, 11656 /* m_nJointUpdateFlags */, value, 15, 0x1, 1ULL << 32);
}

// ── 31. Insert 4 bits at +11628 bits 28-31 + dirty40 ───────── 4B18 (0x28)
// rlwimi r10,r4,28,0,3 → (value & 0xF) << 28; rldicr 39 → 1ULL<<39
void rage::phArticulatedCollider::SetConstraint_28b(uint32_t value) {
    InsertBitsAndDirty40(this, 11628 /* m_nJoints */, value, 28, 0xF, 1ULL << 39);
}

// ── 32. Insert 4 bits at +11632 bits 28-31 + dirty40 ───────── 4C90 (0x28)
// rlwimi r10,r4,28,0,3 → (value & 0xF) << 28; rldicr 39
void rage::phArticulatedCollider::SetJointParam_28(uint32_t value) {
    InsertBitsAndDirty40(this, 11632, value, 28, 0xF, 1ULL << 39);
}

// ── 33. Insert 1 bit at +11776 bit 0 + dirty48 ─────────────── 5148 (0x28)
// rlwimi r10,r4,0,31,31 → (value & 1); rldicr 61 → 1ULL<<61
void rage::phArticulatedCollider::SetDofFlag_0(uint32_t value) {
    InsertBitsAndDirty48(this, 11776 /* m_nDofFlag */, value, 0, 0x1, 1ULL << 61);
}

// ── 34. Insert 1 bit at +11656 bit 21 + dirty40 ────────────── 5180 (0x28)
// rlwimi r10,r4,21,10,10 → (value & 1) << 21; rldicr 32
void rage::phArticulatedCollider::SetSolverParam_21(uint32_t value) {
    InsertBitsAndDirty40(this, 11656 /* m_nJointUpdateFlags */, value, 21, 0x1, 1ULL << 32);
}

// ── 35. Insert 1 bit at +11644 bit 4 + dirty40 ─────────────── 51E0 (0x28)
// rlwimi r10,r4,4,27,27 → (value & 1) << 4; rldicr 35 → 1ULL<<35
void rage::phArticulatedCollider::SetFlag7C_4b(uint32_t value) {
    InsertBitsAndDirty40(this, 11644 /* m_nCollisionFlags */, value, 4, 0x1, 1ULL << 35);
}

// ── 36. Insert 8 bits at +11644 bits 24-31 + dirty40 ───────── 5218 (0x28)
// rlwimi r10,r4,24,0,7 → (value & 0xFF) << 24; rldicr 35
void rage::phArticulatedCollider::SetFlag7C_24(uint32_t value) {
    InsertBitsAndDirty40(this, 11644 /* m_nCollisionFlags */, value, 24, 0xFF, 1ULL << 35);
}

// ── 37. Store float + dirty48 at +11788 ─────────────────────── 5258 (0x28)
// stfs f0,11788(r3); rldicr r12,r12,58 → 1ULL<<58
void rage::phArticulatedCollider::SetRangeFloat_11788(float value) {
    StoreFloatAndDirty48(this, 11788, value, 1ULL << 58);
}

// ── 38. Store float + dirty48 at +11780 ─────────────────────── 5288 (0x28)
// stfs f0,11780(r3); rldicr r12,r12,60 → 1ULL<<60
void rage::phArticulatedCollider::SetRangeFloat_11780(float value) {
    StoreFloatAndDirty48(this, 11780, value, 1ULL << 60);
}

// ── 39. Store float + dirty48 at +11792 ─────────────────────── 52B8 (0x28)
// stfs f0,11792(r3); rldicr r12,r12,57 → 1ULL<<57
void rage::phArticulatedCollider::SetRangeFloat_11792(float value) {
    StoreFloatAndDirty48(this, 11792, value, 1ULL << 57);
}

// ── 40. Store float + dirty48 at +11784 ─────────────────────── 52E8 (0x28)
// stfs f0,11784(r3); rldicr r12,r12,59 → 1ULL<<59
void rage::phArticulatedCollider::SetRangeFloat_11784(float value) {
    StoreFloatAndDirty48(this, 11784, value, 1ULL << 59);
}

// ── 41. Insert 1 bit at +11648 bit 3 + dirty40 ─────────────── 5318 (0x28)
// rlwimi r10,r4,3,28,28 → (value & 1) << 3; rldicr 34 → 1ULL<<34
void rage::phArticulatedCollider::SetActive_3(uint32_t value) {
    InsertBitsAndDirty40(this, 11648 /* m_nActiveState */, value, 3, 0x1, 1ULL << 34);
}

// ── 42. Insert 1 bit at +11648 bit 2 + dirty40 ─────────────── 5350 (0x28)
// rlwimi r10,r4,2,29,29 → (value & 1) << 2; rldicr 34
void rage::phArticulatedCollider::SetActive_2b(uint32_t value) {
    InsertBitsAndDirty40(this, 11648 /* m_nActiveState */, value, 2, 0x1, 1ULL << 34);
}

// ── 43. Insert 1 bit at +11648 bit 5 + dirty40 ─────────────── 5388 (0x28)
// rlwimi r10,r4,5,26,26 → (value & 1) << 5; rldicr 34
void rage::phArticulatedCollider::SetActive_5(uint32_t value) {
    InsertBitsAndDirty40(this, 11648 /* m_nActiveState */, value, 5, 0x1, 1ULL << 34);
}

// ── 44. Insert 6-bit low + dirty40 at +11652 ───────────────── 4578 (0x2c)
// rlwinm r10,r10,0,0,25 → clear low 6 bits; or r10,r10,r4; rldicr 33 → 1ULL<<33
void rage::phArticulatedCollider::SetMiscField_11652(uint32_t value) {
    uint32_t word = this->m_nConstraintFlags; // +0x2D84
    word = (word & 0xFFFFFFC0) | (value & 0x3F);
    this->m_nConstraintFlags = word;
    *(uint64_t*)((char*)this + 40) |= (1ULL << 33); // +0x28 dirty mask (overlaps m_pConstraints+pad)
}

// ── 45. Insert 4 bits at +11628 bit 0 + dirty40 ────────────── 49C8 (0x2c)
// rlwinm r10,r10,0,0,27 → clear low 4 bits; or r10,r10,r4; rldicr 39
void rage::phArticulatedCollider::SetConstraint_0b(uint32_t value) {
    uint32_t word = *(uint32_t*)&this->m_nJoints /* +0x2D6C */;
    word = (word & 0xFFFFFFF0) | (value & 0xF);
    *(uint32_t*)&this->m_nJoints /* +0x2D6C */ = word;
    *(uint64_t*)((char*)this + 40) |= (1ULL << 39);
}

// ── 46. Insert 4 bits at +11632 bit 0 + dirty40 ────────────── 4B40 (0x2c)
// rlwinm r10,r10,0,0,27 → clear low 4 bits; or; rldicr 39
void rage::phArticulatedCollider::SetJointParam_0(uint32_t value) {
    uint32_t word = *(uint32_t*)&this->m_nActiveJointCount /* +0x2D70 */;
    word = (word & 0xFFFFFFF0) | (value & 0xF);
    *(uint32_t*)&this->m_nActiveJointCount /* +0x2D70 */ = word;
    *(uint64_t*)((char*)this + 40) |= (1ULL << 39);
}

// ── 47. vfn_57 @ 0x822508E0 | size: 0x30 ───────────────────────────────────
// Computes interpolated joint limit: result = arr492[idx]*k1 + arr500[idx]*k2
// where k1 and k2 are float constants from .rodata.
float rage::phArticulatedCollider::GetInterpolatedLimit(int index) { // vfn_57
    float* arr500 = (float*)(uintptr_t)this->m_pJointDampingArray;   // +0x1F4
    float* arr492 = (float*)(uintptr_t)this->m_pJointInertiaArray;   // +0x1EC
    static const float kBlendA = 0.01745329f;                        // PI/180 (degrees to radians)
    static const float kBlendB = 57.29578f;                          // 180/PI (radians to degrees)
    float valA = arr500[index];
    float valB = arr492[index];
    return valB * kBlendA + valA * kBlendB;
}

// ── 48. Insert 4 bits at +11628 bits 4-7 + dirty40 ─────────── 49F8 (0x30)
// clear bits 4-7, insert value<<4; rldicr 39
void rage::phArticulatedCollider::SetConstraint_4b(uint32_t value) {
    InsertBitsAndDirty40(this, 11628 /* m_nJoints */, value, 4, 0xF, 1ULL << 39);
}

// ── 49. Insert 4 bits at +11628 bits 8-11 + dirty40 ────────── 4A28 (0x30)
void rage::phArticulatedCollider::SetConstraint_8b(uint32_t value) {
    InsertBitsAndDirty40(this, 11628 /* m_nJoints */, value, 8, 0xF, 1ULL << 39);
}

// ── 50. Insert 4 bits at +11628 bits 12-15 + dirty40 ───────── 4A58 (0x30)
void rage::phArticulatedCollider::SetConstraint_12b(uint32_t value) {
    InsertBitsAndDirty40(this, 11628 /* m_nJoints */, value, 12, 0xF, 1ULL << 39);
}

} // namespace rage

// Joint index lookup

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ClearJointForces (vfn_3) @ 0x8224E1D0 | size: 0x74
//
// Zeros out the force and torque accumulation vectors for every joint in
// the articulated chain. Each joint has four 16-byte vectors cleared:
//   +272  linear force accumulator
//   +288  angular torque accumulator
//   +304  external force accumulator
//   +320  external torque accumulator
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ClearJointForces() {
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    int32_t numJoints = *(int32_t*)((uint8_t*)jointArray + 4);

    if (numJoints <= 0)
        return;

    uint32_t** jointPtrs = (uint32_t**)((uint8_t*)jointArray + 40);

    for (int32_t i = 0; i < numJoints; i++) {
        uint8_t* joint = (uint8_t*)jointPtrs[i];

        // Zero 4 consecutive 16-byte vectors at +272, +288, +304, +320
        memset(joint + 272, 0, 16);
        memset(joint + 288, 0, 16);
        memset(joint + 304, 0, 16);
        memset(joint + 320, 0, 16);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DispatchConstraintSolver (vfn_37) @ 0x8224EFC8
// size: 0x18
//
// Vtable trampoline: loads the base collider vtable and dispatches to slot 38
// (ApplyConstraints). Shifts params so r4<-r5, r5<-r6 before the tail call.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DispatchConstraintSolver(void* param1, void* param2) {
    // Load vtable from base object, call slot 38 (offset 152)
    // This is a direct tail-call trampoline to the parent ApplyConstraints
    void** vtable = *(void***)this;
    typedef void (*ApplyConstraintsFn)(phArticulatedCollider*, void*, void*);
    ApplyConstraintsFn fn = (ApplyConstraintsFn)vtable[38];
    fn(this, param1, param2);
}

// Adds a force vector to a specific joint's force accumulator. The joint
// index is computed from GetJointIndex (E668), the result + 10 is used
// as a dword index into the joint array, then the force vector is added
// to the joint's force accumulator at offset +384.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateJointForce(int jointParam, const float* forceVec) {
    // Look up the joint index via E668 helper
    int32_t jointIndex = phArticulatedCollider_E668_GetJointIndex((void*)this, jointParam);

    // Load joint pointer from jointArray[(jointIndex + 10)]
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    uint8_t* jointPtr = (uint8_t*)(((uint32_t*)jointArray)[jointIndex + 10]);

    // Add force vector to the joint's force accumulator at +384
    float* accumulator = (float*)(jointPtr + 384);
    accumulator[0] += forceVec[0];
    accumulator[1] += forceVec[1];
    accumulator[2] += forceVec[2];
    accumulator[3] += forceVec[3];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::PostIntegrate (vfn_6) @ 0x8224EA28 | size: 0x48
//
// Called after physics integration to update the articulated collider state.
// Dispatches to four subroutines in sequence:
//   1. Update capsule bounds from joint positions
//   2. Post-integrate joint transforms
//   3. Update articulated collider internal state (F0E0)
//   4. Reset joint integration state
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::PostIntegrate() {
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)

    // Step 1: Update capsule bounds from current joint positions
    ph_IntegrateJointPositions(jointArray);

    // Step 2: Post-integrate joint transforms
    phArticulatedCollider_8450(jointArray);

    // Step 3: Update internal articulated state
    phArticulatedCollider_F0E0((void*)this);

    // Step 4: Reset joint integration accumulators
    jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // reload after potential modification
    phArticulatedCollider_5D58(jointArray);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::Reset (vfn_1) @ 0x8224E6D8 | size: 0x48
//
// Resets the articulated collider to its initial state. Calls the base
// phCollider::Reset, zeros out status fields, then resets the joint chain
// and integration state.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::Reset() {
    // Call base class reset
    phCollider_vfn_1((void*)this);

    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)

    // Clear status fields
    m_pPhysicsData = 0; // +472 (0x1D8) — joint state pointer
    m_bJointsDirty = 0; // +468 (0x1D4) — dirty flag (byte)

    // Reset joint chain state
    phArticulatedCollider_ResetJointChain(jointArray);

    // Reset joint integration accumulators
    jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // reload
    phArticulatedCollider_5D58(jointArray);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ClearForces (vfn_2) @ 0x8224E720 | size: 0x80
//
// Clears all force/velocity accumulation vectors and dispatches to the
// Update virtual method to recompute joint state. Zeros four 16-byte
// vectors at offsets +224, +240, +256, +272, then calls vfn_4 (Update)
// and resets joint force accumulators.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ClearForces() {
    // Zero the linear velocity vector (+256)
    memset((uint8_t*)this + 256, 0, 16);

    // Zero the angular velocity vector (+272)
    memset((uint8_t*)this + 272, 0, 16);

    // Zero the accumulated force vector (+224)
    memset((uint8_t*)this + 224, 0, 16);

    // Zero the accumulated torque vector (+240)
    memset((uint8_t*)this + 240, 0, 16);

    // Call Update (vfn_4) to recompute joint state from cleared forces
    this->Update();

    // Reset per-joint force accumulators
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    phArticulatedCollider_ResetForceAccumulators(jointArray);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::UpdateChildJoints (vfn_9) @ 0x8224EBC8 | size: 0x8C
//
// Iterates through child joints (indices 1..N-1) and calls their PreStep
// virtual method (vtable slot 18) on each joint that has a valid constraint
// pointer (field_0x14 != 0).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::UpdateChildJoints() {
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    int32_t numJoints = *(int32_t*)((uint8_t*)jointArray + 4);
    int32_t count = numJoints - 1;

    if (count <= 0)
        return;

    // Joint pointers start at offset +168 in the joint array
    uint32_t** jointPtrs = (uint32_t**)((uint8_t*)jointArray + 168);

    for (int32_t i = 0; i < count; i++) {
        void* joint = (void*)jointPtrs[i];

        // Check if joint has a valid constraint (field +20 != 0)
        uint32_t constraint = *(uint32_t*)((uint8_t*)joint + 20);
        bool hasConstraint = (constraint != 0);

        if (hasConstraint) {
            // Call vtable slot 18 (PreStep) on the joint
            void** jointVtable = *(void***)joint;
            typedef void (*PreStepFn)(void*);
            PreStepFn preStep = (PreStepFn)jointVtable[18];
            preStep(joint);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ApplyScaledForce (vfn_27) @ 0x8224FD58 | size: 0x4C
//
// Builds a force vector where Y = mass * scaleFactor (f1 parameter),
// X and Z = 0, then dispatches to vtable slot 32 to apply it.
// Used for gravity-like forces scaled by the collider's mass.
//
// @param scaleFactor - Scale multiplier applied to the collider's mass
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ApplyScaledForce(float scaleFactor) {
    float mass = *(float*)((uint8_t*)this + 100); // +100 (0x64)

    // Build force vector: {0, mass * scaleFactor, 0, 0}
    float forceVec[4];
    forceVec[0] = 0.0f;
    forceVec[1] = mass * scaleFactor;
    forceVec[2] = 0.0f;

    // Dispatch to vtable slot 32 to apply the force
    void** vtable = *(void***)this;
    typedef void (*ApplyForceFn)(phArticulatedCollider*, const float*);
    ApplyForceFn applyForce = (ApplyForceFn)vtable[32];
    applyForce(this, forceVec);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::SetVelocityAndSync (vfn_41) @ 0x8224F8C8
// size: 0x44
//
// Stores the given velocity vector to the linear velocity field (+256),
// calls the base collider position update, then syncs joint velocities
// from the updated collider state.
//
// @param velocityVec - Pointer to a 16-byte velocity vector
void rage::phArticulatedCollider::SetVelocityAndSync(const float* velocityVec) {
    // Store velocity vector at offset +256
    memcpy((uint8_t*)this + 256, velocityVec, 16);

    // Update collider position from new velocity (base class)
    phCollider_CDF0_p39((void*)this);

    // Sync joint velocities from the updated state
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    float* forceVec = (float*)((uint8_t*)this + 224);           // +224
    phArticulatedCollider_8A30(jointArray, forceVec);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::SyncAfterBaseUpdate (vfn_42) @ 0x8224F910
// size: 0x38
//
// Calls the base phCollider::vfn_42, then syncs joint torques from the
// collider's torque vector at +240.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::SyncAfterBaseUpdate() {
    // Call base class vfn_42
    phCollider_vfn_42((void*)this);

    // Sync joint torques from the collider's angular state
    uint32_t* jointArray = (uint32_t*)(uintptr_t)m_pJointArray; // +464 (0x1D0)
    float* torqueVec = (float*)((uint8_t*)this + 240);          // +240
    phArticulatedCollider_8B10(jointArray, torqueVec);
}

// ---------------------------------------------------------------------------
// phArticulatedCollider::Shutdown (vfn_1) @ 0x8224E6D8 | size: 0x48
//
// Overrides phCollider::Shutdown (scalar destructor slot). Calls the base
// class shutdown, then zeros the joint processing state (m_pPhysicsData
// at +472 and m_bJointsDirty flag at +468), and performs two-phase joint
// data cleanup via phArticulatedCollider_ResetJointChain and _5D58.
// ---------------------------------------------------------------------------
void rage::phArticulatedCollider::Shutdown() {
    phCollider_vfn_1((void*)this);

    m_pPhysicsData = 0; // +472
    m_bJointsDirty = 0; // +468 (byte)

    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464
    phArticulatedCollider_ResetJointChain(jointData);

    jointData = (void*)(uintptr_t)m_pJointArray; // reload +464
    phArticulatedCollider_5D58(jointData);
}

// ---------------------------------------------------------------------------
// phArticulatedCollider::ApplyScaledMatrixRowX (vfn_28) @ 0x8224FDA8 | size: 0x94
//
// Extracts the X-axis row from the 4x4 transform matrix at offset +144
// within the root joint data (joint[0] at +40 in the joint data block).
// Uses vmrghw to interleave high words from matrix rows 0..3 to form
// the X-components, then scales the result by the float at matrix +128
// multiplied by the input scale, and calls vtable slot 33 (ApplyForce).
// ---------------------------------------------------------------------------
void rage::phArticulatedCollider::ApplyScaledMatrixRowX(float scale) {
    void** vtbl = *(void***)this;
    uint32_t* jointDataBase = (uint32_t*)(uintptr_t)m_pJointArray; // +464

    // Get root joint's transform matrix base at +144
    uint32_t* rootJoint = (uint32_t*)(uintptr_t)*(uint32_t*)((char*)jointDataBase + 40);
    float* matrixBase = (float*)((char*)rootJoint + 144);

    // Extract X-axis row using high-word interleave of matrix columns
    // Rows at +0, +16, +32, +48 of the 4x4 matrix
    float axisVec[4];
    axisVec[0] = matrixBase[0];  // row0.x
    axisVec[1] = matrixBase[4];  // row1.x
    axisVec[2] = matrixBase[8];  // row2.x
    axisVec[3] = matrixBase[12]; // row3.x

    // Scale by mass float at matrix +128 (offset -16 from matrix = rootJoint+128)
    float massScale = *(float*)((char*)rootJoint + 128);
    float combinedScale = massScale * scale;

    axisVec[0] *= combinedScale;
    axisVec[1] *= combinedScale;
    axisVec[2] *= combinedScale;
    axisVec[3] *= combinedScale;

    // Call vtable slot 33 (ApplyForce)
    typedef void (*ApplyForceFunc)(void*, float*);
    ApplyForceFunc fn = (ApplyForceFunc)vtbl[33];
    fn(this, axisVec);
}

// ---------------------------------------------------------------------------
// phArticulatedCollider::ApplyScaledMatrixRowY (vfn_29) @ 0x8224FE40 | size: 0x94
//
// Same pattern as ApplyScaledMatrixRowX but extracts the Y-axis row using
// vmrglw (low-word interleave). Scales by the float at rootJoint +136
// multiplied by the input scale, and calls vtable slot 33.
// ---------------------------------------------------------------------------
void rage::phArticulatedCollider::ApplyScaledMatrixRowY(float scale) {
    void** vtbl = *(void***)this;
    uint32_t* jointDataBase = (uint32_t*)(uintptr_t)m_pJointArray; // +464

    uint32_t* rootJoint = (uint32_t*)(uintptr_t)*(uint32_t*)((char*)jointDataBase + 40);
    float* matrixBase = (float*)((char*)rootJoint + 144);

    // Extract Y-axis row using low-word interleave of matrix columns
    float axisVec[4];
    axisVec[0] = matrixBase[1];  // row0.y
    axisVec[1] = matrixBase[5];  // row1.y
    axisVec[2] = matrixBase[9];  // row2.y
    axisVec[3] = matrixBase[13]; // row3.y

    // Scale by float at rootJoint +136
    float massScale = *(float*)((char*)rootJoint + 136);
    float combinedScale = massScale * scale;

    axisVec[0] *= combinedScale;
    axisVec[1] *= combinedScale;
    axisVec[2] *= combinedScale;
    axisVec[3] *= combinedScale;

    typedef void (*ApplyForceFunc)(void*, float*);
    ApplyForceFunc fn = (ApplyForceFunc)vtbl[33];
    fn(this, axisVec);
}

// ---------------------------------------------------------------------------
// phArticulatedCollider::ApplyScaledMatrixRowZ (vfn_30) @ 0x8224FED8 | size: 0x94
//
// Same pattern as the X/Y variants but extracts the Z-axis row. Uses a
// combination of vmrghw and vmrglw to pick out the third component from
// each matrix row. Scales by the float at rootJoint +132 multiplied by
// the input scale, and calls vtable slot 33.
// ---------------------------------------------------------------------------
void rage::phArticulatedCollider::ApplyScaledMatrixRowZ(float scale) {
    void** vtbl = *(void***)this;
    uint32_t* jointDataBase = (uint32_t*)(uintptr_t)m_pJointArray; // +464

    uint32_t* rootJoint = (uint32_t*)(uintptr_t)*(uint32_t*)((char*)jointDataBase + 40);
    float* matrixBase = (float*)((char*)rootJoint + 144);

    // Extract Z-axis row from matrix columns
    float axisVec[4];
    axisVec[0] = matrixBase[2];  // row0.z
    axisVec[1] = matrixBase[6];  // row1.z
    axisVec[2] = matrixBase[10]; // row2.z
    axisVec[3] = matrixBase[14]; // row3.z

    // Scale by float at rootJoint +132
    float massScale = *(float*)((char*)rootJoint + 132);
    float combinedScale = massScale * scale;

    axisVec[0] *= combinedScale;
    axisVec[1] *= combinedScale;
    axisVec[2] *= combinedScale;
    axisVec[3] *= combinedScale;

    typedef void (*ApplyForceFunc)(void*, float*);
    ApplyForceFunc fn = (ApplyForceFunc)vtbl[33];
    fn(this, axisVec);
}

// ---------------------------------------------------------------------------
// phArticulatedCollider::SetupJointConstraints (vfn_47) @ 0x82250528 | size: 0x50
//
// Initializes the joint constraint system. Sets m_bJointsDirty
// to 1, loads five parameter pointers (m_pJointTypeArray, m_pJointConfigArray,
// m_pJointInertiaArray, m_pJointDampingArray, m_pJointMassArray), and
// dispatches to phArticulatedCollider_CreateJointConstraints for constraint setup.
// Stores the returned constraint handle in m_pPhysicsData.
// ---------------------------------------------------------------------------
void rage::phArticulatedCollider::SetupJointConstraints() {
    m_bJointsDirty = 1; // +468 (byte flag)

    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464
    uint32_t boneMap = m_pJointTypeArray;              // +0x1DC
    uint32_t constraintMap = m_pJointConfigArray;      // +0x1E4
    uint32_t jointParamA = m_pJointInertiaArray;       // +0x1EC
    uint32_t jointParamB = m_pJointDampingArray;       // +0x1F4
    uint32_t jointParamC = m_pJointMassArray;          // +0x1FC

    uint32_t result = (uint32_t)(uintptr_t)phArticulatedCollider_CreateJointConstraints(
        jointData, boneMap, constraintMap, jointParamA, jointParamB, jointParamC);

    m_pPhysicsData = result; // +472
}

// ---------------------------------------------------------------------------
// phArticulatedCollider::DispatchJointUpdate (vfn_17) @ 0x822505B0 | size: 0x34
//
// Looks up a joint by index through two indirection tables (bone map at +484,
// link map at +476), resolves the joint object from the joint data array at
// +464, and tail-calls vtable slot 1 on the resolved joint object.
//
// Index resolution: boneMap[index] -> linkIndex, linkMap[index] -> nodeIndex,
//   then jointData[(nodeIndex + 42) * 4] -> joint object -> vtable[1](joint, boneMapEntry)
// ---------------------------------------------------------------------------
void rage::phArticulatedCollider::DispatchJointUpdate(int index) {
    uint32_t* boneMap = (uint32_t*)(uintptr_t)m_pJointConfigArray; // +0x1E4
    uint32_t* linkMap = (uint32_t*)(uintptr_t)m_pJointTypeArray;   // +0x1DC
    uint32_t* jointDataBase = (uint32_t*)(uintptr_t)m_pJointArray; // +0x1D0

    uint32_t boneEntry = linkMap[index];
    uint32_t nodeIndex = boneEntry + 42;
    uint32_t constraintEntry = boneMap[index];

    void* jointObj = (void*)(uintptr_t)jointDataBase[nodeIndex];

    // Tail-call vtable slot 1 on the joint object
    void** vtbl = *(void***)jointObj;
    typedef void (*JointUpdateFunc)(void*, uint32_t);
    JointUpdateFunc fn = (JointUpdateFunc)vtbl[1];
    fn(jointObj, constraintEntry);
}

void rage::phArticulatedCollider::DispatchJointSolve(int index) {
    uint32_t* linkMap = (uint32_t*)(uintptr_t)m_pJointTypeArray;   // +0x1DC
    uint32_t* jointDataBase = (uint32_t*)(uintptr_t)m_pJointArray; // +0x1D0
    uint32_t* boneMap = (uint32_t*)(uintptr_t)m_pJointConfigArray; // +0x1E4

    uint32_t nodeIndex = linkMap[index] + 42;
    uint32_t constraintEntry = boneMap[index];

    void* jointObj = (void*)(uintptr_t)jointDataBase[nodeIndex];

    // Tail-call vtable slot 6 on the joint object
    void** vtbl = *(void***)jointObj;
    typedef void (*JointSolveFunc)(void*, uint32_t);
    JointSolveFunc fn = (JointSolveFunc)vtbl[6];
    fn(jointObj, constraintEntry);
}

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::CopyJointTransformMatrix (vfn_13) @ 0x822500E8 | size: 0x88
//
// Copies the 4x4 transform matrix (64 bytes at offset +720) from the joint
// body identified by boneIndex into the caller-supplied output buffer.
// Uses GetJointLinkIndex (E668) to resolve the bone to a body pointer.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::CopyJointTransformMatrix(float* outMatrix, int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    uint32_t bodyPtr = *(uint32_t*)((char*)jointData + (linkIndex + 10) * 4);

    // Copy 4 row vectors (64 bytes) from body + 720
    float* srcMatrix = (float*)(bodyPtr + 720);
    float* dst0 = outMatrix;
    float* dst1 = outMatrix + 4;
    float* dst2 = outMatrix + 8;
    float* dst3 = outMatrix + 12;

    dst0[0] = srcMatrix[0];
    dst0[1] = srcMatrix[1];
    dst0[2] = srcMatrix[2];
    dst0[3] = srcMatrix[3];
    dst1[0] = srcMatrix[4];
    dst1[1] = srcMatrix[5];
    dst1[2] = srcMatrix[6];
    dst1[3] = srcMatrix[7];
    dst2[0] = srcMatrix[8];
    dst2[1] = srcMatrix[9];
    dst2[2] = srcMatrix[10];
    dst2[3] = srcMatrix[11];
    dst3[0] = srcMatrix[12];
    dst3[1] = srcMatrix[13];
    dst3[2] = srcMatrix[14];
    dst3[3] = srcMatrix[15];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::CopyJointVelocityMatrix (vfn_14) @ 0x82250170 | size: 0x88
//
// Same as CopyJointTransformMatrix but copies from offset +784 in the joint
// body, which stores the velocity/angular velocity matrix.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::CopyJointVelocityMatrix(float* outMatrix, int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    uint32_t bodyPtr = *(uint32_t*)((char*)jointData + (linkIndex + 10) * 4);

    float* srcMatrix = (float*)(bodyPtr + 784);
    float* dst0 = outMatrix;
    float* dst1 = outMatrix + 4;
    float* dst2 = outMatrix + 8;
    float* dst3 = outMatrix + 12;

    dst0[0] = srcMatrix[0];
    dst0[1] = srcMatrix[1];
    dst0[2] = srcMatrix[2];
    dst0[3] = srcMatrix[3];
    dst1[0] = srcMatrix[4];
    dst1[1] = srcMatrix[5];
    dst1[2] = srcMatrix[6];
    dst1[3] = srcMatrix[7];
    dst2[0] = srcMatrix[8];
    dst2[1] = srcMatrix[9];
    dst2[2] = srcMatrix[10];
    dst2[3] = srcMatrix[11];
    dst3[0] = srcMatrix[12];
    dst3[1] = srcMatrix[13];
    dst3[2] = srcMatrix[14];
    dst3[3] = srcMatrix[15];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ApplyDeltaPositionToJoint (vfn_15) @ 0x822501F8 | size: 0x90
//
// Computes a delta vector by subtracting the collider's current position
// (offset +208) from a target position, then dispatches the delta to the
// joint solver. If an alternate target (r6) is provided, uses that instead.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ApplyDeltaPositionToJoint(int param, const float* targetPos, const float* altTarget,
                                                            int solverParam) {
    const float* target = (altTarget != nullptr) ? altTarget : targetPos;
    int resolveParam = (altTarget != nullptr) ? solverParam : solverParam;

    float* currentPos = (float*)((char*)this + 208);
    float delta[4];
    delta[0] = target[0] - currentPos[0];
    delta[1] = target[1] - currentPos[1];
    delta[2] = target[2] - currentPos[2];
    delta[3] = target[3] - currentPos[3];

    int linkIndex = phArticulatedCollider_E668(this, resolveParam);

    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464
    phJoint_ApplyDelta(jointData, linkIndex, delta, param);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetJointBackupForce (vfn_20) @ 0x82250440 | size: 0x64
//
// Retrieves the backup force vector (at body offset +1072) for the joint
// identified by boneIndex from a secondary collider.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::GetJointBackupForce(float* outVec, phArticulatedCollider* srcCollider,
                                                      int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(srcCollider, boneIndex);

    uint32_t* jointData = (uint32_t*)(uintptr_t)srcCollider->m_pJointArray; // +464
    uint32_t bodyPtr = *(uint32_t*)((char*)jointData + (linkIndex + 10) * 4);

    float* srcVec = (float*)(bodyPtr + 1072);
    outVec[0] = srcVec[0];
    outVec[1] = srcVec[1];
    outVec[2] = srcVec[2];
    outVec[3] = srcVec[3];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AccumulateScaledJointForces (vfn_39) @ 0x822504A8 | size: 0x80
//
// Iterates over all joint bodies and accumulates scaled force contributions.
// For each body, scales the force at +336 by the given factor, adds the
// gravity vector at +368, and accumulates into the output vector.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateScaledJointForces(float* outVec, float scale) {
    outVec[0] = 0.0f;
    outVec[1] = 0.0f;
    outVec[2] = 0.0f;
    outVec[3] = 0.0f;

    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    int bodyCount = (int)jointData[1];                         // +4

    if (bodyCount <= 0)
        return;

    for (int i = 0; i < bodyCount; i++) {
        uint32_t bodyPtr = jointData[10 + i]; // +40 array

        float* forceVec = (float*)(bodyPtr + 336);

        outVec[0] += forceVec[0] * scale;
        outVec[1] += forceVec[1] * scale;
        outVec[2] += forceVec[2] * scale;
        outVec[3] += forceVec[3] * scale;

        float* gravityVec = (float*)(bodyPtr + 368);
        outVec[0] += gravityVec[0];
        outVec[1] += gravityVec[1];
        outVec[2] += gravityVec[2];
        outVec[3] += gravityVec[3];
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetJointOrientationVector (vfn_49) @ 0x82250710 | size: 0x60
//
// Retrieves an orientation vector from a joint body. Loads the stride word
// from body[0], computes offset = stride*32 + 16, and copies that vector.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::GetJointOrientationVector(float* outVec, int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    uint32_t bodyPtr = *(uint32_t*)((char*)jointData + (linkIndex + 10) * 4);

    uint32_t strideWord = *(uint32_t*)(bodyPtr);
    uint32_t byteOffset = strideWord * 32;

    float* srcVec = (float*)(bodyPtr + byteOffset + 16);
    outVec[0] = srcVec[0];
    outVec[1] = srcVec[1];
    outVec[2] = srcVec[2];
    outVec[3] = srcVec[3];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ApplyDeltaToJointForce (vfn_52) @ 0x82250818 | size: 0x54
//
// Computes the delta between a target position and the collider's position
// (offset +208), then dispatches via phArticulatedCollider_ApplyJointDelta.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ApplyDeltaToJointForce(const float* targetPos, int boneIndex) {
    float* currentPos = (float*)((char*)this + 208);
    float delta[4];
    delta[0] = targetPos[0] - currentPos[0];
    delta[1] = targetPos[1] - currentPos[1];
    delta[2] = targetPos[2] - currentPos[2];
    delta[3] = targetPos[3] - currentPos[3];

    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464
    phArticulatedCollider_ApplyJointDelta(jointData, linkIndex, delta);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ResetJointConstraintState (vfn_53) @ 0x82250870 | size: 0x38
//
// Resets the constraint state for a specific joint identified by bone index.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ResetJointConstraintState(int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    void* jointData = (void*)(uintptr_t)m_pJointArray; // +464
    phArticulatedCollider_ResetJointLink(jointData, linkIndex);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DispatchJointSlot12 (vfn_55) @ 0x822508A8 | size: 0x38
//
// Resolves a joint index to a body pointer via bone-to-body mapping arrays
// at +476 and +484, then dispatches to that body's vtable slot 12.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DispatchJointSlot12(int jointIndex, float* outVec) {
    uint32_t* parentIndexArray = (uint32_t*)(uintptr_t)m_pJointTypeArray; // +0x1DC
    uint32_t* jointTypeArray = (uint32_t*)(uintptr_t)m_pJointConfigArray; // +0x1E4
    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray;            // +0x1D0

    uint32_t parentIndex = parentIndexArray[jointIndex];
    uint32_t jointType = jointTypeArray[jointIndex];

    uint32_t bodyPtr = *(uint32_t*)((char*)jointData + (parentIndex + 42) * 4);

    void** bodyVTable = *(void***)(uintptr_t)bodyPtr;
    typedef void (*Slot12Func)(void*, int, float*);
    Slot12Func fn = (Slot12Func)bodyVTable[12];
    fn((void*)(uintptr_t)bodyPtr, (int)jointType, outVec);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DispatchJointSlot7 (vfn_58) @ 0x82250910 | size: 0x34
//
// Same as DispatchJointSlot12 but dispatches to vtable slot 7 (byte offset 28).
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DispatchJointSlot7(int jointIndex) {
    uint32_t* parentIndexArray = (uint32_t*)(uintptr_t)m_pJointTypeArray; // +0x1DC
    uint32_t* jointTypeArray = (uint32_t*)(uintptr_t)m_pJointConfigArray; // +0x1E4
    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray;            // +0x1D0

    uint32_t parentIndex = parentIndexArray[jointIndex];
    uint32_t jointType = jointTypeArray[jointIndex];

    uint32_t bodyPtr = *(uint32_t*)((char*)jointData + (parentIndex + 42) * 4);

    void** bodyVTable = *(void***)(uintptr_t)bodyPtr;
    typedef void (*Slot7Func)(void*, int);
    Slot7Func fn = (Slot7Func)bodyVTable[7];
    fn((void*)(uintptr_t)bodyPtr, (int)jointType);
}

// Keep these namespace overloads after the earlier global-overload callers.
extern void phArticulatedCollider_8A30(void* jointData, const float* velocity);

extern void phArticulatedCollider_8B10(void* jointData, const float* angularVelocity);

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DelegateToBoundCapsule (vfn_24) @ 0x822CC700 | size: 0x8
//
// Adjusts 'this' by +352 to reach the embedded phBoundCapsule sub-object,
// then tail-calls phBoundCapsule_ACB0_p45.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DelegateToBoundCapsule() {
    phBoundCapsule_ACB0_p45((char*)this + 352);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::DispatchJointSlot5 (vfn_51) @ 0x822505E8 | size: 0x34
//
// Resolves the joint object for the given index through the type/object/active
// arrays, computes linkDataIndex = jointType + 42, then tail-calls vtable
// slot 5 on the resolved joint object.
//
// @param jointIndex - Index of the joint to dispatch on
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::DispatchJointSlot5(int jointIndex) {
    uint32_t* jointTypeArray = (uint32_t*)(uintptr_t)m_pJointTypeArray;  // +476
    uint32_t* activeJointsArr = (uint32_t*)(uintptr_t)m_pJointArray;     // +464
    uint32_t* jointObjArray = (uint32_t*)(uintptr_t)m_pJointConfigArray; // +484

    uint32_t linkType = jointTypeArray[jointIndex];
    int linkDataIndex = linkType + 42;
    void* jointObj = (void*)(uintptr_t)jointObjArray[jointIndex];
    void* linkData = (void*)(uintptr_t)activeJointsArr[linkDataIndex];

    void** jvt = *(void***)jointObj;
    typedef void (*JointFunc)(void*, void*);
    ((JointFunc)jvt[5])(jointObj, linkData);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::GetJointStiffness (vfn_62) @ 0x8224E280 | size: 0x58
//
// Resolves joint object and link data via type/object/active arrays,
// then calls vtable slot 8 on the joint object to retrieve the stiffness
// value into a stack-local float, which is returned.
//
// @param jointIndex - Index of the joint to query
// @return Stiffness value for the specified joint
// ─────────────────────────────────────────────────────────────────────────────
float rage::phArticulatedCollider::GetJointStiffness(int jointIndex) {
    uint32_t* jointTypeArray = (uint32_t*)(uintptr_t)m_pJointTypeArray;  // +476
    uint32_t* activeJointsArr = (uint32_t*)(uintptr_t)m_pJointArray;     // +464
    uint32_t* jointObjArray = (uint32_t*)(uintptr_t)m_pJointConfigArray; // +484

    uint32_t linkType = jointTypeArray[jointIndex];
    int linkDataIndex = linkType + 42;
    void* jointObj = (void*)(uintptr_t)jointObjArray[jointIndex];
    void* linkData = (void*)(uintptr_t)activeJointsArr[linkDataIndex];

    float result;
    void** jvt = *(void***)jointObj;
    typedef void (*GetStiffnessFunc)(void*, void*, void*, float*);
    ((GetStiffnessFunc)jvt[8])(jointObj, (void*)(uintptr_t)jointObjArray[jointIndex], linkData, &result);

    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AccumulateForceAtJoint (vfn_38) @ 0x8224EFE0 | size: 0x60
//
// Resolves a bone index to a body pointer via E668, then adds a 16-byte
// force vector (SIMD add) to the body's accumulated force at offset +384.
//
// @param forceVec   - 16-byte aligned force vector to accumulate
// @param boneIndex  - Bone index to resolve to a body
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateForceAtJoint(const float* forceVec, int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    int bodyIndex = linkIndex + 10;
    uint8_t* bodyPtr = (uint8_t*)(uintptr_t)jointData[bodyIndex];

    // Add force vector to accumulated force at body + 384
    float* accForce = (float*)(bodyPtr + 384);
    accForce[0] += forceVec[0];
    accForce[1] += forceVec[1];
    accForce[2] += forceVec[2];
    accForce[3] += forceVec[3];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::SetVelocityScaled (vfn_40) @ 0x8224F870 | size: 0x58
//
// Stores the input velocity vector at offset +224, scales it by the
// restitution coefficient at +100, stores the result at +256, then
// propagates velocity to all joints via phArticulatedCollider_8A30.
//
// @param velocity - 16-byte aligned velocity vector
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::SetVelocityScaled(const float* velocity) {
    uint8_t* self = (uint8_t*)this;

    // Read restitution coefficient from +100
    float restitution = *(float*)(self + 100);

    // Store velocity at +224
    float* storedVel = (float*)(self + 224);
    storedVel[0] = velocity[0];
    storedVel[1] = velocity[1];
    storedVel[2] = velocity[2];
    storedVel[3] = velocity[3];

    // Scale velocity by restitution and store at +256
    float* scaledVel = (float*)(self + 256);
    scaledVel[0] = storedVel[0] * restitution;
    scaledVel[1] = storedVel[1] * restitution;
    scaledVel[2] = storedVel[2] * restitution;
    scaledVel[3] = storedVel[3] * restitution;

    // Propagate to all joints
    void* jointDataPtr = (void*)(uintptr_t)m_pJointArray; // +464
    phArticulatedCollider_8A30(jointDataPtr, storedVel);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::SetAngularVelocity (vfn_43) @ 0x8224F948 | size: 0x44
//
// Stores angular velocity at offset +272, calls the base class handler
// (game_CE58), then propagates angular velocity from +240 to all joints
// via phArticulatedCollider_8B10.
//
// @param angularVelocity - 16-byte aligned angular velocity vector
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::SetAngularVelocity(const float* angularVelocity) {
    uint8_t* self = (uint8_t*)this;

    // Store angular velocity at +272
    float* storedAngVel = (float*)(self + 272);
    storedAngVel[0] = angularVelocity[0];
    storedAngVel[1] = angularVelocity[1];
    storedAngVel[2] = angularVelocity[2];
    storedAngVel[3] = angularVelocity[3];

    // Call base class handler
    game_CE58(this);

    // Propagate angular velocity at +240 to all joints
    float* angVel = (float*)(self + 240);
    void* jointDataPtr = (void*)(uintptr_t)m_pJointArray; // +464
    phArticulatedCollider_8B10(jointDataPtr, angVel);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::UpdatePostIntegrate (vfn_11) @ 0x822CB360 | size: 0x54
//
// Calls vtable slot 10 (self-dispatch), then phCollider_RecalcBounds for post-integration
// cleanup, then dispatches vtable slot 28 on the skeleton object at +16.
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::UpdatePostIntegrate() {
    // Self-dispatch vtable slot 10
    void** vt = *(void***)this;
    typedef void (*Slot10Func)(phArticulatedCollider*);
    ((Slot10Func)vt[10])(this);

    // Post-integration cleanup
    phCollider_RecalcBounds(this);

    // Dispatch vtable slot 28 on skeleton at +16 (m_pBound)
    void* skeleton = (void*)(uintptr_t)this->m_pBound;
    void** skelVt = *(void***)skeleton;
    typedef void (*Slot28Func)(void*);
    ((Slot28Func)skelVt[28])(skeleton);
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::CopyJointRotationMatrix (vfn_54) @ 0x82250770 | size: 0xA4
//
// Resolves a bone index to a body pointer via E668, then copies the 3x3
// rotation submatrix (rows at +16/+48/+80, columns 0-2) from the body into
// the output buffer as a 4x4 matrix with zeroed last row.
//
// @param outMatrix  - 60-byte output buffer for 3x3 + zero row
// @param boneIndex  - Bone index to resolve
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::CopyJointRotationMatrix(float* outMatrix, int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(this, boneIndex);

    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    int bodyIndex = linkIndex + 10;
    uint8_t* bodyPtr = (uint8_t*)(uintptr_t)jointData[bodyIndex];

    // Copy 3x3 rotation from body: rows at +16, +48, +80 (float triplets)
    float* row0 = (float*)(bodyPtr + 16);
    float* row1 = (float*)(bodyPtr + 48);
    float* row2 = (float*)(bodyPtr + 80);

    // Row 0
    outMatrix[0] = row0[0]; // +16
    outMatrix[1] = row0[2]; // +48 (body col 1 at +48 of row0? No, +48 is row1)
    // Actually: scaffold reads +16,+48,+80,+84,+20,+52,+24,+56,+88
    // Re-reading scaffold: f5=+16, f13=+48, f12=+80, f11=+84, f10=+52, f9=+20, f8=+88, f7=+56, f6=+24
    // Stores: +0=f5, +4=f13, +8=f12, +24=f11, +20=f10, +16=f9, +40=f8, +36=f7, +32=f6
    // +48,+52,+56 = 0.0f

    outMatrix[0] = *(float*)(bodyPtr + 16); // row0 col0
    outMatrix[1] = *(float*)(bodyPtr + 48); // row1 col0
    outMatrix[2] = *(float*)(bodyPtr + 80); // row2 col0
    // padding
    outMatrix[4] = *(float*)(bodyPtr + 20); // row0 col1
    outMatrix[5] = *(float*)(bodyPtr + 52); // row1 col1
    outMatrix[6] = *(float*)(bodyPtr + 84); // row2 col1
    // padding
    outMatrix[8] = *(float*)(bodyPtr + 24);  // row0 col2
    outMatrix[9] = *(float*)(bodyPtr + 56);  // row1 col2
    outMatrix[10] = *(float*)(bodyPtr + 88); // row2 col2
    // padding

    // Zero last row
    outMatrix[12] = 0.0f;
    outMatrix[13] = 0.0f;
    outMatrix[14] = 0.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::ComputeJointCrossProduct (vfn_19) @ 0x82250370 | size: 0xCC
//
// Looks up a body position via E668 in another collider, loads its orientation
// matrix from +1072 and the row at +1088, computes a cross product between
// that row and a delta vector (input - otherCollider.position@+208), and
// adds the cross product to the row at +1088.
//
// @param outVec       - 16-byte output vector (receives cross+row result)
// @param targetPos    - 16-byte input position vector
// @param otherCollider - The other phArticulatedCollider to look up
// @param boneIndex    - Bone index in otherCollider
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::ComputeJointCrossProduct(float* outVec, const float* targetPos,
                                                           phArticulatedCollider* otherCollider, int boneIndex) {
    int linkIndex = phArticulatedCollider_E668(otherCollider, boneIndex);

    // Get body pointer from other collider's joint array
    uint32_t* otherJointData = (uint32_t*)(uintptr_t)otherCollider->m_pJointArray;
    int bodyIndex = linkIndex + 10;
    uint8_t* bodyPtr = (uint8_t*)(uintptr_t)otherJointData[bodyIndex];

    // Load position vector from body +1072
    float* bodyPos1072 = (float*)(bodyPtr + 1072);

    // Compute delta = targetPos - otherCollider.position(+208)
    float* otherPos = (float*)((char*)otherCollider + 208);
    float dx = targetPos[0] - otherPos[0];
    float dy = targetPos[1] - otherPos[1];
    float dz = targetPos[2] - otherPos[2];

    // Load row from body +1088
    float* bodyRow1088 = (float*)(bodyPtr + 1088);

    // Cross product: delta x bodyPos1072 row
    float cx = dy * bodyPos1072[2] - dz * bodyPos1072[1];
    float cy = dz * bodyPos1072[0] - dx * bodyPos1072[2];
    float cz = dx * bodyPos1072[1] - dy * bodyPos1072[0];

    // Add cross product to bodyRow1088 values and store in outVec
    outVec[0] = cx + bodyRow1088[0];
    outVec[2] = cy + bodyRow1088[2];
    outVec[1] = cz + bodyRow1088[1];
}

// ─────────────────────────────────────────────────────────────────────────────
// phArticulatedCollider::AccumulateTorqueAtRootJoint (vfn_32) @ 0x8224FB90 | size: 0xCC
//
// Calls vtable slot 16 on the skeleton at +16 with a global identity vector,
// then computes a cross product between the input force vector and the root
// body's column vectors (at +336/+352), accumulating the torque into the
// root body's torque vector at +352 and force vector at +336.
//
// @param forceVec - 16-byte force vector to accumulate
// ─────────────────────────────────────────────────────────────────────────────
void rage::phArticulatedCollider::AccumulateTorqueAtRootJoint(const float* forceVec) {
    // Call vtable slot 16 on skeleton at +16 (m_pBound) with identity vector
    void* skeleton = (void*)(uintptr_t)this->m_pBound;
    void** skelVt = *(void***)skeleton;
    typedef void (*Slot16Func)(void*, void*, void*, int);
    ((Slot16Func)skelVt[16])(skeleton, (void*)g_identityVec, nullptr, 0);

    // Get root body from active joints array, slot [10] (first body)
    uint32_t* jointData = (uint32_t*)(uintptr_t)m_pJointArray; // +464
    uint8_t* rootBody = (uint8_t*)(uintptr_t)jointData[10];    // +40

    // Load torque vector at body +352
    float* torque = (float*)(rootBody + 352);
    // Load position from global identity vector
    float identX = ((float*)g_identityVec)[0];
    float identY = ((float*)g_identityVec)[1];
    float identZ = ((float*)g_identityVec)[2];

    // Load force vector components
    float fX = forceVec[0];
    float fY = forceVec[1];
    float fZ = forceVec[2];

    // Cross product: identity x force
    float cx = identY * fZ - identZ * fY;
    float cy = identZ * fX - identX * fZ;
    float cz = identX * fY - identY * fX;

    // Accumulate into torque vector at body +352
    torque[0] += cx;
    torque[1] += cy;
    torque[2] += cz;

    // Accumulate force vector into body +336
    float* bodyForce = (float*)(rootBody + 336);
    bodyForce[0] += forceVec[0];
    bodyForce[1] += forceVec[1];
    bodyForce[2] += forceVec[2];
    bodyForce[3] += forceVec[3];
}

} // namespace rage
