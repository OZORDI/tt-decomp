/**
 * ph_joints.cpp — Existing ph physics implementations grouped by owner.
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

extern const float g_phJoint1Dof_angleMin;

extern const float g_phJoint1Dof_angleMin, g_phJoint1Dof_angleMax;

extern const float g_phJoint1Dof_errTol;

extern const float g_phJoint1Dof_errTol, g_phJoint1Dof_maxCorr;

extern const float g_phJoint1Dof_mass;

extern const float g_phJoint1Dof_mass, g_phJoint1Dof_stiffness;

extern const float g_phJoint1Dof_maxTorque;

extern const float g_phZeroFloat;

extern const void* g_phJoint3DofTemplate;

extern void* g_phJoint1DofVtable;

extern void* g_phJointChainVtable;

extern void* g_phJointVtable;

extern float phJoint1Dof_AE38(void*);

float ph_Sqrt(float x);  // @ 0x824301D0

extern void phJoint1Dof_AFF8_p42(rage::phJoint3Dof*, int, float*);

extern void phJoint_1388(rage::phJoint3Dof*, int, float, float*, float*);

extern void phJoint_PreSyncState(rage::phJoint3Dof*);

extern void phJoint3Dof_ResetAllJoints(rage::phJoint3Dof*, int);

namespace rage {

extern void phJoint3Dof_0170_g(void*, int, int, void*);

} // namespace rage

extern void phJoint_Constructor(void*);

extern void phJoint3Dof_0170_g(void* dest, int stride, const void* srcTemplate, int count);

namespace rage {

/**
 * rage::phJoint3Dof::SetDampingAndStiffness @ 0x82251268 | size: 0x40
 *
 * Aliases: phJoint_InitConstraint
 * Sets internal damping/stiffness values based on input parameters.
 */
void phJoint3Dof::SetDampingAndStiffness(float arg1, float arg2) {
    this->m_fJacob3Row00 = arg1;
    this->m_fJacob3Row01 = arg1;
    this->m_fJacob3Row02 = arg1;
    this->m_fJacob3Row03 = arg1;
    this->m_fCurrentAngle0 = arg2;
    this->m_fCurrentAngle1 = arg2;
    this->m_bLimitActive0 = 0;

    // 0x82079AD8 in .rdata usually represents 0.0f
    if (arg2 == 0.0f) {
        this->m_bLimitActive1 = 0; // no limit active on axis 1
    } else {
        this->m_bLimitActive1 = 1; // limit active on axis 1
    }
}

/**
 * phJoint3Dof_C4F8_w @ 0x821DC4F8 | size: 0x64
 *
 * Iterates through 4 sequential sub-blocks embedded in the joint
 * and initializes them via a generic structural callback.
 */
void phJoint3Dof_C4F8_w(phJoint3Dof* joint) {
    char* current = reinterpret_cast<char*>(joint);

    for (int i = 3; i >= 0; i--) {
        // phJoint3Dof_0170_g iterates over the block calling phJoint3Dof_ResetAllJoints
        phJoint3Dof_0170_g(current, 64, 8, reinterpret_cast<void*>(0x8207E6D0));

        phJoint3Dof* blockObj = reinterpret_cast<phJoint3Dof*>(current);
        *(uint16_t*)(current + 528) = 3; // offset 0x0210
        *(uint16_t*)(current + 530) = 3; // offset 0x0212

        phJoint3Dof_ResetAllJoints(blockObj, -1);

        // Advance pointer to the next block (544 bytes stride)
        current += 544;
    }
}

/**
 * rage::phJoint3Dof::SetLimitAtIndex @ 0x82251200 | size: 0x64
 *
 * Fetches intermediate geometry bounds via phJoint1Dof_AFF8_p42 and
 * delegates to phJoint_1388.
 */
