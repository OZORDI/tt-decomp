/**
 * ph_bound_layout.hpp — vectors, polygons and segments: what the bounds of
 * ph_bound.hpp and the rest of the physics code are made of.
 *
 * A pointer inside an object is a 32-bit address, see phGuestPtr, so that the
 * offsets are those of the original.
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

/**
 * a * b rounded by itself. The build joins a * b + c into one operation, as the original's compiler did; where the
 * original rounds the product first, because it needs it twice or in another function, that would be wrong.
 */
inline float phProduct(float a, float b) {
#pragma clang fp contract(off)
    float product = a * b;
#if defined(__aarch64__)
    __asm__("" : "+w"(product));  // the compiler for arm64 would still join it with a sum in the caller
#endif
    return product;
}

/** The products are rounded by themselves; use phAddScaled for a sum that the original rounds once. */
inline phVec4 operator*(const phVec4& v, float s) {
    return {phProduct(v.x, s), phProduct(v.y, s), phProduct(v.z, s), phProduct(v.w, s)};
}

inline phVec4 phScale(const phVec4& a, const phVec4& b) {
    return {phProduct(a.x, b.x), phProduct(a.y, b.y), phProduct(a.z, b.z), phProduct(a.w, b.w)};
}

/** Scales x, y and z and clears w. */
inline phVec4 phScale3(const phVec4& v, float s) {
    return {phProduct(v.x, s), phProduct(v.y, s), phProduct(v.z, s), 0.0f};
}

inline phVec4 phSplat(float s) {
    return {s, s, s, s};
}

/** base + v * s, rounded once, as the vector unit does it. */
inline phVec4 phAddScaled(const phVec4& base, const phVec4& v, float s) {
    return {fmaf(v.x, s, base.x), fmaf(v.y, s, base.y), fmaf(v.z, s, base.z), fmaf(v.w, s, base.w)};
}

/** base - v * s, rounded once. */
inline phVec4 phSubtractScaled(const phVec4& base, const phVec4& v, float s) {
    return {-fmaf(v.x, s, -base.x), -fmaf(v.y, s, -base.y), -fmaf(v.z, s, -base.z), -fmaf(v.w, s, -base.w)};
}

/** The vector unit rounds the sum of the three products only once. */
inline float phDot3(const phVec4& a, const phVec4& b) {
    return static_cast<float>(static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y +
                              static_cast<double>(a.z) * b.z);
}

/** a * b - c * d as the vector unit computes it: only the first product is rounded. */
inline float phSubtractProducts(float a, float b, float c, float d) {
    return -fmaf(c, d, -(a * b));
}

/** The vector unit computes w with the others, which leaves the rounding error of a.w * b.w there. */
inline phVec4 phCross3(const phVec4& a, const phVec4& b) {
    return {phSubtractProducts(a.y, b.z, a.z, b.y), phSubtractProducts(a.z, b.x, a.x, b.z),
            phSubtractProducts(a.x, b.y, a.y, b.x), phSubtractProducts(a.w, b.w, a.w, b.w)};
}

/** The cross product where the original uses scalar code, which rounds the second product instead. w is 0. */
inline phVec4 phCross3Scalar(const phVec4& a, const phVec4& b) {
    return {fmaf(a.y, b.z, -(a.z * b.y)), fmaf(a.z, b.x, -(a.x * b.z)), fmaf(a.x, b.y, -(a.y * b.x)), 0.0f};
}

/**
 * v / divisor as the vector code computes it: the estimate of the reciprocal gets one step of Newton's method. By that
 * a divisor of 0 gives not-a-number. In w the constant 1 is missing, which leaves a rounding error times v.w.
 */
inline phVec4 phDivide3(const phVec4& v, float divisor) {
    const float estimate = 1.0f / divisor;
    const float reciprocal = fmaf(estimate, -fmaf(estimate, divisor, -1.0f), estimate);
    return phScale(v, {reciprocal, reciprocal, reciprocal, fmaf(estimate, -(estimate * divisor), estimate)});
}

/** 1 / sqrt(value) rounded once, for the estimate of the vector unit. The console's own has fewer correct bits. */
inline float phEstimateReciprocalRoot(float value) {
    return static_cast<float>(1.0 / sqrt(static_cast<double>(value)));
}

/**
 * 1 / sqrt(lengthSq) as the vector code computes it, or 0 for 0: an estimate gets one step of Newton's method, whose
 * products are not rounded before they are added. If lengthSq is out of range, the result is not a number.
 */
inline float phReciprocalLength(float lengthSq) {
    const float estimate = lengthSq == 0.0f ? 0.0f : phEstimateReciprocalRoot(lengthSq);
    const float error = -fmaf(lengthSq, estimate * estimate, -1.0f);
    return fmaf(error, 0.5f * estimate, estimate);
}

/** The length for its square, as the vector code computes it. */
inline float phLengthFromSquare(float lengthSq) {
    return phProduct(lengthSq, phReciprocalLength(lengthSq));
}

/** The same in all lanes. In w the constants 0.5 and 1 of the step are 0, so that the bare estimate stays there. */
inline phVec4 phLengthsFromSquare(float lengthSq) {
    const float length = phLengthFromSquare(lengthSq);
    const float estimate = lengthSq == 0.0f ? 0.0f : phEstimateReciprocalRoot(lengthSq);
    return {length, length, length, phProduct(lengthSq, estimate)};
}

