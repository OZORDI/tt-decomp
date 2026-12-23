/**
 * ph_bound_geometry_capsule.cpp — contacts of a polygon mesh with a capsule.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The mesh is object A of the impact list and the capsule object B. Except for
 * the vertices, all tests are done in the space of the mesh.
 */

#include "ph_bound_geometry.hpp"
#include "ph_impact_list.hpp"
#include "ph_segment_tests.hpp"
#include "ph_sphere_sweep.hpp"

extern float g_phNearlyStillDistance;    // @ 0x825C48E0

struct vec3;
int Segment_ClosestToOrigin(const vec3* start, const vec3* path, vec3* outPoint);  // @ 0x8223C3B8

static const int kCapsuleSide = 2;             // part number, after the two ends
static const float kEdgeTolerance = 0.003f;    // @ 0x82079F84

/** The capsule in the space of the mesh. Index 0 is the end at -y, 1 the one at +y. */
struct CapsuleInMesh {
    const phBoundCapsuleLayout* bound;
    float  radius;
    float  halfLength;
    phVec4 centre;
    phVec4 travel;      // relative to the mesh in this step
    phVec4 end[2];
    phVec4 outward[2];  // from the centre to each end, unit length
    phVec4 lastEnd[2];  // at the start of the step
    bool   touched[2];  // whether an impact near this end was found
};

static float Get(const phVec4& v, int axis) {
    return (&v.x)[axis];
}

/**
 * @ 0x822B0D78 | size: 0x198
 *
 * Whether a segment is further than `radius` from the corner of a centred box
 * that is nearest to it, in a direction that leads away from the box.
 */
bool phSegment_IsBeyondBoxCorner(const phVec4* delta, const phVec4* start, const phVec4* halfExtents, float radius) {
    phVec4 nearest;
    Segment_ClosestToOrigin(reinterpret_cast<const vec3*>(start), reinterpret_cast<const vec3*>(delta),
                            reinterpret_cast<vec3*>(&nearest));
    phVec4 corner = *halfExtents;
    if (nearest.x < 0.0f) {
        corner.x = -corner.x;
    }
    if (nearest.y < 0.0f) {
        corner.y = -corner.y;
    }
    if (nearest.z < 0.0f) {
        corner.z = -corner.z;
    }

    const phVec4 fromCorner = *start - corner;
    phVec4 away;
    Segment_ClosestToOrigin(reinterpret_cast<const vec3*>(&fromCorner), reinterpret_cast<const vec3*>(delta),
                            reinterpret_cast<vec3*>(&away));
    away = away + corner - corner;
    return phDot3(away, away) > radius * radius && __builtin_signbit(nearest.x) == __builtin_signbit(away.x) &&
           __builtin_signbit(nearest.y) == __builtin_signbit(away.y) &&
           __builtin_signbit(nearest.z) == __builtin_signbit(away.z);
}

/**
 * Whether the capsule, seen along one axis, is further than `radius` from the
 * box. `a` and `b` are the other two axes; everything is relative to the box centre.
 */
static bool IsApartInPlane(const phVec4& low, const phVec4& high, const phVec4& halfExtents, float radius, int a,
                           int b) {
    float normalA = Get(high, b) - Get(low, b);
    float normalB = Get(low, a) - Get(high, a);
    if (normalA * Get(high, a) + normalB * Get(high, b) > 0.0f) {
        normalA = -normalA;
        normalB = -normalB;
    }
    // The corner that is nearest to the capsule.
    const float cornerA = normalA > 0.0f ? -Get(halfExtents, a) : Get(halfExtents, a);
    const float cornerB = normalB > 0.0f ? -Get(halfExtents, b) : Get(halfExtents, b);
    const float distance = (cornerA - Get(high, a)) * normalA + (cornerB - Get(high, b)) * normalB;
    if (distance < 0.0f) {
        return false;
    }
    return distance * distance > (normalB * normalB + normalA * normalA) * radius * radius;
}