void phJoint3Dof::SetLimitAtIndex(int index, float val) {
    float scratchBounds[8]; // Uses 2 SIMD vectors (32 bytes)

    // Fill first 16 bytes (r1+80)
    phJoint1Dof_AFF8_p42(this, index, &scratchBounds[0]);

    // Pass both the result vector and a second scratch vector
    phJoint_1388(this, index, val, &scratchBounds[4], &scratchBounds[0]);
}

/**
 * rage::phJoint3Dof::AccumulateForces @ 0x82254D28 | size: 0x68
 *
 * Calls vfn_24 to get two vectors, and accumulates them into outVec.
 */
void phJoint3Dof::AccumulateForces(int index, float* outVec) {
    float scratch[8]; // 2 vectors

    // Dispatch to slot 24 (96 / 4)
    typedef void (*VFn24)(phJoint3Dof*, int, float*);
    VFn24 fn = (VFn24)this->vtable[24];
    fn(this, index, scratch);

    // Accumulate results using SIMD-style vector add
    for (int i = 0; i < 4; i++)
        outVec[i] += scratch[i]; // Vector 1
    for (int i = 0; i < 4; i++)
        outVec[i + 4] += scratch[i + 4]; // Vector 2
}

/**
 * rage::phJoint3Dof::AccumulateTorques @ 0x82254D90 | size: 0x68
 *
 * Calls vfn_23 to get two vectors, and accumulates them into outVec.
 */
void phJoint3Dof::AccumulateTorques(int index, float* outVec) {
    float scratch[8]; // 2 vectors

    // Dispatch to slot 23 (92 / 4)
    typedef void (*VFn23)(phJoint3Dof*, int, float*);
    VFn23 fn = (VFn23)this->vtable[23];
    fn(this, index, scratch);

    // Accumulate results
    for (int i = 0; i < 4; i++)
        outVec[i] += scratch[i]; // Vector 1
    for (int i = 0; i < 4; i++)
        outVec[i + 4] += scratch[i + 4]; // Vector 2
}

/**
 * rage::phJoint3Dof::GetLowerLimit @ 0x822550F8 | size: 0x68
 *
 * Calls vfn_28 to get two vectors, and accumulates them into outVec.
 */
void phJoint3Dof::GetLowerLimit(int index, float* outVec) {
    float scratch[8]; // 2 vectors

    // Dispatch to slot 28 (112 / 4)
    typedef void (*VFn28)(phJoint3Dof*, int, float*);
    VFn28 fn = (VFn28)this->vtable[28];
    fn(this, index, scratch);

    // Accumulate results
    for (int i = 0; i < 4; i++)
        outVec[i] += scratch[i]; // Vector 1
    for (int i = 0; i < 4; i++)
        outVec[i + 4] += scratch[i + 4]; // Vector 2
}

/**
 * rage::phJoint3Dof::GetUpperLimit @ 0x82255160 | size: 0x68
 *
 * Calls vfn_27 to get two vectors, and accumulates them into outVec.
 */
void phJoint3Dof::GetUpperLimit(int index, float* outVec) {
    float scratch[8]; // 2 vectors

    // Dispatch to slot 27 (108 / 4)
    typedef void (*VFn27)(phJoint3Dof*, int, float*);
    VFn27 fn = (VFn27)this->vtable[27];
    fn(this, index, scratch);

    // Accumulate results
    for (int i = 0; i < 4; i++)
        outVec[i] += scratch[i]; // Vector 1
    for (int i = 0; i < 4; i++)
        outVec[i + 4] += scratch[i + 4]; // Vector 2
}

/**
 * rage::phJoint3Dof::ComputeJacobian @ 0x82255340 | size: 0x74
 *
 * Performs matrix/state clearing and resets internal angular components.
 */
