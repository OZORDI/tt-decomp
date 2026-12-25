/**
 * ph_bound_primitives.cpp — rage::phBound, the base class of every collision
 * bound: construction, reference counting, centroid handling, the segment
 * query entry point and the factory.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_bound.hpp"
#include "ph_impact_list.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1, bounds are only released when this is set

/** @ 0x8228CE50 | size: 0x90 */
phBound::phBound()
    : m_type(PH_BOUND_UNSET), m_hasCentroidOffset(false), m_hasCGOffset(false), m_updatesWorldSpace(false),
      m_radiusAboutCentroid(0.0f), m_radiusAboutOrigin(0.0f), m_boxMax(), m_boxMin(), m_centroidOffset(),
      m_cgOffset(), m_refCount(1), m_reservedAfterRefCount() {}

/** @ 0x8228CEE0 | size: 0x94 */
int phBound::Release(bool destroy) {
    if (g_phBoundRefCounting == 0) {
        return 1;
    }
    if (--m_refCount != 0) {
        return m_refCount;
    }
    if (destroy) {
        delete this;
    }
    return 0;
}

void phBound::AddRef() {
    if (g_phBoundRefCounting != 0) {
        m_refCount++;
    }
}

/**
 * @ 0x8228CF78 | size: 0x170
 *
 * Puts the centroid at the middle of the local box and rebuilds both radii:
 * the half diagonal, and the distance from the origin to the farthest corner.
 */
void phBound::CenterOnBox() {
    const phVec4 boxMax = m_boxMax;
    const phVec4 boxMin = m_boxMin;

    // The original scales by {0.5, 0.5, 0.5, 0} (0x825CB7D0).
    phVec4 center = (boxMax + boxMin) * 0.5f;
    center.w = 0.0f;
    m_centroidOffset = center;
    m_hasCentroidOffset = phAnyNonZero3(center);

    const phVec4 halfDiagonal = center - boxMax;
    m_radiusAboutCentroid = phLengthFromSquare(phDot3(halfDiagonal, halfDiagonal));

    const phVec4 farCorner = {
        phSelect(fabsf(boxMax.x) - fabsf(boxMin.x), fabsf(boxMax.x), fabsf(boxMin.x)),
        phSelect(fabsf(boxMax.y) - fabsf(boxMin.y), fabsf(boxMax.y), fabsf(boxMin.y)),
        phSelect(fabsf(boxMax.z) - fabsf(boxMin.z), fabsf(boxMax.z), fabsf(boxMin.z)),
        0.0f,
    };
    m_radiusAboutOrigin = sqrtf(phDot3(farCorner, farCorner));
}

/** @ 0x8228DD88 | size: 0x18 */
bool phBound::HasCentroidOffset() const {
    return m_hasCentroidOffset;
}

/** Slot 1 @ 0x8228CE18 | size: 0x8 */
void phBound::SetUpdatesWorldSpace(bool updates) {
    m_updatesWorldSpace = updates;
}

/** Slot 2 @ 0x8228CE20 | size: 0x8 */
bool phBound::UpdatesWorldSpace() const {
    return m_updatesWorldSpace;
}

/** Slot 3 @ 0x8228D0E8 | size: 0x90. Only the centroid. */
void phBound::UpdateWorldSpace(const phMat44* matrix) {
    if (m_updatesWorldSpace) {
        m_worldCentroid = phTransformPoint(*matrix, m_centroidOffset);
    }
}

/** @ 0x8228D1B8 | size: 0x18 */
void phBound::SetCGOffset(const phVec4* offset) {
    m_hasCGOffset = true;
    m_cgOffset = *offset;
}

/** @ 0x8228D1D0 | size: 0x80 */
void phBound::GetWorldCentroid(const phMat44* matrix, phVec4* outCentroid) const {
    *outCentroid = phTransformPoint(*matrix, m_centroidOffset);
}

/** @ 0x8228D250 | size: 0x98 */
void phBound::GetWorldCG(const phMat44* matrix, phVec4* outCG) const {
    *outCG = m_hasCGOffset ? phTransformPoint(*matrix, m_cgOffset) : matrix->row[3];
}

