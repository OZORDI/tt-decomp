/**
 * ph_bound_ribbon.cpp — rage::phBoundRibbon (vtable 0x820589BC): life time,
 * loading and the data computed from the curves. The tests are in
 * ph_bound_ribbon_tests.cpp and ph_bound_ribbon_impacts.cpp. Also the one
 * written method of rage::phBoundSurface.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound_ribbon.hpp"

#include "ph_archetype_internal.hpp"
#include "ph_bound_load.hpp"
#include "ph_heap.hpp"
#include "ph_physics.hpp"

#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <cstring>

void ph_AdvanceSegmentedPtr(void* resource, void* pointer);  // @ 0x820C3870, relocates one pointer
extern "C" void rage_free(void* block);                      // operator delete @ 0x820C00C0
extern "C" int _stricmp(const char* a, const char* b);       // @ 0x82433A40
extern "C" uint32_t g_pCurveManager;       // object that owns all curves, may be null  @ 0x8260666C

namespace {

const uint32_t kReportSizes = 0x200;  // in g_phCollisionFlags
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
void BalanceSegments(const void* self, float* sectionT, int count, float* halfHeights, float* offsets,
                     phVec4* normals) {
    phBoundRibbon_MeasureSegments(self, sectionT, count, halfHeights, offsets, normals);
    for (int pass = 0; pass < kBalancePasses; pass++) {
        for (int i = 0; i < count; i++) {
            halfHeights[i] = phSelect(halfHeights[i] - kMinWeight, halfHeights[i], kMinWeight);
        }
        phBoundRibbon_BalanceSections(self, sectionT, count, halfHeights);
        phBoundRibbon_MeasureSegments(self, sectionT, count, halfHeights, offsets, normals);
    }
}

}  // namespace

// ── Life time ───────────────────────────────────────────────────────────────

/** @ 0x8229D8D0 | size: 0xA0 */
void phBoundRibbon_Constructor(void* self) {
    phBound_Constructor(self);

    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_pVtable = 0x820589BC;
    ribbon->m_type = PH_BOUND_RIBBON;
    ribbon->m_radiusAboutCentroid = 1.0f;
    ribbon->m_radiusAboutOrigin = 1.0f;
    ribbon->m_centroidOffset = phSplat(0.0f);
    ribbon->m_materialId = 0;
    ribbon->m_pCurves = 0;
    ribbon->m_curveCount = 0;
    ribbon->m_pointsPerCurve = 0;
    ribbon->m_pointStep = 1.0f;
    ribbon->m_sectionCount = -1;
    ribbon->m_pNodeCentres = 0;
    ribbon->m_pNodeRadii = 0;
    ribbon->m_pNodeNormals = 0;
    ribbon->m_pNodeHalfHeights = 0;
    ribbon->m_pNodeOffsets = 0;
    ribbon->m_pSectionT = 0;
    ribbon->m_pSectionNormals = 0;
    ribbon->m_pSectionPoints = 0;
    ribbon->m_pSegmentNormals = 0;
    ribbon->m_pSegmentHalfHeights = 0;
    ribbon->m_pSegmentOffsets = 0;
}

/** Destructor @ 0x8229D9C0 | size: 0x3C0. The curves are deleted only if no manager owns them. */
void phBoundRibbon_Destructor(void* self) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_pVtable = 0x820589BC;
    if (g_pCurveManager == 0) {
        for (int i = 0; i < ribbon->m_curveCount; i++) {
            const uint32_t curve = phRibbon_Curves(ribbon)[i];
            if (curve != 0) {
                phGuestVCall<0>(phGuestPtr<void>(curve), 1);
            }
        }
    }
    if (ribbon->m_pCurves != 0) {
        phHeap_Free(ribbon->m_pCurves);
    }
    FreeArray(&ribbon->m_pNodeRadii);
    FreeArray(&ribbon->m_pNodeCentres);
    FreeArray(&ribbon->m_pSectionT);
    FreeArray(&ribbon->m_pSectionNormals);
    FreeArray(&ribbon->m_pSectionPoints);
    FreeArray(&ribbon->m_pSegmentNormals);
    FreeArray(&ribbon->m_pSegmentHalfHeights);
    FreeArray(&ribbon->m_pSegmentOffsets);
    FreeArray(&ribbon->m_pNodeNormals);
    FreeArray(&ribbon->m_pNodeHalfHeights);
    FreeArray(&ribbon->m_pNodeOffsets);
    ribbon->m_pVtable = 0x820276C4;
}