/** Whether the capsule cannot touch the bounding box of the mesh, which is first extended by the travel. */
static bool MissesBox(const phBoundGeometryLayout* mesh, const CapsuleInMesh& capsule) {
    phVec4 boxMax = mesh->m_boxMax;
    phVec4 boxMin = mesh->m_boxMin;
    for (int i = 0; i < 3; i++) {
        const float travel = Get(capsule.travel, i);
        if (travel > 0.0f) {
            (&boxMax.x)[i] += travel;
        } else {
            (&boxMin.x)[i] += travel;
        }
        const float a = Get(capsule.end[0], i);
        const float b = Get(capsule.end[1], i);
        const float highest = a > b ? a : b;
        const float lowest = a > b ? b : a;
        if (lowest - capsule.radius > Get(boxMax, i) || highest + capsule.radius < Get(boxMin, i)) {
            return true;
        }
    }

    const phVec4 middle = (boxMin + boxMax) * 0.5f;
    const phVec4 halfExtents = boxMax - middle;
    const phVec4 low = capsule.end[0] - middle;
    const phVec4 high = capsule.end[1] - middle;
    if (IsApartInPlane(low, high, halfExtents, capsule.radius, 0, 1) ||
        IsApartInPlane(low, high, halfExtents, capsule.radius, 1, 2) ||
        IsApartInPlane(low, high, halfExtents, capsule.radius, 0, 2)) {
        return true;
    }
    const phVec4 delta = high - low;
    return phSegment_IsBeyondBoxCorner(&delta, &low, &halfExtents, capsule.radius);
}

/** Vertices of the mesh that enter the capsule during the step. Returns true if the list is full. */
static bool AddVertexImpacts(const phBoundGeometryLayout* mesh, const CapsuleInMesh& capsule,
                             const phVec4& worldTravel, phSegmentHit* hit, phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phVec4* vertices = phGuestPtr<const phVec4>(mesh->m_pVertices);
    const uint16_t* listed = phGuestPtr<const uint16_t>(mesh->m_pListedVertices);
    const int count = static_cast<int>(mesh->m_isCulled ? mesh->m_listedVertexCount : mesh->m_vertexCount);
    void* other = const_cast<phBoundCapsuleLayout*>(capsule.bound);

    bool full = false;
    phVec4 middle = {0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < count; i++) {
        const int vertex = mesh->m_isCulled ? listed[i] : i;
        // In the space of the capsule the vertex moves the other way.
        const phVec4 positionA = phTransformPoint(*matrixA, vertices[vertex]);
        const phSegment path = {phUnrotate(*matrixB, worldTravel + positionA - matrixB->row[3]),
                                phUnrotate(*matrixB, positionA - matrixB->row[3])};
        if (!phGuestVCall<19, uint8_t>(other, &path, hit, 2.0f)) {
            continue;
        }
        const phVec4 positionB = phTransformPoint(*matrixB, hit->m_position);
        const phVec4 normal = phRotate(*matrixB, hit->m_normal);
        int cull = PH_CULL_ALL;
        if (hit->m_part == kCapsuleSide) {
            cull = PH_CULL_SAME_SIDE;
            middle = matrixB->row[3];
            if (phBound_HasCentroidOffset(other)) {
                middle = middle + phRotate(*matrixB, capsule.bound->m_centroidOffset);
            }
        }
        full = phImpactList_AddCulled(impacts, 1, cull, &positionA, &positionB, &normal, hit->m_depth,
                                      PH_IMPACT_FACE_ON_B, vertex, hit->m_part, 0, &middle, &matrixB->row[1]);
    }
    return full;
}

/** Sine of the fold at an edge, times lengths. Negative if the edge is concave. */
static float EdgeFold(const phPolygonLayout& polygon, const phPolygonLayout& neighbour, const phVec4& edge) {
    return phDot3(phCross3(phPolygonLayout_Normal(polygon), phPolygonLayout_Normal(neighbour)), edge);
}

/** Whether a contact at an edge can have this normal, which points into the mesh. */
static bool IsNormalOfEdge(const phBoundGeometryLayout* mesh, const phPolygonLayout& polygon, uint16_t neighbour,
                           const phVec4& edge, const phVec4& normal) {
    if (neighbour == 0xFFFF) {
        return !(phDot3(normal, phPolygonLayout_Normal(polygon)) > 0.0f);
    }
    const phPolygonLayout& other = phGuestPtr<const phPolygonLayout>(mesh->m_pPolygons)[neighbour];
    return !(EdgeFold(polygon, other, edge) < 0.0f) &&
           phEdge_IsNormalBetween(&normal, reinterpret_cast<const phVec4*>(polygon.m_normal),
                                  reinterpret_cast<const phVec4*>(other.m_normal), nullptr, 1, kEdgeTolerance);
}

