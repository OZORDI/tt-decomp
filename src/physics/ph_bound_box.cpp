/**
 * ph_bound_box.cpp — rage::phBoundBox.
 *
 * The point, segment and sphere tests are in ph_bound_box_tests.cpp and the
 * contacts in ph_bound_box_impacts.cpp.
 */

#include "ph_bound_geometry.hpp"
#include "ph_bound_load.hpp"

void phCollisionPairArrayInit(void* polygon);  // @ 0x8221FD78, resets one phPolygonLayout

/** Corner positions of a unit cube. @ 0x825CBA60 */
static const phVec4 kUnitCorners[8] = {
    {0.5f, 0.5f, 0.5f, 0.0f},   {-0.5f, 0.5f, 0.5f, 0.0f},   {-0.5f, -0.5f, 0.5f, 0.0f},   {0.5f, -0.5f, 0.5f, 0.0f},
    {0.5f, 0.5f, -0.5f, 0.0f},  {-0.5f, 0.5f, -0.5f, 0.0f},  {-0.5f, -0.5f, -0.5f, 0.0f},  {0.5f, -0.5f, -0.5f, 0.0f},
};

/** Vertices of each face. @ 0x8202CF10 */
static const uint16_t kFaceVertices[6][4] = {
    {4, 0, 3, 7}, {2, 1, 5, 6}, {1, 0, 4, 5}, {7, 3, 2, 6}, {3, 0, 1, 2}, {5, 4, 7, 6},
};

/** Face across each edge. @ 0x8202CF40 */
static const uint16_t kFaceNeighbors[6][4] = {
    {2, 4, 3, 5}, {4, 2, 5, 3}, {4, 0, 5, 1}, {0, 4, 1, 5}, {0, 2, 1, 3}, {2, 0, 3, 1},
};

/** Slot 37 @ 0x822A78D0 | size: 0x130. Rebuilds the box and both radii from the size and centroid. */
void phBoundBox::CalculateExtents() {
    const phVec4 halfSize = m_size * 0.5f;
    m_radiusAboutCentroid = phLengthFromSquare(phDot3(halfSize, halfSize));
    m_boxMax = halfSize + m_centroidOffset;
    m_boxMin = (phSplat(0.0f) - halfSize) + m_centroidOffset;

    // The farthest corner is taken to be one of the two this extremes.
    const float maxSq = phDot3(m_boxMax, m_boxMax);
    const float minSq = phDot3(m_boxMin, m_boxMin);
    m_radiusAboutOrigin = sqrtf(phSelect(maxSq - minSq, maxSq, minSq));
}

/** @ 0x822A7450 | size: 0x180 */
phBoundBox::phBoundBox(const phVec4& size) : m_size(size), m_materialId(0) {
    m_type = PH_BOUND_BOX;
    m_pVertices = phGuestAddress(m_corners);
    m_vertexCount = 8;
    m_pPolygons = phGuestAddress(m_polygons);
    m_polygonCount = 6;
    for (int i = 0; i < 8; i++) {
        const phVec4& unit = kUnitCorners[i];
        m_corners[i] = {size.x * unit.x, size.y * unit.y, size.z * unit.z, size.w * unit.w};
    }

    for (phPolygonLayout& polygon : m_polygons) {
        phCollisionPairArrayInit(&polygon);
    }
    for (int i = 0; i < 6; i++) {
        phPolygonLayout& polygon = m_polygons[i];
        for (int edge = 0; edge < 4; edge++) {
            polygon.m_vertex[edge] = kFaceVertices[i][edge];
            polygon.m_neighbor[edge] = kFaceNeighbors[i][edge];
        }
        phPolygon_ComputeNormalAndArea(&polygon, m_corners);
        phPolygon_SetMaterialIndex(&polygon, 0);
    }

    phBoundBox::CalculateExtents();
    m_reservedAfterMaterial[0] = 0;
    m_reservedAfterMaterial[1] = 0;
    m_reservedAfterMaterial[2] = 0;
}

/** For a box in a resource. The polygons keep their values. */
phBoundBox::phBoundBox(const rage::ResourceMap& map) : phBoundPolyhedron(map) {
    for (phPolygonLayout& polygon : m_polygons) {
        phCollisionPairArrayInit(&polygon);
    }
}

