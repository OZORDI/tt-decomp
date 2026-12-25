/**
 * ph_mesh_inertia.cpp — mass and inertia of a closed polygon mesh.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each triangle and the origin span a tetrahedron. The sums over all triangles
 * are those of the mesh, because the parts outside it cancel out.
 */
#include "ph_mesh_inertia.hpp"
#include "rage/math/rounded_product.hpp"

/** @ 0x824116B8 | size: 0x74. Whether the foot of the third corner lies between the first two. */
static bool HasFootOnFirstSide(const phVec4* corners) {
    const phVec4 side = corners[1] - corners[0];
    return !(phDot3(corners[2] - corners[0], side) < 0.0f) && !(phDot3(corners[2] - corners[1], -side) < 0.0f);
}

/** @ 0x82411650 | size: 0x64. Turns a triangle until HasFootOnFirstSide holds. */
static void TurnTriangle(phVec4* corners) {
    while (!HasFootOnFirstSide(corners)) {
        const phVec4 first = corners[0];
        corners[0] = corners[1];
        corners[1] = corners[2];
        corners[2] = first;
    }
}

/**
 * phTriangle_Inertia @ 0x82411730 | size: 0x26C
 *
 * Second moments of a flat triangle about the origin, times a fifth. The
 * corners may be turned around.
 */
void phTriangle_Inertia(phVec4* corners, float* xx, float* yy, float* zz, float* xy, float* xz, float* yz) {
    TurnTriangle(corners);
    const phVec4& a = corners[0];
    const phVec4& b = corners[1];
    const phVec4& c = corners[2];
    const phVec4 side = b - a;
    const float sideSq = phDot3(side, side);
    const float along = phDot3(c - a, side) / sideSq;
    const phVec4 height = c - phAddScaled(a, side, along);
    const float scale = phLengthFromSquare(phDot3(height, height)) * sqrtf(sideSq) * (1.0f / 60.0f);

    const float sumXX = rage::RoundedProduct(a.x * a.x + ((c.x + b.x + a.x) * c.x + (b.x + a.x) * b.x), scale);
    const float sumYY = rage::RoundedProduct(a.y * a.y + ((c.y + b.y + a.y) * c.y + (b.y + a.y) * b.y), scale);
    const float sumZZ = rage::RoundedProduct(a.z * a.z + ((c.z + b.z + a.z) * c.z + (b.z + a.z) * b.z), scale);
    *xx = sumZZ + sumYY;
    *yy = sumZZ + sumXX;
    *zz = sumYY + sumXX;

    const float productScale = scale * -0.5f;
    *xy = ((a.x * a.y + b.x * b.y + c.x * c.y) * 2.0f + b.y * c.x + a.y * c.x + c.y * b.x + c.y * a.x + a.y * b.x +
           b.y * a.x) *
          productScale;
    *xz = ((a.x * a.z + b.x * b.z + c.x * c.z) * 2.0f + b.z * c.x + a.z * c.x + c.z * b.x + c.z * a.x + a.z * b.x +
           b.z * a.x) *
          productScale;
    *yz = ((a.y * a.z + b.y * b.z + c.y * c.z) * 2.0f + b.z * c.y + a.z * c.y + c.z * b.y + c.z * a.y + a.z * b.y +
           b.z * a.y) *
          productScale;
}

/**
 * phMesh_MassAndInertia @ 0x82411C18 | size: 0x220
 *
 * `density` is relative to water. The inertia is about `center`; only its
 * diagonal is written.
 */
void phMesh_MassAndInertia(float density, const phVec4* vertices, const phPolygonLayout* polygons, int polygonCount,
                           const phVec4* center, float* outMass, float* outInertia) {
    const float kWaterDensity = 1000.0f;
    float sumX = 0.0f;
    float sumY = 0.0f;
    float sumZ = 0.0f;
    float volume = 0.0f;
    for (int i = 0; i < polygonCount; i++) {
        const phPolygonLayout& polygon = polygons[i];
        const phVec4 normal = {polygon.m_normal[0], polygon.m_normal[1], polygon.m_normal[2], 0.0f};
        const phVec4 first = vertices[polygon.m_vertex[0]] - *center;
        const phVec4 third = vertices[polygon.m_vertex[2]] - *center;
        const float height = phDot3(normal, first);
        phVec4 corners[3] = {first, vertices[polygon.m_vertex[1]] - *center, third};
        float xx, yy, zz, xy, xz, yz;
        phTriangle_Inertia(corners, &xx, &yy, &zz, &xy, &xz, &yz);
        sumX += height * xx;
        sumY += height * yy;
        sumZ += height * zz;
        if (polygon.m_vertex[3] != 0) {
            corners[0] = first;
            corners[1] = third;
            corners[2] = vertices[polygon.m_vertex[3]] - *center;
            phTriangle_Inertia(corners, &xx, &yy, &zz, &xy, &xz, &yz);
            sumX += height * xx;
            sumY += height * yy;
            sumZ += height * zz;
        }
        volume += polygon.m_area * height;
    }
    const float scale = density * kWaterDensity;
    outInertia[0] = scale * fabsf(sumX);
    outInertia[1] = scale * fabsf(sumY);
    outInertia[2] = scale * fabsf(sumZ);
    *outMass = scale * fabsf(volume) * (1.0f / 3.0f);
}
