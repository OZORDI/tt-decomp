/**
 * ph_bound_ribbon.cpp — rage::phBoundRibbon: life time,
 * loading and the data computed from the curves. The tests are in
 * ph_bound_ribbon_tests.cpp and ph_bound_ribbon_impacts.cpp. Also the one
 * written method of rage::phBoundSurface.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_ribbon.hpp"
#include "platform/platform.h"

#include "ph_archetype_internal.hpp"
#include "ph_bound_load.hpp"
#include "ph_heap.hpp"
#include "rage/rage_string.h"

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>

uint32_t g_pCurveManager = 0;  // object that owns all curves, may be null @ 0x8260666C

namespace {

const int kMaxSegments = 64;
const int kMaxLevels = 6;
const int kBalancePasses = 20;
const float kMinWeight = 1e-5f;       // @ 0x8207A0D8

/** new T[count]; a count that overflows asks for the largest size, which fails. */
template <class T> uint32_t AllocateArray(int count) {
    const bool overflows = static_cast<uint32_t>(count) > 0xFFFFFFFFu / sizeof(T);
    return phHeap_Allocate(overflows ? 0xFFFFFFFFu : static_cast<uint32_t>(count * sizeof(T)));
}

void FreeArray(uint32_t* pointer) {
    if (*pointer != 0) {
        phHeap_Free(*pointer);
    }
    *pointer = 0;
}

/** Finds sections that give every segment about the same height, starting from equal steps. */
void BalanceSegments(const phBoundRibbon* bound, float* sectionT, int count, float* halfHeights, float* offsets,
                     phVec4* normals) {
    bound->MeasureSegments(sectionT, count, halfHeights, offsets, normals);
    for (int pass = 0; pass < kBalancePasses; pass++) {
        for (int i = 0; i < count; i++) {
            halfHeights[i] = phSelect(halfHeights[i] - kMinWeight, halfHeights[i], kMinWeight);
        }
        bound->BalanceSections(sectionT, count, halfHeights);
        bound->MeasureSegments(sectionT, count, halfHeights, offsets, normals);
    }
}

}  // namespace

// ── Life time ───────────────────────────────────────────────────────────────

/** @ 0x8229D8D0 | size: 0xA0 */
phBoundRibbon::phBoundRibbon()
    : m_materialId(0), m_pCurves(0), m_curveCount(0), m_pointsPerCurve(0), m_pointStep(1.0f), m_sectionCount(-1),
      m_pNodeCenters(0), m_pNodeRadii(0), m_pNodeNormals(0), m_pNodeHalfHeights(0), m_pNodeOffsets(0), m_pSectionT(0),
      m_pSectionNormals(0), m_pSectionPoints(0), m_pSegmentNormals(0), m_pSegmentHalfHeights(0), m_pSegmentOffsets(0) {
    m_type = PH_BOUND_RIBBON;
    m_radiusAboutCentroid = 1.0f;
    m_radiusAboutOrigin = 1.0f;
    m_centroidOffset = phSplat(0.0f);
}

/** @ 0x8229D9C0 | size: 0x3C0. The deleting destructor is @ 0x8229D970 | size: 0x50. */
phBoundRibbon::~phBoundRibbon() {
    if (g_pCurveManager == 0) {
        for (int i = 0; i < m_curveCount; i++) {
            delete GetCurve(i);
        }
    }
    if (m_pCurves != 0) {
        phHeap_Free(m_pCurves);
    }
    FreeArray(&m_pNodeRadii);
    FreeArray(&m_pNodeCenters);
    FreeArray(&m_pSectionT);
    FreeArray(&m_pSectionNormals);
    FreeArray(&m_pSectionPoints);
    FreeArray(&m_pSegmentNormals);
    FreeArray(&m_pSegmentHalfHeights);
    FreeArray(&m_pSegmentOffsets);
    FreeArray(&m_pNodeNormals);
    FreeArray(&m_pNodeHalfHeights);
    FreeArray(&m_pNodeOffsets);
}

