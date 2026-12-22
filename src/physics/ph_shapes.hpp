/**
 * ph_shapes.hpp — collision bound class declarations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace rage {

// ── rage::phBound  [vtable @ 0x82057EF4] ─────────────────────────────────────
// Confirmed methods: Load_v110
struct phBound {
    void**      vtable;           // +0x00

    virtual void SetType(uint8_t type);                     // [1] @ 0x8228CE18
    virtual uint8_t GetType();                              // [2] @ 0x8228CE20
    virtual void CalcAABB();                                // [3] @ 0x8228D0E8  — transform AABB by matrix
    virtual void SetCentroidOffset(const float* centroid);  // [6] @ 0x8228D178  — store centroid, set flag
    virtual void GetInertia(float* outInertiaXYZ);          // [9] @ 0x8228CE38  — write inertia to output
    virtual void DebugDraw();                               // [14] @ 0x8228D2F0 — draw via display object
    virtual int  CastRay(const void* ray, void* hitOut);    // [25] @ 0x8228D450 — ray/bound intersection
    virtual int  CollideDispatch(void* other);              // [27] @ 0x8228D978 — dispatch by collision type
    virtual float GetMargin(void*, bool useOuter);          // [33] @ 0x8228D9F8
    virtual void CopyFrom(const phBound* src);              // [34] @ 0x8228DA18 — copy bound from source
    virtual phBound* Clone();                               // [35] @ 0x8228DB08 — allocate and copy bound
    virtual void LoadFromStream();                          // [37] @ 0x8228D438 — load bound version 110

    // debug string: "phBound::Load_v110 - not defined for this bound type (%d)"
    void Load_v110();

    // Per-shape allocator dispatch — @ 0x8228C1F0 (460B switch on type id).
    // Returns a heap-allocated concrete phBound subclass for the given type
    // byte, with its shape-specific constructor already invoked.
    static phBound* AllocateByType(uint8_t boundType);
};

// ── rage::phBoundBox  [vtable @ 0x82058B8C] ──────────────────────────────────
// Confirmed methods: FindImpactsToBox
// Field hints: m_maxImpacts:int
struct phBoundBox {
    void**      vtable;           // +0x00

    uint32_t    m_nBoundType;     // +0x0004  R:10 W:1 — bound type ID
    uint8_t     m_bHasOffset;     // +0x0005  R:2 W:1  — centroid offset present
    uint8_t     m_nMaterialFlags; // +0x0006  W:2      — material flag bits
    uint32_t    m_nFaceCount;     // +0x0008  R:11 W:2 — number of faces
    uint32_t    m_nEdgeCount;     // +0x000c  W:1      — number of edges
    uint32_t    m_vCentroidX;     // +0x0010  R:1      — centroid X
    uint32_t    m_vCentroidY;     // +0x0014  R:1      — centroid Y
    uint32_t    m_vCentroidZ;     // +0x0018  R:1      — centroid Z
    uint32_t    m_vExtentMinX;    // +0x0020  R:1      — AABB min X
    uint32_t    m_vExtentMinY;    // +0x0024  R:1      — AABB min Y
    uint32_t    m_vExtentMinZ;    // +0x0028  R:1      — AABB min Z
    uint8_t     _pad0x002c[52];
    uint16_t    m_nRefCount;      // +0x0060  W:1      — reference count
    uint8_t     _pad0x0062[12];
    uint32_t    m_pVertices;      // +0x0070  R:3 W:1  — vertex array ptr
    uint32_t    m_pFaceIndices;   // +0x0078  R:2 W:1  — face index array ptr
    uint8_t     _pad0x007c[24];
    uint32_t    m_nVertexCount;   // +0x0094  R:2      — number of vertices
    uint32_t    m_nIndexCount;    // +0x0098  R:2      — number of indices
    uint32_t    m_pMaterials;     // +0x00a0  R:1      — material array ptr
    uint32_t    m_pCurrentMaterial;// +0x00a4  R:1     — current material ptr
    uint32_t    m_nMaterialCount; // +0x00a8  R:1      — number of materials
    uint8_t     _pad0x00ac[324];
    uint32_t    m_maxImpacts;     // +0x01f0  R:4 W:2 — max collision impacts
    uint8_t     _pad0x01f4[22944];
    uint32_t    m_nBoxImpactIdx;  // +0x5b94  W:2  — impact write index

    virtual void SetCentroidOffset();     // [6] @ 0x822A77E0
    virtual void TranslateAndDispatch(); // [7] @ 0x822A7898
    virtual void GetVolume();            // [8] @ 0x822A6A10
    virtual void GetSupportPoint();      // [9] @ 0x822A7AA0
    virtual void UpdateBound();          // [11] @ 0x822A69E0
    virtual void GetMaterialIndex();     // [12] @ 0x822A6A00
    virtual void SetMaterialIndex();     // [13] @ 0x822A6A08
    virtual void ContainsPoint();        // [18] @ 0x822AACF0
    virtual void TestSegment();          // [19] @ 0x822AAEB0
    virtual void TestMovingSphere();     // [20] @ 0x822AB018
    virtual void TestAABBOverlap();      // [21] @ 0x822AB2E0
    virtual void TestSweep();            // [22] @ 0x822ABA68
    virtual void CollideVsBound();       // [28] @ 0x822A7B10
    virtual void ComputeSupportDistance(); // [33] @ 0x822A7A00
    virtual void CopyFrom();             // [34] @ 0x822B99F0
    virtual void Deserialize();          // [36] @ 0x822A75D0
    virtual void RecalcBounds();         // [37] @ 0x822A78D0

    // debug string: "phBoundBox::FindImpactsToBox() -- MAX_NUM_IMPACTS %d exceeded"
    void FindImpactsToBox();
};

// ── rage::phBoundCapsule  [vtable @ 0x82058AAC] ───────────────────────────────
struct phBoundCapsule {
    void**      vtable;           // +0x00

    uint8_t     m_nBoundFlags;    // +0x0001  R:1  — bound-level flags
    uint32_t    m_nType;          // +0x0004  R:72 W:20  — bound type / flags
    uint8_t     m_bHasOffset;     // +0x0005  R:5 W:1  — set when center has non-zero offset
    uint8_t     m_nPadFlags;      // +0x0006  W:2  — padding/alignment flags
    uint8_t     m_bHasTransform;  // +0x0007  R:1  — checked before applying world transform
    uint64_t    m_fAABBMinX;      // +0x0008  R:59 W:21  — AABB min X (packed)
    uint32_t    m_fAABBMinY;      // +0x000c  R:20 W:10  — AABB min Y
    uint32_t    m_fAABBMinZ;      // +0x0010  R:14 W:8  — AABB min Z
    uint8_t     m_nAABBMinZHi;    // +0x0011  W:3  — high byte overlap
    uint8_t     m_nAABBPad0;      // +0x0012  R:1 W:2  — AABB padding
    uint8_t     m_nAABBPad1;      // +0x0013  R:2  — AABB padding
    uint32_t    m_fAABBMaxX;      // +0x0014  R:24 W:6  — AABB max X
    uint32_t    m_fAABBMaxY;      // +0x0018  R:20 W:8  — AABB max Y
    uint8_t     m_nAABBMaxYHi;    // +0x0019  R:1  — high byte overlap
    uint32_t    m_fAABBMaxZ;      // +0x001c  R:20 W:6  — AABB max Z
    uint16_t    m_nAABBMaxZHi;    // +0x001e  W:1  — high bytes overlap
    uint32_t    m_fExtentX;       // +0x0020  R:13 W:5  — X half-extent
    uint16_t    m_nExtentFlags;   // +0x0022  R:27 W:2  — extent flags / packed data
    uint32_t    m_fExtentY;       // +0x0024  R:14 W:13  — Y half-extent
    uint32_t    m_fExtentZ;       // +0x0028  R:19 W:21  — Z half-extent
    uint8_t     m_nExtentPad;     // +0x002a  W:1  — extent padding
    uint32_t    m_pOwnerBound;    // +0x002c  R:13 W:3  — owner/parent bound ptr
    uint32_t    m_vCenterX;       // +0x0030  R:15 W:4  — center position X
    uint32_t    m_vCenterY;       // +0x0034  R:10 W:3  — center position Y
    uint32_t    m_vCenterZ;       // +0x0038  R:7 W:3   — center position Z
    uint8_t     m_nCenterW;       // +0x0039  R:1 W:1  — centroid W component
    uint32_t    m_fCGOffsetX;     // +0x003c  R:13 W:4  — CG offset X
    uint32_t    m_fCGOffsetY;     // +0x0040  R:9 W:4  — CG offset Y
    uint32_t    m_fCGOffsetZ;     // +0x0044  R:3 W:2  — CG offset Z
    uint32_t    m_fCGOffsetW;     // +0x0048  W:2  — CG offset W (padding)
    uint32_t    m_fInertiaScaleX; // +0x004c  W:2  — inertia scale X
    uint32_t    m_fInertiaX;      // +0x0050  R:8 W:3  — inertia tensor X
    uint32_t    m_fInertiaY;      // +0x0054  R:2 W:3  — inertia tensor Y
    uint32_t    m_fInertiaZ;      // +0x0058  R:3 W:3  — inertia tensor Z
    uint32_t    m_fInertiaW;      // +0x005c  R:1 W:3  — inertia tensor W (padding)
    uint32_t    m_fMarginX;       // +0x0060  R:7 W:5  — collision margin X
    uint32_t    m_fMarginY;       // +0x0064  R:2 W:2  — collision margin Y
    uint32_t    m_fMarginZ;       // +0x0068  R:2 W:3  — collision margin Z
    uint32_t    m_fMarginW;       // +0x006c  R:1 W:4  — collision margin W
    uint16_t    m_nPolygonCount;  // +0x006e  R:7 W:2  — polygon/face count
    uint32_t    m_pVertices;      // +0x0070  R:17 W:2  — vertex array ptr (or halfHeight for capsule)
    uint32_t    m_pNormals;       // +0x0074  R:7 W:3  — normal array ptr
    uint32_t    m_pFaceIndices;   // +0x0078  R:3 W:2  — face index array ptr
    uint32_t    m_pEdgeData;      // +0x007c  R:1 W:1  — edge data ptr
    uint32_t    m_fRadius;        // +0x0080  R:12 W:1  — capsule radius (float as uint32)
    uint32_t    m_fHalfHeight;    // +0x0084  R:2 W:1  — capsule half-height
    uint32_t    m_fLength;         // +0x0088  R:1  — capsule length
    uint32_t    m_fVolume;        // +0x008c  R:7 W:1  — precomputed volume
    uint32_t    m_fSurfaceArea;   // +0x0090  R:8 W:1  — precomputed surface area
    uint32_t    m_nVertexCount;   // +0x0094  R:2 W:1  — number of vertices
    uint32_t    m_nEdgeCount;     // +0x0098  R:4 W:1  — edge count
    uint16_t    m_nEdgePad;       // +0x009a  W:1  — edge count padding
    uint32_t    m_nFaceStride;    // +0x009c  R:2 W:2  — face data stride
    uint8_t     m_nVertexStride;  // +0x009d  R:1  — vertex data stride
    uint8_t     m_nNormalStride;  // +0x009e  W:3  — normal data stride
    uint32_t    m_pMaterials;     // +0x00a0  R:2 W:1  — pointer to material array
    uint32_t    m_pCurrentMaterial; // +0x00a4  R:3 W:1  — current material pointer
    uint64_t    m_nMaterialCount; // +0x00a8  R:2 W:1  — material count (uint8 low byte)
    uint32_t    m_pMaterialFlags; // +0x00ac  R:2  — material flags ptr
    uint64_t    m_pCollisionData; // +0x00b0  R:2 W:2  — collision data ptr
    uint32_t    m_nCollisionSize; // +0x00b4  R:1  — collision data size
    uint64_t    m_pDisplayObject; // +0x00b8  R:1 W:2  — debug display object ptr
    uint32_t    m_nMaterialIndex; // +0x00c0  R:8 W:4  — active material index
    uint8_t     m_nStreamFlags0;  // +0x00c8  W:1  — stream deserialization flag
    uint8_t     m_nStreamFlags1;  // +0x00c9  W:1  — stream deserialization flag
    uint16_t    m_nStreamFlags2;  // +0x00ca  W:1  — stream deserialization flag
    uint32_t    m_nBoundVersion;  // +0x00cc  R:1 W:1  — bound format version
    uint32_t    m_nSerialFlags0;  // +0x00d0  W:1  — serialization flag
    uint16_t    m_nSerialFlags1;  // +0x00d2  W:1  — serialization flag
    uint32_t    m_fCollisionExtX; // +0x00d4  W:5  — collision extent X
    uint32_t    m_fCollisionExtY; // +0x00d8  R:1 W:5  — collision extent Y
    uint32_t    m_fCollisionExtZ; // +0x00dc  W:4  — collision extent Z
    uint8_t     m_nCollisionExtHi;// +0x00dd  W:1  — collision extent high byte
    uint8_t     m_nCollisionPad;  // +0x00de  W:1  — collision extent padding
    uint32_t    m_fCollisionMinX; // +0x00e0  W:2  — collision AABB min X
    uint32_t    m_fCollisionMinY; // +0x00e4  R:3 W:8  — collision AABB min Y
    uint8_t     m_nCollisionMinHi;// +0x00e5  W:1  — collision min high byte
    uint32_t    m_fCollisionMinZ; // +0x00e8  W:3  — collision AABB min Z
    uint32_t    m_fCollisionMaxX; // +0x00ec  W:4  — collision AABB max X
    uint8_t     m_nCollisionMaxHi;// +0x00ed  W:1  — collision max high byte
    uint8_t     m_nCollisionMaxPd;// +0x00ee  W:1  — collision max padding
    uint32_t    m_fCollisionMaxY; // +0x00f0  W:4  — collision AABB max Y
    uint32_t    m_fCollisionMaxZ; // +0x00f4  R:6 W:4  — collision AABB max Z
    uint32_t    m_nBoundState0;   // +0x00f8  W:3  — bound state data
    uint32_t    m_nBoundState1;   // +0x00fc  R:3 W:3  — bound state data
    uint32_t    m_vAxisTop;       // +0x0100  R:15 W:2  — capsule axis top endpoint
    uint32_t    m_vAxisTopY;      // +0x0104  R:1 W:2  — axis top Y
    uint32_t    m_vAxisTopZ;      // +0x0108  R:1 W:2  — axis top Z
    uint32_t    m_vAxisTopW;      // +0x010c  R:5 W:2  — axis top W (padding)
    uint32_t    m_vAxisBotX;      // +0x0110  R:1 W:3  — axis bottom X
    uint32_t    m_vAxisBotY;      // +0x0114  R:2 W:4  — axis bottom Y
    uint32_t    m_vAxisBotZ;      // +0x0118  R:2 W:3  — axis bottom Z
    uint32_t    m_vAxisBotW;      // +0x011c  W:2  — axis bottom W (padding)
    uint32_t    m_fTransformM00;  // +0x0120  W:5  — transform row 0 col 0
    uint32_t    m_fTransformM01;  // +0x0124  W:3  — transform row 0 col 1
    uint32_t    m_fTransformM02;  // +0x0128  R:1 W:4  — transform row 0 col 2
    uint8_t     m_nTransformPad;  // +0x0129  W:1  — transform padding
    uint32_t    m_fTransformM03;  // +0x012c  R:1 W:4  — transform row 0 col 3
    uint32_t    m_fTransformM10;  // +0x0130  W:1  — transform row 1 col 0
    uint32_t    m_fTransformM11;  // +0x0134  W:1  — transform row 1 col 1
    uint32_t    m_fTransformM12;  // +0x0138  W:1  — transform row 1 col 2
    uint32_t    m_fTransformM13;  // +0x013c  W:1  — transform row 1 col 3
    uint32_t    m_fTransformM20;  // +0x0140  R:12 W:1  — transform row 2 col 0
    uint32_t    m_fTransformM21;  // +0x0144  R:3 W:1  — transform row 2 col 1
    uint32_t    m_fTransformM22;  // +0x0148  R:2 W:1  — transform row 2 col 2
    uint32_t    m_fTransformM23;  // +0x014c  R:1 W:1  — transform row 2 col 3
    uint32_t    m_fTransformM30;  // +0x0150  R:1 W:1  — transform row 3 col 0
    uint32_t    m_fTransformM31;  // +0x0154  R:3 W:1  — transform row 3 col 1
    uint32_t    m_fTransformM32;  // +0x0158  R:2 W:1  — transform row 3 col 2
    uint32_t    m_fTransformM33;  // +0x015c  R:3 W:1  — transform row 3 col 3
    uint32_t    m_fInvTransM00;   // +0x0160  W:1  — inverse transform row 0
    uint32_t    m_fInvTransM01;   // +0x0164  R:1 W:1  — inverse transform
    uint32_t    m_fInvTransM02;   // +0x0168  R:1 W:1  — inverse transform
    uint32_t    m_fInvTransM03;   // +0x016c  R:1 W:1  — inverse transform
    uint32_t    m_fInvTransM10;   // +0x0170  R:1 W:1  — inverse transform
    uint32_t    m_fInvTransM11;   // +0x0174  W:2  — inverse transform
    uint32_t    m_fInvTransM12;   // +0x0178  W:1  — inverse transform
    uint32_t    m_fInvTransM13;   // +0x017c  W:1  — inverse transform
    uint32_t    m_fInvTransM21;   // +0x0184  R:2 W:3  — inverse transform
    uint32_t    m_fInvTransM22;   // +0x0188  R:1 W:3  — inverse transform
    uint32_t    m_nCollisionState; // +0x018c  W:18  — collision state (heavy write)
    uint32_t    m_nCollisionPairA; // +0x0190  R:1 W:1  — collision pair A
    uint32_t    m_nCollisionPairB; // +0x0194  R:1 W:1  — collision pair B
    uint32_t    m_nImpactState;   // +0x0198  W:5  — impact state (heavy write)
    uint32_t    m_nImpactData0;   // +0x019c  W:1  — impact data
    uint32_t    m_nImpactData1;   // +0x01a0  W:1  — impact data
    uint32_t    m_nImpactData2;   // +0x01a4  W:1  — impact data
    uint32_t    m_nImpactData3;   // +0x01a8  W:1  — impact data
    uint32_t    m_nImpactData4;   // +0x01ac  W:1  — impact data
    uint32_t    m_nImpactData5;   // +0x01b0  W:1  — impact data
    uint32_t    m_nImpactData6;   // +0x01b4  W:1  — impact data
    uint32_t    m_nContactFlags;  // +0x01b8  W:2  — contact flags
    uint32_t    m_fContactPointX; // +0x01bc  R:2 W:3  — contact point X
    uint32_t    m_fContactPointY; // +0x01c0  R:4 W:3  — contact point Y
    uint32_t    m_fContactPointZ; // +0x01c4  R:1 W:6  — contact point Z
    uint32_t    m_pContactData;   // +0x01c8  R:17 W:6  — contact data ptr (most-read)
    uint32_t    m_nContactCount;  // +0x01cc  R:4 W:3  — contact count
    uint32_t    m_fContactNormX;  // +0x01d0  R:7 W:4  — contact normal X
    uint32_t    m_fContactNormY;  // +0x01d4  R:4 W:4  — contact normal Y
    uint32_t    m_fContactNormZ;  // +0x01d8  W:4  — contact normal Z
    uint32_t    m_fContactNormW;  // +0x01dc  W:4  — contact normal W
    uint32_t    m_fContactDepth;  // +0x01e0  W:1  — contact penetration depth
    uint32_t    m_nContactMaterial;// +0x01e4  W:1  — contact material index
    uint32_t    m_nSweepState;    // +0x01e8  W:6  — sweep test state
    uint32_t    m_nSweepResult;   // +0x01ec  W:1  — sweep test result
    uint32_t    m_fSweepFraction; // +0x01f0  R:2 W:3  — sweep fraction
    uint32_t    m_fSweepNormX;    // +0x01f4  W:2  — sweep normal X
    uint32_t    m_fSweepNormY;    // +0x01f8  W:2  — sweep normal Y
    uint32_t    m_fSweepNormZ;    // +0x01fc  W:2  — sweep normal Z
    uint32_t    m_fSweepPointX;   // +0x0200  R:1 W:2  — sweep hit point X
    uint32_t    m_fSweepPointY;   // +0x0204  R:1 W:3  — sweep hit point Y
    uint32_t    m_fSweepPointZ;   // +0x0208  R:1 W:1  — sweep hit point Z
    uint32_t    m_nSweepMaterial;  // +0x020c  W:1  — sweep material index
    uint8_t     _pad0x0210[12];
    uint32_t    m_nOverlapState0;  // +0x021c  W:1  — overlap test state
    uint32_t    m_nOverlapState1;  // +0x0220  W:1  — overlap test state
    uint32_t    m_nOverlapState2;  // +0x0224  W:1  — overlap test state
    uint32_t    m_nOverlapState3;  // +0x0228  W:1  — overlap test state
    uint32_t    m_nOverlapState4;  // +0x022c  W:1  — overlap test state
    uint32_t    m_nOverlapState5;  // +0x0230  W:1  — overlap test state
    uint32_t    m_nOverlapState6;  // +0x0234  W:1  — overlap test state
    uint32_t    m_nOverlapState7;  // +0x0238  W:1  — overlap test state
    uint32_t    m_nOverlapState8;  // +0x023c  W:1  — overlap test state
    uint32_t    m_nOverlapState9;  // +0x0240  W:1  — overlap test state
    uint16_t    m_nRayTestFlags;  // +0x0244  R:2 W:1  — ray test flags
    uint32_t    m_fRayTestDist;   // +0x0248  R:1 W:1  — ray test distance
    uint32_t    m_nRayTestResult;  // +0x024c  W:2  — ray test result
    uint32_t    m_nRayMaterial;    // +0x0254  W:1  — ray hit material index
    uint32_t    m_fRayHitNormX;   // +0x0258  W:2  — ray hit normal X
    uint32_t    m_fRayHitNormY;   // +0x025c  W:2  — ray hit normal Y
    uint32_t    m_fRayHitNormZ;   // +0x0260  W:1  — ray hit normal Z
    uint32_t    m_fRayHitPointX;  // +0x0264  W:1  — ray hit point X
    uint32_t    m_fRayHitPointY;  // +0x0268  W:1  — ray hit point Y
    uint32_t    m_fRayHitPointZ;  // +0x026c  W:1  — ray hit point Z
    uint32_t    m_nDebugFlags;    // +0x0270  W:2  — debug rendering flags
    uint8_t     _pad0x0274[28];
    uint32_t    m_nDebugColor;    // +0x0290  W:1  — debug render color
    uint8_t     _pad0x0294[32];
    uint32_t    m_nDebugLineWidth;// +0x02b4  W:1  — debug line width
    uint32_t    m_nDebugMode;     // +0x02b8  W:1  — debug display mode
    uint8_t     _pad0x02bc[20];
    uint32_t    m_fSegmentStartX; // +0x02d0  R:12 W:1  — segment test start X
    uint32_t    m_fSegmentStartY; // +0x02d4  R:12 W:1  — segment test start Y
    uint8_t     _pad0x02d8[12];
    uint32_t    m_fSegmentStartZ; // +0x02e4  W:1  — segment test start Z
    uint32_t    m_nSegmentFlags;  // +0x02e8  W:2  — segment test flags
    uint8_t     _pad0x02ec[36];
    uint32_t    m_nQueryFlags;    // +0x0310  W:1  — spatial query flags
    uint8_t     _pad0x0314[28];
    uint8_t     m_nClosestPtFlag0;// +0x0330  W:1  — closest point flag
    uint8_t     m_nClosestPtFlag1;// +0x0331  W:1  — closest point flag
    uint8_t     m_nClosestPtFlag2;// +0x0332  W:1  — closest point flag
    uint8_t     m_nClosestPtFlag3;// +0x0333  W:1  — closest point flag
    uint32_t    m_nClosestPtDist; // +0x0334  W:2  — closest point distance
    uint8_t     m_nClosestPtPad;  // +0x0335  W:1  — closest point padding
    uint32_t    m_pSphereTestData;// +0x0338  R:3  — sphere test data ptr
    uint32_t    m_nSphereTestRes; // +0x033c  W:1  — sphere test result
    uint32_t    m_fSphereTestDist;// +0x0340  R:1 W:1  — sphere test distance
    uint32_t    m_fSphereTestRad; // +0x0344  R:1 W:1  — sphere test radius
    uint32_t    m_nSphereTestMat; // +0x0348  W:1  — sphere test material
    uint8_t     _pad0x034c[24];
    uint32_t    m_fSweepAABBMinX; // +0x0364  R:1  — sweep AABB min X
    uint32_t    m_fSweepAABBMinY; // +0x0368  R:1  — sweep AABB min Y
    uint32_t    m_fSweepAABBMinZ; // +0x036c  R:1  — sweep AABB min Z
    uint32_t    m_fSweepAABBMinW; // +0x0370  R:1  — sweep AABB min W
    uint32_t    m_fSweepAABBMaxX; // +0x0374  R:1  — sweep AABB max X
    uint32_t    m_fSweepAABBMaxY; // +0x0378  R:1  — sweep AABB max Y
    uint32_t    m_fSweepAABBMaxZ; // +0x037c  R:1  — sweep AABB max Z
    uint32_t    m_fSweepAABBMaxW; // +0x0380  R:1  — sweep AABB max W
    uint8_t     _pad0x0384[190];
    uint8_t     m_nCollidePairIdx; // +0x0442  W:2  — collide pair index
    uint8_t     _pad0x0443[26];
    uint32_t    m_pCollideBound;  // +0x0460  R:1  — collide bound ptr
    uint8_t     _pad0x0464[5012];
    uint8_t     m_nImpactTableIdx;// +0x17f8  W:2  — impact table write index
    uint8_t     _pad0x17f9[3464];
    uint32_t    m_pCollideResult0;// +0x2584  R:2  — collide result ptr A
    uint8_t     _pad0x2588[32];
    uint32_t    m_pCollideResult1;// +0x25a8  R:2  — collide result ptr B
    uint8_t     _pad0x25ac[260];
    uint32_t    m_pCollideGrid;   // +0x26b0  R:1  — collide grid ptr
    uint8_t     _pad0x26b4[2480];
    uint32_t    m_nGridCellIdxA;  // +0x3064  W:1  — grid cell index A
    uint32_t    m_nGridCellIdxB;  // +0x306c  W:1  — grid cell index B
    uint8_t     _pad0x3070[36];
    uint32_t    m_nGridCellState; // +0x3094  W:1  — grid cell state
    uint8_t     _pad0x3098[16796];
    uint32_t    m_nTriangleData;  // +0x7234  R:1  — triangle data offset

    virtual void CalcAABB();              // [3] @ 0x822A30C8  — extends base with capsule extents
    virtual void TranslateAndDispatch(); // [7] @ 0x8233AB50
    virtual void GetVolume();            // [8] @ 0x822A2DB0
    virtual void GetSupportPoint();      // [9] @ 0x822A3258
    virtual void UpdateBound();          // [11] @ 0x822A2DE0
    virtual void GetMaterialIndex();     // [12] @ 0x8256FBD0
    virtual void SetMaterialIndex();     // [13] @ 0x822A2E00
    virtual void ContainsPoint();        // [18] @ 0x822A32B8 — test point inside capsule
    virtual void TestSegment();          // [19] @ 0x822A3490 — segment vs capsule
    virtual void TestMovingSphere();     // [20] @ 0x822A3648 — moving sphere vs capsule
    virtual void TestAABBOverlap();      // [21] @ 0x822A3948 — AABB overlap test
    virtual void TestSweep();            // [22] @ 0x822A3DB0 — sweep with contact gen
    virtual void GetClosestPoint();      // [23] @ 0x822A3C70 — closest point on capsule
    virtual void TestSphereOverlap();    // [24] @ 0x822A3B10 — sphere overlap test
    virtual void CollideVsBound();       // [28] @ 0x822A48D8 — capsule vs bound collision
    virtual void CollideVsCapsule();     // [29] @ 0x822A4DC8 — capsule vs capsule collision
    virtual void ComputeSupportDistance(); // [33] @ 0x822A3268
    virtual void CopyFrom();             // [34] @ 0x822A2F28 — copy capsule from source
    virtual void Deserialize();          // [36] @ 0x822A6828 — read data from stream
    virtual void RecalcBounds();         // [37] @ 0x822A2FE8 — recompute AABB extents

    // Non-virtual methods
    int32_t ComputeFixedPointDotProduct();  // @ 0x824C35C8
    float GetRadius() const;
    float ScaleRadius(float scale);
    void ComputeBounds(float scale, float* outMin, float* outMax);
    float ComputeExtent(float param1, float param2) const;
    void InitializeAxisAlignedX(float halfLength, float* outMatrix);
    void InitializeAxisAlignedY(float halfLength, float* outMatrix);
    void InitializeAxisAlignedZ(float halfLength, float* outMatrix);
    void TransformByDirection(float halfLength, const float* direction, float* outMatrix);
    void InitializeFromDirection(float halfLength, const float* direction, float* outMatrix);
    void ApplyTransform(const float* transform, const float* inPoints);
    void SetMaterialIndex(uint32_t index);
    uint32_t GetMaterialIndex() const;
    float GetVolume() const;
    void GetSupportPoint(void* direction, void* outPoint);
    void CopyFrom(const phBoundCapsule* source);
    int CheckValueSign() const;
    int CheckScaledValueSign() const;
    void SetupCapsuleFromState();
    float SumFloatArray(int count) const;
    void RotateVectors();
    void RotateVectorsAlt();
    int NormalizeVector2D(float* outVec) const;
    void LookupTableValues(void* outValues);
    void SetActiveState(int stateIndex);
    void DispatchCapsuleFromCamera(void* param1, void* param2);
    int32_t TestPointContainment(const float* point);
    void InitializeCapsule(float halfHeight, float radius);
    uint32_t GetPolygonCount() const;
    void SetPolygonCount(uint32_t count);
    void GetExtents(float* outExtents, const void* params);
    void RenderDebug();
    float CalculateVolume() const;
    void SetCentroidOffset(const float* offset);
    float GetBoundingDistance(const float* direction, uint8_t includeCenter) const;
    void ValidateAndSetExtents(const float* matrix);
    void GetJointLimitsForAxis(uint32_t jointIndex, uint32_t axis, float* outMin, float* outMax);
};

// ── rage::phBoundComposite  [vtable @ 0x82057FD4] ────────────────────────────
struct phBoundComposite {
    void**      vtable;           // +0x00

    uint32_t    m_nBoundType;     // +0x0004  R:32     — bound type flags
    uint8_t     m_bHasTransform;  // +0x0007  R:1      — has world transform
    uint32_t    m_nChildren;      // +0x0008  R:15 W:15 — child bound count
    uint8_t     m_nChildType;     // +0x000d  R:30     — child type flags (heavily read)
    uint32_t    m_pChildBounds;   // +0x0014  R:30     — child bound array ptr
    uint32_t    m_pChildTransforms;// +0x0018  R:30    — child transform array ptr
    uint32_t    m_pChildFlags;    // +0x001c  R:15 W:15 — child enabled flags array
    uint32_t    m_pChildData;     // +0x0024  R:15 W:15 — child data array
    uint32_t    m_pChildMaterials;// +0x0028  R:15     — child material indices
    uint8_t     _pad0x002c[8];
    uint32_t    m_nCompositeFlags;// +0x0034  R:7 W:11 — composite state flags
    uint8_t     _pad0x0038[40];
    uint16_t    m_nRefCount;      // +0x0060  W:1      — reference count
    uint8_t     _pad0x0062[12];
    uint32_t    m_pVertices;      // +0x0070  R:13 W:2 — vertex data ptr
    uint32_t    m_pFaceData;      // +0x0074  R:2 W:2  — face data ptr
    uint32_t    m_pEdgeData;      // +0x0078  R:2 W:2  — edge data ptr
    uint32_t    m_pAdjacency;     // +0x007c  R:1 W:2  — adjacency data ptr
    uint16_t    m_nVertexCount;   // +0x0080  R:2 W:2  — vertex count
    uint16_t    m_nMaxChildren;   // +0x0082  R:13 W:1  — allocated capacity

    virtual ~phBoundComposite();            // [0] @ 0x8228DF00
    virtual void CalcAABB();                // [3] @ 0x8228E1E0
    virtual void GetVolume();               // [8] @ 0x8228EE00
    virtual void GetSupportPoint();         // [9] @ 0x8228EE78
    virtual void* GetFirstChildCentroid();  // [10] @ 0x82290808
    virtual void UpdateChildBounds();       // [11] @ 0x822906F0
    virtual void RebuildChildBounds();      // [12] @ 0x82290788
    virtual void SetAllMaterials();         // [13] @ 0x82290830
    virtual void DebugDraw();               // [14] @ 0x82290898
    virtual void SelectMaterialForRender(); // [15] @ 0x82290988
    virtual void GetMaterialCount();        // [16] @ 0x82290918
    virtual void ContainsPointComposite();  // [17] @ 0x8228F668
    virtual void ContainsPoint();           // [18] @ 0x8228F910
    virtual void TestSegment();             // [19] @ 0x8228FB60
    virtual void TestMovingSphere();        // [20] @ 0x8228FDE0
    virtual void TestAABBOverlap();         // [21] @ 0x822901C0
    virtual void TestSweep();               // [22] @ 0x82290428
    virtual void CollideDispatch();         // [27] @ 0x822909F0
    virtual void CalculateExtents();        // [28] @ 0x8228DDA0
    virtual void CopyFrom();               // [34] @ 0x8228F6C0
    virtual void Clone();                   // [35] @ 0x8228F870
    virtual void Deserialize();             // [36] @ 0x8228E2B0
    virtual void SetDefaultFlags();         // [37] @ 0x8228E820
    virtual void GetChildMaterialIndex();   // [38] @ 0x82290708
    virtual void SetChildMaterialIndex();   // [39] @ 0x822907A0
};

// ── rage::phBoundGeomCullable  [vtable @ 0x82058E7C] ─────────────────────────
struct phBoundGeomCullable {
    void**      vtable;           // +0x00

    virtual ~phBoundGeomCullable();  // [0] @ 0x822BB2D8
};

// ── rage::phBoundGeometry  [vtable @ 0x82058494] ─────────────────────────────
// Confirmed methods: Load_v110
struct phBoundGeometry {
    void**      vtable;           // +0x00

    uint32_t    m_nBoundType;     // +0x0004  R:31 W:3 — bound type / flags
    uint8_t     m_bHasOffset;     // +0x0005  R:1 W:2  — centroid offset present
    uint8_t     m_bHasTransform;  // +0x0007  R:1      — world transform set
    uint32_t    m_nFaces;         // +0x0008  R:17 W:15 — face/polygon count
    uint32_t    m_nEdgeCount;     // +0x000c  W:1       — edge count
    uint8_t     m_nChildType;     // +0x000d  R:30      — type flags (heavily read)
    uint8_t     m_nVersion;       // +0x000f  R:1       — format version
    uint16_t    m_nStride;        // +0x0010  R:1       — vertex stride
    uint16_t    m_nTriStride;     // +0x0012  R:1       — triangle stride
    uint32_t    m_pFaceData;      // +0x0014  R:32 W:2  — face data array ptr (most-read)
    uint16_t    m_nFaceStride;    // +0x0016  R:1       — face data stride
    uint32_t    m_pNormals;       // +0x0018  R:31 W:2  — normal array ptr
    uint32_t    m_pAABBTree;      // +0x001c  R:15 W:15 — AABB tree for spatial accel
    uint32_t    m_pTriangleData;  // +0x0024  R:16 W:17 — triangle data array
    uint32_t    m_pEdgeData;      // +0x0028  R:16 W:2  — edge data array ptr
    uint8_t     _pad0x002c[52];
    uint16_t    m_nRefCount;      // +0x0060  W:1       — reference count
    uint8_t     _pad0x0062[12];
    uint32_t    m_pVertices;      // +0x0070  R:20 W:2  — pointer to vertex array
    uint32_t    m_pColorData;     // +0x0074  R:2 W:1  — vertex color data ptr
    uint32_t    m_pTexCoords;     // +0x0078  R:11 W:2 — texture coordinate ptr
    uint32_t    m_pOctreeData;    // +0x007c  R:4 W:1  — octree/bvh node data
    uint8_t     m_nVertexFormat;  // +0x0080  R:2 W:1  — vertex format flags
    uint8_t     m_nColorFormat;   // +0x0081  W:1      — color format
    uint8_t     m_nTexFormat;     // +0x0082  W:1      — texcoord format
    uint8_t     m_nNormalFormat;  // +0x0083  W:1      — normal format
    uint32_t    m_nVertexAlloc;   // +0x0084  R:1 W:1  — vertex allocation size
    uint32_t    m_nFaceAlloc;     // +0x0088  R:1 W:1  — face allocation size
    uint32_t    m_nEdgeAlloc;     // +0x008c  W:1      — edge allocation size
    uint32_t    m_nNormalAlloc;   // +0x0090  W:1      — normal allocation size
    uint32_t    m_nVertexCount;   // +0x0094  R:12 W:1  — number of vertices
    uint32_t    m_nIndexCount;    // +0x0098  R:11 W:1 — number of triangle indices
    uint8_t     m_bCompressed;    // +0x009c  W:1      — data is compressed
    uint8_t     m_bQuantized;     // +0x009d  W:1      — vertices are quantized
    uint8_t     m_bShared;        // +0x009e  W:1      — shared geometry
    uint8_t     m_bDynamic;       // +0x009f  W:1      — dynamic geometry
    uint32_t    m_pMaterials;     // +0x00a0  R:5 W:2  — pointer to material array
    uint32_t    m_pCurrentMaterial; // +0x00a4  R:2 W:2 — current material ptr
    uint8_t     m_nMaterialCount; // +0x00a8  R:7 W:1  — number of materials
    uint8_t     m_nDefaultMaterial;// +0x00a9  W:1     — default material index
    uint8_t     m_nShadowMaterial;// +0x00aa  W:1      — shadow material index
    uint8_t     m_nCollisionMaterial;// +0x00ab  W:1   — collision material index
    uint8_t     m_nFlags0;        // +0x00ac  W:1      — flag byte 0
    uint8_t     m_nFlags1;        // +0x00ad  W:1      — flag byte 1
    uint8_t     m_nFlags2;        // +0x00ae  W:1      — flag byte 2
    uint8_t     m_nFlags3;        // +0x00af  W:1      — flag byte 3
    uint32_t    m_pQuantizeScale; // +0x00b0  R:5      — quantization scale ptr
    uint32_t    m_pQuantizeOffset;// +0x00b8  R:4      — quantization offset ptr
    uint16_t    m_nQuantizeBits;  // +0x00bc  R:2      — quantization bit depth
    uint32_t    m_pDisplayObject; // +0x00c0  W:1      — display object ptr
    uint32_t    m_pSurfaceData;   // +0x00c4  R:4 W:2  — surface/shader data ptr
    uint8_t     _pad0x00c8[16856];
    uint32_t    m_nGeomTriResult0;// +0x42a0  R:1  — triangle result 0
    uint32_t    m_nGeomTriResult1;// +0x42a4  R:1  — triangle result 1

    virtual ~phBoundGeometry();               // [0] @ 0x82291008
    virtual void CalcAABB();                  // [3] @ 0x822B00D0
    virtual void SetCentroidOffset();         // [6] @ 0x82293D88 — CheckBoundsAndUpdate
    virtual void TranslateAndDispatch();      // [7] @ 0x82293E10 — UpdateBounds
    virtual void GetVolume();                 // [8] @ 0x822B9468
    virtual void GetSupportPoint();           // [9] @ 0x822B9918
    virtual void GetMaterialCount();          // [10] @ 0x82290F60
    virtual void UpdateBound();               // [11] @ 0x822912A8
    virtual void GetMaterialAtIndex();        // [12] @ 0x82290F68
    virtual void SetAllMaterials();           // [13] @ 0x82293D50
    virtual void DebugDraw();                 // [14] @ 0x82293BE8 — RenderDebugGeometry
    virtual void SelectMaterialForRender();   // [15] @ 0x82293CF8
    virtual void GetMaterialCountAlt();       // [16] @ 0x82293C48
    virtual void ContainsPoint();             // [18] @ 0x822B9AD8
    virtual void TestSegment();               // [19] @ 0x822B9D40
    virtual void TestMovingSphere();          // [20] @ 0x822B9DE8
    virtual void TestAABBOverlap();           // [21] @ 0x822BA048
    virtual void TestSweep();                 // [22] @ 0x822BA0B0
    virtual void CollideVsBound();            // [28] @ 0x822B08A8
    virtual void CollideVsGeometry();         // [29] @ 0x822B0F10
    virtual void CollideVsQuadtree();         // [30] @ 0x822AD8C8
    virtual void CollideVsOTGrid();           // [31] @ 0x822B29B0
    virtual void ComputeSupportDistance();    // [33] @ 0x822B0818
    virtual void CopyFrom();                  // [34] @ 0x822941D0
    virtual void Deserialize();               // [36] @ 0x82291738
    virtual void RecalcBounds();              // [37] @ 0x82293E98
    virtual void GetTriangleData();           // [38] @ 0x822B94D0
    virtual void TestSweepTriangles();        // [39] @ 0x822BA530
    virtual void IsConvex();                  // [40] @ 0x82291260

    // debug string: "phBoundGeometry::Load_v110(%s) -- 'centroid:' not supported"
    void Load_v110();

    // Non-virtual methods
    void* GetDisplayObject();
    uint8_t GetMaterialCount() const;
    void* GetMaterialAtIndex(int index) const;
    void SetAllMaterials(void* material);
    void RenderDebugGeometry();
    void SelectMaterialForRendering();
    void CheckBoundsAndUpdate(const float* point);
    void UpdateBounds(const float* offset);
    void Destructor(int shouldFree);
    bool CallVTableSlot37();
};

// ── rage::phBoundOTGrid  [vtable @ 0x82058854] ───────────────────────────────
//
// Octree-based spatial partitioning grid for collision detection.
// Divides 3D space into a hierarchical grid of cells, each containing
// collision geometry. Supports dimension reduction (3D -> 2D -> 1D) based
// on which extents are zero.
struct phBoundOTGrid {
    void**      vtable;           // +0x00

    uint8_t     _pad0x04[112];
    float       m_gridScaleFactor;    // +0x74 (116) - World-to-grid scale factor
    int32_t     m_gridOffsetY;        // +0x78 (120) - Grid Y offset
    uint8_t     _pad0x7c[4];
    int32_t     m_gridDimensionY;     // +0x80 (128) - Grid Y dimension
    int32_t     m_gridOffsetX;        // +0x84 (132) - Grid X offset
    uint8_t     _pad0x88[4];
    int32_t     m_gridDimensionX;     // +0x8C (140) - Grid X dimension
    void*       m_pGridData;          // +0x90 (144) - Pointer to grid cell array

    uint8_t     _pad0x94[15144];
    void*       m_pGridMinX;      // +0x3BBC (15292) - Min X grid cell
    void*       m_pGridMinY;      // +0x3BC0 (15296) - Min Y grid cell
    void*       m_pGridMinZ;      // +0x3BC4 (15300) - Min Z grid cell
    void*       m_pGridMaxX;      // +0x3BC8 (15304) - Max X grid cell
    void*       m_pGridMaxY;      // +0x3BCC (15308) - Max Y grid cell
    void*       m_pGridMaxZ;      // +0x3BD0 (15312) - Max Z grid cell

    virtual ~phBoundOTGrid();                         // [0] @ 0x8229B550
    virtual void GetCellAtIndex();                    // [11] @ 0x8229D448
    virtual void* QueryCellState();                   // [12] @ 0x8229D488
    virtual void RenderCell(int cellIndex);           // [14] @ 0x8229D4B8
    virtual void UpdateCell(int cellIndex);           // [15] @ 0x8229D548
    virtual void* ProcessCell(int cellIndex);         // [16] @ 0x8229D508
    virtual bool IsCellValid(int cellIndex);          // [17] @ 0x8229D598
    virtual void TestSegment();                        // [19] @ 0x8229C888
    virtual void TestAABBOverlap();                    // [21] @ 0x8229CE38
    virtual void TestSweep();                          // [22] @ 0x8229D120
    virtual void CastRay();                            // [25] @ 0x8229CA78
    virtual void CollideVsBound();                     // [28] @ 0x8229BCB0
    virtual void CollideVsGeometry();                  // [29] @ 0x8229BF98
    virtual void CollideVsOTGrid();                    // [31] @ 0x8229C280
    virtual void Deserialize();                        // [36] @ 0x8229B8D0
    virtual void RecalcBounds();                       // [37] @ 0x8229B860
    virtual void GetTriangleData();                    // [38] @ 0x8229B5B8
    virtual void TestSweepTriangles();                 // [39] @ 0x8229B7A0

    // Non-virtual methods
    int SetupCollisionGrid(void* gridMinX, void* gridMinY, void* gridMinZ,
                          float extentX, float extentY, float extentZ,
                          void* gridMaxX, void* gridMaxY, void* gridMaxZ,
                          float minX, float minY, float minZ,
                          float maxX, float maxY, float maxZ);  // @ 0x82508098

    // Grid coordinate conversion
    double RoundToNearestInt(double value);                     // @ 0x82431910
    int WorldPositionToGridIndex(const float* position);        // @ 0x8229B418

    // Collision detection helpers (called by SetupCollisionGrid)
    int CollideLineX(float minX, float maxX, float z);
    int CollidePlaneXZ(float minX, float maxX, float minZ, float maxZ);
    int CollidePlaneXY(float minX, float maxX, float y);
    int Collide3D(float minX, float maxX, float y, float minZ, float maxZ);
    int Collide3DYExtent(float minX, float maxX, float minY, float maxY);
    int Collide3DFull(float minX, float maxX, float minY, float maxY, float minZ, float maxZ);
    int CollideCapsule(float minX, float maxX, float minY, float maxY,
                      float minZ, float maxZ, float extentY, float extentZ);
};

// ── rage::phBoundOctree  [vtable @ 0x8205872C] ───────────────────────────────
struct phBoundOctree {
    void**      vtable;           // +0x00

    virtual ~phBoundOctree();     // [0] @ 0x8229B6F8
    virtual void TestSegment();    // [19] @ 0x82298DB8
    virtual void TestAABBOverlap();// [21] @ 0x82298DC0
    virtual void TestSweep();      // [22] @ 0x82298E10
    virtual void CastRay();        // [25] @ 0x82298F18
    virtual void CollideVsBound(); // [28] @ 0x82297660
    virtual void CollideVsGeometry(); // [29] @ 0x82297790
    virtual void Deserialize();    // [36] @ 0x822973D0
};

// ── rage::phBoundPolyhedron  [vtable @ 0x82058DD4] ───────────────────────────
struct phBoundPolyhedron {
    void**      vtable;           // +0x00
};

// ── rage::phBoundQuadtree  [vtable @ 0x82058C34] ─────────────────────────────
struct phBoundQuadtree {
    void**      vtable;           // +0x00

    virtual ~phBoundQuadtree();   // [0] @ 0x822AD0F0
    virtual void TestSegment();    // [19] @ 0x822AED40
    virtual void TestAABBOverlap();// [21] @ 0x822AEDB0
    virtual void TestSweep();      // [22] @ 0x822AEE00
    virtual void CastRay();        // [25] @ 0x822AED78
    virtual void CollideVsBound(); // [28] @ 0x822AD668
    virtual void CollideVsGeometry(); // [29] @ 0x822AD798
    virtual void CollideVsOTGrid();// [31] @ 0x822AD8D8
    virtual void Deserialize();    // [36] @ 0x822AD358
};

// ── rage::phBoundRibbon  [vtable @ 0x820589BC] ───────────────────────────────
// Physics bound for ribbon/strip geometry (likely used for cloth or flexible objects)
// Total size: 168 bytes (0xA8)
struct phBoundRibbon {
    void**      vtable;           // +0x00
    uint32_t    m_nBoundType;     // +0x04 — bound type ID
    uint32_t    m_nRibbonFlags;   // +0x08 — ribbon flags
    uint32_t    m_nSegmentCount;  // +0x0C — segment count
    uint32_t    m_pSegmentData;   // +0x10 — segment data ptr
    uint8_t     _pad0x14[12];     // +0x14

    // SIMD vectors for geometry/physics data
    float       m_vec1[4];        // +0x20 (32)  - 16-byte aligned vector
    float       m_vec2[4];        // +0x30 (48)
    float       m_vec3[4];        // +0x40 (64)

    // Float parameters
    float       m_float1;         // +0x50 (80)
    float       m_float2;         // +0x54 (84)
    float       m_float3;         // +0x58 (88)
    uint8_t     m_flags;          // +0x5C (92)
    uint8_t     _pad0x5D[3];      // +0x5D

    // Additional SIMD vectors
    float       m_vec4[4];        // +0x60 (96)
    float       m_vec5[4];        // +0x70 (112)
    float       m_vec6[4];        // +0x80 (128)
    float       m_vec7[4];        // +0x90 (144)

    // Trailing fields
    uint32_t    m_nMaterialIndex; // +0xA0 (160) — material index
    uint32_t    m_pMaterialData;  // +0xA4 (164) — material data ptr

    virtual ~phBoundRibbon();     // [0] @ 0x8229D970
    virtual void UpdateBound();    // [11] @ 0x8229D6A0
    virtual void GetMaterialIndex(); // [12] @ 0x8229D6C0
    virtual void SetMaterialIndex(); // [13] @ 0x8229D6C8
    virtual void TestSegment();    // [19] @ 0x822A2300
    virtual void TestMovingSphere(); // [20] @ 0x822A1E48
    virtual void TestAABBOverlap();// [21] @ 0x822A2420
    virtual void TestSweep();      // [22] @ 0x822A25B0
    virtual void CollideVsBound(); // [28] @ 0x822A09E0
    virtual void CollideVsGeometry(); // [29] @ 0x822A0BF0
    virtual void CollideVsOTGrid();// [31] @ 0x822A1198
    virtual void Deserialize();    // [36] @ 0x822A06D0
    virtual void RecalcBounds();   // [37] @ 0x8229DDF8

    // @ 0x82294AB8 | size: 0xD4
    void CopyFrom(const phBoundRibbon* source);
};

// ── rage::phBoundSphere  [vtable @ 0x82058584] ───────────────────────────────
struct phBoundSphere {
    void**      vtable;           // +0x00

    virtual void SetCentroidOffset();     // [6] @ 0x8233AB08
    virtual void TranslateAndDispatch(); // [7] @ 0x82295548
    virtual void GetVolume();            // [8] @ 0x822954A8
    virtual void GetSupportPoint();      // [9] @ 0x82295678
    virtual void UpdateBound();          // [11] @ 0x82295478
    virtual void GetMaterialIndex();     // [12] @ 0x82295498
    virtual void SetMaterialIndex();     // [13] @ 0x822954A0
    virtual void DebugDraw();            // [14] @ 0x8233A8F8
    virtual void ContainsPoint();                           // [18] @ 0x82295C70
    virtual int  TestSegment(const float* point, uint8_t* hitOut); // [19] @ 0x82295DC8
    virtual void TestMovingSphere();     // [20] @ 0x82295FA0
    virtual void TestAABBOverlap();      // [21] @ 0x82296300
    virtual void TestSweep();            // [22] @ 0x82296438
    virtual void GetClosestPoint();      // [23] @ 0x82296B38
    virtual void TestSphereOverlap();    // [24] @ 0x82296A10
    virtual void CollideVsBound();       // [28] @ 0x82295898
    virtual void ComputeSupportDistance(); // [33] @ 0x82295860
    virtual void Deserialize();          // [36] @ 0x822956A8
    virtual void RecalcBounds();         // [37] @ 0x82295598

    // Non-virtual methods
    void DispatchMaterialAlloc();
    void SetMaterialIndex(uint32_t index);
    float ComputeVolume();
    void ComputeInertiaTensor(float* outTensor, const void* source, float density);
    float GetProjectedExtent(const float* direction, uint8_t flags);
    void RenderDebug();
    void SetPositionAndUpdateFlags(const float* position);
};

// ── rage::phBoundSurface  [vtable @ 0x82058CE4] ──────────────────────────────
struct phBoundSurface {
    void**      vtable;           // +0x00

    virtual float SampleHeightBilinear(float fx, float fy); // [38] @ 0x822AFE88
};

// ── rage::phBoundTaperedCapsule  [vtable @ 0x82064FBC] ───────────────────────
struct phBoundTaperedCapsule {
    void**      vtable;           // +0x00
    // Layout inherits phBoundCapsule (size ≈ 0xCC).  Tapered-specific fields
    // added by this subclass begin after the parent's trailing padding.
    uint8_t     _pad_parent[112 - sizeof(void*)]; // parent phBoundCapsule body
    float       m_fRadiusA;       // +0x70  first-endpoint radius (tapered)
    uint8_t     _pad_0x74[0x3C];  // +0x74
    float       m_fRadiusB;       // +0x90  second-endpoint radius (tapered)
    uint8_t     _pad_0x94[0x58];  // +0x94
    uint32_t    m_nMaterialIndex; // +0xF0  active material/face index (used by slot 12/13)

    virtual ~phBoundTaperedCapsule();                        // [0] @ 0x820C9168
    virtual void   CalcAABB();                                // [3]  @ 0x8233AB98
    virtual float  GetVolume();                               // [8]  @ 0x8233A898
    virtual void   GetSupportPoint(void* direction,
                                   void* outPoint);           // [9]  @ 0x8233AD38
    virtual void   UpdateBound();                             // [11] @ 0x8233A8C8
    virtual uint32_t GetMaterialIndex();                      // [12] @ 0x8233A8E8
    virtual void   SetMaterialIndex(uint32_t idx);            // [13] @ 0x8233A8F0
    virtual void   ContainsPoint();                           // [18] @ 0x8233B020
    virtual void   TestSegment();                             // [19] @ 0x8233B1F8
    virtual void   TestMovingSphere();                        // [20] @ 0x8233ADA8
    virtual void   TestAABBOverlap();                         // [21] @ 0x8233B6F8
    virtual void   TestSweep();                               // [22] @ 0x8233BC28
    virtual void   TestMovingBound();                         // [23] @ 0x8233BA48
    virtual void   TestMovingCapsule();                       // [24] @ 0x8233B8B8
    virtual void   CollideVsBound();                          // [28] @ 0x8233C760
    virtual void   CollideVsBoundEx();                        // [29] @ 0x8233CC50
    virtual float  ComputeSupportDistance();                  // [33] @ 0x8233AD48
    virtual void   Deserialize();                             // [36] @ 0x8233E688
    virtual void   RecalcBounds();                            // [37] @ 0x8233AA00
};

} // namespace rage