/** Slot 6 @ 0x8228D178 | size: 0x3C */
void phBound::SetCentroidOffset(const phVec4* offset) {
    m_centroidOffset = *offset;
    m_hasCentroidOffset = phAnyNonZero3(m_centroidOffset);
}

/** @ 0x8228D6B0 | size: 0xD4. The comparisons are written so that NaN gives false, as in the original. */
bool phSegment_TouchesSphere(const phVec4* center, float radius, const phSegment* segment) {
    const phVec4 toStart = segment->start - *center;
    const phVec4 delta = segment->end - segment->start;
    const float along = phDot3(toStart, delta);

    if (along >= 0.0f) {  // the segment leads away from the center
        return phDot3(toStart, toStart) <= radius * radius;
    }
    const float lengthSq = phDot3(delta, delta);
    if (-along >= lengthSq) {  // the closest point is the end
        const phVec4 toEnd = segment->end - *center;
        return phDot3(toEnd, toEnd) <= radius * radius;
    }
    return phDot3(toStart, toStart) * lengthSq - along * along <= lengthSq * radius * radius;
}

/** World to local through an orthonormal matrix. */
static phVec4 phUntransformPoint(const phMat44& m, const phVec4& point) {
    const phVec4 v = point - m.row[3];
    // The original leaves a copy of y in the w lane.
    return {phDot3(m.row[0], v), phDot3(m.row[1], v), phDot3(m.row[2], v), phDot3(m.row[1], v)};
}

/**
 * Slot 25 @ 0x8228D450 | size: 0x25C
 *
 * Tests each segment that touches the bounding sphere with slot 19. A caller's
 * hit record limits the search to its current m_t and is overwritten, in the
 * bound's local space, by a closer hit. Returns true if anything was hit.
 */
bool phBound::TestSegments(phBoundSegmentQuery* query) {
    phSegmentHit hit;
    memset(&hit, 0, sizeof hit);
    hit.m_reservedAfterMaterial = -1;
    hit.m_part = 0xFFFF;

    query->m_hitCount = 0;
    for (int32_t i = 0; i < query->m_segmentCount; i++) {
        const phSegment* segment = phGuestPtr<phSegment>(phGuestPtr<uint32_t>(query->m_pSegments)[i]);
        if (!phSegment_TouchesSphere(&query->m_boundCenter, m_radiusAboutCentroid, segment)) {
            continue;
        }
        const phMat44* matrix = phGuestPtr<phMat44>(query->m_pMatrix);
        const phSegment local = {phUntransformPoint(*matrix, segment->start),
                                 phUntransformPoint(*matrix, segment->end)};

        const uint32_t record = query->m_pHits != 0 ? phGuestPtr<uint32_t>(query->m_pHits)[i] : 0;
        phSegmentHit* callerHit = record != 0 ? phGuestPtr<phSegmentHit>(record) : nullptr;
        const float maxT = callerHit != nullptr ? callerHit->m_t : 2.0f;

        if (!TestSegment(&local, callerHit != nullptr ? &hit : nullptr, maxT)) {
            continue;
        }
        phGuestPtr<uint16_t>(query->m_pHitIndices)[query->m_hitCount++] = static_cast<uint16_t>(i);
        if (callerHit != nullptr) {
            callerHit->m_position = hit.m_position;
            callerHit->m_normal = hit.m_normal;
            callerHit->m_t = hit.m_t;
            callerHit->m_depth = hit.m_depth;
            callerHit->m_materialId = hit.m_materialId;
            callerHit->m_reservedAfterMaterial = hit.m_reservedAfterMaterial;
            callerHit->m_part = hit.m_part;
            callerHit->m_feature = hit.m_feature;
            callerHit->m_startsOutside = hit.m_startsOutside;
            callerHit->m_compositePart = hit.m_compositePart;
        }
    }
    return query->m_hitCount > 0;
}

