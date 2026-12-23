/**
 * ph_bound_layout.hpp — guest memory layout of the phBound family, plus the
 * small helpers shared by the ph_bound_*.cpp files. Private to src/physics.
 *
 * The bound structs in ph_physics.hpp start with a 64-bit host pointer and do
 * not match the original offsets. The structs here do: every pointer is a
 * 32-bit guest address and each offset is checked at compile time.
 */
#pragma once

#include "ph_material_mgr.hpp"

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "platform/host_address.h"

#define PH_CHECK_OFFSET(type, member, offset) \
    static_assert(offsetof(type, member) == (offset), #type "::" #member)

/** For a class with virtual functions, whose vtable pointer is 8 bytes on the host: only checked in a 32-bit build. */
#define PH_CHECK_OFFSET32(type, member, offset)                                                                  \
    _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Winvalid-offsetof\"")                      \
    static_assert(sizeof(void*) != 4 || offsetof(type, member) == (offset), #type "::" #member);                 \
    _Pragma("GCC diagnostic pop") static_assert(true, "")

// ── Guest pointers ──────────────────────────────────────────────────────────

template <class T = void> inline T* phGuestPtr(uint32_t address) {
    return static_cast<T*>(HostPointer(address));
}

inline uint32_t phGuestAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

/** Calls virtual slot `Slot` (vtable byte offset Slot * 4) of a guest object. */
template <int Slot, class R = void, class... Args> inline R phGuestVCall(void* self, Args... args) {
    const uint32_t* vtable = phGuestPtr<const uint32_t>(*static_cast<const uint32_t*>(self));
    typedef R (*Method)(void*, Args...);
    return reinterpret_cast<Method>(static_cast<uintptr_t>(vtable[Slot]))(self, args...);
}

// ── Vectors ─────────────────────────────────────────────────────────────────

struct phVec4 {
    float x, y, z, w;
};

struct phMat44 {
    phVec4 row[4];  // row 3 is the translation
};

inline phVec4 operator+(const phVec4& a, const phVec4& b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
}

inline phVec4 operator-(const phVec4& a, const phVec4& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
}

inline phVec4 operator-(const phVec4& v) {
    return {-v.x, -v.y, -v.z, -v.w};
}

inline phVec4 operator*(const phVec4& v, float s) {
    return {v.x * s, v.y * s, v.z * s, v.w * s};
}

/** Scales x, y and z and clears w, as the vector reciprocal code does. */
inline phVec4 phScale3(const phVec4& v, float s) {
    return {v.x * s, v.y * s, v.z * s, 0.0f};
}

inline phVec4 phSplat(float s) {
    return {s, s, s, s};
}

inline float phDot3(const phVec4& a, const phVec4& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline phVec4 phCross3(const phVec4& a, const phVec4& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x, 0.0f};
}

/**
 * v / |v|, all four lanes scaled by the 3D length. A zero vector stays zero.
 * The original refines a vrsqrtefp estimate, so its last bits differ.
 */
inline phVec4 phNormalize3(const phVec4& v) {
    const float lengthSq = phDot3(v, v);
    return v * (lengthSq == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSq));
}

/** Point transform: v.x*row0 + v.y*row1 + v.z*row2 + row3. The vector code leaves v.x in w. */
inline phVec4 phTransformPoint(const phMat44& m, const phVec4& v) {
    phVec4 result = m.row[0] * v.x + m.row[1] * v.y + m.row[2] * v.z + m.row[3];
    result.w = v.x;
    return result;
}

/** Direction transform. The vector code leaves x in w. */
inline phVec4 phRotate(const phMat44& m, const phVec4& v) {
    phVec4 result = m.row[0] * v.x + m.row[1] * v.y + m.row[2] * v.z;
    result.w = result.x;
    return result;
}

/** Inverse of phRotate for a rotation matrix. */
inline phVec4 phUnrotate(const phMat44& m, const phVec4& v) {
    const float x = phDot3(m.row[0], v);
    return {x, phDot3(m.row[1], v), phDot3(m.row[2], v), x};
}