/** Slot 0 @ 0x8229D970 | size: 0x50 */
void* phBoundRibbon_Delete(void* self, int flags) {
    phBoundRibbon_Destructor(self);
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

/** Resource constructor @ 0x822A2668 | size: 0x2E0. Relocates every pointer of a ribbon loaded in place. */
void phBoundRibbon_ResourceConstructor(void* self, void* resource) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_pVtable = 0x820589BC;
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pCurves);
    for (int i = 0; i < ribbon->m_curveCount; i++) {
        ph_AdvanceSegmentedPtr(resource, phGuestPtr<uint32_t>(ribbon->m_pCurves) + i);
    }
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pSectionT);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pSectionNormals);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pSectionPoints);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pSegmentNormals);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pSegmentHalfHeights);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pSegmentOffsets);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pNodeCentres);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pNodeRadii);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pNodeNormals);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pNodeHalfHeights);
    ph_AdvanceSegmentedPtr(resource, &ribbon->m_pNodeOffsets);
}

/** Slot 11 @ 0x8229D6A0 | size: 0x20 */
const rage::phMaterial* phBoundRibbon_GetMaterial(const void* self) {
    return phBound_GetMaterial(phLayout<phBoundRibbonLayout>(self)->m_materialId);
}

/** Slot 12 @ 0x8229D6C0 | size: 0x8 */
uint32_t phBoundRibbon_GetMaterialId(const void* self) {
    return phLayout<phBoundRibbonLayout>(self)->m_materialId;
}

/** Slot 13 @ 0x8229D6C8 | size: 0x8 */
void phBoundRibbon_SetMaterial(void* self, uint32_t materialId) {
    phLayout<phBoundRibbonLayout>(self)->m_materialId = materialId;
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

/** Sets the count; an array without memory gets it. phVec4Array_Resize @ 0x82247C20 (was xe_7C20) | size: 0x78 */
void phVec4Array_Resize(void* array, int count) {
    uint16_t* const sizes = static_cast<uint16_t*>(array) + 2;    // count and capacity
    if (sizes[1] == 0) {
        phVec4Array_Allocate(static_cast<uint32_t*>(array), count);
    }
    sizes[0] = static_cast<uint16_t>(count);
}

/** Slot 0 of cvCurve @ 0x822A2B98 | size: 0x70 */
void phCurve_Delete(phCurveLayout* self, uint32_t flags) {
    self->m_pVtable = 0x82058A84;
    if (self->m_capacity != 0) {
        rage_free(phGuestPtr<void>(self->m_pPoints));
    }
    if ((flags & 1) != 0) {
        rage_free(self);
    }
}

/** @ 0x822A2948 | size: 0x198. Text form: name[count] open|closed { x y z ... } */
void phCurve_Load(phCurveLayout* self, void* tokenizer) {
    char name[128];
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    char* bracket = strrchr(name, '[');
    *bracket = '\0';
    const int count = atoi(bracket + 1);

    phVec4Array_Allocate(&self->m_pPoints, count);
    if (self->m_capacity == 0) {
        self->m_capacity = 0;
        self->m_pPoints = 0;
    }
    self->m_pointCount = 0;
    phGuestVCall<6>(self);
    phVec4Array_Resize(&self->m_pPoints, count);

    char shape[16];
    phTokenizer_GetToken(tokenizer, shape, static_cast<int>(sizeof shape));
    bool isClosed = false;
    if (_stricmp(shape, "closed") == 0) {
        isClosed = true;
    } else if (_stricmp(shape, "open") != 0) {
        nop_8240E6D0("Unrecognized token '%s'", shape);
    }

    phTokenizer_SkipToken(tokenizer, "{");
    for (int i = 0; i < count; i++) {
        phTokenizer_GetVector3(tokenizer, &phGuestPtr<phVec4>(self->m_pPoints)[i].x);
    }
    phTokenizer_SkipToken(tokenizer, "}");
    self->m_isClosed = isClosed;
    phGuestVCall<7>(self);
}

/** @ 0x8229DD80 | size: 0x78 */
void phBoundRibbon_AllocateCurves(void* self, int count) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_curveCount = count;
    ribbon->m_pCurves = AllocateArray<uint32_t>(count);
}

/**
 * Slot 36 @ 0x822A06D0 | size: 0x310
 *
 * A curve is "curve:" and a number in the manager, or its points. The number
 * of points is taken from the first curve.
 */