/** @ 0x822A2668 | size: 0x2E0. The curves themselves are not constructed. */
phBoundRibbon::phBoundRibbon(const rage::ResourceMap& map) : phBound(map) {
    rage::Relocate(m_pCurves, map);
    for (int i = 0; i < m_curveCount; i++) {
        rage::Relocate(phGuestPtr<uint32_t>(m_pCurves)[i], map);
    }
    rage::Relocate(m_pSectionT, map);
    rage::Relocate(m_pSectionNormals, map);
    rage::Relocate(m_pSectionPoints, map);
    rage::Relocate(m_pSegmentNormals, map);
    rage::Relocate(m_pSegmentHalfHeights, map);
    rage::Relocate(m_pSegmentOffsets, map);
    rage::Relocate(m_pNodeCenters, map);
    rage::Relocate(m_pNodeRadii, map);
    rage::Relocate(m_pNodeNormals, map);
    rage::Relocate(m_pNodeHalfHeights, map);
    rage::Relocate(m_pNodeOffsets, map);
}

/** Slot 11 @ 0x8229D6A0 | size: 0x20 */
const rage::phMaterial* phBoundRibbon::GetMaterial(int /*index*/) const {
    return phBound_GetMaterial(m_materialId);
}

/** Slot 12 @ 0x8229D6C0 | size: 0x8 */
uint32_t phBoundRibbon::GetMaterialId(int /*index*/) const {
    return m_materialId;
}

/** Slot 13 @ 0x8229D6C8 | size: 0x8 */
void phBoundRibbon::SetMaterial(uint32_t materialId) {
    m_materialId = materialId;
}

// ── Curves ──────────────────────────────────────────────────────────────────

void phBoundRibbon::EvaluateCurve(int curve, phVec4* outPoint, int unused, float t, phVec4* outTangent) const {
#if !TT_PLATFORM_XBOX360
    // A Vector3 has a stricter alignment than the variables of the callers.
    Vector3 point, tangent;
    GetCurve(curve)->EvaluateDerivative(&point, unused, t, outTangent != nullptr ? &tangent : nullptr, nullptr);
    std::memcpy(outPoint, &point, sizeof(*outPoint));
    if (outTangent != nullptr) {
        std::memcpy(outTangent, &tangent, sizeof(*outTangent));
    }
#else
    GetCurve(curve)->EvaluateDerivative(reinterpret_cast<Vector3*>(outPoint), unused, t,
                                        reinterpret_cast<Vector3*>(outTangent), nullptr);
#endif
}