/** PowerPC fsel: a >= 0 ? b : c, with a NaN `a` giving c. */
inline float phSelect(float a, float b, float c) {
    return a >= 0.0f ? b : c;
}

inline bool phAnyNonZero3(const phVec4& v) {
    return v.x != 0.0f || v.y != 0.0f || v.z != 0.0f;
}

// ── Bounds ──────────────────────────────────────────────────────────────────

enum phBoundType : uint8_t {
    PH_BOUND_SPHERE = 0,
    PH_BOUND_CAPSULE = 1,
    PH_BOUND_BOX = 2,
    PH_BOUND_GEOMETRY = 3,
    PH_BOUND_OCTREE = 4,
    PH_BOUND_QUADTREE = 5,
    PH_BOUND_OTGRID = 6,
    PH_BOUND_RIBBON = 7,
    PH_BOUND_SURFACE = 8,
    PH_BOUND_COMPOSITE = 9,
    PH_BOUND_MORPH_GEOMETRY = 12,
    PH_BOUND_TAPERED_CAPSULE = 13,
    PH_BOUND_UNSET = 0xFF,
};

/** Fields common to every bound. Vtable of the base class: 0x82057EF4. */
struct phBoundLayout {
    uint32_t m_pVtable;            // +0x00
    uint8_t  m_type;               // +0x04  phBoundType
    uint8_t  m_hasCentroidOffset;  // +0x05  any of m_centroidOffset.xyz != 0
    uint8_t  m_hasCGOffset;        // +0x06  set by phBound_SetCGOffset
    uint8_t  m_unk07;              // +0x07  slot 3 updates the world centroid only if set
    float    m_radiusAboutCentroid;  // +0x08
    float    m_radiusAboutOrigin;    // +0x0C
    phVec4   m_boxMax;             // +0x10
    phVec4   m_boxMin;             // +0x20
    phVec4   m_centroidOffset;     // +0x30
    phVec4   m_worldCentroid;      // +0x40
    phVec4   m_cgOffset;           // +0x50
    uint16_t m_refCount;           // +0x60
    uint16_t m_unk62[7];           // +0x62  zeroed by the constructor
};
PH_CHECK_OFFSET(phBoundLayout, m_unk07, 0x07);
PH_CHECK_OFFSET(phBoundLayout, m_boxMax, 0x10);
PH_CHECK_OFFSET(phBoundLayout, m_centroidOffset, 0x30);
PH_CHECK_OFFSET(phBoundLayout, m_refCount, 0x60);
static_assert(sizeof(phBoundLayout) == 0x70, "phBoundLayout");

// The shapes derive from phBoundLayout, which makes offsetof conditionally
// supported; clang and GCC both implement it for single inheritance.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"

struct phBoundSphereLayout : phBoundLayout {  // vtable 0x82058584
    phVec4   m_radius;         // +0x70  splat
    uint32_t m_materialId;     // +0x80
    uint32_t m_unk84[3];       // +0x84
};
static_assert(sizeof(phBoundSphereLayout) == 0x90, "phBoundSphereLayout");

struct phBoundCapsuleLayout : phBoundLayout {  // vtable 0x82058AAC
    phVec4   m_radius;         // +0x70  splat
    phVec4   m_length;         // +0x80  splat; distance between the cap centres
    phVec4   m_worldEndA;      // +0x90  cap centre at local +y
    phVec4   m_worldEndB;      // +0xA0  cap centre at local -y
    phVec4   m_worldAxis;      // +0xB0  unit vector from A to B
    uint32_t m_materialId;     // +0xC0
    uint32_t m_unkC4[3];       // +0xC4
};
static_assert(sizeof(phBoundCapsuleLayout) == 0xD0, "phBoundCapsuleLayout");

