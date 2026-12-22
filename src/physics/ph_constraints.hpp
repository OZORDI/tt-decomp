/**
 * ph_constraints.hpp — articulated joint declarations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rage {

// ── rage::phJoint  [vtable @ 0x8204FE9C] ─────────────────────────────────────
struct phJoint {
    void**      vtable;           // +0x00

    virtual void vfn_17();        // [17] @ 0x8225B430
};

// ── rage::phJoint1Dof  [vtable @ 0x8203315C] ─────────────────────────────────
struct phJoint1Dof {
    void**      vtable;           // +0x00

    uint32_t    m_pColliderA;     // +0x0004  R:5      — first connected collider
    uint32_t    m_pColliderB;     // +0x0008  R:1      — second connected collider
    uint32_t    m_pAnchorA;       // +0x0010  R:5      — anchor point on body A
    uint32_t    m_pAnchorB;       // +0x0014  R:1      — anchor point on body B
    uint32_t    m_fStiffness;     // +0x0018  R:11 W:1 — joint stiffness
    uint32_t    m_fDamping;       // +0x001c  R:22 W:1 — joint damping (most-read field)
    uint8_t     _pad0x0020[544];
    uint32_t    m_fLimitMinX;     // +0x0240  R:1  — lower limit X
    uint32_t    m_fLimitMinY;     // +0x0248  R:1  — lower limit Y
    uint32_t    m_fLimitMinZ;     // +0x0250  R:1  — lower limit Z
    uint32_t    m_fLimitMaxX;     // +0x0258  R:1  — upper limit X
    uint32_t    m_fLimitMaxY;     // +0x0260  R:1  — upper limit Y
    uint32_t    m_fLimitMaxZ;     // +0x0268  R:1  — upper limit Z
    uint8_t     _pad0x0270[36];
    uint32_t    m_fAngleX;        // +0x0290  R:1  — current angle X
    uint32_t    m_fAngleY;        // +0x0298  R:2  — current angle Y
    uint32_t    m_fAngleZ;        // +0x02a0  R:1  — current angle Z
    uint32_t    m_fTorqueX;       // +0x02a8  R:2  — applied torque X
    uint32_t    m_fTorqueY;       // +0x02b0  R:1  — applied torque Y
    uint32_t    m_fTorqueZ;       // +0x02b8  R:2  — applied torque Z
    uint8_t     _pad0x02c0[20];
    uint32_t    m_fJacobianRow0;  // +0x02d0  R:2 W:1  — Jacobian row 0
    uint32_t    m_fJacobianRow1;  // +0x02d4  R:2 W:1  — Jacobian row 1
    uint32_t    m_fJacobianRow2;  // +0x02d8  R:2 W:1  — Jacobian row 2
    uint32_t    m_fJacobianRow3;  // +0x02dc  R:2 W:1  — Jacobian row 3
    uint32_t    m_fCurrentAngle;  // +0x02e0  R:3 W:1 — current joint angle
    uint32_t    m_fTargetAngle;   // +0x02e4  R:2 W:3 — target angle
    uint32_t    m_fMotorTorque;   // +0x02e8  R:8 W:3 — motor applied torque (most-accessed)
    uint8_t     _pad0x02ec[132];
    uint32_t    m_fLimitLow;      // +0x0370  R:1 W:1 — lower angle limit
    uint32_t    m_fLimitHigh;     // +0x0374  R:5 W:1 — upper angle limit
    uint32_t    m_fLimitRestitution;// +0x0378  R:5 W:1 — limit bounce coefficient
    uint32_t    m_fLimitSpring;   // +0x037c  W:2     — limit spring constant

    virtual ~phJoint1Dof();                       // [0] @ 0x82259FF8
    virtual void ScalarDtor(int flags);           // [1] @ 0x82259AB0
    virtual void vfn_2();                         // [2] @ 0x82126EA0
    virtual void vfn_3();                         // [3] @ 0x82259910
    virtual void vfn_4();                         // [4] @ 0x82259958
    virtual void vfn_5();                         // [5] @ 0x822599C8
    virtual void vfn_6();                         // [6] @ 0x82259A40
    virtual void vfn_7();                         // [7] @ 0x82259B78
    virtual void vfn_8();                         // [8] @ 0x82259BE8
    virtual void vfn_9();                         // [9] @ 0x82259AB8
    virtual void vfn_10();                        // [10] @ 0x82259B30
    virtual void vfn_11();                        // [11] @ 0x82259C50
    virtual void vfn_12();                        // [12] @ 0x82259DF8
    virtual void vfn_13();                        // [13] @ 0x82259428
    virtual void vfn_14();                        // [14] @ 0x822597E0
    virtual void* GetMotorData();                  // [15] @ 0x82126CF8
    virtual void vfn_16();                        // [16] @ 0x82255318
    virtual void vfn_17();                        // [17] @ 0x8225AB78
    virtual void vfn_18();                        // [18] @ 0x82259E58
    virtual void vfn_19();                        // [19] @ 0x8225A4B0
    virtual void vfn_20();                        // [20] @ 0x8225A348
    virtual void vfn_21();                        // [21] @ 0x8225A540
    virtual void vfn_22();                        // [22] @ 0x8225A590
    virtual void vfn_23();                        // [23] @ 0x8225A758
    virtual void vfn_24();                        // [24] @ 0x8225A5E0
    virtual void vfn_25();                        // [25] @ 0x8225A6A0
    virtual void vfn_26();                        // [26] @ 0x8225A800
    virtual void vfn_27();                        // [27] @ 0x8225AA18
    virtual void vfn_28();                        // [28] @ 0x8225A8B8
    virtual void vfn_29();                        // [29] @ 0x8225A960
    virtual void vfn_30();                        // [30] @ 0x8225AAC0
    virtual void vfn_31();                        // [31] @ 0x8225A310
    virtual void vfn_32();                        // [32] @ 0x82126CD0
    virtual void vfn_33();                        // [33] @ 0x82126C80
};

// ── rage::phJoint3Dof  [vtable @ 0x820331EC] ─────────────────────────────────
struct phJoint3Dof {
    void**      vtable;           // +0x00

    uint32_t    m_pColliderA;     // +0x0004  R:16 W:11 — first connected collider
    uint16_t    m_nJointType;     // +0x0006  R:4 W:8  — joint type / DOF config
    uint32_t    m_pColliderB;     // +0x0008  R:17 W:6 — second connected collider
    uint32_t    m_pAnchorA;       // +0x000c  R:8 W:3  — anchor on body A
    uint8_t     m_bEnabled;       // +0x000d  W:1      — joint enabled
    uint16_t    m_nAnchorFlags;   // +0x000e  W:1      — anchor configuration flags
    uint32_t    m_pAnchorB;       // +0x0010  R:3 W:6  — anchor on body B
    uint32_t    m_pAxisData;      // +0x0014  R:5 W:6  — axis/frame data ptr
    uint16_t    m_nAxisFlags;     // +0x0016  W:1      — axis configuration flags
    uint32_t    m_angularLimits;  // +0x0018  R:14 W:3  — angular constraint limits
    uint32_t    m_angularDamping; // +0x001c  R:28 W:1  — most-read; angular damping
    uint16_t    m_nAngDampHi;     // +0x001e  W:1  — angular damping high byte
    uint32_t    m_fStiffness3Dof; // +0x0020  R:2 W:4  — 3DOF stiffness
    uint32_t    m_pMotorData;     // +0x0024  R:8 W:3 — motor/drive data ptr
    uint16_t    m_nMotorFlags;    // +0x0026  W:1     — motor configuration flags
    uint32_t    m_pBreakForce;    // +0x0028  R:2 W:5 — break force data
    uint16_t    m_nBreakPad0;     // +0x002c  W:1  — break force padding
    uint16_t    m_nBreakPad1;     // +0x002e  W:1  — break force padding
    uint32_t    m_fBreakTorque;   // +0x0030  W:2  — break torque threshold
    uint16_t    m_nBreakTorquePd; // +0x0034  W:1  — break torque padding
    uint16_t    m_nBreakTorquePd2;// +0x0036  W:1  — break torque padding
    uint32_t    m_fMaxTorque;     // +0x0038  W:1  — max torque
    uint32_t    m_fSpringConst;   // +0x003c  R:1 W:1  — spring constant
    uint16_t    m_nSpringPad;     // +0x003e  W:1  — spring padding
    uint32_t    m_fDampingRatio;  // +0x0040  R:2 W:1  — damping ratio
    uint16_t    m_nDampRatioPd;   // +0x0044  W:1  — damping ratio padding
    uint16_t    m_nDampRatioPd2;  // +0x0046  W:1  — damping ratio padding
    uint8_t     _pad0x0048[22];
    uint32_t    m_pFrameA;        // +0x0060  R:7     — reference frame A
    uint32_t    m_pFrameB;        // +0x0064  R:5     — reference frame B
    uint8_t     _pad0x0068[8];
    uint32_t    m_pConstraintRow2;// +0x0070  R:1  — constraint row 2 ptr
    uint8_t     _pad0x0074[8];
    uint32_t    m_nConstraintInit;// +0x007c  W:1  — constraint init flag
    uint32_t    m_pSolverCache;   // +0x0080  R:4 W:1 — solver constraint cache
    uint32_t    m_fColliderVelZ;  // +0x0088  R:1  — collider velocity Z
    uint32_t    m_fGeomVolume;    // +0x008c  W:1  — precomputed volume
    uint32_t    m_nInitState;     // +0x0090  W:1  — initialization state flag
    uint32_t    m_fSolverParam01; // +0x0094  W:1  — solver parameter
    uint32_t    m_fSolverParam02; // +0x0098  W:1  — solver parameter
    uint32_t    m_nGeomFaceStride;// +0x009c  W:1  — face stride
    uint32_t    m_fSolverParam04; // +0x00a0  W:1  — solver parameter
    uint32_t    m_fSolverParam05; // +0x00a4  W:1  — solver parameter
    uint32_t    m_fSolverParam06; // +0x00a8  W:1  — solver parameter
    uint32_t    m_nGeomMatFlags;  // +0x00ac  W:1  — material flags
    uint32_t    m_fSolverParam08; // +0x00b0  W:1  — solver parameter
    uint8_t     _pad0x00b4[64];
    uint32_t    m_fEffMass00;     // +0x00f4  W:1  — effective mass row 0
    uint32_t    m_fEffMass01;     // +0x00f8  W:1  — effective mass row 1
    uint32_t    m_fEffMass02;     // +0x00fc  W:1  — effective mass row 2
    uint32_t    m_fEffMass03;     // +0x0100  W:1  — effective mass row 3
    uint32_t    m_fEffMass04;     // +0x0104  W:1  — effective mass row 4
    uint32_t    m_fEffMass05;     // +0x0108  W:1  — effective mass row 5
    uint8_t     _pad0x010c[8];
    uint32_t    m_fRHS00;         // +0x0114  W:1  — RHS vector elem 0
    uint32_t    m_fRHS01;         // +0x0118  W:1  — RHS vector elem 1
    uint32_t    m_fRHS02;         // +0x011c  W:1  — RHS vector elem 2
    uint32_t    m_fRHS03;         // +0x0120  W:1  — RHS vector elem 3
    uint32_t    m_fRHS04;         // +0x0124  W:1  — RHS vector elem 4
    uint32_t    m_fRHS05;         // +0x0128  W:1  — RHS vector elem 5
    uint8_t     _pad0x012c[420];
    uint32_t    m_fJacob3Row00;   // +0x02d0  W:1  — 3DOF Jacobian row 0
    uint32_t    m_fJacob3Row01;   // +0x02d4  W:1  — 3DOF Jacobian row 1
    uint32_t    m_fJacob3Row02;   // +0x02d8  W:1  — 3DOF Jacobian row 2
    uint32_t    m_fJacob3Row03;   // +0x02dc  W:1  — 3DOF Jacobian row 3
    uint32_t    m_fCurrentAngle0; // +0x02e0  R:2 W:1 — current angle axis 0
    uint32_t    m_fCurrentAngle1; // +0x02e4  R:1 W:1 — current angle axis 1
    uint8_t     m_bLimitActive0;  // +0x02e8  W:1     — limit active axis 0
    uint8_t     m_bLimitActive1;  // +0x02e9  R:2 W:1 — limit active axis 1
    uint8_t     m_nSolverState;   // +0x02ea  R:4 W:3 — solver state flags (heavily-read)
    uint8_t     m_nIterCount;     // +0x02eb  R:1 W:4 — iteration counter
    uint32_t    m_fLambda3X;      // +0x02ec  R:2  — lambda X component
    uint32_t    m_fLambda3Y;      // +0x02f0  R:2  — lambda Y component
    uint32_t    m_fMotorTarget0;  // +0x02f4  R:3 W:2 — motor target axis 0
    uint32_t    m_fMotorTarget1;  // +0x02f8  R:4 W:2 — motor target axis 1
    uint32_t    m_fMotorTarget2;  // +0x02fc  R:2 W:2 — motor target axis 2
    uint32_t    m_fMotorForce;    // +0x0300  R:3 W:4 — motor applied force
    uint32_t    m_fMotorStiffness;// +0x0304  R:3     — motor stiffness
    uint32_t    m_fMotorDamping;  // +0x0308  R:5     — motor damping
    uint8_t     _pad0x030c[148];
    uint32_t    m_pConstraintData;// +0x03a0  R:10    — constraint solver data (most-read)
    uint8_t     _pad0x03a4[12];
    uint32_t    m_fSolverRow0;    // +0x03b0  R:1  — solver row data 0
    uint32_t    m_fSolverRow1;    // +0x03b4  R:1  — solver row data 1
    uint8_t     _pad0x03b8[8];
    uint32_t    m_fSolverRow2;    // +0x03c0  R:1  — solver row data 2
    uint32_t    m_fSolverRow3;    // +0x03c4  R:1  — solver row data 3
    uint8_t     _pad0x03c8[8];
    uint32_t    m_fSolverRow4;    // +0x03d0  R:1  — solver row data 4
    uint32_t    m_fSolverRow5;    // +0x03d4  R:1  — solver row data 5
    uint8_t     _pad0x03d8[380];
    uint32_t    m_nWarmStartFlg;  // +0x0554  R:1  — warm start flag
    uint8_t     _pad0x0558[16];
    uint32_t    m_nWarmStartData; // +0x0568  R:1  — warm start data
    uint8_t     _pad0x056c[276];
    uint32_t    m_nConstraints;   // +0x0680  R:6 W:1  — constraint count
    uint8_t     _pad0x0684[8728];
    uint32_t    m_nLargeState;    // +0x289c  R:1  — large state tracking
    uint8_t     _pad0x28a0[1108];
    uint32_t    m_nFinalState;    // +0x2cf4  R:1  — final state tracking

    virtual ~phJoint3Dof();                       // [0] @ 0x822551C8
    virtual void ScalarDtor(int flags);           // [1] @ 0x822526C8
    virtual void vfn_3();                         // [3] @ 0x822520C0
    virtual void vfn_4();                         // [4] @ 0x822522E0
    virtual void vfn_5();                         // [5] @ 0x82252440
    virtual void vfn_6();                         // [6] @ 0x82252508
    virtual void vfn_7();                         // [7] @ 0x82252790
    virtual void vfn_8();                         // [8] @ 0x82252928
    virtual void vfn_9();                         // [9] @ 0x82252AA8
    virtual void vfn_10();                        // [10] @ 0x82252B68
    virtual void vfn_11();                        // [11] @ 0x82252C10
    virtual void vfn_12();                        // [12] @ 0x82253358
    virtual void vfn_13();                        // [13] @ 0x82251200
    virtual void vfn_14();                        // [14] @ 0x82251268
    virtual void vfn_17();                        // [17] @ 0x82255340
    virtual void vfn_18();                        // [18] @ 0x82253460
    virtual void vfn_19();                        // [19] @ 0x82253BB8
    virtual void vfn_20();                        // [20] @ 0x822539A8
    virtual void vfn_21();                        // [21] @ 0x82253D38
    virtual void vfn_22();                        // [22] @ 0x82254150
    virtual void vfn_23();                        // [23] @ 0x82254B40
    virtual void vfn_24();                        // [24] @ 0x82254958
    virtual void vfn_25();                        // [25] @ 0x82254D28
    virtual void vfn_26();                        // [26] @ 0x82254D90
    virtual void vfn_27();                        // [27] @ 0x82254F78
    virtual void vfn_28();                        // [28] @ 0x82254DF8
    virtual void vfn_29();                        // [29] @ 0x822550F8
    virtual void vfn_30();                        // [30] @ 0x82255160
    virtual void vfn_31();                        // [31] @ 0x82253920

    // Non-virtual methods
    void SetDampingAndStiffness(float arg1, float arg2);
    void SetLimitAtIndex(int index, float val);
    void AccumulateForces(int index, float* outVec);
    void AccumulateTorques(int index, float* outVec);
    void GetLowerLimit(int index, float* outVec);
    void GetUpperLimit(int index, float* outVec);
    void ComputeJacobian();
    void SetLimits();
};

} // namespace rage