void phJoint3Dof::ComputeJacobian() {
    this->m_fMotorTarget2 = 0.0f; // +0x02FC
    this->m_fMotorForce = 0.0f;   // +0x0300

    // Clear 6 separate 16-byte vectors
    uint32_t* vecs = reinterpret_cast<uint32_t*>(this);

    // offset 432 (0x1B0) and 448 (0x1C0)
    for (int i = 0; i < 4; i++)
        vecs[(432 / 4) + i] = 0;
    for (int i = 0; i < 4; i++)
        vecs[(448 / 4) + i] = 0;

    // offset 464 (0x1D0) and 480 (0x1E0)
    for (int i = 0; i < 4; i++)
        vecs[(464 / 4) + i] = 0;
    for (int i = 0; i < 4; i++)
        vecs[(480 / 4) + i] = 0;

    // offset 528 (0x210) and 544 (0x220)
    for (int i = 0; i < 4; i++)
        vecs[(528 / 4) + i] = 0;
    for (int i = 0; i < 4; i++)
        vecs[(544 / 4) + i] = 0;
}

/**
 * rage::phJoint3Dof::SetLimits @ 0x82253920 | size: 0x88
 *
 * Calculates vector dot products and magnitude norms for the sub-joints.
 */
void phJoint3Dof::SetLimits() {
    phJoint_PreSyncState(this); // Pre-sync

    float f1_a = phJoint1Dof_AE38(reinterpret_cast<char*>(this) + 896); // +0x380
    float f0_a = *(float*)((char*)this + 928);                          // +0x3A0
    *(float*)((char*)this + 1672) = f0_a * f1_a;                        // +0x688

    float f1_b = phJoint1Dof_AE38(reinterpret_cast<char*>(this) + 880); // +0x370 = m_fLimitLow
    float f1_c = phJoint1Dof_AE38(reinterpret_cast<char*>(this) + 912); // +0x390

    float lengthSq = (f1_b * f1_b) + (f1_c * f1_c);

    // Root of the mean square of the two limits; 0.5 @ 0x8202D10C
    *(float*)((char*)this + 1668) = ph_Sqrt(lengthSq * 0.5f); // +0x684
}

/**
 * phJoint3Dof_E7C8_2h @ 0x822CE7C8 | size: 0x8C
 *
 * Initializes an indexed constraint matrix to identity and clears
 * subsequent row vectors.
 */
void phJoint3Dof_E7C8_2h(phJoint3Dof* joint, uint32_t index) {
    // Navigate to the constraint structure base
    // Constraint stride is 64 bytes, starting offset is 112
    char* base = reinterpret_cast<char*>(joint) + (index * 64) + 112;

    // Identity matrix values (f13=1.0f, f0=0.0f)
    float* mat = reinterpret_cast<float*>(base);
    mat[0] = 1.0f;
    mat[1] = 0.0f;
    mat[2] = 0.0f;
    mat[3] = 0.0f; // offset 0..12
    mat[4] = 0.0f;
    mat[5] = 1.0f;
    mat[6] = 0.0f;
    mat[7] = 0.0f; // offset 16..28
    mat[8] = 0.0f;
    mat[9] = 0.0f;
    mat[10] = 1.0f;
    mat[11] = 0.0f; // offset 32..44

    // Clear 16-byte vector directly contiguous to matrix (offset 48)
    for (int i = 0; i < 4; i++)
        reinterpret_cast<uint32_t*>(base + 48)[i] = 0;

    // Clear next four vectors located at strict offset 240+ relative to joint
    uint32_t* baseVecs = reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(joint) + 240);

    for (int i = 0; i < 4; i++)
        baseVecs[0 + i] = 0; // 240
    for (int i = 0; i < 4; i++)
        baseVecs[4 + i] = 0; // 256
    for (int i = 0; i < 4; i++)
        baseVecs[8 + i] = 0; // 272
    for (int i = 0; i < 4; i++)
        baseVecs[12 + i] = 0; // 288
}