/** The two ends of the capsule, as spheres, against the polygons. Returns true if the list is full. */
static bool AddEndImpacts(const phBoundGeometryLayout* mesh, CapsuleInMesh& capsule, phSegmentHit* hit, bool full,
                          phImpactListLayout* impacts) {
    const phPolygonSelection selection(mesh);
    for (int i = 0; i < selection.count && !full; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout& polygon = selection.polygons[index];
        phVec4 corners[4];
        const int cornerCount = selection.CopyCorners(polygon, corners);
        const phVec4 polygonNormal = phPolygonLayout_Normal(polygon);
        for (int end = 0; end < 2 && !full; end++) {
            if (!(phDot3(polygonNormal, capsule.outward[end]) <= 0.1f)) {
                continue;  // the end points away from the polygon
            }
            const phVec4 centre = capsule.end[end];
            phVec4 positionA, positionB, normal;
            float depth;
            int element;
            uint32_t kind;
            const int feature = phPolygon_TestSphere(&centre, capsule.radius, corners, cornerCount, &polygonNormal,
                                                     &positionB, &positionA, &element, &normal, &depth);
            if (feature == PH_POLYGON_FACE) {
                normal = -normal;
                kind = PH_IMPACT_FACE_ON_A;
                element = index;
            } else if (feature != PH_POLYGON_VERTEX && feature != PH_POLYGON_EDGE) {
                // It may have passed through.
                if (!(phDot3(polygonNormal, capsule.travel) < 0.0f)) {
                    continue;
                }
                const phSegment path = {capsule.lastEnd[end], centre};
                if (!phPolygonLayout_TestSegment(&polygon, selection.vertices, &path, hit, 2.0f)) {
                    continue;
                }
                positionB = centre - polygonNormal * capsule.radius;
                depth = phDot3(corners[0] - positionB, polygonNormal);
                positionA = positionB + polygonNormal * depth;
                normal = -polygonNormal;
                kind = PH_IMPACT_FACE_ON_A;
                element = index;
            } else {
                normal = -normal;
                if (phDot3(positionB - centre, capsule.outward[end]) < 0.0f) {
                    continue;  // on the half of the sphere that is inside the capsule
                }
                if (feature == PH_POLYGON_VERTEX) {
                    kind = PH_IMPACT_FACE_ON_B;
                    element = polygon.m_vertex[element];
                } else {
                    const int side = element;
                    const int next = (side + 1) % phPolygonLayout_VertexCount(polygon);
                    const phVec4 edge =
                        selection.vertices[polygon.m_vertex[next]] - selection.vertices[polygon.m_vertex[side]];
                    if (!IsNormalOfEdge(mesh, polygon, polygon.m_neighbour[side], edge, normal)) {
                        continue;
                    }
                    kind = PH_IMPACT_GENERAL;
                    element = index * 4 + side;
                }
            }
            const int approaches = phDot3(normal, capsule.travel) > g_phNearlyStillDistance;
            full = phImpactList_AddCulled(impacts, approaches, PH_CULL_ALL, &positionA, &positionB, &normal, depth,
                                          kind, element, end, 1, &g_phZeroVector, &g_phZeroVector);
            capsule.touched[end] = true;
        }
    }
    return full;
}

/**
 * The edges of the mesh against the side of the capsule. Each edge is tested
 * from the polygon with the smaller index. Sets `outHitWhileMoving` if an edge
 * met the capsule during the step. Returns true if the list is full.
 */