void phBoundRibbon::EvaluateCurves(phVec4* outEdges, float t, phVec4* outTangent) const {
    const cvCurve<Vector3>* const curves[2] = {GetCurve(0), GetCurve(1)};
#if !TT_PLATFORM_XBOX360
    Vector3 edges[2], tangent;
    Vector3* const tangents[2] = {outTangent != nullptr ? &tangent : nullptr, nullptr};
    GetCurve(0)->EvaluateMany(2, curves, edges, -1, t, tangents);
    std::memcpy(outEdges, edges, sizeof(edges));
    if (outTangent != nullptr) {
        std::memcpy(outTangent, &tangent, sizeof(*outTangent));
    }
#else
    Vector3* const tangents[2] = {reinterpret_cast<Vector3*>(outTangent), nullptr};
    GetCurve(0)->EvaluateMany(2, curves, reinterpret_cast<Vector3*>(outEdges), -1, t, tangents);
#endif
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** @ 0x822A2C08 | size: 0x68. The array is a pointer, a count and a capacity. */
void phVec4Array_Allocate(uint32_t* array, int count) {
    uint32_t points = 0;
    if (count != 0) {
        const bool overflows = static_cast<uint32_t>(count) > 0x0FFFFFFFu;
        points = phGuestAddress(rage_Alloc(overflows ? 0xFFFFFFFFu : count * sizeof(phVec4)));
    }
    array[0] = points;
    reinterpret_cast<uint16_t*>(array)[3] = static_cast<uint16_t>(count);
}

/** Sets the count; an array without memory gets it. phVec4Array_Resize @ 0x82247C20 | size: 0x78 */
void phVec4Array_Resize(void* array, int count) {
    uint16_t* const sizes = static_cast<uint16_t*>(array) + 2;    // count and capacity
    if (sizes[1] == 0) {
        phVec4Array_Allocate(static_cast<uint32_t*>(array), count);
    }
    sizes[0] = static_cast<uint16_t>(count);
}

static void AllocatePoints(cvCurve<Vector3>* curve, int count) {
    curve->m_points = nullptr;
    if (count != 0) {
        const bool overflows = static_cast<uint32_t>(count) > 0x0FFFFFFFu;
        curve->m_points =
            static_cast<Vector3*>(rage_Alloc(overflows ? 0xFFFFFFFFu : count * static_cast<uint32_t>(sizeof(Vector3))));
    }
    curve->m_pointCapacity = static_cast<uint16_t>(count);
}

/** @ 0x822A2948 | size: 0x198. Text form: name[count] open|closed { x y z ... } */
void cvCurve_Load(cvCurve<Vector3>* curve, void* tokenizer) {
    char name[128];
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    char* bracket = strrchr(name, '[');
    *bracket = '\0';
    const int count = atoi(bracket + 1);

    AllocatePoints(curve, count);
    if (curve->m_pointCapacity == 0) {
        curve->m_points = nullptr;
    }
    curve->m_pointCount = 0;
    curve->BeforeLoadPoints();
    if (curve->m_pointCapacity == 0) {
        AllocatePoints(curve, count);
    }
    curve->m_pointCount = static_cast<uint16_t>(count);

    char shape[16];
    phTokenizer_GetToken(tokenizer, shape, static_cast<int>(sizeof shape));
    bool isClosed = false;
    if (_stricmp(shape, "closed") == 0) {
        isClosed = true;
    } else if (_stricmp(shape, "open") != 0) {
        rage_DebugLog("Unrecognized token '%s'", shape);
    }

    phTokenizer_SkipToken(tokenizer, "{");
    for (int i = 0; i < count; i++) {
        phTokenizer_GetVector3(tokenizer, &curve->m_points[i].m_x);
    }
    phTokenizer_SkipToken(tokenizer, "}");
    curve->m_isLooping = isClosed;
    curve->Rebuild();
}

/** @ 0x8229DD80 | size: 0x78 */
void phBoundRibbon::AllocateCurves(int count) {
    m_curveCount = count;
    m_pCurves = AllocateArray<uint32_t>(count);
}

/**
 * Slot 36 @ 0x822A06D0 | size: 0x310
 *
 * A curve is "curve:" and a number in the manager, or its points. The number
 * of points is taken from the first curve.
 */
bool phBoundRibbon::Load_v110(void* tokenizer) {
    AllocateCurves(phBoundLoad_NamedInt(tokenizer));

    for (int i = 0; i < m_curveCount; i++) {
        uint32_t curve;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "curve:", true)) {
            const int index = phTokenizer_GetInt(tokenizer);
            curve = phGuestVCall<7, uint32_t>(phGuestPtr<void>(g_pCurveManager), index);
        } else if (g_pCurveManager != 0) {
            curve = phGuestVCall<5, uint32_t>(phGuestPtr<void>(g_pCurveManager), tokenizer);
        } else {
            cvCurve<Vector3>* created = new cvCurve<Vector3>;
            cvCurve_Load(created, tokenizer);
            curve = phGuestAddress(created);
        }
        phGuestPtr<uint32_t>(m_pCurves)[i] = curve;
        if (m_pointsPerCurve == 0) {
            const int count = GetCurve(i)->m_pointCount;
            m_pointStep = 1.0f / static_cast<float>(count - 1);
            m_pointsPerCurve = count;
        }
    }
    m_pointsPerCurve = GetCurve(0)->m_pointCount;

    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        SetCentroidOffset(&centroid);
    }
    if (phBoundLoad_MaterialCount(tokenizer) > 0) {
        m_materialId = phBound_LoadMaterial(tokenizer);
    }
    BuildSegments();
    CalculateExtents();
    return true;
}

// ── Box tree ────────────────────────────────────────────────────────────────

/**
 * @ 0x8229E2F0 | size: 0x454
 *
 * Sphere and box around the part of all curves from startT to endT. The sphere
 * starts as the longest of four lines between the ends and grows over samples.
 * `outMin` and `outMax` may be null.
 */
