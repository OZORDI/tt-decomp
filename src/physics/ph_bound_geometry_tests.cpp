/**
 * ph_bound_geometry_tests.cpp — points, segments and spheres against
 * rage::phBoundGeometry. Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "ph_bound_geometry.hpp"
#include "ph_mesh_inertia.hpp"
#include "ph_segment_tests.hpp"
#include "ph_sphere_sweep.hpp"

#include <cmath>

int phPolygon_VertexCount(const void* polygon);  // @ 0x8221FD58

static phVec4 Normal(const phPolygonLayout& polygon) {
    return *reinterpret_cast<const phVec4*>(polygon.m_normal);
}

static int VertexCount(const phPolygonLayout& polygon) {
    return polygon.m_vertex[3] == 0 ? 3 : 4;
}

/** The polygons that a test has to look at: all of them, or the ones that a tree listed. */
struct PolygonSelection {
    const phPolygonLayout* polygons;
    const phVec4* vertices;
    const uint16_t* listed;  // null for all
    int count;

    explicit PolygonSelection(const phBoundGeometryLayout* bound)
        : polygons(phGuestPtr<const phPolygonLayout>(bound->m_pPolygons)),
          vertices(phGuestPtr<const phVec4>(bound->m_pVertices)),
          listed(bound->m_isCulled ? phGuestPtr<const uint16_t>(bound->m_pListedPolygons) : nullptr),
          count(static_cast<int>(bound->m_isCulled ? bound->m_listedPolygonCount : bound->m_polygonCount)) {}

    int Index(int i) const { return listed != nullptr ? listed[i] : i; }

    int CopyCorners(const phPolygonLayout& polygon, phVec4* corners) const {
        const int cornerCount = VertexCount(polygon);
        for (int i = 0; i < cornerCount; i++) {
            corners[i] = vertices[polygon.m_vertex[i]];
        }
        return cornerCount;
    }
};

/** The material slots in the hits hold a polygon's material index; turns it into the id. */
static void ResolveMaterial(void* self, phSegmentHit* hit) {
    hit->m_materialId = phGuestVCall<12, uint32_t>(self, hit->m_materialId);
}

static void SetHit(phSegmentHit* hit, float t, float depth, int part, int feature, uint8_t startsOutside,
                   const phVec4& position, const phVec4& normal) {
    phSegmentHit_SetCommon(hit, t, depth, static_cast<uint16_t>(part), 0, startsOutside);
    hit->m_feature = static_cast<uint16_t>(feature);
    hit->m_position = position;
    hit->m_normal = normal;
}

// ── World copy and inertia ──────────────────────────────────────────────────

/** Slot 3 @ 0x822B00D0 | size: 0x1CC. Updates the world copies of the vertices and polygons, if there are any. */
void phBoundGeometry_UpdateWorld(void* self, const phMat44* matrix) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    if (bound->m_unk07 == 0) {
        return;
    }
    phBound_CalcAABB(self, matrix);
    if (bound->m_pWorldVertices != 0) {
        const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
        phVec4* worldVertices = phGuestPtr<phVec4>(bound->m_pWorldVertices);
        for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
            worldVertices[i] = phTransformPoint(*matrix, vertices[i]);
        }
    }
    if (bound->m_pWorldPolygons != 0) {
        const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
        phPolygonLayout* worldPolygons = phGuestPtr<phPolygonLayout>(bound->m_pWorldPolygons);
        const int vertexCount = VertexCount(polygons[0]);  // the first one decides for all
        for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
            *reinterpret_cast<phVec4*>(worldPolygons[i].m_normal) = phRotate(*matrix, Normal(polygons[i]));
            for (int j = 0; j < vertexCount; j++) {
                worldPolygons[i].m_vertex[j] = polygons[i].m_vertex[j];
                worldPolygons[i].m_neighbour[j] = polygons[i].m_neighbour[j];
            }
        }
    }
}