// ═══════════════════════════════════════════════════════════════════════════
// rage::phJoint1Dof virtual method implementations
// ═══════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// phJoint1Dof::GetMotorData (vfn_15 / slot 15) @ 0x82126CF8 | size: 0x8
//
// Returns a pointer to the joint's motor/drive parameters block,
// stored at offset +0x230 (560 bytes) from the start of the object.
// The motor data controls the joint's target angle and drive strength.
// ─────────────────────────────────────────────────────────────────────────────
void* phJoint1Dof::GetMotorData() {
    // addi r3,r3,560
    return reinterpret_cast<void*>(reinterpret_cast<uint8_t*>(this) + 560);
}

} // namespace rage

void phJoint1Dof_Constructor(void* thisPtr) {
    uint8_t* self = (uint8_t*)thisPtr;
    phJoint_Constructor(thisPtr);
    *(void**)(self) = &g_phJoint1DofVtable;
    *(uint8_t*)(self + 32) = 0;
    *(float*)(self + 720) = g_phJoint1Dof_angleMin;
    *(float*)(self + 728) = g_phJoint1Dof_angleMin;
    *(float*)(self + 724) = g_phJoint1Dof_angleMax;
    *(float*)(self + 732) = g_phJoint1Dof_angleMax;
    *(float*)(self + 16) = g_phJoint1Dof_mass;
    *(float*)(self + 784) = g_phJoint1Dof_stiffness;
    *(float*)(self + 792) = g_phJoint1Dof_mass;
    *(float*)(self + 796) = g_phJoint1Dof_mass;
    *(float*)(self + 788) = g_phJoint1Dof_maxTorque;
    *(float*)(self + 800) = g_phJoint1Dof_errTol;
    *(float*)(self + 804) = g_phJoint1Dof_maxCorr;
}

// ---------------------------------------------------------------------------
// 9. phJoint_Constructor @ 0x8225ABE8 | size: 0x9C (156 bytes)
//    Base constructor for rage::phJoint. Installs vtable, zeros constraint
//    matrices (2x 192B), body pointers, and accumulated state (128B).
// ---------------------------------------------------------------------------
void phJoint_Constructor(void* thisPtr) {
    uint8_t* self = (uint8_t*)thisPtr;
    *(void**)(self) = &g_phJointVtable;
    *(float*)(self + 16) = g_phZeroFloat;
    *(uint32_t*)(self + 20) = 0;
    *(uint32_t*)(self + 24) = 0;
    *(uint32_t*)(self + 28) = 0;
    uint8_t* p = self + 48;
    for (int i = 0; i < 24; i++) {
        *(uint64_t*)p = 0;
        p += 8;
    }
    p = self + 240;
    for (int i = 0; i < 24; i++) {
        *(uint64_t*)p = 0;
        p += 8;
    }
    for (int i = 0; i < 16; i++)
        *(uint64_t*)(self + 432 + i * 8) = 0;
}

// ---------------------------------------------------------------------------
// phJointChain_Constructor @ 0x8225DD70 | size: 0x74 (116B)
//    Constructor for a physics joint chain containing 16 phJoint3Dof joints.
//    Sets the vtable, then iterates 16 times calling phJoint3Dof_0170_g to
//    initialize each joint slot at a stride of 3016 bytes. After init,
//    clears the total active joints counter and the enabled flag.
// ---------------------------------------------------------------------------
void phJointChain_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    // Install joint chain vtable
    *(void**)(obj + 0) = &g_phJointChainVtable;

    // Base offset for joint array: obj + 8
    uint8_t* jointBase = obj + 8;

    // Initialize 16 joints (index 15 down to 0)
    uint8_t* jointSlot = jointBase + 132; // first joint at +140 from obj

    for (int i = 15; i >= 0; i--) {
        phJoint3Dof_0170_g(jointSlot, 144, &g_phJoint3DofTemplate, 20);
        // Clear per-joint active flag at +2880 from joint slot
        *(uint32_t*)(jointSlot + 2880) = 0;
        jointSlot += 3016; // stride between joint slots
    }

    // Clear total active joints counter at jointBase + 48256
    *(uint32_t*)(jointBase + 48256) = 0;

    // Clear enabled flag
    *(uint8_t*)(obj + 4) = 0;
}