struct phBoundTaperedCapsuleLayout : phBoundLayout {  // vtable 0x82064FBC
    phVec4   m_radiusA;        // +0x70  splat
    phVec4   m_radiusB;        // +0x80  splat
    phVec4   m_length;         // +0x90  splat
    phVec4   m_taperSine;      // +0xA0  (radiusA - radiusB) / length
    phVec4   m_taperCosine;    // +0xB0
    phVec4   m_worldEndA;      // +0xC0
    phVec4   m_worldEndB;      // +0xD0
    phVec4   m_worldAxis;      // +0xE0  unit vector
    uint32_t m_materialId;     // +0xF0
};
PH_CHECK_OFFSET(phBoundTaperedCapsuleLayout, m_materialId, 0xF0);

/** A strip between two curves. Everything from +0x80 on is computed from the curves. */
struct phBoundRibbonLayout : phBoundLayout {  // vtable 0x820589BC
    uint32_t m_materialId;        // +0x70
    uint32_t m_pCurves;           // +0x74  phCurveLayout* []; the surface lies between the first two
    int32_t  m_curveCount;        // +0x78
    int32_t  m_pointsPerCurve;    // +0x7C
    float    m_pointStep;         // +0x80  1 / (m_pointsPerCurve - 1)
    int32_t  m_segmentCount;      // +0x84  not written by the constructor
    int32_t  m_sectionCount;      // +0x88  cross-sections between the segments, m_segmentCount + 1
    int32_t  m_levelCount;        // +0x8C  of the box tree; not written by the constructor
    // Box tree: a node is a sphere with a slab. Level n = 1.. has 2^n nodes, see phRibbonNode_Index.
    uint32_t m_pNodeCentres;      // +0x90  phVec4[]
    uint32_t m_pNodeRadii;        // +0x94  float[]
    uint32_t m_pNodeNormals;      // +0x98  phVec4[]
    uint32_t m_pNodeHalfHeights;  // +0x9C  float[], along the normal
    uint32_t m_pNodeOffsets;      // +0xA0  float[], middle of the slab over the centre
    uint32_t m_pSectionT;         // +0xA4  float[], position of a section on the curves, 0..1
    uint32_t m_pSectionNormals;   // +0xA8  phVec4[], along the strip
    uint32_t m_pSectionPoints;    // +0xAC  phVec4[], on the first curve
    uint32_t m_pSegmentNormals;   // +0xB0  phVec4[], up from the surface
    uint32_t m_pSegmentHalfHeights;  // +0xB4  float[], along the segment normal
    uint32_t m_pSegmentOffsets;   // +0xB8  float[]
    uint32_t m_unkBC;             // +0xBC  not written by the constructor
};
PH_CHECK_OFFSET(phBoundRibbonLayout, m_levelCount, 0x8C);
PH_CHECK_OFFSET(phBoundRibbonLayout, m_pSectionT, 0xA4);
static_assert(sizeof(phBoundRibbonLayout) == 0xC0, "phBoundRibbonLayout");

/** Triangle or quad. The low byte of the area's bit pattern holds the material index. */
struct phPolygonLayout {
    float    m_normal[3];      // +0x00  unit length
    float    m_area;           // +0x0C  see phPolygon_GetMaterialIndex
    uint16_t m_vertex[4];      // +0x10  the fourth is 0 for a triangle
    uint16_t m_neighbour[4];   // +0x18  polygon across each edge, 0xFFFF = none
};
static_assert(sizeof(phPolygonLayout) == 0x20, "phPolygonLayout");

inline uint8_t phPolygon_GetMaterialIndex(const phPolygonLayout* polygon) {
    uint32_t bits;
    memcpy(&bits, &polygon->m_area, sizeof bits);
    return static_cast<uint8_t>(bits);
}

inline void phPolygon_SetMaterialIndex(phPolygonLayout* polygon, uint8_t index) {
    uint32_t bits;
    memcpy(&bits, &polygon->m_area, sizeof bits);
    bits = (bits & 0xFFFFFF00u) | index;
    memcpy(&polygon->m_area, &bits, sizeof bits);
}