/** Slot 9 @ 0x822B9918 | size: 0xD8. Diagonal of the inertia for a given mass, about the centre of gravity. */
void phBoundGeometry_CalculateInertia(phVec4* outInertia, const void* self, float mass) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    float massOfWater;
    phMesh_MassAndInertia(1.0f, phGuestPtr<const phVec4>(bound->m_pVertices),
                          phGuestPtr<const phPolygonLayout>(bound->m_pPolygons),
                          static_cast<int>(bound->m_polygonCount), &bound->m_cgOffset, &massOfWater, &outInertia->x);
    if (massOfWater > 1e-6f) {
        *outInertia = *outInertia * (mass / massOfWater);
    } else if (mass < 1e-6f) {
        *outInertia = phSplat(0.0f);
    } else {
        *outInertia = phSplat(3.40282347e+38f);
    }
}

// ── Points ──────────────────────────────────────────────────────────────────

/**
 * @ 0x822BB018 | size: 0x2C0
 *
 * Distance from a point to a polygon, with the direction from the polygon to
 * the point. If the point lies above or below the polygon the direction is its
 * normal, whichever side the point is on; otherwise the distance is to the
 * outline. The original returns the distance to the last side, not to the
 * nearest one, and scales the direction by it.
 */
static float DistanceToPolygon(const phBoundGeometryLayout* bound, const phVec4* point, int polygonIndex,
                               phVec4* outDirection) {
    const phPolygonLayout& polygon = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons)[polygonIndex];
    const phVec4* vertices = phGuestPtr<const phVec4>(bound->m_pVertices);
    const phVec4 normal = Normal(polygon);
    *outDirection = normal;
    const int count = VertexCount(polygon);
    const float height = phDot3(normal, *point - vertices[polygon.m_vertex[0]]);

    bool isInside = true;
    int next = polygon.m_vertex[0];
    for (int i = count - 1; i >= 0; i--) {
        const phVec4& corner = vertices[polygon.m_vertex[i]];
        const float side = phDot3(phCross3(corner - vertices[next], *point - corner), normal);
        if (std::signbit(side) == std::signbit(height)) {
            next = polygon.m_vertex[i];
        } else {
            isInside = false;
            break;
        }
    }
    if (isInside) {
        return fabsf(height);
    }

    float nearestSq = 3.40282347e+38f;
    float distanceSq = 0.0f;
    next = polygon.m_vertex[0];
    for (int i = count - 1; i >= 0; i--) {
        const phVec4& corner = vertices[polygon.m_vertex[i]];
        const phVec4 side = corner - vertices[next];
        phVec4 nearest = corner;
        const float along = -phDot3(side, corner - *point);
        if (!(along <= 0.0f)) {
            const float lengthSq = phDot3(side, side);
            if (lengthSq <= along) {
                nearest = vertices[next];
            } else {
                const float t = along / lengthSq;
                if (!(t <= 0.0f)) {
                    nearest = t >= 1.0f ? vertices[next] : side * t + corner;
                }
            }
        }
        const phVec4 offset = *point - nearest;
        distanceSq = phDot3(offset, offset);
        if (distanceSq < nearestSq) {
            *outDirection = offset;
            nearestSq = distanceSq;
        }
        next = polygon.m_vertex[i];
    }
    const float distance = sqrtf(distanceSq);
    *outDirection = phScale3(*outDirection, 1.0f / distance);
    return distance;
}

/**
 * Slot 18 @ 0x822B9AD8 | size: 0x264
 *
 * Whether a point is inside the mesh: the surface next above it faces up. The
 * hit gets the nearest point of all polygons.
 */