/** Slot 9 @ 0x8228CE38 | size: 0x18. For a bound that does not compute it. */
phVec4 phBound::GetInertia(float /*mass*/) const {
    phVec4 inertia;  // w is not set
    inertia.x = 1.0f;
    inertia.y = 1.0f;
    inertia.z = 1.0f;
    return inertia;
}

/** @ 0x8228DA50 | size: 0xB0 */
phBound& phBound::operator=(const phBound& source) = default;

/** @ 0x82411B78 | size: 0x9C */
void phBound_CapsuleInertia(float mass, float radius, float length, phVec4* outInertia) {
    const float radiusSq = radius * radius;
    const float lengthSq = length * length;
    const float inverse = 1.0f / fmaf(radius, 1.3333334f, length);

    const float along = fmaf(radius, 1.0666667f, length) * radiusSq * inverse * mass;
    outInertia->y = along * 0.5f;

    float across = fmaf(radiusSq * radius, 1.6f, lengthSq * radius);
    across = fmaf(lengthSq * length, 0.25f, across);
    across = fmaf(radiusSq * length, 2.25f, across);
    outInertia->x = across * inverse * mass * (1.0f / 3.0f);
    outInertia->z = outInertia->x;
}

/** Slot 14 @ 0x8228D2F0 | size: 0x18. The default material. */
const rage::phMaterial* phBound::GetMaterialFromPartIndex(int /*partIndex*/, int /*component*/) const {
    return phBound_GetDefaultMaterial();
}

/** Slot 15. The same code as the function above. */
const rage::phMaterial* phBound::GetComponentMaterial(int /*component*/) const {
    return phBound_GetDefaultMaterial();
}

/** Slot 27 @ 0x8228D978 | size: 0x80. Contacts with the other types are looked for from their side. */
bool phBound::FindImpacts(phImpactListLayout* impacts) {
    switch (phGuestPtr<const phBound>(impacts->m_pBound[1])->m_type) {
        case PH_BOUND_SPHERE:   return FindImpactsToSphere(impacts);
        case PH_BOUND_CAPSULE:  return FindImpactsToCapsule(impacts);
        case PH_BOUND_BOX:      return FindImpactsToBox(impacts);
        case PH_BOUND_GEOMETRY: return FindImpactsToGeometry(impacts);
        default:                return false;
    }
}

/** Slot 33 @ 0x8228D9F8 | size: 0x1C. A radius, whatever the direction. */
float phBound::GetReach(const phVec4* /*direction*/, bool fromCentroid) const {
    return fromCentroid ? m_radiusAboutCentroid : m_radiusAboutOrigin;
}

/** Slot 34 @ 0x8228DA18 | size: 0x34 */
void phBound::Copy(const phBound* source) {
    *this = *source;
    m_refCount = 1;
}

/** Slot 35 @ 0x8228DB08 | size: 0x54. A failed allocation is not checked. */
phBound* phBound::Clone() const {
    phBound* copy = CreateByType(m_type);
    copy->Copy(this);
    return copy;
}

/** Slot 37 @ 0x8228D438 | size: 0x18. Every shape that has an extent overrides this. */
void phBound::CalculateExtents() {
    rage_DebugLog("phBound:CalculateExtents - not defined for this bound type, %d", static_cast<unsigned>(m_type));
}

/** @ 0x8228C1F0 | size: 0x1CC */
phBound* phBound::CreateByType(uint8_t type) {
    switch (type) {
        case PH_BOUND_SPHERE:    return new phBoundSphere;
        case PH_BOUND_CAPSULE:   return new phBoundCapsule;
        case PH_BOUND_BOX:       return new phBoundBox({1.0f, 1.0f, 1.0f, 0.0f});  // w is not set in the original
        case PH_BOUND_GEOMETRY:  return new phBoundGeometry;
        case PH_BOUND_OCTREE:    return new phBoundOctree;
        case PH_BOUND_QUADTREE:  return new phBoundQuadtree;
        case PH_BOUND_OTGRID:    return new phBoundOTGrid;
        case PH_BOUND_RIBBON:    return new phBoundRibbon;
        case PH_BOUND_COMPOSITE: return new phBoundComposite;
        default:                 return nullptr;
    }
}