struct phBoundGeometryLayout : phBoundLayout {  // vtable 0x82058494
    uint32_t m_pVertices;        // +0x70  phVec4[]
    uint32_t m_pWorldVertices;   // +0x74  phVec4[], may be null
    uint32_t m_pPolygons;        // +0x78  phPolygonLayout[]
    uint32_t m_pWorldPolygons;   // +0x7C  phPolygonLayout[], may be null
    uint8_t  m_isCulled;         // +0x80  tests use only the listed polygons; 1 for an octree or quadtree
    uint8_t  m_unk81[3];         // +0x81
    uint32_t m_listedPolygonCount;  // +0x84
    uint32_t m_pListedPolygons;  // +0x88  uint16_t[]
    uint32_t m_listedVertexCount;  // +0x8C  corners of the listed polygons
    uint32_t m_pListedVertices;  // +0x90  uint16_t[]
    uint32_t m_vertexCount;      // +0x94
    uint32_t m_polygonCount;     // +0x98
    uint32_t m_unk9C;            // +0x9C
    uint32_t m_pMaterials;       // +0xA0  pointer array
    uint32_t m_currentMaterial; // +0xA4
    uint8_t  m_materialCount;    // +0xA8
    uint8_t  m_unkA9[7];         // +0xA9
};
PH_CHECK_OFFSET(phBoundGeometryLayout, m_vertexCount, 0x94);
PH_CHECK_OFFSET(phBoundGeometryLayout, m_materialCount, 0xA8);
static_assert(sizeof(phBoundGeometryLayout) == 0xB0, "phBoundGeometryLayout");

struct phBoundTreeLayout : phBoundGeometryLayout {  // octree 0x8205872C, quadtree 0x82058C34
    uint32_t m_pTree;          // +0xB0  phPolytree
    uint32_t m_unkB4[3];       // +0xB4  zeroed by the octree constructor only
};
static_assert(sizeof(phBoundTreeLayout) == 0xC0, "phBoundTreeLayout");

/** Grid of octrees or quadtrees laid out in the xz plane. Vtable 0x82058854. */
struct phBoundOTGridLayout : phBoundLayout {
    float    m_cellSize;         // +0x70
    float    m_cellsPerUnit;     // +0x74  1 / m_cellSize
    int32_t  m_minCellX;         // +0x78
    int32_t  m_maxCellX;         // +0x7C
    int32_t  m_cellCountX;       // +0x80
    int32_t  m_minCellZ;         // +0x84
    int32_t  m_maxCellZ;         // +0x88
    int32_t  m_cellCountZ;       // +0x8C
    uint32_t m_pCells;           // +0x90  phBoundTreeLayout[], index = z * m_cellCountX + x
    int32_t  m_unk94;            // +0x94
    uint32_t m_unk98[2];         // +0x98
};
PH_CHECK_OFFSET(phBoundOTGridLayout, m_pCells, 0x90);
static_assert(sizeof(phBoundOTGridLayout) == 0xA0, "phBoundOTGridLayout");

struct phBoundBoxLayout : phBoundLayout {  // vtable 0x82058B8C
    uint32_t m_pVertices;      // +0x70  points at m_corners
    uint32_t m_unk74;          // +0x74
    uint32_t m_pPolygons;      // +0x78  points at m_polygons
    uint32_t m_unk7C;          // +0x7C
    uint8_t  m_unk80;          // +0x80
    uint8_t  m_unk81[3];       // +0x81
    uint32_t m_unk84[4];       // +0x84
    uint32_t m_vertexCount;    // +0x94  8
    uint32_t m_polygonCount;   // +0x98  6
    uint32_t m_unk9C;          // +0x9C  not written by the constructor
    phVec4   m_size;           // +0xA0  full edge lengths
    phVec4   m_corners[8];     // +0xB0
    phPolygonLayout m_polygons[6];  // +0x130
    uint32_t m_materialId;     // +0x1F0
    uint32_t m_unk1F4[3];      // +0x1F4
};
PH_CHECK_OFFSET(phBoundBoxLayout, m_size, 0xA0);
PH_CHECK_OFFSET(phBoundBoxLayout, m_materialId, 0x1F0);
static_assert(sizeof(phBoundBoxLayout) == 0x200, "phBoundBoxLayout");