/** Slot 6 @ 0x822A77E0 | size: 0xB8. Rebuilds the corners about a new centroid. */
void phBoundBox::SetCentroidOffset(const phVec4* offset) {
    phVec4* vertices = phGuestPtr<phVec4>(m_pVertices);
    for (int i = 0; i < 8; i++) {
        const phVec4& unit = kUnitCorners[i];
        // w is not recomputed: the offset's w accumulates in it.
        const phVec4 corner = {m_size.x * unit.x, m_size.y * unit.y, m_size.z * unit.z, vertices[i].w};
        vertices[i] = corner + *offset;
    }
    m_centroidOffset = *offset;
    m_hasCentroidOffset = phAnyNonZero3(*offset);
    CalculateExtents();
}

/**
 * Slot 7 @ 0x822A7898 | size: 0x38
 * Moves the corners and recomputes the extents. Unlike the other shapes it
 * leaves m_centroidOffset alone.
 */
void phBoundBox::AddCentroidOffset(const phVec4* offset) {
    for (phVec4& corner : m_corners) {
        corner = corner + *offset;
    }
    CalculateExtents();
}

/** Slot 8 @ 0x822A6A10 | size: 0x30 */
float phBoundBox::GetVolume() const {
    const phVec4 size = m_boxMax - m_boxMin;
    return size.z * size.y * size.x;
}

/** Slot 9 @ 0x822A7AA0 | size: 0x6C. Principal moments of a solid box. */
phVec4 phBoundBox::GetInertia(float mass) const {
    const phVec4 size = m_boxMax - m_boxMin;
    const float xx = phProduct(size.x, size.x);
    const float yy = phProduct(size.y, size.y);
    const float zz = phProduct(size.z, size.z);
    const float kTwelfth = 1.0f / 12.0f;  // @ 0x82079BC0
    phVec4 inertia;  // w is not set
    inertia.x = (zz + yy) * mass * kTwelfth;
    inertia.y = (zz + xx) * mass * kTwelfth;
    inertia.z = (yy + xx) * mass * kTwelfth;
    return inertia;
}

/** Slot 11 @ 0x822A69E0 | size: 0x20 */
const rage::phMaterial* phBoundBox::GetMaterial(int /*index*/) const {
    return phBound_GetMaterial(m_materialId);
}

/** Slot 12 @ 0x822A6A00 | size: 0x8 */
uint32_t phBoundBox::GetMaterialId(int /*index*/) const {
    return m_materialId;
}

/** Slot 13 @ 0x822A6A08 | size: 0x8 */
void phBoundBox::SetMaterial(uint32_t materialId) {
    m_materialId = materialId;
}

/**
 * Slot 33 @ 0x822A7A00 | size: 0xA0
 * Farthest extent along `direction`: from the origin, or from the centroid if
 * `fromCentroid` is set.
 */
float phBoundBox::GetReach(const phVec4* direction, bool fromCentroid) const {
    const phVec4 halfSize = (m_boxMax - m_boxMin) * 0.5f;
    const float reach =
        fabsf(direction->z * halfSize.z) + fabsf(direction->y * halfSize.y) + fabsf(direction->x * halfSize.x);
    return fromCentroid ? reach : phDot3(m_centroidOffset, *direction) + reach;
}

/** Slot 36, Load_v110 @ 0x822A75D0 | size: 0x210. A label and the edge lengths come first. */
bool phBoundBox::Load_v110(void* tokenizer) {
    char label[64];
    label[0] = '\0';
    phTokenizer_GetToken(tokenizer, label, static_cast<int>(sizeof label));
    phVec4 size;
    phTokenizer_GetVector3(tokenizer, &size.x);
    m_size = size;
    for (int i = 7; i >= 0; i--) {
        const phVec4& unit = kUnitCorners[i];
        const phVec4 corner = {size.x * unit.x, size.y * unit.y, size.z * unit.z, size.w * unit.w};
        m_corners[i] = corner + m_centroidOffset;
    }
    for (int i = 5; i >= 0; i--) {
        phPolygon_ComputeNormalAndArea(&m_polygons[i], m_corners);
    }
    CalculateExtents();
    phBoundLoad_Centroids(this, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) == 1) {
        m_materialId = phBound_LoadMaterial(tokenizer);
    }
    CalculateExtents();
    return true;
}