static bool AddSideImpacts(const phBoundGeometryLayout* mesh, CapsuleInMesh& capsule, bool full,
                           bool* outHitWhileMoving, phImpactListLayout* impacts) {
    const phPolygonSelection selection(mesh);
    const float radius = capsule.radius;
    for (int i = 0; i < selection.count && !full; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout& polygon = selection.polygons[index];
        const int cornerCount = phPolygonLayout_VertexCount(polygon);
        for (int side = 0; side < cornerCount; side++) {
            const uint16_t neighbour = polygon.m_neighbour[side];
            if (index > neighbour) {
                continue;
            }
            const int next = side < cornerCount - 1 ? side + 1 : 0;
            const phVec4 edgeStart = selection.vertices[polygon.m_vertex[side]];
            const phVec4 edgeEnd = selection.vertices[polygon.m_vertex[next]];
            const phVec4 edge = edgeEnd - edgeStart;
            phVec4 normal = phCross3(capsule.outward[1], edge);
            phVec4 positionA, positionB, onAxis;
            float depth;
            int element = index * 4 + side;
            uint32_t kind = PH_IMPACT_GENERAL;

            bool moving = false;
            const float normalSq = phDot3(normal, normal);
            if (normalSq > 1e-6f) {
                if (phDot3(normal, capsule.travel) < 0.0f) {
                    normal = -normal;
                }
                normal = phScale3(normal, 1.0f / sqrtf(normalSq));
                // The line of the capsule's surface that would touch first.
                const phVec4 lineStart = normal * radius + capsule.end[0];
                const phVec4 lineEnd = capsule.end[1] + normal * radius;
                const phVec4 line = lineEnd - lineStart;
                moving = phEdges_TestMoving(&edgeStart, &edgeEnd, &edge, &lineStart, &lineEnd, &line, &capsule.travel,
                                            &positionA, &positionB);
                if (moving) {
                    depth = phLines_Distance(&edgeStart, &edge, &lineStart, &line, nullptr, 1e-6f);
                    onAxis = positionB - normal * radius;
                    *outHitWhileMoving = true;
                }
            }

            if (!moving) {
                int vertex;
                float along;
                const int contact = phEdge_TestCapsule(&capsule.end[0], &capsule.end[1], &edgeStart, &edgeEnd, radius,
                                                       &vertex, &normal, &depth, &onAxis, &along);
                if (contact == PH_EDGE_NONE || contact == PH_EDGE_CAPSULE_END) {
                    continue;
                }
                normal = -normal;
                positionB = normal * radius + onAxis;
                bool pushOtherWay;
                if (contact == PH_EDGE_VERTEX) {
                    kind = PH_IMPACT_FACE_ON_B;
                    element = polygon.m_vertex[vertex == 1 ? side : next];
                    pushOtherWay = phDot3(normal, capsule.travel) * -1.5f > radius * 2.0f - depth;
                } else {
                    phVec4 outside = phPolygonLayout_Normal(polygon);
                    if (neighbour != 0xFFFF) {
                        outside = outside + phPolygonLayout_Normal(selection.polygons[neighbour]);
                    }
                    pushOtherWay = phDot3(normal, outside) > 0.0f;
                }
                if (pushOtherWay) {
                    depth = radius * 2.0f - depth;
                    positionB = positionB - normal * (radius * 2.0f);
                    normal = -normal;
                }
                if (contact == PH_EDGE_VERTEX) {
                    // The original takes the position of the vertex for a direction out of the mesh.
                    if (phDot3(selection.vertices[element], normal) > 0.0f) {
                        continue;
                    }
                } else if (!IsNormalOfEdge(mesh, polygon, neighbour, edge, normal)) {
                    continue;
                }
                positionA = positionB - normal * depth;
            }

            full = phImpactList_AddCulled(impacts, moving, PH_CULL_SAME_SIDE, &positionA, &positionB, &normal, depth,
                                          kind, element, kCapsuleSide, 1, &capsule.centre, &capsule.outward[0]);
            const phVec4 fromLow = onAxis - capsule.end[0];
            capsule.touched[phDot3(fromLow, fromLow) > capsule.halfLength * capsule.halfLength ? 1 : 0] = true;
        }
    }
    return full;
}

/**
 * Pushes the capsule out where its axis passes through the surface: towards the
 * edge that suits the travel best, else towards the nearest edge, or along the
 * normal of the polygon if that is shorter. An edge that is not against the
 * travel only counts at an end without an impact.
 */