struct phBoundCompositeLayout : phBoundLayout {  // vtable 0x82057FD4
    uint32_t m_pChildren;       // +0x70  phBound* []
    uint32_t m_pOwnMatrices;    // +0x74  phMat44[], null if somebody else has the matrices
    uint32_t m_pChildMatrices;  // +0x78  phMat44[]
    uint32_t m_pLastChildMatrices;  // +0x7C  phMat44[] at the start of the step; may be the same array
    uint16_t m_maxChildren;     // +0x80
    uint16_t m_childCount;      // +0x82
    uint32_t m_unk84[3];        // +0x84
};
PH_CHECK_OFFSET(phBoundCompositeLayout, m_childCount, 0x82);
static_assert(sizeof(phBoundCompositeLayout) == 0x90, "phBoundCompositeLayout");

#pragma GCC diagnostic pop

/** Reads a bound object through its guest layout. */
template <class Layout> inline Layout* phLayout(void* bound) {
    return static_cast<Layout*>(bound);
}
template <class Layout> inline const Layout* phLayout(const void* bound) {
    return static_cast<const Layout*>(bound);
}

/** The larger of the two end radii. */
inline float phLargerRadius(const phBoundTaperedCapsuleLayout* capsule) {
    const float a = capsule->m_radiusA.x;
    const float b = capsule->m_radiusB.x;
    return phSelect(a - b, a, b);
}

// ── Segment queries ─────────────────────────────────────────────────────────

struct phSegment {
    phVec4 start;
    phVec4 end;
};

/** One hit written by the segment tests (virtual slot 19). */
struct phSegmentHit {
    uint32_t m_pInstance;      // +0x00  phInst, set by the tests of the level; else 0
    uint8_t  m_unk04[12];      // +0x04
    phVec4   m_position;       // +0x10
    phVec4   m_normal;         // +0x20
    float    m_t;              // +0x30  0 at the segment start, 1 at its end
    float    m_depth;          // +0x34  how far the segment end lies behind the surface
    uint32_t m_materialId;     // +0x38
    int32_t  m_unk3C;          // +0x3C  set to -1
    uint16_t m_part;           // +0x40  polygon, edge or vertex; for a capsule 0 = -y cap, 1 = +y cap, 2 = side
    uint16_t m_feature;        // +0x42  phPolygonFeature; 2 for a sphere or capsule
    uint8_t  m_startsOutside;  // +0x44  1 if the probe started outside the surface
    uint8_t  m_unk45;          // +0x45
    uint16_t m_compositePart;  // +0x46  part of a composite (phBoundComposite_FindPart), else 0
    uint8_t  m_unk48[8];       // +0x48
};
PH_CHECK_OFFSET(phSegmentHit, m_t, 0x30);
PH_CHECK_OFFSET(phSegmentHit, m_compositePart, 0x46);

/** Default values of a hit; +0x04 to +0x0F stay as they are. */
inline void phSegmentHit_Reset(phSegmentHit* hit) {
    hit->m_pInstance = 0;
    hit->m_position = {0.0f, 0.0f, 0.0f, 0.0f};
    hit->m_normal = {0.0f, 0.0f, 0.0f, 0.0f};
    hit->m_t = 0.0f;
    hit->m_depth = 0.0f;
    hit->m_materialId = 0;
    hit->m_unk3C = -1;
    hit->m_part = 0xFFFF;
    hit->m_feature = 0;
    hit->m_startsOutside = 0;
    hit->m_compositePart = 0;
}

/** Fields that every shape with one material sets the same way. */
inline void phSegmentHit_SetCommon(phSegmentHit* hit, float t, float depth, uint16_t part, uint32_t materialId,
                                   uint8_t startsOutside) {
    hit->m_t = t;
    hit->m_depth = depth;
    hit->m_materialId = materialId;
    hit->m_unk3C = -1;
    hit->m_part = part;
    hit->m_feature = 2;
    hit->m_startsOutside = startsOutside;
    hit->m_compositePart = 0;
}