void phBoundRibbon::CalculateSphere(phVec4* outCenter, float* outRadius, float startT, float endT,
                                    phVec4* outMin, phVec4* outMax) const {
    if (outMin != nullptr) {
        outMin->x = outMin->y = outMin->z = FLT_MAX;
    }
    if (outMax != nullptr) {
        outMax->x = outMax->y = outMax->z = -FLT_MAX;
    }

    phVec4 corners[2][2];  // curve, end
    EvaluateCurve(0, &corners[0][0], -1, startT);
    EvaluateCurve(0, &corners[0][1], -1, endT);
    EvaluateCurve(1, &corners[1][0], -1, startT);
    EvaluateCurve(1, &corners[1][1], -1, endT);

    const phVec4* const kLines[4][2] = {
        {&corners[0][0], &corners[0][1]},
        {&corners[0][0], &corners[1][1]},
        {&corners[1][0], &corners[0][1]},
        {&corners[1][0], &corners[1][1]},
    };
    float radiusSq = 0.0f;
    for (int i = 0; i < 4; i++) {
        const phVec4 line = *kLines[i][0] - *kLines[i][1];
        const float lengthSq = phDot3(line, line);
        if (i == 0 || lengthSq > radiusSq * 4.0f) {
            *outCenter = phScale(*kLines[i][0] + *kLines[i][1], {0.5f, 0.5f, 0.5f, 0.0f});
            radiusSq = lengthSq * 0.25f;
        }
    }

    // Ten samples for each piece between two points
    for (int sample = 0; sample <= m_pointsPerCurve * 10 - 10; sample++) {
        const float t = static_cast<float>(sample) * m_pointStep * (endT - startT) * 0.1f + startT;
        for (int curve = 0; curve < m_curveCount; curve++) {
            phVec4 point;
            EvaluateCurve(curve, &point, -1, t);
            const phVec4 away = point - *outCenter;
            const float distanceSq = phDot3(away, away);
            if (distanceSq > radiusSq) {
                const float ratio = sqrtf(radiusSq / distanceSq);
                *outCenter = phAddScaled(*outCenter, away, (1.0f - ratio) * 0.5f);
                const phVec4 newRadius = *outCenter - point;
                radiusSq = phDot3(newRadius, newRadius);
            }
            if (outMin != nullptr) {
                outMin->x = point.x < outMin->x ? point.x : outMin->x;
                outMin->y = point.y < outMin->y ? point.y : outMin->y;
                outMin->z = point.z < outMin->z ? point.z : outMin->z;
            }
            if (outMax != nullptr) {
                outMax->x = point.x > outMax->x ? point.x : outMax->x;
                outMax->y = point.y > outMax->y ? point.y : outMax->y;
                outMax->z = point.z > outMax->z ? point.z : outMax->z;
            }
        }
    }
    *outRadius = sqrtf(radiusSq);
}

/** @ 0x8229E748 | size: 0x2B4. Mean normal of a part of the strip, and its extent along that normal from `center`. */
void phBoundRibbon::CalculateSlab(const phVec4* center, phVec4* outNormal, float* outHalfHeight,
                                  float* outOffset, float startT, float endT) const {
    phVec4 corners[2][2];  // curve, end
    EvaluateCurve(0, &corners[0][0], -1, startT);
    EvaluateCurve(0, &corners[0][1], -1, endT);
    EvaluateCurve(1, &corners[1][0], -1, startT);
    EvaluateCurve(1, &corners[1][1], -1, endT);
    *outNormal = phNormalize3(phCross3(corners[1][0] - corners[0][1], corners[1][1] - corners[0][0]));

    float lowest = 0.0f;
    float highest = 0.0f;
    for (float t = startT; t <= endT; t = (endT - startT) * m_pointStep * 0.25f + t) {
        for (int curve = 0; curve < 2; curve++) {
            phVec4 point;
            EvaluateCurve(curve, &point, -1, t);
            const float height = phDot3(point - *center, *outNormal);
            lowest = phSelect(height - lowest, lowest, height);
            highest = phSelect(height - highest, height, highest);
        }
    }
    *outHalfHeight = (highest - lowest) * 0.5f;
    *outOffset = (highest + lowest) * 0.5f;
}

