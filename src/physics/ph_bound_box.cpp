/**
 * ph_bound_box.cpp — rage::phBoundBox. Vtable 0x82058B8C.
 *
 * A box is laid out like a phBoundGeometry whose eight vertices and six
 * quads are stored inside the object. The point, segment and sphere tests are
 * in ph_bound_box_tests.cpp and the contacts in ph_bound_box_impacts.cpp.
 *
 * These are free functions because the declarations in ph_shapes.hpp lack
 * the arguments that the code reads.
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
static const uint16_t kFaceNeighbours[6][4] = {
    {2, 4, 3, 5}, {4, 2, 5, 3}, {4, 0, 5, 1}, {0, 4, 1, 5}, {0, 2, 1, 3}, {2, 0, 3, 1},
};

/** Slot 37 @ 0x822A78D0 | size: 0x130. Rebuilds the box and both radii from the size and centroid. */
void phBoundBox_CalculateExtents(void* self) {
    phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    const phVec4 halfSize = box->m_size * 0.5f;
    box->m_radiusAboutCentroid = sqrtf(phDot3(halfSize, halfSize));
    box->m_boxMax = halfSize + box->m_centroidOffset;
    box->m_boxMin = (phSplat(0.0f) - halfSize) + box->m_centroidOffset;

    // The farthest corner is taken to be one of the two box extremes.
    const float maxSq = phDot3(box->m_boxMax, box->m_boxMax);
    const float minSq = phDot3(box->m_boxMin, box->m_boxMin);
    box->m_radiusAboutOrigin = sqrtf(phSelect(maxSq - minSq, maxSq, minSq));
}

/** @ 0x822A7450 | size: 0x180. `size` holds the full edge lengths. */
void phBoundBox_Constructor(void* self, const float* sizePtr) {
    phBound_Constructor(self);

    const phVec4 size = *reinterpret_cast<const phVec4*>(sizePtr);
    phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    box->m_pVtable = 0x82058B8C;
    box->m_type = PH_BOUND_BOX;
    box->m_unk74 = 0;
    box->m_unk7C = 0;
    box->m_unk80 = 0;
    box->m_unk84[0] = 0xFFFFFFFF;
    box->m_unk84[1] = 0;
    box->m_unk84[2] = 0xFFFFFFFF;
    box->m_unk84[3] = 0;
    box->m_pVertices = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(box->m_corners));
    box->m_vertexCount = 8;
    box->m_pPolygons = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(box->m_polygons));
    box->m_polygonCount = 6;
    box->m_materialId = 0;
    box->m_size = size;
    for (int i = 0; i < 8; i++) {
        const phVec4& unit = kUnitCorners[i];
        box->m_corners[i] = {size.x * unit.x, size.y * unit.y, size.z * unit.z, size.w * unit.w};
    }

    for (phPolygonLayout& polygon : box->m_polygons) {
        phCollisionPairArrayInit(&polygon);
    }
    for (int i = 0; i < 6; i++) {
        phPolygonLayout& polygon = box->m_polygons[i];
        for (int edge = 0; edge < 4; edge++) {
            polygon.m_vertex[edge] = kFaceVertices[i][edge];
            polygon.m_neighbour[edge] = kFaceNeighbours[i][edge];
        }
        phPolygon_ComputeNormalAndArea(&polygon, box->m_corners);
        phPolygon_SetMaterialIndex(&polygon, 0);
    }

    phBoundBox_CalculateExtents(self);
    box->m_unk1F4[0] = 0;
    box->m_unk1F4[1] = 0;
    box->m_unk1F4[2] = 0;
}

/** Slot 6 @ 0x822A77E0 | size: 0xB8. Rebuilds the corners about a new centroid. */
void phBoundBox_SetCentroidOffset(void* self, const phVec4* offset) {
    phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    phVec4* vertices = phGuestPtr<phVec4>(box->m_pVertices);
    for (int i = 0; i < 8; i++) {
        const phVec4& unit = kUnitCorners[i];
        // w is not recomputed: the offset's w accumulates in it.
        const phVec4 corner = {box->m_size.x * unit.x, box->m_size.y * unit.y, box->m_size.z * unit.z, vertices[i].w};
        vertices[i] = corner + *offset;
    }
    box->m_centroidOffset = *offset;
    box->m_hasCentroidOffset = phAnyNonZero3(*offset);
    phGuestVCall<37>(self);
}

/**
 * Slot 7 @ 0x822A7898 | size: 0x38
 * Moves the corners and recomputes the extents. Unlike the other shapes it
 * leaves m_centroidOffset alone.
 */