bool phBoundRibbon_Load(void* self, void* tokenizer) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    phBoundRibbon_AllocateCurves(self, phBoundLoad_NamedInt(tokenizer));

    for (int i = 0; i < ribbon->m_curveCount; i++) {
        uint32_t curve;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "curve:", true)) {
            const int index = phTokenizer_GetInt(tokenizer);
            curve = phGuestVCall<7, uint32_t>(phGuestPtr<void>(g_pCurveManager), index);
        } else if (g_pCurveManager != 0) {
            curve = phGuestVCall<5, uint32_t>(phGuestPtr<void>(g_pCurveManager), tokenizer);
        } else {
            curve = phHeap_Allocate(sizeof(phCurveLayout));
            phCurveLayout* created = phGuestPtr<phCurveLayout>(curve);
            if (created != nullptr) {
                created->m_pVtable = 0x82058A84;
                created->m_pPoints = 0;
                created->m_pointCount = 0;
                created->m_capacity = 0;
                created->m_isClosed = 0;
                created->m_unk04 = 0;
            }
            phCurve_Load(created, tokenizer);
        }
        phGuestPtr<uint32_t>(ribbon->m_pCurves)[i] = curve;
        if (ribbon->m_pointsPerCurve == 0) {
            const int count = phGuestPtr<const phCurveLayout>(phRibbon_Curves(ribbon)[i])->m_pointCount;
            ribbon->m_pointStep = 1.0f / static_cast<float>(count - 1);
            ribbon->m_pointsPerCurve = count;
        }
    }
    ribbon->m_pointsPerCurve = phGuestPtr<const phCurveLayout>(phRibbon_Curves(ribbon)[0])->m_pointCount;

    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        phGuestVCall<6>(self, static_cast<const phVec4*>(&centroid));
    }
    if (phBoundLoad_MaterialCount(tokenizer) > 0) {
        ribbon->m_materialId = phBound_LoadMaterial(tokenizer);
    }
    phBoundRibbon_BuildSegments(self);
    phGuestVCall<37>(self);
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
void phBoundRibbon_CalculateSphere(const void* self, phVec4* outCentre, float* outRadius, float startT, float endT,
                                   phVec4* outMin, phVec4* outMax) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    if (outMin != nullptr) {
        outMin->x = outMin->y = outMin->z = FLT_MAX;
    }
    if (outMax != nullptr) {
        outMax->x = outMax->y = outMax->z = -FLT_MAX;
    }

    phVec4 corners[2][2];  // curve, end
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &corners[0][0], -1, startT);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &corners[0][1], -1, endT);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &corners[1][0], -1, startT);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &corners[1][1], -1, endT);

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
            *outCentre = phScale3(*kLines[i][0] + *kLines[i][1], 0.5f);
            radiusSq = lengthSq * 0.25f;
        }
    }

    // Ten samples for each piece between two points
    for (int sample = 0; sample <= ribbon->m_pointsPerCurve * 10 - 10; sample++) {
        const float t = static_cast<float>(sample) * ribbon->m_pointStep * (endT - startT) * 0.1f + startT;
        for (int curve = 0; curve < ribbon->m_curveCount; curve++) {
            phVec4 point;
            phCurve_Evaluate(phRibbon_Curves(ribbon)[curve], &point, -1, t);
            const phVec4 away = point - *outCentre;
            const float distanceSq = phDot3(away, away);
            if (distanceSq > radiusSq) {
                const float ratio = sqrtf(radiusSq / distanceSq);
                *outCentre = away * ((1.0f - ratio) * 0.5f) + *outCentre;
                const phVec4 newRadius = *outCentre - point;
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

/** @ 0x8229E748 | size: 0x2B4. Mean normal of a part of the strip, and its extent along that normal from `centre`. */
void phBoundRibbon_CalculateSlab(const void* self, const phVec4* centre, phVec4* outNormal, float* outHalfHeight,
                                 float* outOffset, float startT, float endT) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    phVec4 corners[2][2];  // curve, end
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &corners[0][0], -1, startT);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &corners[0][1], -1, endT);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &corners[1][0], -1, startT);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &corners[1][1], -1, endT);
    *outNormal = phNormalize3(phCross3(corners[1][0] - corners[0][1], corners[1][1] - corners[0][0]));

    float lowest = 0.0f;
    float highest = 0.0f;
    for (float t = startT; t <= endT; t = (endT - startT) * ribbon->m_pointStep * 0.25f + t) {
        for (int curve = 0; curve < 2; curve++) {
            phVec4 point;
            phCurve_Evaluate(phRibbon_Curves(ribbon)[curve], &point, -1, t);
            const float height = phDot3(point - *centre, *outNormal);
            lowest = phSelect(height - lowest, lowest, height);
            highest = phSelect(height - highest, height, highest);
        }
    }
    *outHalfHeight = (highest - lowest) * 0.5f;
    *outOffset = (highest + lowest) * 0.5f;
}