bool phBoundGeometry_ContainsPoint(void* self, const phVec4* point, phSegmentHit* hit) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    phSegmentHit crossings[2];
    phSegmentHit_Reset(&crossings[0]);
    phSegmentHit_Reset(&crossings[1]);
    phSegment up;
    up.start = *point;
    up.end = *point;
    up.end.y = bound->m_radiusAboutCentroid * 2.0f + point->y;
    const int count =
        phGuestVCall<20, int>(self, static_cast<const phSegment*>(&up), &crossings[0], &crossings[1], 2.0f, -1.0f);
    if (count <= 0) {
        return false;
    }
    const int lower = count != 1 && !(crossings[0].m_position.y <= crossings[1].m_position.y) ? 1 : 0;
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    if (polygons[crossings[lower].m_part].m_normal[1] < 0.0f) {
        return false;
    }
    if (hit != nullptr) {
        float nearest = 3.40282347e+38f;
        int nearestPolygon = 0;
        phVec4 normal = {0.0f, 0.0f, 0.0f, 0.0f};
        for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
            phVec4 direction;
            const float distance = DistanceToPolygon(bound, point, i, &direction);
            if (distance < nearest) {
                nearest = distance;
                nearestPolygon = i;
                normal = direction;
            }
        }
        SetHit(hit, 0.0f, nearest, nearestPolygon, PH_POLYGON_FACE, 0, normal * nearest + *point, normal);
        hit->m_materialId = phGuestVCall<12, uint32_t>(
            self, static_cast<uint32_t>(phPolygon_GetMaterialIndex(&polygons[nearestPolygon])));
    }
    return true;
}

// ── Segments ────────────────────────────────────────────────────────────────

/** Slot 19 @ 0x822B9D40 | size: 0xA8. First polygon that a segment enters from the front before `maxT`. */
bool phBoundGeometry_TestSegment(void* self, const phSegment* segment, phSegmentHit* hit, float maxT) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    bool found = false;
    for (int i = static_cast<int>(bound->m_polygonCount) - 1; i >= 0; i--) {
        const phPolygonLayout* polygon = &phGuestPtr<const phPolygonLayout>(bound->m_pPolygons)[i];
        if (!phPolygonLayout_TestSegment(polygon, phGuestPtr<const phVec4>(bound->m_pVertices), segment, hit, maxT)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        hit->m_part = static_cast<uint16_t>(i);
        ResolveMaterial(self, hit);
        maxT = hit->m_t;
        found = true;
    }
    return found;
}

/**
 * Slot 20 @ 0x822B9DE8 | size: 0x25C
 *
 * First and last polygon that a segment crosses. Returns how many of the two
 * were found; one crossing counts twice.
 */
int phBoundGeometry_TestSegmentBothWays(void* self, const phSegment* segment, phSegmentHit* first, phSegmentHit* last,
                                        float firstT, float lastT) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const PolygonSelection selection(bound);
    int foundFirst = 0;
    int foundLast = 0;
    phSegmentHit crossing;
    phSegmentHit_Reset(&crossing);
    for (int i = selection.count - 1; i >= 0; i--) {
        const int index = selection.Index(i);
        if (!phPolygonLayout_TestSegmentTwoSided(&selection.polygons[index], selection.vertices, segment, &crossing,
                                                 firstT, lastT)) {
            continue;
        }
        // Of two crossings at the same place the one from the front comes first.
        if (crossing.m_t < firstT || (crossing.m_startsOutside != 0 && crossing.m_t == firstT)) {
            foundFirst = 1;
            if (first != nullptr) {
                SetHit(first, crossing.m_t, crossing.m_depth, index, crossing.m_feature, crossing.m_startsOutside,
                       crossing.m_position, crossing.m_normal);
                first->m_unk3C = crossing.m_unk3C;
                first->m_unk46 = crossing.m_unk46;
                first->m_materialId = phGuestVCall<12, uint32_t>(self, crossing.m_materialId);
                firstT = crossing.m_t;
            }
        }
        if (crossing.m_t > lastT || (crossing.m_startsOutside == 0 && crossing.m_t == lastT)) {
            foundLast = 1;
            if (last != nullptr) {
                SetHit(last, crossing.m_t, crossing.m_depth, index, crossing.m_feature, crossing.m_startsOutside,
                       crossing.m_position, crossing.m_normal);
                last->m_unk3C = crossing.m_unk3C;
                last->m_unk46 = crossing.m_unk46;
                last->m_materialId = phGuestVCall<12, uint32_t>(self, crossing.m_materialId);
                lastT = crossing.m_t;
            }
        }
    }
    return foundFirst + foundLast;
}