// ── Constructors (each returns nothing; `bound` is raw storage) ─────────────

void phBound_Constructor(void* bound);              // @ 0x8228CE50
void phBoundSphere_Constructor(void* bound);        // @ 0x822954C8
void phBoundCapsule_Constructor(void* bound);       // @ 0x822A2E08
void phBoundBox_Constructor(void* bound, const float* size);  // @ 0x822A7450
void* phBoundGeometry_Constructor(void* bound);     // @ 0x82290F78
void phBoundOctree_Constructor(void* bound);        // @ 0x822971A8
void phBoundQuadtree_Constructor(void* bound);      // @ 0x822AD088
void phBoundOTGrid_Constructor(void* bound);        // @ 0x8229B4E0
void phBoundRibbon_Constructor(void* bound);        // @ 0x8229D8D0
void phBoundComposite_Constructor(void* bound);     // @ 0x8228DE80

// ── Shared base helpers ─────────────────────────────────────────────────────

bool  phBound_HasCentroidOffset(const void* bound);             // @ 0x8228DD88
void  phBound_CalcAABB(void* bound, const phMat44* matrix);     // slot 3 @ 0x8228D0E8
void  phBound_CentreOnBox(void* bound);                         // @ 0x8228CF78
void  phBound_CopyBase(void* bound, const void* source);        // @ 0x8228DA50
void  phBound_CapsuleInertia(float mass, float radius, float length, float* outInertia);  // @ 0x82411B78
void  phBound_AddCentroidOffset(void* bound, const phVec4* offset);          // slot 7 @ 0x8233AB50
void  phBound_SetCentroidOffsetAndRecalc(void* bound, const phVec4* offset); // slot 6 @ 0x8233AB08
const rage::phMaterial* phBound_GetFirstMaterial(void* bound);               // slots 14 and 15 @ 0x8233A8F8
int   phIntersectSegmentSphere(const phVec4* start, const phVec4* delta, float radiusSq, float* outNear, float* outFar,
                               bool nearOnly);                               // @ 0x8223DF98

/** Batch of segments tested against one bound (virtual slot 25). */
struct phBoundSegmentQuery {
    int32_t  m_segmentCount;   // +0x00
    uint32_t m_pSegments;      // +0x04  phSegment* []
    uint8_t  m_unk08[8];       // +0x08
    phVec4   m_boundCentre;    // +0x10  world space
    phVec4   m_boxCentre;      // +0x20  of a box around all segments, world space
    phMat44  m_box;            // +0x30  its axes, and half the size of its box in row 3
    float    m_boxRadius;      // +0x70  of a sphere around the box
    uint32_t m_pMatrix;        // +0x74  bound to world
    uint32_t m_pHits;          // +0x78  phSegmentHit* [], may be null, as may each entry
    int32_t  m_hitCount;       // +0x7C
    uint32_t m_pHitIndices;    // +0x80  uint16_t[], segment index of each hit
};
PH_CHECK_OFFSET(phBoundSegmentQuery, m_boundCentre, 0x10);
PH_CHECK_OFFSET(phBoundSegmentQuery, m_pMatrix, 0x74);

void  phPolygon_ComputeNormalAndArea(phPolygonLayout* polygon, const phVec4* vertices);  // @ 0x8221FE48
void  phSphere_Enclose(phVec4* centre, float* radius, const phVec4* points, uint32_t count);  // @ 0x822B7208
void  phBoundGeometry_ComputeSphereAndBox(const void* bound, phVec4* outCentre, float* outRadius, phVec4* outMin,
                                          phVec4* outMax);  // @ 0x822B7288

/** Slot 11 of the shapes that hold one material id. */
inline const rage::phMaterial* phBound_GetMaterial(uint32_t materialId) {
    return &g_pMaterialMgr->GetMaterial(static_cast<int32_t>(materialId));
}

/** For a bound without a material. */
inline const rage::phMaterial* phBound_GetDefaultMaterial() {
    return &g_pMaterialMgr->GetDefaultMaterial();
}