static void AddAxisImpacts(void* self, const CapsuleInMesh& capsule, phSegmentHit* hits,
                           phImpactListLayout* impacts) {
    const phBoundGeometryLayout* mesh = phLayout<phBoundGeometryLayout>(self);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(mesh->m_pPolygons);
    const phVec4* vertices = phGuestPtr<const phVec4>(mesh->m_pVertices);
    const phSegment axis = {capsule.end[0], capsule.end[1]};
    const int crossings = phGuestVCall<20, int>(self, &axis, &hits[0], &hits[1], 2.0f, -1.0f);
    const phVec4 delta = capsule.end[1] - capsule.end[0];

    bool full = false;
    for (int i = 0; i < crossings && !full; i++) {
        const int index = hits[i].m_part;
        const phPolygonLayout& polygon = polygons[index];
        const int cornerCount = phPolygonLayout_VertexCount(polygon);
        float shortest = 3.40282347e+38f;
        float bestFacing = 0.0f;
        bool found = false;
        bool foundFacing = false;
        int element = -1;
        phVec4 positionA, normal;
        for (int side = 0; side < cornerCount; side++) {
            const int next = side < cornerCount - 1 ? side + 1 : 0;
            const phVec4 edgeStart = vertices[polygon.m_vertex[side]];
            const phVec4 edge = vertices[polygon.m_vertex[next]] - edgeStart;
            float alongEdge, alongAxis;
            if (!phSegments_Nearest(&edgeStart, &edge, &capsule.end[0], &delta, &alongEdge, &alongAxis)) {
                continue;
            }
            const phVec4 onEdge = edge * alongEdge + edgeStart;
            const phVec4 between = delta * alongAxis + capsule.end[0] - onEdge;
            const float lengthSq = phDot3(between, between);
            if (!(lengthSq > 0.0f)) {
                continue;
            }
            const float length = sqrtf(lengthSq);
            const phVec4 direction = phScale3(between, 1.0f / length);
            const float facing = phDot3(direction, capsule.travel);
            const bool suitsTravel = facing * 1.5f > length;  // @ 0x825C9C8C
            if (!suitsTravel && capsule.touched[alongAxis > 0.5f ? 1 : 0]) {
                continue;
            }
            if (suitsTravel) {
                if (foundFacing && !(facing > bestFacing)) {
                    continue;
                }
                bestFacing = facing;
                foundFacing = true;
            } else if (foundFacing || !(length < shortest)) {
                continue;
            }
            shortest = length;
            found = true;
            element = index * 4 + side;
            normal = direction;
            positionA = onEdge;
        }
        if (!found) {
            continue;
        }

        int cull = PH_CULL_SAME_SIDE;
        uint32_t kind = PH_IMPACT_GENERAL;
        int elementB = kCapsuleSide;
        phVec4 middle = capsule.centre;
        if (!foundFacing) {
            const phVec4 polygonNormal = phPolygonLayout_Normal(polygon);
            const int end = phDot3(delta, polygonNormal) > 0.0f ? 0 : 1;
            const float below = -phDot3(capsule.end[end] - vertices[polygon.m_vertex[0]], polygonNormal);
            if (below < shortest) {
                // The original moves the point further away from the polygon instead of onto it.
                positionA = capsule.end[end] - polygonNormal * below;
                normal = -polygonNormal;
                shortest = phSelect(below, below, 0.0f);
                cull = PH_CULL_ALL;
                kind = PH_IMPACT_FACE_ON_A;
                element = index;
                elementB = end;
            }
        }
        const float depth = capsule.radius + shortest;
        const phVec4 positionB = normal * depth + positionA;
        full = phImpactList_AddCulled(impacts, 0, cull, &positionA, &positionB, &normal, depth, kind, element,
                                      elementB, 1, &middle, &delta);
    }
}

/**
 * Slot 29 @ 0x822B0F10 | size: 0x1AA0
 *
 * Finds the contacts in four steps: vertices that enter the capsule, its two
 * ends against the polygons, its side against the edges, and if no edge moved
 * into it, the places where its axis passes through the surface.
 */
bool phBoundGeometry_FindImpactsToCapsule(void* self, phImpactListLayout* impacts) {
    const phBoundGeometryLayout* mesh = phLayout<phBoundGeometryLayout>(self);
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);

    CapsuleInMesh capsule;
    capsule.bound = phGuestPtr<phBoundCapsuleLayout>(impacts->m_pBound[1]);
    capsule.radius = capsule.bound->m_radius.x;
    capsule.halfLength = capsule.bound->m_length.x * 0.5f;
    if (capsule.bound->m_hasCentroidOffset) {
        separation = separation + phRotate(*matrixB, capsule.bound->m_centroidOffset);
    }
    capsule.centre = phUnrotate(*matrixA, separation);
    capsule.travel = phUnrotate(*matrixA, travel);
    capsule.outward[1] = phUnrotate(*matrixA, matrixB->row[1]);
    capsule.outward[0] = -capsule.outward[1];
    const phVec4 toLow = capsule.outward[0] * capsule.halfLength;
    capsule.end[0] = toLow + capsule.centre;
    capsule.end[1] = -toLow + capsule.centre;
    if (MissesBox(mesh, capsule)) {
        return false;
    }

    const phVec4 lastAxis = phUnrotate(impacts->m_lastMatrix[0], impacts->m_lastMatrix[1].row[1]);
    const phVec4 lastCentre = capsule.centre - capsule.travel;
    const phVec4 toLastLow = lastAxis * -capsule.halfLength;
    capsule.lastEnd[0] = toLastLow + lastCentre;
    capsule.lastEnd[1] = -toLastLow + lastCentre;
    capsule.touched[0] = false;
    capsule.touched[1] = false;

    phSegmentHit hits[2];
    phSegmentHit_Reset(&hits[0]);
    phSegmentHit_Reset(&hits[1]);
    bool hitWhileMoving = false;
    bool full = AddVertexImpacts(mesh, capsule, travel, &hits[0], impacts);
    full = AddEndImpacts(mesh, capsule, &hits[0], full, impacts);
    full = AddSideImpacts(mesh, capsule, full, &hitWhileMoving, impacts);
    if (!hitWhileMoving && !full) {
        AddAxisImpacts(self, capsule, hits, impacts);
    }
    phImpactList_CullBackFacing(impacts, &travel);
    return impacts->m_count > impacts->m_firstOfPair;
}