// ── Spheres ─────────────────────────────────────────────────────────────────

/** @ 0x822B4D20 | size: 0x26C. The contact of a sphere whose depth is nearest to its radius. */
bool phBoundGeometry_FindSphereContact(const phVec4* centre, float radius, const void* self, phSegmentHit* hit) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phVec4 offset = *centre - bound->m_centroidOffset;
    const float reach = bound->m_radiusAboutCentroid + radius;
    if (phDot3(offset, offset) > reach * reach) {
        return false;
    }
    const PolygonSelection selection(bound);
    if (hit != nullptr) {
        hit->m_depth = -1.0f;
    }
    bool found = false;
    for (int i = 0; i < selection.count; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout& polygon = selection.polygons[index];
        phVec4 corners[4];
        const int cornerCount = selection.CopyCorners(polygon, corners);
        phVec4 onSphere, onPolygon, normal;
        float depth;
        int element;
        const int feature =
            phPolygon_TestSphere(centre, radius, corners, cornerCount,
                                 reinterpret_cast<const phVec4*>(polygon.m_normal), &onSphere, &onPolygon, &element,
                                 &normal, &depth);
        if (feature == PH_POLYGON_NONE) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        if (!(fabsf(depth - radius) < fabsf(hit->m_depth - radius))) {
            continue;
        }
        int part = index;
        if (feature == PH_POLYGON_VERTEX) {
            part = polygon.m_vertex[element];
        } else if (feature == PH_POLYGON_EDGE) {
            part = (index >> 2) + element;  // the moving test uses index * 4 + edge
        }
        SetHit(hit, 0.0f, depth, part, feature, depth < radius ? 1 : 0, onPolygon, normal);
        found = true;
    }
    return found;
}

/** Slot 21 @ 0x822BA048 | size: 0x64 */
bool phBoundGeometry_TestSphere(void* self, const phVec4* centre, float radius, phSegmentHit* hit) {
    const bool found = phBoundGeometry_FindSphereContact(centre, radius, self, hit);
    if (found && hit != nullptr) {
        ResolveMaterial(self, hit);
    }
    return found;
}

/** What the two kinds of moving sphere tests share. */
struct MovingSphere {
    const phVec4* start;
    const phVec4* travel;
    float radius;
    float length;
    phVec4 end;
};

/**
 * Deepest contact of a sphere anywhere on its way: with the vertices, edges and
 * faces at both ends, where the centre crosses a face, and along the edges.
 * Returns 1 at the first contact without a hit.
 */