/** Slot 37 @ 0x8229DDF8 | size: 0x4F8. Box and radii of the bound, and the box tree. */
void phBoundRibbon_CalculateExtents(void* self) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_boxMin.x = ribbon->m_boxMin.y = ribbon->m_boxMin.z = FLT_MAX;
    ribbon->m_boxMax.x = ribbon->m_boxMax.y = ribbon->m_boxMax.z = -FLT_MAX;
    phVec4 centre;
    phBoundRibbon_CalculateSphere(self, &centre, &ribbon->m_radiusAboutCentroid, 0.0f, 1.0f, &ribbon->m_boxMin,
                                  &ribbon->m_boxMax);
    phGuestVCall<6>(self, static_cast<const phVec4*>(&centre));
    ribbon->m_radiusAboutOrigin =
        sqrtf(phDot3(ribbon->m_centroidOffset, ribbon->m_centroidOffset)) + ribbon->m_radiusAboutCentroid;

    ribbon->m_levelCount = 0;
    while ((1 << ribbon->m_levelCount) < ribbon->m_pointsPerCurve * 4 - 4) {
        ribbon->m_levelCount++;
    }
    if (ribbon->m_levelCount > kMaxLevels) {
        if ((g_phCollisionFlags & kReportSizes) != 0) {
            nop_8240E6D0("Road has %d vertices, resulting in a tree of depth %d.  This is too many (clamping to 6)",
                         ribbon->m_pointsPerCurve, ribbon->m_levelCount);
        }
        ribbon->m_levelCount = kMaxLevels;
    }

    const int nodeCount = phRibbonNode_Index(ribbon->m_levelCount, 0);
    ribbon->m_pNodeCentres = AllocateArray<phVec4>(nodeCount);
    ribbon->m_pNodeRadii = AllocateArray<float>(nodeCount);
    ribbon->m_pNodeNormals = AllocateArray<phVec4>(nodeCount);
    ribbon->m_pNodeHalfHeights = AllocateArray<float>(nodeCount);
    ribbon->m_pNodeOffsets = AllocateArray<float>(nodeCount);

    // The last level sets the borders of all nodes. No level at all gives a shift by -1, which is 0 on the PowerPC.
    const int leafCount = ribbon->m_levelCount > 0 ? 1 << (ribbon->m_levelCount - 1) : 0;
    float* borderT = static_cast<float*>(__builtin_alloca((leafCount + 1) * sizeof(float)));
    float* halfHeights = static_cast<float*>(__builtin_alloca((leafCount + 1) * sizeof(float)));
    float* offsets = static_cast<float*>(__builtin_alloca((leafCount + 1) * sizeof(float)));
    phVec4* normals = static_cast<phVec4*>(__builtin_alloca((leafCount + 1) * sizeof(phVec4)));
    const float step = 1.0f / static_cast<float>(leafCount);
    for (int i = 0; i < leafCount + 1; i++) {
        borderT[i] = static_cast<float>(i) * step;
    }
    BalanceSegments(self, borderT, leafCount, halfHeights, offsets, normals);

    for (int level = 1; level < ribbon->m_levelCount; level++) {
        const int width = 1 << (ribbon->m_levelCount - level - 1);
        for (int i = 0; i < 1 << level; i++) {
            const int node = phRibbonNode_Index(level, i);
            const float startT = borderT[i * width];
            const float endT = borderT[(i + 1) * width];
            phVec4* nodeCentre = phGuestPtr<phVec4>(ribbon->m_pNodeCentres) + node;
            phBoundRibbon_CalculateSphere(self, nodeCentre, phGuestPtr<float>(ribbon->m_pNodeRadii) + node, startT,
                                          endT, nullptr, nullptr);
            phBoundRibbon_CalculateSlab(self, nodeCentre, phGuestPtr<phVec4>(ribbon->m_pNodeNormals) + node,
                                        phGuestPtr<float>(ribbon->m_pNodeHalfHeights) + node,
                                        phGuestPtr<float>(ribbon->m_pNodeOffsets) + node, startT, endT);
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
void phBoundRibbon_BalanceSections(const void* /* unused */, float* sectionT, int segmentCount,
                                   const float* weights) {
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
        const float target = static_cast<float>(i) * share * total;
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
void phBoundRibbon_MeasureSegments(const void* self, const float* sectionT, int segmentCount, float* outHalfHeights,
                                   float* outOffsets, phVec4* outNormals) {
    const phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    phVec4 leftEnd;
    phVec4 rightEnd;
    phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &leftEnd, -1, 0.0f);
    phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &rightEnd, -1, 0.0f);

    for (int i = 0; i < segmentCount; i++) {
        const phVec4 left = leftEnd;
        const phVec4 right = rightEnd;
        phCurve_Evaluate(phRibbon_Curves(ribbon)[0], &leftEnd, -1, sectionT[i + 1]);
        phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &rightEnd, -1, sectionT[i + 1]);
        outNormals[i] = phNormalize3(phCross3(right - leftEnd, rightEnd - left));

        const float endHeight = phDot3(leftEnd - left, outNormals[i]);
        float lowest = phSelect(endHeight, 0.0f, endHeight);
        float highest = phSelect(endHeight, endHeight, 0.0f);
        float part = 0.1f;
        do {
            for (int curve = 0; curve < 2; curve++) {
                phVec4 point;
                phCurve_Evaluate(phRibbon_Curves(ribbon)[curve], &point, -1,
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
void phBoundRibbon_BuildSegments(void* self) {
    phBoundRibbonLayout* ribbon = phLayout<phBoundRibbonLayout>(self);
    ribbon->m_segmentCount = ribbon->m_pointsPerCurve * 8 - 8;
    if (ribbon->m_segmentCount > kMaxSegments) {
        if ((g_phCollisionFlags & kReportSizes) != 0) {
            nop_8240E6D0("Road has %d vertices, resulting in %d segments.  This is too many (clamping to 64)",
                         ribbon->m_pointsPerCurve, ribbon->m_segmentCount);
        }
        ribbon->m_segmentCount = kMaxSegments;
    }
    ribbon->m_sectionCount = ribbon->m_segmentCount + 1;
    ribbon->m_pSectionT = AllocateArray<float>(ribbon->m_sectionCount);
    ribbon->m_pSectionNormals = AllocateArray<phVec4>(ribbon->m_sectionCount);
    ribbon->m_pSectionPoints = AllocateArray<phVec4>(ribbon->m_sectionCount);
    ribbon->m_pSegmentNormals = AllocateArray<phVec4>(ribbon->m_segmentCount);
    ribbon->m_pSegmentHalfHeights = AllocateArray<float>(ribbon->m_segmentCount);
    ribbon->m_pSegmentOffsets = AllocateArray<float>(ribbon->m_segmentCount);

    float* sectionT = phGuestPtr<float>(ribbon->m_pSectionT);
    const float step = 1.0f / static_cast<float>(ribbon->m_segmentCount);
    for (int i = 0; i < ribbon->m_sectionCount - 1; i++) {
        sectionT[i] = static_cast<float>(i) * step;
    }
    sectionT[ribbon->m_segmentCount] = 1.0f;
    BalanceSegments(self, sectionT, ribbon->m_segmentCount, phGuestPtr<float>(ribbon->m_pSegmentHalfHeights),
                    phGuestPtr<float>(ribbon->m_pSegmentOffsets), phGuestPtr<phVec4>(ribbon->m_pSegmentNormals));

    for (int i = 0; i < ribbon->m_sectionCount; i++) {
        phVec4* left = phGuestPtr<phVec4>(ribbon->m_pSectionPoints) + i;
        phVec4 right;
        phVec4 tangent;
        phCurve_Evaluate(phRibbon_Curves(ribbon)[0], left, -1, sectionT[i], &tangent);
        phCurve_Evaluate(phRibbon_Curves(ribbon)[1], &right, -1, sectionT[i]);
        const phVec4 across = right - *left;
        phGuestPtr<phVec4>(ribbon->m_pSectionNormals)[i] =
            phNormalize3(phCross3(phCross3(across, tangent), across));
    }
}

/**
 * phBoundSurface slot 38 @ 0x822AFE88 | size: 0x12C
 *
 * Bilinear lookup in a 32 x 32 height grid with two units between samples,
 * centred on the origin. Samples past the last row or column count as 0.
 */
float rage::phBoundSurface::SampleHeightBilinear(float fx, float fy) {
    const uint32_t surfaceData = reinterpret_cast<const uint32_t*>(this)[0x70 / 4];
    if (surfaceData == 0) {
        return 0.0f;
    }
    const float* heights = phGuestPtr<const float>(phGuestPtr<const uint32_t>(surfaceData)[0x2000 / 4]);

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
    return tx * ty * h00 + (1.0f - tx) * ty * h10 + tx * (1.0f - ty) * h01 + (1.0f - tx) * (1.0f - ty) * h11;
}