/** v / |v|, all four lanes scaled by the 3D length. A zero vector stays zero. */
inline phVec4 phNormalize3(const phVec4& v) {
    const float lengthSq = phDot3(v, v);
    const float scale = phReciprocalLength(lengthSq);
    // The constants 0x825CB7C0 and 0x825CB7D0 have 0 as w, so the estimate stays as it is there.
    const float estimate = lengthSq == 0.0f ? 0.0f : phEstimateReciprocalRoot(lengthSq);
    return phScale(v, {scale, scale, scale, fmaf(-(lengthSq * (estimate * estimate)), 0.0f, estimate)});
}

/** v . (x, y, z) + w. The vector unit rounds such a sum only once, at the end. */
inline float phSumProducts(const phVec4& v, float x, float y, float z, float w = 0.0f) {
    return static_cast<float>(static_cast<double>(v.x) * x + static_cast<double>(v.y) * y +
                              static_cast<double>(v.z) * z + w);
}

/** Point transform: v.x*row0 + v.y*row1 + v.z*row2 + row3. The vector code leaves v.x in w. */
inline phVec4 phTransformPoint(const phMat44& m, const phVec4& v) {
    const phVec4* row = m.row;
    return {phSumProducts(v, row[0].x, row[1].x, row[2].x, row[3].x),
            phSumProducts(v, row[0].y, row[1].y, row[2].y, row[3].y),
            phSumProducts(v, row[0].z, row[1].z, row[2].z, row[3].z), v.x};
}

/** Direction transform. The vector code leaves x in w. */
inline phVec4 phRotate(const phMat44& m, const phVec4& v) {
    const phVec4* row = m.row;
    const float x = phSumProducts(v, row[0].x, row[1].x, row[2].x);
    return {x, phSumProducts(v, row[0].y, row[1].y, row[2].y), phSumProducts(v, row[0].z, row[1].z, row[2].z), x};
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

// ── Polygons ────────────────────────────────────────────────────────────────

/** Triangle or quad. The low byte of the area's bit pattern holds the material index. */
struct phPolygonLayout {
    float    m_normal[3];      // +0x00  unit length
    float    m_area;           // +0x0C  see phPolygon_GetMaterialIndex
    uint16_t m_vertex[4];      // +0x10  the fourth is 0 for a triangle
    uint16_t m_neighbor[4];   // +0x18  polygon across each edge, 0xFFFF = none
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

// ── Segment queries ─────────────────────────────────────────────────────────

struct phSegment {
    phVec4 start;
    phVec4 end;
};

/** One hit written by the segment tests (virtual slot 19). */
struct phSegmentHit {
    uint32_t m_pInstance;      // +0x00  phInst, set by the tests of the level; else 0
    uint8_t  m_paddingAfterInstance[12];      // +0x04
    phVec4   m_position;       // +0x10
    phVec4   m_normal;         // +0x20
    float    m_t;              // +0x30  0 at the segment start, 1 at its end
    float    m_depth;          // +0x34  how far the segment end lies behind the surface
    uint32_t m_materialId;     // +0x38
    int32_t  m_reservedAfterMaterial;  // +0x3C  set to -1, purpose unknown
    uint16_t m_part;           // +0x40  polygon, edge or vertex; for a capsule 0 = -y cap, 1 = +y cap, 2 = side
    uint16_t m_feature;        // +0x42  phPolygonFeature; 2 for a sphere or capsule
    uint8_t  m_startsOutside;  // +0x44  1 if the probe started outside the surface
    uint8_t  m_paddingAfterStartsOutside;          // +0x45
    uint16_t m_compositePart;  // +0x46  component of a composite, else 0
    uint8_t  m_paddingAfterCompositePart[8];       // +0x48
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
    hit->m_reservedAfterMaterial = -1;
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
    hit->m_reservedAfterMaterial = -1;
    hit->m_part = part;
    hit->m_feature = 2;
    hit->m_startsOutside = startsOutside;
    hit->m_compositePart = 0;
}

/** Batch of segments tested against one bound (virtual slot 25). */
struct phBoundSegmentQuery {
    int32_t  m_segmentCount;   // +0x00
    uint32_t m_pSegments;      // +0x04  phSegment* []
    uint8_t  m_paddingAfterSegments[8];       // +0x08
    phVec4   m_boundCenter;    // +0x10  world space
    phVec4   m_boxCenter;      // +0x20  of a box around all segments, world space
    phMat44  m_box;            // +0x30  its axes, and half the size of its box in row 3
    float    m_boxRadius;      // +0x70  of a sphere around the box
    uint32_t m_pMatrix;        // +0x74  bound to world
    uint32_t m_pHits;          // +0x78  phSegmentHit* [], may be null, as may each entry
    int32_t  m_hitCount;       // +0x7C
    uint32_t m_pHitIndices;    // +0x80  uint16_t[], segment index of each hit
};
PH_CHECK_OFFSET(phBoundSegmentQuery, m_boundCenter, 0x10);
PH_CHECK_OFFSET(phBoundSegmentQuery, m_pMatrix, 0x74);

int phIntersectSegmentSphere(const phVec4* start, const phVec4* delta, float radiusSq, float* outNear, float* outFar,
                             bool nearOnly);  // @ 0x8223DF98
/** Whether any point of a segment is within `radius` of `center`. */
bool phSegment_TouchesSphere(const phVec4* center, float radius, const phSegment* segment);  // @ 0x8228D6B0

void phPolygon_ComputeNormalAndArea(phPolygonLayout* polygon, const phVec4* vertices);  // @ 0x8221FE48
void phSphere_Enclose(phVec4* center, float* radius, const phVec4* points, uint32_t count);  // @ 0x822B7208

#include "ph_bound.hpp"