void phBoundBox_AddCentroidOffset(void* self, const phVec4* offset) {
    for (phVec4& corner : phLayout<phBoundBoxLayout>(self)->m_corners) {
        corner = corner + *offset;
    }
    phGuestVCall<37>(self);
}

/** Slot 8 @ 0x822A6A10 | size: 0x30 */
float phBoundBox_GetVolume(const void* self) {
    const phBoundLayout* bound = phLayout<phBoundLayout>(self);
    const phVec4 size = bound->m_boxMax - bound->m_boxMin;
    return size.z * size.y * size.x;
}

/** Slot 9 @ 0x822A7AA0 | size: 0x6C. Principal moments of a solid box; w is not written. */
void phBoundBox_GetInertia(float* outInertia, const void* self, float mass) {
    const phBoundLayout* bound = phLayout<phBoundLayout>(self);
    const phVec4 size = bound->m_boxMax - bound->m_boxMin;
    const float xx = size.x * size.x;
    const float yy = size.y * size.y;
    const float zz = size.z * size.z;
    const float kTwelfth = 1.0f / 12.0f;  // @ 0x82079BC0
    outInertia[0] = (zz + yy) * mass * kTwelfth;
    outInertia[1] = (zz + xx) * mass * kTwelfth;
    outInertia[2] = (yy + xx) * mass * kTwelfth;
}

/** Slot 11 @ 0x822A69E0 | size: 0x20 */
const rage::phMaterial* phBoundBox_GetMaterial(const void* self) {
    return phBound_GetMaterial(phLayout<phBoundBoxLayout>(self)->m_materialId);
}

/** Slot 12 @ 0x822A6A00 | size: 0x8 */
uint32_t phBoundBox_GetMaterialId(const void* self) {
    return phLayout<phBoundBoxLayout>(self)->m_materialId;
}

/** Slot 13 @ 0x822A6A08 | size: 0x8 */
void phBoundBox_SetMaterial(void* self, uint32_t materialId) {
    phLayout<phBoundBoxLayout>(self)->m_materialId = materialId;
}

/**
 * Slot 33 @ 0x822A7A00 | size: 0xA0
 * Farthest extent along `direction`: from the origin, or from the centroid if
 * `fromCentroid` is set.
 */
float phBoundBox_GetReach(const void* self, const phVec4* direction, uint8_t fromCentroid) {
    const phBoundLayout* bound = phLayout<phBoundLayout>(self);
    const phVec4 halfSize = (bound->m_boxMax - bound->m_boxMin) * 0.5f;
    const float reach =
        fabsf(direction->z * halfSize.z) + fabsf(direction->y * halfSize.y) + fabsf(direction->x * halfSize.x);
    return fromCentroid ? reach : phDot3(bound->m_centroidOffset, *direction) + reach;
}

/** Slot 34 @ 0x822B99F0 | size: 0xE8. The vertices and polygons are inside the object, so they are copied over. */
void phBoundBox_Copy(void* self, const void* other) {
    phBoundGeometryLayout* box = phLayout<phBoundGeometryLayout>(self);
    const uint32_t vertices = box->m_pVertices;
    const uint32_t polygons = box->m_pPolygons;
    phBoundPolyhedron_CopyFields(self, other);
    if (g_phBoundRefCounting != 0) {
        box->m_refCount = 1;
    }
    box->m_pVertices = vertices;
    box->m_pPolygons = polygons;
    phBoundPolyhedron_CopyArrays(box, phLayout<phBoundGeometryLayout>(other));
}

/** Slot 36, Load_v110 @ 0x822A75D0 | size: 0x210. A label and the edge lengths come first. */
bool phBoundBox_Load(void* self, void* tokenizer) {
    phBoundBoxLayout* box = phLayout<phBoundBoxLayout>(self);
    char label[64];
    label[0] = '\0';
    phTokenizer_GetToken(tokenizer, label, static_cast<int>(sizeof label));
    phVec4 size;
    phTokenizer_GetVector3(tokenizer, &size.x);
    box->m_size = size;
    for (int i = 7; i >= 0; i--) {
        const phVec4& unit = kUnitCorners[i];
        const phVec4 corner = {size.x * unit.x, size.y * unit.y, size.z * unit.z, size.w * unit.w};
        box->m_corners[i] = corner + box->m_centroidOffset;
    }
    for (int i = 5; i >= 0; i--) {
        phPolygon_ComputeNormalAndArea(&box->m_polygons[i], box->m_corners);
    }
    phGuestVCall<37>(self);
    phBoundLoad_Centroids(self, tokenizer);
    if (phBoundLoad_MaterialCount(tokenizer) == 1) {
        box->m_materialId = phBound_LoadMaterial(tokenizer);
    }
    phGuestVCall<37>(self);
    return true;
}