/** Slot 37 @ 0x8229DDF8 | size: 0x4F8. Box and radii of the bound, and the box tree. */
void phBoundRibbon::CalculateExtents() {
    m_boxMin.x = m_boxMin.y = m_boxMin.z = FLT_MAX;
    m_boxMax.x = m_boxMax.y = m_boxMax.z = -FLT_MAX;
    phVec4 center;
    CalculateSphere(&center, &m_radiusAboutCentroid, 0.0f, 1.0f, &m_boxMin,
                    &m_boxMax);
    SetCentroidOffset(&center);
    m_radiusAboutOrigin =
        phLengthFromSquare(phDot3(m_centroidOffset, m_centroidOffset)) + m_radiusAboutCentroid;

    m_levelCount = 0;
    while ((1 << m_levelCount) < m_pointsPerCurve * 4 - 4) {
        m_levelCount++;
    }
    if (m_levelCount > kMaxLevels) {
        if ((g_phCollisionFlags & kReportProblems) != 0) {
            rage_DebugLog("Road has %d vertices, resulting in a tree of depth %d.  This is too many (clamping to 6).",
                          m_pointsPerCurve, m_levelCount);
        }
        m_levelCount = kMaxLevels;
    }

    const int nodeCount = phRibbonNode_Index(m_levelCount, 0);
    m_pNodeCenters = AllocateArray<phVec4>(nodeCount);
    m_pNodeRadii = AllocateArray<float>(nodeCount);
    m_pNodeNormals = AllocateArray<phVec4>(nodeCount);
    m_pNodeHalfHeights = AllocateArray<float>(nodeCount);
    m_pNodeOffsets = AllocateArray<float>(nodeCount);

    // The last level sets the borders of all nodes. No level at all gives a shift by -1, which is 0 on the PowerPC.
    const int leafCount = m_levelCount > 0 ? 1 << (m_levelCount - 1) : 0;
    float* borderT = static_cast<float*>(__builtin_alloca((leafCount + 1) * sizeof(float)));
    float* halfHeights = static_cast<float*>(__builtin_alloca((leafCount + 1) * sizeof(float)));
    float* offsets = static_cast<float*>(__builtin_alloca((leafCount + 1) * sizeof(float)));
    phVec4* normals = static_cast<phVec4*>(__builtin_alloca((leafCount + 1) * sizeof(phVec4)));
    const float step = 1.0f / static_cast<float>(leafCount);
    for (int i = 0; i < leafCount + 1; i++) {
        borderT[i] = static_cast<float>(i) * step;
    }
    BalanceSegments(this, borderT, leafCount, halfHeights, offsets, normals);

    for (int level = 1; level < m_levelCount; level++) {
        const int width = 1 << (m_levelCount - level - 1);
        for (int i = 0; i < 1 << level; i++) {
            const int node = phRibbonNode_Index(level, i);
            const float startT = borderT[i * width];
            const float endT = borderT[(i + 1) * width];
            phVec4* nodeCenter = phGuestPtr<phVec4>(m_pNodeCenters) + node;
            CalculateSphere(nodeCenter, phGuestPtr<float>(m_pNodeRadii) + node, startT, endT,
                            nullptr, nullptr);
            CalculateSlab(nodeCenter, phGuestPtr<phVec4>(m_pNodeNormals) + node,
                          phGuestPtr<float>(m_pNodeHalfHeights) + node,
                          phGuestPtr<float>(m_pNodeOffsets) + node, startT, endT);
        }
    }
}

// ── Segments ────────────────────────────────────────────────────────────────

/**
 * @ 0x8229EA00 | size: 0x250
 *
 * Moves the inner sections so that all segments get the same share of the
 * weights, taking the weight of a segment as spread evenly over its length.
 */
void phBoundRibbon::BalanceSections(float* sectionT, int segmentCount, const float* weights) const {
    float* moves = static_cast<float*>(__builtin_alloca(segmentCount * sizeof(float)));
    float total = 0.0f;
    for (int i = 0; i < segmentCount; i++) {
        total += weights[i];
    }

    const float share = 1.0f / static_cast<float>(segmentCount);
    int segment = 0;
    float before = 0.0f;              // weight of the segments in front of `segment`
    float after = weights[0];         // the same with `segment` itself
    for (int i = 1; i < segmentCount; i++) {
        const float target = phProduct(static_cast<float>(i) * share, total);
        while (target > after) {
            segment++;
            before = after;
            after += weights[segment];
        }
        const float start = sectionT[segment];
        moves[i] = (target - before) / (after - before) * (sectionT[segment + 1] - start) + start - sectionT[i];
    }
    for (int i = 1; i < segmentCount; i++) {
        sectionT[i] += moves[i];
    }
}

/** @ 0x8229EC50 | size: 0x2E4. Normal of each segment and its extent along it from the start of the first curve. */
void phBoundRibbon::MeasureSegments(const float* sectionT, int segmentCount, float* outHalfHeights,
                                    float* outOffsets, phVec4* outNormals) const {
    phVec4 leftEnd;
    phVec4 rightEnd;
    EvaluateCurve(0, &leftEnd, -1, 0.0f);
    EvaluateCurve(1, &rightEnd, -1, 0.0f);

    for (int i = 0; i < segmentCount; i++) {
        const phVec4 left = leftEnd;
        const phVec4 right = rightEnd;
        EvaluateCurve(0, &leftEnd, -1, sectionT[i + 1]);
        EvaluateCurve(1, &rightEnd, -1, sectionT[i + 1]);
        outNormals[i] = phNormalize3(phCross3(right - leftEnd, rightEnd - left));

        const float endHeight = phDot3(leftEnd - left, outNormals[i]);
        float lowest = phSelect(endHeight, 0.0f, endHeight);
        float highest = phSelect(endHeight, endHeight, 0.0f);
        float part = 0.1f;
        do {
            for (int curve = 0; curve < 2; curve++) {
                phVec4 point;
                EvaluateCurve(curve, &point, -1,
                              (sectionT[i + 1] - sectionT[i]) * part + sectionT[i]);
                const float height = phDot3(point - left, outNormals[i]) * 1.001f;
                lowest = phSelect(height - lowest, lowest, height);
                highest = phSelect(height - highest, height, highest);
            }
            part += 0.1f;
        } while (part < 1.0f);
        outHalfHeights[i] = (highest - lowest) * 0.5f;
        outOffsets[i] = (highest + lowest) * 0.5f;
    }
}