static bool FindDeepestContact(const MovingSphere& sphere, const phBoundGeometryLayout* bound, phSegmentHit* hit) {
    const PolygonSelection selection(bound);
    phSegment path;
    path.start = *sphere.start;
    path.end = sphere.end;
    phSegmentHit crossing;  // its part stays 0xFFFF
    phSegmentHit_Reset(&crossing);
    bool found = false;
    phVec4 onSphere, onPolygon, normal;
    float depth;
    int element;
    for (int i = 0; i < selection.count; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout& polygon = selection.polygons[index];
        phVec4 corners[4];
        const int cornerCount = selection.CopyCorners(polygon, corners);
        const phVec4 polygonNormal = Normal(polygon);
        for (int end = 0; end < 2; end++) {
            // At the start the travel must lead away from the polygon, at the end towards it.
            const int feature =
                phPolygon_TestSphere(end == 0 ? sphere.start : &sphere.end, sphere.radius, corners, cornerCount,
                                     &polygonNormal, &onSphere, &onPolygon, &element, &normal, &depth);
            if (feature == PH_POLYGON_NONE) {
                continue;
            }
            const float direction = phDot3(normal, *sphere.travel);
            if (end == 0 ? !(direction >= 0.0f) : !(direction <= 0.0f)) {
                continue;
            }
            if (hit == nullptr) {
                return true;
            }
            if (!(depth > hit->m_depth)) {
                continue;
            }
            if (feature == PH_POLYGON_EDGE) {
                element += index >> 2;
            }
            // For a vertex this is its place in the polygon, and for a face the value of an earlier test.
            SetHit(hit, end == 0 ? 0.0f : 1.0f, depth, element, feature, 1, onPolygon, normal);
            found = true;
        }

        if (phPolygonLayout_TestSegmentTwoSided(&polygon, selection.vertices, &path, &crossing, 2.0f, 2.0f)) {
            if (hit == nullptr) {
                return true;
            }
            if (crossing.m_depth > hit->m_depth) {
                SetHit(hit, crossing.m_t, crossing.m_depth, crossing.m_part, crossing.m_feature,
                       crossing.m_startsOutside, crossing.m_position, crossing.m_normal);
                hit->m_unk46 = crossing.m_unk46;
                hit->m_materialId = crossing.m_materialId;
                hit->m_unk3C = crossing.m_unk3C;
                found = true;
            }
        }
    }

    // The original leaves out the last polygon.
    for (int i = 0; i < selection.count - 1; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout* polygon = &selection.polygons[index];
        for (int side = 0; side < phPolygon_VertexCount(polygon); side++) {
            if (index > polygon->m_neighbour[side]) {
                continue;  // done with the other polygon
            }
            const int next = side < phPolygon_VertexCount(polygon) - 1 ? side + 1 : 0;
            phVec4 onAxis;
            float along;
            const int contact = phEdge_TestCapsule(
                sphere.start, &sphere.end, &selection.vertices[polygon->m_vertex[side]],
                &selection.vertices[polygon->m_vertex[next]], sphere.radius, &element, &normal, &depth, &onAxis, &along);
            if (contact == PH_EDGE_NONE || contact == PH_EDGE_CAPSULE_END) {
                continue;
            }
            if (hit == nullptr) {
                return true;
            }
            if (depth > hit->m_depth) {
                SetHit(hit, along, depth, index * 4 + side, PH_POLYGON_EDGE, 1,
                       onAxis - normal * (sphere.radius - depth), normal);
                found = true;
            }
        }
    }
    return found;
}

/**
 * First contact of a sphere on its way: with the faces from the front, then
 * with the edges. The depth of the hit is the part of the way after it.
 */
