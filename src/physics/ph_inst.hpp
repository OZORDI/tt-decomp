/**
 * ph_inst.hpp — physics instance declarations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rage {

// ── rage::phInst  [vtable @ 0x8205991C] ──────────────────────────────────────
//
// Core physics instance. Holds transform, bound data, and simulation state.
// The struct is very large (~0x506C bytes) reflecting full articulated-body state.
struct phInst {
    void**      vtable;           // +0x00

    uint8_t     m_nInstFlags;     // +0x0001  R:3  — instance flags byte
    uint32_t    m_pBound;         // +0x0004  R:28 W:21  — pointer to phBound
    uint8_t     m_nInstPadByte;   // +0x0005  R:1  — padding byte
    uint64_t    m_pDestructor;    // +0x0008  R:52 W:15  — destructor callback
    uint8_t     m_nDestructorHi;  // +0x0009  R:1  — destructor high byte
    uint32_t    m_nRefCount;      // +0x000c  R:19 W:11  — atomic reference count
    uint64_t    m_CriticalSection; // +0x0010  R:12 W:8  — mutex for Lock/Unlock
    uint32_t    m_pBoundData;     // +0x0014  R:7 W:5   — secondary bound data ptr
    uint8_t     m_nBoundDataHi;   // +0x0015  W:3  — bound data high bytes
    uint64_t    m_pDirtyFlags;    // +0x0018  R:10 W:6  — dirty flag tracking
    uint8_t     m_nDirtyHi;       // +0x0019  R:1  — dirty flags high byte
    uint16_t    m_nDirtyPad;      // +0x001a  R:1  — dirty flags padding
    uint32_t    m_nLayerMask;     // +0x001c  R:4 W:3  — physics layer mask
    uint32_t    m_nFlags;         // +0x0020  R:7 W:4   — packed flags (physics layer bits 6-9)
    uint32_t    m_pBoundResource; // +0x0024  R:8 W:3   — page-aligned bound resource ptr
    uint16_t    m_nResourceHi;    // +0x0026  R:1  — resource high byte
    uint64_t    m_pGroupData;     // +0x0028  R:3 W:2  — group data ptr
    uint16_t    m_nGroupDataHi;   // +0x002a  R:1  — group data high byte
    uint32_t    m_nStatusFlags;   // +0x002c  R:12 W:10  — status flags word
    uint64_t    m_pPositionVec;   // +0x0030  R:4 W:11  — position vector ptr
    uint32_t    m_pRotationQuat;  // +0x0034  R:3 W:5  — rotation quaternion ptr
    uint64_t    m_pOwner;         // +0x0038  R:37 W:8  — pointer to owner/parent object
    uint8_t     m_nOwnerHi;       // +0x003b  R:1  — owner ptr high byte
    uint32_t    m_nSimState;      // +0x003c  R:8 W:7  — simulation state
    uint16_t    m_nSimFlags;      // +0x003e  R:5 W:4  — simulation flags
    uint64_t    m_pArchetype;     // +0x0040  R:7 W:10  — archetype (shared phys properties)
    uint32_t    m_nDataIndex;     // +0x0044  R:8 W:7   — index into physics data table
    uint8_t     m_nDataIndexHi;   // +0x0045  R:2 W:1  — data index high byte
    uint64_t    m_pSimulator;     // +0x0048  R:12 W:12 — simulator / physics world ptr
    uint32_t    m_pBoundShape;    // +0x004c  R:10 W:4  — bound shape for SetBoundScale
    uint64_t    m_pMotionState;   // +0x0050  R:4 W:6  — motion state ptr
    uint32_t    m_nMotionStateHi; // +0x0054  R:1  — motion state high byte
    uint64_t    m_pBroadphaseNode;// +0x0058  R:7 W:3  — broadphase node ptr
    uint32_t    m_fMassInv;       // +0x0060  R:9 W:2  — inverse mass
    uint32_t    m_fFriction;      // +0x0064  R:5 W:2  — friction coefficient
    uint32_t    m_fRestitution;   // +0x0068  R:5 W:5  — restitution coefficient
    uint32_t    m_fDamping;       // +0x006c  R:2 W:2  — damping coefficient
    uint32_t    m_fColliderPosX;  // +0x0070  R:1  — collider position X W:2
    uint32_t    m_fLinearDamping; // +0x0074  R:5 W:6  — linear damping
    uint32_t    m_fAngularDamping;// +0x0078  R:8 W:3  — angular damping
    uint32_t    m_fMaxAngVel;     // +0x007c  R:4 W:3  — max angular velocity
    uint32_t    m_fBuoyancy;      // +0x0080  R:3 W:1  — buoyancy factor
    uint8_t     _pad0x0084[12];
    uint8_t     m_fGeomSurfArea;  // +0x0090  W:1  — precomputed surface area
    uint8_t     _pad0x0091[83];
    uint16_t    m_nBoneCount;     // +0x00e4  R:2  — bone count
    uint8_t     _pad0x00e6[34];
    uint32_t    m_fInertiaTensXX; // +0x0108  R:1  — inertia tensor XX
    uint32_t    m_fInertiaTensYY; // +0x010c  R:1  — inertia tensor YY
    uint32_t    m_fInertiaTensZZ; // +0x0110  R:1  — inertia tensor ZZ
    uint32_t    m_fInertiaTensWW; // +0x0114  R:1  — inertia tensor WW
    uint64_t    m_pConstraintList;// +0x0118  R:2  — constraint list ptr
    uint32_t    m_nCollisionGroup; // +0x011c  R:2 W:2  — collision group ID
    uint8_t     _pad0x0120[8];
    uint64_t    m_pContactCallbk; // +0x0128  W:1  — contact callback ptr
    uint32_t    m_nContactFilter; // +0x0130  W:1  — contact filter word
    uint8_t     m_nContactFlags;  // +0x0134  W:1  — contact flags byte
    uint32_t    m_pEventCallback; // +0x0138  W:1  — event callback ptr
    uint8_t     _pad0x013c[8];
    uint32_t    m_fSleepEnergy;   // +0x0144  R:2 W:3  — sleep energy threshold
    uint32_t    m_fSleepTimer;    // +0x0148  R:2 W:3  — sleep timer
    uint32_t    m_nSleepFlags;    // +0x014c  W:1  — sleep flags
    uint32_t    m_fVelocityX;     // +0x0150  W:2  — linear velocity X
    uint32_t    m_fVelocityY;     // +0x0154  W:2  — linear velocity Y
    uint32_t    m_fVelocityZ;     // +0x0158  W:2  — linear velocity Z
    uint32_t    m_fVelocityW;     // +0x015c  W:2  — linear velocity W (pad)
    uint32_t    m_fAngVelocityX;  // +0x0160  W:2  — angular velocity X
    uint32_t    m_fAngVelocityY;  // +0x0164  W:2  — angular velocity Y
    uint32_t    m_fAngVelocityZ;  // +0x0168  W:2  — angular velocity Z
    uint32_t    m_fAngVelocityW;  // +0x016c  W:2  — angular velocity W (pad)
    uint32_t    m_fAccelerationX; // +0x0170  R:2 W:1  — acceleration X
    uint32_t    m_fAccelerationY; // +0x0174  R:6 W:3  — acceleration Y
    uint8_t     _pad0x0178[16];
    uint32_t    m_pTransform;     // +0x0188  R:2 W:8  — pointer to transform matrix
    uint64_t    m_pPrevTransform; // +0x0190  W:2  — previous transform ptr
    uint64_t    m_pInterpTransfrm;// +0x0198  W:1  — interpolated transform ptr
    uint32_t    m_nTransformFlags;// +0x01a0  W:2  — transform flags
    uint32_t    m_nTransformState;// +0x01a4  W:2  — transform state
    uint32_t    m_nCachedFlags;   // +0x01a8  R:1  — cached flags
    uint32_t    m_nWorldFlags;    // +0x01b0  R:1  — world placement flags
    uint8_t     _pad0x01b4[8];
    uint32_t    m_nCollisionMask; // +0x01bc  R:1 W:2  — collision filter bitmask
    uint32_t    m_nUserData;      // +0x01c0  R:1 W:2  — user-defined data word
    uint8_t     _pad0x01c4[40];
    uint32_t    m_nArchetypeIdx;  // +0x01ec  R:1  — archetype index
    uint16_t    m_nBoneIdx;       // +0x01f0  R:1  — bone index
    uint16_t    field_0x01f2;     // +0x01f2  R:1
    uint8_t     m_nSimFlags2;     // +0x01f4  R:2  — simulation flags 2
    uint8_t     _pad0x01f5[15];
    uint8_t     m_nJointState;    // +0x0204  R:1  — joint state byte
    uint16_t    m_nJointCount;    // +0x0206  R:2  — joint count
    uint16_t    m_nJointFlags;    // +0x0208  W:1  — joint flags
    uint8_t     m_nJointInit;     // +0x020c  W:1  — joint init flag
    uint8_t     m_nCollisionLayer;// +0x020d  R:2  — collision layer
    uint8_t     _pad0x020e[14];
    uint32_t    m_nArticState;    // +0x021c  R:2 W:2  — articulated state
    uint16_t    m_nArticFlags;    // +0x0220  R:2 W:1  — articulated flags
    uint32_t    m_nArticData;     // +0x0224  R:2  — articulated data
    uint8_t     _pad0x0228[916];
    uint32_t    m_nConstraintCnt; // +0x05bc  R:2 W:1  — constraint count
    uint32_t    m_nConstraintFlg; // +0x05c0  W:3  — constraint flags
    uint32_t    m_pJointArray;    // +0x05c4  R:5 W:3  — joint array ptr
    uint32_t    m_nJointArraySz;  // +0x05c8  R:3 W:4  — joint array size
    uint32_t    m_nJointArrayFlg; // +0x05cc  R:1 W:2  — joint array flags
    uint8_t     _pad0x05d0[8896];
    uint32_t    m_fWorldPosX;     // +0x2890  R:2  — world position X
    uint32_t    m_fWorldPosY;     // +0x2894  R:2  — world position Y
    uint8_t     _pad0x2898[41];
    uint8_t     m_nWorldState;    // +0x28c1  R:1  — world state byte
    uint8_t     m_nWorldActive;   // +0x28c2  R:1 W:1  — world active flag
    uint8_t     _pad0x28c3[9];
    uint32_t    m_nWorldEnable;   // +0x28cc  R:1 W:1  — world enable flag
    uint8_t     _pad0x28d0[2496];
    uint32_t    m_nPhysicsState;  // +0x3290  R:1 W:1  — physics state flag
    uint8_t     _pad0x3294[588];
    uint32_t    m_pSkeletonData;  // +0x34e0  R:3  — skeleton data ptr
    uint32_t    m_nSkeletonSize;  // +0x34e4  R:3  — skeleton data size
    uint8_t     _pad0x34e8[452];
    uint32_t    m_nAnimState0;    // +0x36ac  R:1  — animation state
    uint32_t    m_nAnimState1;    // +0x36b0  R:1  — animation state
    uint32_t    m_nAnimState2;    // +0x36b4  R:1  — animation state
    uint32_t    m_nAnimFlags;     // +0x36b8  R:2  — animation flags
    uint32_t    m_nAnimIndex;     // +0x36bc  R:1  — animation index
    uint32_t    m_fAnimBlend;     // +0x36c0  R:1 W:3  — animation blend weight
    uint32_t    m_fAnimSpeed;     // +0x36c4  R:4 W:1  — animation speed
    uint32_t    m_fAnimTime;      // +0x36c8  R:2 W:2  — animation time
    uint32_t    m_nAnimFrame;     // +0x36cc  R:1  — animation frame
    uint8_t     _pad0x36d0[6416];
    uint32_t    m_pRenderData;    // +0x4fe0  R:4  — render data ptr
    uint8_t     _pad0x4fe4[136];
    uint32_t    m_nRenderFlags;   // +0x506c  R:2  — render flags

    virtual ~phInst();                            // [0] @ 0x82346400
    virtual void vfn_9();                         // [9] @ 0x8248D7C8
    virtual void vfn_10();                        // [10] @ 0x824829E0
    virtual void vfn_11();                        // [11] @ 0x82484018
    virtual void vfn_12();                        // [12] @ 0x82482A40
    virtual void vfn_13();                        // [13] @ 0x82494160
    virtual void vfn_14();                        // [14] @ 0x82482A90
    virtual void vfn_15();                        // [15] @ 0x8248D888
    virtual void vfn_16();                        // [16] @ 0x8248B8C8
    virtual void vfn_17();                        // [17] @ 0x8248D840
    virtual void vfn_18();                        // [18] @ 0x824840A0
    virtual void vfn_19();                        // [19] @ 0x8248B8D0
    virtual void vfn_20();                        // [20] @ 0x82484268
    virtual void vfn_21();                        // [21] @ 0x82483EB0
    virtual void vfn_22();                        // [22] @ 0x82483E30
    virtual void vfn_23();                        // [23] @ 0x82483FD8
    virtual void vfn_24();                        // [24] @ 0x82484650
    virtual void vfn_25();                        // [25] @ 0x82483F28
    virtual void vfn_32();                        // [32] @ 0x8248D758
    virtual void vfn_34();                        // [34] @ 0x8248D868
    virtual void vfn_35();                        // [35] @ 0x8248D848
    virtual void vfn_38();                        // [38] @ 0x8248D808
    virtual void vfn_39();                        // [39] @ 0x8248D818
    virtual void vfn_40();                        // [40] @ 0x8248D880
    virtual void vfn_42();                        // [42] @ 0x8248D860
    virtual void vfn_44();                        // [44] @ 0x8248D810
    virtual void vfn_45();                        // [45] @ 0x8248D820
    virtual void vfn_46();                        // [46] @ 0x8248E078
    virtual void vfn_48();                        // [48] @ 0x8247E2D0
    virtual void vfn_58();                        // [58] @ 0x8248D9C8
    virtual void vfn_59();                        // [59] @ 0x8248DA68
    virtual void vfn_60();                        // [60] @ 0x8248DA88
    virtual void vfn_61();                        // [61] @ 0x8248DAA8
    virtual void vfn_62();                        // [62] @ 0x8248DAC8
    virtual void vfn_63();                        // [63] @ 0x8248DAE8
    virtual void vfn_64();                        // [64] @ 0x82487FD8
    virtual void vfn_65();                        // [65] @ 0x82488028
    virtual void vfn_66();                        // [66] @ 0x8248DB48
    virtual void vfn_67();                        // [67] @ 0x8248DB68
    virtual void vfn_68();                        // [68] @ 0x8248DB88
    virtual void vfn_69();                        // [69] @ 0x8248DBA8
    virtual void vfn_71();                        // [71] @ 0x82488480
    virtual void vfn_74();                        // [74] @ 0x82487A20
    virtual void vfn_75();                        // [75] @ 0x824879A0
    virtual void vfn_76();                        // [76] @ 0x82487890
    virtual void vfn_77();                        // [77] @ 0x82487840
    virtual void vfn_78();                        // [78] @ 0x82487AA8
    virtual void vfn_79();                        // [79] @ 0x82487CE0
    virtual void vfn_80();                        // [80] @ 0x82487E60

    // Non-virtual methods. The original address of each is given in ph_instances.cpp.
    void* GetBoundPtr();
    void* GetField14();
    void SetField9(void* value);
    void SetField11(void* value);
    void SetUnk11C(uint32_t value);
    uint32_t GetUnk11C();
    void SetUnk1BC(uint32_t value);
    uint32_t GetUnk1BC();
    void SetUnk1C0(uint32_t value);
    uint32_t GetUnk1C0();
    uint64_t GetUnk40();
    void* GetUnkCC();
    uint32_t GetErrorCode();
    int GetPhysicsLayer();
    int StoreSize(int* outSize);
    int StoreSizeConstant(uint32_t* outSize);
    int GetDescriptorStorageSize(uint32_t* outSize);

    void ForwardSlot23(void* arg);
    void ForwardSlot12(void* a, void* b);
    void AdjustorSlot1();
    void AdjustorSlot2(void* arg);
    void AdjustorSlot5();
    void AdjustorSlot6(void* arg);
    void DispatchTransformA(void* buffer, uint32_t bufferSize);
    void CopyCurrentTransform(void* buffer, uint32_t bufferSize);
    void CopyLastTransform(void* buffer, uint32_t bufferSize);
    void CallVfn12ThenInit();

    void ZeroFieldRange();
    void ZeroFieldRanges();
    int ConditionalStore(int selector, uint32_t valueA, uint32_t valueB);
    int SetIndexedFlag();
    int ClearIndexedFlag();
    void ClearSubStatePtr();
    void InitVtableAndCleanup();
    void InitWithParam(void* param);

    void Release();
    void AtomicDecrementAndCallback();

    static int GetU16Delta(const uint16_t* a, const uint16_t* b);
    static void LoadGlobalAndCall();
};

// ── rage::phInstStatic ───────────────────────────────────────────────────────
struct phInstStatic {
    void**      vtable;           // +0x00

    void ClearMotionState();
    void ClearAllMotion();
};

// ── rage::phInstBehavior  [vtable @ 0x82065080] ──────────────────────────────
struct phInstBehavior {
    void**      vtable;           // +0x00

    virtual ~phInstBehavior();    // [0] @ 0x82382560
};

} // namespace rage

// Free functions defined in ph_instances.cpp.
void phInst_D020_w(void* container);
void phInst_5910_p39(void* object);
int phInst_5938_p39(void* object, uint32_t* outSize);
int phInst_5980_p39(void* params, void* allocator, uint32_t* outObject);
void phInst_6158_p39(void* object);
int phInst_9070_p42(const void* object, uint32_t* outSize);
void phInst_92F8_p42(void* a, void* b, void* c, void* d, void* e);
void phInst_9310_p42(rage::phInst* inst);
void phInst_AC00_2hr();
int phInst_0800_2h(void* unused0, void* unused1, void* params, void* allocator);
void phInst_A3A0_p33(void* list);
void ph_FC68_h(void* listPair);
extern "C" uint32_t phInst_BFB8_2hr(void* object);