/** @ 0x822A0268 | size: 0x468. Chooses the sections and computes the arrays from +0xA4 on. */
void phBoundRibbon::BuildSegments() {
    m_segmentCount = m_pointsPerCurve * 8 - 8;
    if (m_segmentCount > kMaxSegments) {
        if ((g_phCollisionFlags & kReportProblems) != 0) {
            rage_DebugLog("Road has %d vertices, resulting in %d segments.  This is too many (clamping to 64).",
                          m_pointsPerCurve, m_segmentCount);
        }
        m_segmentCount = kMaxSegments;
    }
    m_sectionCount = m_segmentCount + 1;
    m_pSectionT = AllocateArray<float>(m_sectionCount);
    m_pSectionNormals = AllocateArray<phVec4>(m_sectionCount);
    m_pSectionPoints = AllocateArray<phVec4>(m_sectionCount);
    m_pSegmentNormals = AllocateArray<phVec4>(m_segmentCount);
    m_pSegmentHalfHeights = AllocateArray<float>(m_segmentCount);
    m_pSegmentOffsets = AllocateArray<float>(m_segmentCount);

    float* sectionT = phGuestPtr<float>(m_pSectionT);
    const float step = 1.0f / static_cast<float>(m_segmentCount);
    for (int i = 0; i < m_sectionCount - 1; i++) {
        sectionT[i] = static_cast<float>(i) * step;
    }
    sectionT[m_segmentCount] = 1.0f;
    BalanceSegments(this, sectionT, m_segmentCount, phGuestPtr<float>(m_pSegmentHalfHeights),
                    phGuestPtr<float>(m_pSegmentOffsets), phGuestPtr<phVec4>(m_pSegmentNormals));

    for (int i = 0; i < m_sectionCount; i++) {
        phVec4* left = phGuestPtr<phVec4>(m_pSectionPoints) + i;
        phVec4 right;
        phVec4 tangent;
        EvaluateCurve(0, left, -1, sectionT[i], &tangent);
        EvaluateCurve(1, &right, -1, sectionT[i]);
        const phVec4 across = right - *left;
        phGuestPtr<phVec4>(m_pSectionNormals)[i] =
            phNormalize3(phCross3(phCross3(across, tangent), across));
    }
}

/**
 * Slot 38 of phBoundSurface @ 0x822AFE88 | size: 0x12C
 *
 * Bilinear lookup in a 32 x 32 height grid with two units between samples,
 * centered on the origin. Samples past the last row or column count as 0.
 */
float phBoundSurface::SampleHeight(float fx, float fy) const {
    if (m_pSamples == 0) {
        return 0.0f;
    }
    const float* heights = phGuestPtr<const float>(phGuestPtr<const uint32_t>(m_pSamples)[0x2000 / 4]);

    const float x = fx * 0.5f;
    const float y = fy * 0.5f;
    const int column = static_cast<int>(x + 16.0f);
    const int row = static_cast<int>(y + 16.0f);
    const float* sample = heights + row * 32 + column;
    const float h00 = sample[0];
    const float h10 = column < 31 ? sample[1] : 0.0f;
    const float h01 = row < 31 ? sample[32] : 0.0f;
    const float h11 = (column < 31 && row < 31) ? sample[33] : 0.0f;

    const float tx = x - (static_cast<float>(column) - 16.0f);
    const float ty = y - (static_cast<float>(row) - 16.0f);
    float height = tx * (1.0f - ty) * h01;
    height = fmaf((1.0f - tx) * (1.0f - ty), h11, height);
    height = fmaf((1.0f - tx) * ty, h10, height);
    return fmaf(tx * ty, h00, height);
}