static bool FindFirstContact(const MovingSphere& sphere, const phBoundGeometryLayout* bound, phSegmentHit* hit) {
    const PolygonSelection selection(bound);
    const phVec4 zero = {0.0f, 0.0f, 0.0f, 0.0f};
    const phVec4 direction = sphere.length > 0.0f ? phScale3(*sphere.travel, 1.0f / sphere.length) : zero;
    bool found = false;
    for (int i = 0; i < selection.count; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout& polygon = selection.polygons[index];
        const phVec4 polygonNormal = Normal(polygon);
        const float slope = phDot3(direction, polygonNormal);
        const phVec4 fromVertex = *sphere.start - selection.vertices[polygon.m_vertex[0]];
        if (!(slope < 0.0f) || !(-(phDot3(fromVertex, polygonNormal) * slope) > 0.0f)) {
            continue;
        }
        const float descent = slope * sphere.length;
        if (!(descent < 0.0f)) {
            continue;
        }
        const phVec4 normal = phNormalize3(polygonNormal);
        const float radiusT = sphere.radius / descent;  // negative
        const float centreT = -1.0f / descent * phDot3(fromVertex, normal);
        if (!(centreT <= 1.0f - radiusT)) {
            continue;
        }
        const float depth = (1.0f - centreT - radiusT) * sphere.length;
        if (!(depth < sphere.length) || (hit != nullptr && !(depth > hit->m_depth))) {
            continue;
        }
        const phVec4 centre = direction * (sphere.length - depth) + *sphere.start;
        const phVec4 below = centre - normal * (sphere.radius * 1.01f);
        if (!phPolygonLayout_LineEnters(&polygon, selection.vertices, &centre, &below)) {
            continue;
        }
        if (hit == nullptr) {
            return true;
        }
        SetHit(hit, centreT, depth, index, PH_POLYGON_FACE, 1, centre - normal * sphere.radius, normal);
        found = true;
    }

    // The original leaves out the last polygon.
    for (int i = 0; i < selection.count - 1; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout* polygon = &selection.polygons[index];
        for (int side = 0; side < phPolygon_VertexCount(polygon); side++) {
            const int neighbour = polygon->m_neighbour[side];
            if (index > neighbour) {
                continue;
            }
            const int next = side < phPolygon_VertexCount(polygon) - 1 ? side + 1 : 0;
            const phVec4 edgeStart = selection.vertices[polygon->m_vertex[side]];
            const phVec4 edgeDelta = selection.vertices[polygon->m_vertex[next]] - edgeStart;
            const phVec4 end = *sphere.start + *sphere.travel;
            const phVec4 normalA = Normal(*polygon);
            float depth = hit != nullptr ? hit->m_depth : -1.0f;
            phVec4 position, normal;
            bool touches;
            if (neighbour != 0xFFFF) {
                const phVec4 normalB = Normal(selection.polygons[neighbour]);
                touches = phEdge_TestMovingSphere(sphere.start, sphere.travel, &end, &edgeStart, &edgeDelta,
                                                  sphere.radius, sphere.length, &normalA, &normalB, &depth, &position,
                                                  &normal);
            } else {
                touches = phOpenEdge_TestMovingSphere(sphere.start, sphere.travel, &end, &edgeStart, &edgeDelta,
                                                      sphere.radius, sphere.length, &normalA, 0.0f, &depth, &position,
                                                      &normal);
            }
            if (!touches) {
                continue;
            }
            if (hit == nullptr) {
                return true;
            }
            SetHit(hit, (sphere.length - depth) / sphere.length, depth, index * 4 + side, PH_POLYGON_EDGE, 1, position,
                   normal);
            found = true;
        }
    }
    return found;
}

/** @ 0x822B4F90 | size: 0xB94 */
bool phBoundGeometry_FindMovingSphereContact(const phVec4* start, const phVec4* travel, float radius,
                                             float travelLength, const void* self, phSegmentHit* hit,
                                             uint8_t firstContact) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phVec4 offset = *travel * 0.5f + *start - bound->m_centroidOffset;
    const float reach = bound->m_radiusAboutCentroid + (travelLength * 0.5f + radius);
    if (phDot3(offset, offset) > reach * reach) {
        return false;
    }
    if (hit != nullptr) {
        hit->m_depth = -1.0f;
    }
    const MovingSphere sphere = {start, travel, radius, travelLength, *start + *travel};
    return firstContact ? FindFirstContact(sphere, bound, hit) : FindDeepestContact(sphere, bound, hit);
}

/** Slot 22 @ 0x822BA0B0 | size: 0x68 */
bool phBoundGeometry_TestMovingSphere(void* self, const phVec4* start, const phVec4* travel, float radius,
                                      float travelLength, phSegmentHit* hit, uint8_t firstContact) {
    const bool found =
        phBoundGeometry_FindMovingSphereContact(start, travel, radius, travelLength, self, hit, firstContact);
    if (found && hit != nullptr) {
        ResolveMaterial(self, hit);
    }
    return found;
}
