/**
 * ph_mesh_edge_impacts.cpp — impacts between the edges of two meshes, and the
 * function that makes all impacts of two meshes from their cuts.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_mesh_cuts.hpp"
#include "ph_segment_tests.hpp"
#include "ph_sphere_sweep.hpp"

#include <cfloat>
#include <cmath>

extern "C" float g_cm_frameTime;  // @ 0x825CAEC0
extern "C" float g_cm_frameRate;  // @ 0x825CAEC4

static inline bool SameEdge(const phMeshCut& a, const phMeshCut& b) {
    return a.m_edge == b.m_edge;
}

/**
 * @ 0x822B8ED0 | size: 0x98
 *
 * An edge impact covers the vertices that are deeper than half its depth.
 * `withNext` tells that the next cut in the table belongs to the same edge.
 */
void phMeshCuts_ClearPending(phMeshCut* cut, phMeshCut* other, uint8_t withNext, uint8_t otherWithNext, float depth) {
    const float half = depth * 0.5f;
    if (cut->m_depth > half) {
        cut->m_flags &= static_cast<uint8_t>(~PH_CUT_VERTEX_PENDING);
    }
    if (withNext != 0 && cut[1].m_depth > half) {
        cut[1].m_flags &= static_cast<uint8_t>(~PH_CUT_VERTEX_PENDING);
    }
    if (other == nullptr) {
        return;
    }
    if (other->m_depth > half) {
        other->m_flags &= static_cast<uint8_t>(~PH_CUT_VERTEX_PENDING);
    }
    if (otherWithNext != 0 && other[1].m_depth > half) {
        other[1].m_flags &= static_cast<uint8_t>(~PH_CUT_VERTEX_PENDING);
    }
}

/**
 * @ 0x822B2CA0 | size: 0x180
 *
 * Offers a cut an edge of the other mesh; it keeps the best one so far. For
 * edges that approach each other that is the highest over the polygon, for the
 * others the nearest that is not nearly parallel.
 */
void phMeshCut_SetCrossing(phMeshCut* cut, int crossing, uint8_t isMoving, uint8_t isParallel, const phVec4* middle,
                           const phVec4* point, const phVec4* otherPoint, const phVec4* normal, float depth,
                           float depthSq, uint8_t fits, float time, float timeLimit) {
    if ((cut->m_flags & (PH_CUT_NO_EDGE_IMPACT | PH_CUT_INNER_EDGE)) != 0) {
        return;
    }
    const float height = phDot3(*otherPoint - cut->m_position, cut->m_normal);
    if (isMoving != 0) {
        if (cut->m_crossing >= 0 && height <= cut->m_crossingHeight && cut->m_contactTime <= timeLimit &&
            (cut->m_flags & PH_CUT_CROSSING_FITS) != 0) {
            return;
        }
    } else {
        if (isParallel != 0 || depth > cut->m_depth * 1.2f || cut->m_contactTime <= timeLimit) {
            return;
        }
        if (cut->m_crossing >= 0) {
            if (height * height + depthSq * 4.0f >= cut->m_crossingDepth * cut->m_crossingDepth * 4.0f +
                cut->m_crossingHeight * cut->m_crossingHeight) {
                return;
            }
        } else if (height * height + depthSq >= cut->m_depth * cut->m_depth) {
            return;
        }
    }
    cut->m_contactTime = time;
    cut->m_crossingNormal = *normal;
    cut->m_crossingDepth = depth;
    cut->m_flags = static_cast<uint8_t>((cut->m_flags & ~PH_CUT_CROSSING_FITS) | ((fits & 1) << 5));
    cut->m_crossingMiddle = *middle;
    cut->m_crossing = crossing;
    cut->m_crossingHeight = height;
    cut->m_position = *point;
}

/**
 * @ 0x822B2E20 | size: 0x838
 *
 * The edge of the cut polygon over which the cut edge leaves the polygon.
 * `velocity` is that of the edge against the polygon, `direction` that along
 * the edge; `matrix` and its inverse belong to the mesh with the polygon. If no
 * edge is reached in time, the nearest one is used and `*outIsMoving` is 0.
 *
 * Only the outputs that were reached are written.
 */
bool phMeshCut_FindFaceEdge(const phMeshCut* cut, const phVec4* velocity, const phMat44* matrix,
                            const phMat44* inverse, const phVec4* direction, phVec4* outNormal, phVec4* outMiddle,
                            float* outDepth, int* outEdge, uint8_t* outIsMoving, uint8_t edgeIsOfA) {
    using enum phAxisOrder;
    const phPolygonLayout& face = *phGuestPtr<const phPolygonLayout>(cut->m_pFace);
    const phVec4 faceNormal = phPolygonLayout_Normal(face);
    phVec4 edgeNormal = cut->m_edgeNormal;
    phMesh_RotateInPlace<ZYX, YXZ, YXZ>(cut->m_matrix, &edgeNormal);
    if (phDot3(phUnrotate(*inverse, edgeNormal), faceNormal) > 0.0f) {
        return false;
    }

    // The point where the edge goes through the plane of the polygon moves along with `slide`.
    const phVec4 point = phTransformPoint(*inverse, cut->m_position);
    phVec4 localVelocity = *velocity;
    phMesh_RotateInPlace<YXZ, YXZ, YXZ>(*inverse, &localVelocity);
    phVec4 localDirection = *direction;
    phMesh_RotateInPlace<YXZ, YXZ, YXZ>(*inverse, &localDirection);
    const phVec4 across = localVelocity - localDirection * phDot3(localVelocity, localDirection);
    const float slope = fabsf(phDot3(localDirection, faceNormal));
    phVec4 slide = across;
    if (slope == 0.0f) {
        slide = {0.0f, 0.0f, 0.0f, 0.0f};
    } else {
        const phVec4 aside = phCross3(localDirection, faceNormal);
        const float asideSq = phDot3(aside, aside);
        if (!(asideSq < 1e-6f)) {
            slide = phAddScaled(across, across - aside * (phDot3(across, aside) / asideSq), 1.0f / slope - 1.0f);
        }
    }

    const phBoundPolyhedron* other = phGuestPtr<const phBoundPolyhedron>(cut->m_pOther);
    const phVec4* corners = phMesh_Corners(other);
    const int sideCount = phPolygonLayout_VertexCount(face);
    float firstTime = FLT_MAX;
    float nearest = FLT_MAX;
    int firstSide = -1;
    int nearestSide = -1;
    phVec4 previous = corners[face.m_vertex[sideCount - 1]];
    for (int i = 0; i < sideCount; i++) {
        const phVec4 corner = corners[face.m_vertex[i]];
        const phVec4 outward = phCross3(phNormalize3(previous - corner), faceNormal);
        const float distance = phDot3(point - corner, outward);
        const float inside = distance < 0.0f ? 0.0f : distance;
        const float speed = phDot3(outward, slide);
        if (speed > 0.0f && inside < speed * firstTime) {
            firstTime = inside / speed;
            firstSide = i;
        }
        if (distance < nearest) {
            nearest = distance;
            nearestSide = i;
        }
        previous = corner;
    }

    int side = nearestSide;
    if (firstTime < g_cm_frameTime * 1.5f) {
        *outIsMoving = 1;
        side = firstSide;
    } else {
        *outIsMoving = 0;
        if (nearestSide < 0) {
            return false;
        }
    }
    const int startSide = side > 0 ? side - 1 : sideCount - 1;
    phVec4 start = corners[face.m_vertex[startSide]];
    phVec4 end = corners[face.m_vertex[side]];
    phMesh_TransformInPlace<ZYX, ZYX, ZYX>(*matrix, &start);
    phMesh_TransformInPlace<ZYX, ZYX, ZYX>(*matrix, &end);
    const phVec4 delta = end - start;
    const phVec4 cutDelta = cut->m_end - cut->m_start;

    // At an open edge the polygon gives the normal; it is only turned for the edges of B, with the matrix of B.
    const int neighbor = face.m_neighbor[startSide];
    phVec4 openNormal = faceNormal;
    if (neighbor == 0xFFFF && edgeIsOfA == 0) {
        phMesh_RotateInPlace<YZX, YZX, YZX>(cut->m_matrix, &openNormal);
    }
    phVec4 onFaceEdge, onCutEdge;
    uint8_t crosses;
    phEdges_Overlap(&start, &end, &delta, &cut->m_start, &cut->m_end, &cutDelta, outNormal, &onFaceEdge, &onCutEdge,
                    outDepth, &crosses, neighbor == 0xFFFF ? &openNormal : nullptr);
    if (crosses == 0) {
        return false;
    }
    if (neighbor != 0xFFFF) {
        const phVec4 neighborNormal =
            phMesh_NormalAt(phGuestPtr<const phPolygonLayout>(other->m_pPolygons), neighbor);
        if (!(phDot3(phUnrotate(*matrix, delta), phCross3(faceNormal, neighborNormal)) > 0.0f) ||
            !phEdge_IsNormalBetween(outNormal, &faceNormal, &neighborNormal, matrix, 0, 0.003f)) {
            return false;
        }
    } else if (!(phDot3(*outNormal, openNormal) < 0.0f)) {
        return false;
    }
    *outMiddle = (onFaceEdge + onCutEdge) * 0.5f;
    *outEdge = cut->m_part * 4 + startSide;
    return true;
}

/**
 * True if the direction from one end of an edge to its other end and the sum
 * of the two normals are on different sides of `normal`.
 */
static bool IsEdgeAgainstNormal(const phVec4& edge, const phVec4& normalSum, const phMat44& matrix,
                                const phVec4& normal) {
    const float along = phDot3(phRotate(matrix, edge), normal);
    return fabsf(along) > 1e-6f &&
           phMesh_IsNegative(phDot3(phRotate(matrix, normalSum), normal)) != phMesh_IsNegative(along);
}

/**
 * @ 0x822B8F68 | size: 0x500
 *
 * Removes the vertex impacts that a new impact of the edges `edgeA` and
 * `edgeB` replaces. Only those before `end` are looked at. Returns how many
 * were removed.
 *
 * The normals of both polygons are added although each is in the space of its
 * own mesh, and the impact that moves up after a removal is not looked at.
 */
int phMeshes_RemoveVertexImpacts(const phBoundPolyhedron* boundA, phImpactListLayout* list, int end, int edgeA, int edgeB) {
    const phBoundPolyhedron* boundB = phGuestPtr<const phBoundPolyhedron>(list->m_pBound[1]);
    const phPolygonLayout& polygonA = phGuestPtr<const phPolygonLayout>(boundA->m_pPolygons)[edgeA >> 2];
    const phPolygonLayout& polygonB = phGuestPtr<const phPolygonLayout>(boundB->m_pPolygons)[edgeB >> 2];
    const int startA = polygonA.m_vertex[edgeA & 3];
    const int endA = polygonA.m_vertex[phMesh_NextSide(polygonA, edgeA & 3)];
    const int startB = polygonB.m_vertex[edgeB & 3];
    const int endB = polygonB.m_vertex[phMesh_NextSide(polygonB, edgeB & 3)];
    const phVec4* cornersA = phMesh_Corners(boundA);
    const phVec4* cornersB = phMesh_Corners(boundB);
    const phVec4 normalSum = phPolygonLayout_Normal(polygonB) + phPolygonLayout_Normal(polygonA);

    int removed = 0;
    for (int i = list->m_firstOfPair; i < end; i++) {
        const phImpactLayout& impact = list->m_impacts[i];
        const phMat44& matrix = *phGuestPtr<const phMat44>(list->m_pMatrix[impact.m_kind == 1 ? 0 : 1]);
        phVec4 edge;
        phVec4 normal;
        if (impact.m_kind == 1) {
            if (impact.m_element[0] == startA) {
                edge = cornersA[startA] - cornersA[endA];
            } else if (impact.m_element[0] == endA) {
                edge = cornersA[endA] - cornersA[startA];
            } else {
                continue;
            }
            normal = impact.m_normal;
        } else {
            if (impact.m_element[1] == startB) {
                edge = cornersB[startB] - cornersB[endB];
            } else if (impact.m_element[1] == endB) {
                edge = cornersB[endB] - cornersB[startB];
            } else {
                continue;
            }
            normal = g_phZeroVector - impact.m_normal;
        }
        if (!IsEdgeAgainstNormal(edge, normalSum, matrix, normal)) {
            continue;
        }
        list->m_count--;
        for (int j = i; j < list->m_count; j++) {
            phImpact_Copy(&list->m_impacts[j], &list->m_impacts[j + 1]);
        }
        end--;
        removed++;
    }
    return removed;
}

// ── All impacts of two meshes ───────────────────────────────────────────────

/** What the parts of phMeshes_MakeImpacts share. */
struct MeshPair {
    const phBoundPolyhedron* bound;
    const phMat44* matrix[2];
    const phMat44* lastMatrix[2];
    int count[2];  // of the cuts
    phImpactListLayout* impacts;
    phImpactLayout* next;  // where the next impact goes
    int remaining;         // free impacts in the list
    float timeLimit;

    // Results of the last edge test. The original keeps them in two locals that all tests share, and reads them
    // after a test that ended before it wrote them.
    float depth;
    uint8_t flag;
};

static phMeshCut* CutsOf(int side) {
    return side == 0 ? g_phMeshCutsA : g_phMeshCutsB;
}

/** True if cut `index` and the one after it belong to the same edge. */
static bool IsPair(const phMeshCut* cuts, int index, int count) {
    return index < count - 1 && SameEdge(cuts[index], cuts[index + 1]);
}

/** Makes the vertex impacts of one mesh. Returns how many of its cuts are of real edges that go to the outside. */
static int AddVertexImpacts(MeshPair* pair, int side) {
    phMeshCut* cuts = CutsOf(side);
    int edgeCount = 0;
    for (int i = 0; i < pair->count[side]; i++) {
        if ((cuts[i].m_flags & (PH_CUT_VERTEX_PATH | PH_CUT_INNER_EDGE)) == 0) {
            edgeCount++;
        }
        if ((cuts[i].m_flags & (PH_CUT_VERTEX_DONE | PH_CUT_GOES_THROUGH)) == 0 && pair->remaining > 0) {
            phMeshCuts_AddVertexImpact(cuts[i].m_endVertex, cuts, pair->count[side], pair->impacts, &pair->next,
                                       &pair->remaining, side == 0 ? 1 : 0);
        }
    }
    return edgeCount;
}

/** The two cuts of one edge share the flag and the earlier time. */
static void ShareResults(phMeshCut* cuts, int count) {
    for (int i = 0; i < count - 1; i++) {
        if (!SameEdge(cuts[i], cuts[i + 1])) {
            continue;
        }
        phMeshCut* first = &cuts[i];
        phMeshCut* second = &cuts[i + 1];
        if ((first->m_flags & PH_CUT_NO_EDGE_IMPACT) != 0) {
            second->m_flags |= PH_CUT_NO_EDGE_IMPACT;
        } else if ((second->m_flags & PH_CUT_NO_EDGE_IMPACT) != 0) {
            first->m_flags |= PH_CUT_NO_EDGE_IMPACT;
        }
        const float time = phSelect(first->m_contactTime - second->m_contactTime, second->m_contactTime,
                                    first->m_contactTime);
        first->m_contactTime = time;
        second->m_contactTime = time;
        i++;
    }
}

/** An edge of a mesh with its polygons. */
struct EdgeOfCut {
    const phPolygonLayout* polygons;
    const phPolygonLayout* polygon;
    const phVec4* corners;
    int side;
    int neighbor;

    explicit EdgeOfCut(const phMeshCut& cut) {
        const phBoundPolyhedron* bound = phGuestPtr<const phBoundPolyhedron>(cut.m_pBound);
        polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
        polygon = &polygons[cut.m_edge >> 2];
        corners = phMesh_Corners(bound);
        side = cut.m_edge & 3;
        neighbor = polygon->m_neighbor[side];
    }
    bool IsOpen() const { return neighbor == 0xFFFF; }

    /** For an edge between two polygons: it sticks out, and `normal` lies between the polygons. */
    bool HasInFold(const phVec4& normal, const phMat44& matrix, uint8_t reversed) const {
        const phVec4 own = phPolygonLayout_Normal(*polygon);
        const phVec4* next = reinterpret_cast<const phVec4*>(polygons[neighbor].m_normal);
        const phVec4 edge = corners[polygon->m_vertex[(side + 1) % phPolygonLayout_VertexCount(*polygon)]] -
                            corners[polygon->m_vertex[side]];
        return phDot3(phCross3(own, *next), edge) > 0.0f &&
               phEdge_IsNormalBetween(&normal, &own, next, &matrix, reversed, 0.003f);
    }
};

/** Tests one edge of each mesh and tells the cuts of both about each other. */
static void CrossEdges(MeshPair* pair, int indexA, bool withNextA, int indexB, bool withNextB,
                       const phVec4& travelB) {
    phMeshCut* cutA = &g_phMeshCutsA[indexA];
    phMeshCut* cutB = &g_phMeshCutsB[indexB];
    const phVec4 deltaA = cutA->m_end - cutA->m_start;
    const phVec4 deltaB = cutB->m_end - cutB->m_start;
    const EdgeOfCut edgeA(*cutA);
    const EdgeOfCut edgeB(*cutB);

    // An open edge of only one mesh fixes the normal. That of A is used without turning it to world space.
    const bool isFixed = edgeA.IsOpen() != edgeB.IsOpen();
    phVec4 fixedNormal;
    if (isFixed) {
        fixedNormal = edgeA.IsOpen() ? phPolygonLayout_Normal(*edgeA.polygon)
                                     : g_phZeroVector - phRotate(cutB->m_matrix, phPolygonLayout_Normal(*edgeB.polygon));
    }
    phVec4 normal, onA, onB;
    phEdges_Overlap(&cutA->m_start, &cutA->m_end, &deltaA, &cutB->m_start, &cutB->m_end, &deltaB, &normal, &onA, &onB,
                    &pair->depth, &pair->flag, isFixed ? &fixedNormal : nullptr);
    if (pair->flag == 0) {
        if (!phEdges_TestMoving(&cutA->m_start, &cutA->m_end, &deltaA, &cutB->m_start, &cutB->m_end, &deltaB, &travelB,
                                &onA, &onB)) {
            return;
        }
        pair->depth = phLines_Distance(&cutA->m_start, &deltaA, &cutB->m_start, &deltaB, nullptr, 1e-6f);
    }
    if (isFixed) {
        const float along = phDot3(fixedNormal, normal);
        if (!(along > 1e-6f)) {
            return;
        }
        pair->depth = pair->depth / along;
        normal = fixedNormal;
    }
    const float depth = pair->depth;
    const float depthSq = depth * depth;

    bool fits = false;
    if (depth != 0.0f) {
        const bool bothFold = !edgeA.IsOpen() && !edgeB.IsOpen();
        fits = bothFold ? edgeB.HasInFold(normal, cutB->m_matrix, 1)
                        : phDot3(normal, phRotate(cutB->m_matrix, phPolygonLayout_Normal(*edgeB.polygon))) <= 0.0f;
        if (fits) {
            fits = bothFold ? edgeA.HasInFold(normal, cutA->m_matrix, 0)
                            : phDot3(normal, phRotate(cutA->m_matrix, phPolygonLayout_Normal(*edgeA.polygon))) >= 0.0f;
        }
    }
    const phVec4 cross = phCross3(deltaA, deltaB);
    const float crossSq = phDot3(cross, cross);
    const bool isParallel = phDot3(deltaB, deltaB) * depthSq > crossSq || phDot3(deltaA, deltaA) * depthSq > crossSq;

    float time = 0.0f;
    if (depth != 0.0f) {
        phVec4 movedA, movedB;
        phMat44_TravelOfPoint(pair->matrix[0], pair->lastMatrix[0], &onA, &movedA);
        phMat44_TravelOfPoint(pair->matrix[1], pair->lastMatrix[1], &onB, &movedB);
        const float speed = phDot3(normal, (movedA - movedB) * g_cm_frameRate);
        if (speed <= 0.0f) {
            time = FLT_MAX;
        } else if (!(depth < 0.0f)) {
            time = depth / speed;
        }
    }
    const phVec4 middle = phScale3(onB + onA, 0.5f);
    const bool isMoving = time < pair->timeLimit;
    if (isMoving) {
        const uint8_t keep = static_cast<uint8_t>(~PH_CUT_VERTEX_PENDING);
        cutA->m_flags &= keep;
        if (withNextA) {
            cutA[1].m_flags &= keep;
        }
        cutB->m_flags &= keep;
        if (withNextB) {
            cutB[1].m_flags &= keep;
        }
    } else {
        phMeshCuts_ClearPending(cutA, cutB, withNextA, withNextB, depth);
    }
    for (int i = 0; i <= (withNextA ? 1 : 0); i++) {
        phMeshCut_SetCrossing(&cutA[i], indexB, isMoving, isParallel, &middle, &onA, &onB, &normal, depth, depthSq,
                              fits, time, pair->timeLimit);
    }
    for (int i = 0; i <= (withNextB ? 1 : 0); i++) {
        phMeshCut_SetCrossing(&cutB[i], indexA, isMoving, isParallel, &middle, &onB, &onA, &normal, depth, depthSq,
                              fits, time, pair->timeLimit);
    }
}

/** Every edge of A against every edge of B. */
static void CrossAllEdges(MeshPair* pair, const phVec4& separation) {
    const phVec4 offset = pair->lastMatrix[0]->row[3] - pair->lastMatrix[1]->row[3];
    const phVec4 travelB = phRotate(*pair->matrix[0], phUnrotate(*pair->lastMatrix[0], offset)) + separation;
    const int countA = pair->count[0];
    const int countB = pair->count[1];
    for (int b = 0; b < countB; b++) {
        if ((g_phMeshCutsB[b].m_flags & PH_CUT_VERTEX_PATH) != 0) {
            continue;
        }
        const bool withNextB = IsPair(g_phMeshCutsB, b, countB);
        for (int a = 0; a < countA; a++) {
            if ((g_phMeshCutsA[a].m_flags & PH_CUT_VERTEX_PATH) != 0) {
                continue;
            }
            const bool withNextA = IsPair(g_phMeshCutsA, a, countA);
            const uint8_t excluded = PH_CUT_NO_EDGE_IMPACT | PH_CUT_INNER_EDGE;
            if ((g_phMeshCutsB[b].m_flags & excluded) == 0 || (g_phMeshCutsA[a].m_flags & excluded) == 0) {
                CrossEdges(pair, a, withNextA, b, withNextB, travelB);
            }
            if (withNextA) {
                a++;
            }
        }
        if (withNextB) {
            b++;
        }
    }
}

/** Adds an impact of two edges and removes the vertex impacts that it replaces. */
static void AddCrossingImpact(MeshPair* pair, int* vertexImpactsEnd, const phMeshCut& cut, int edgeA, int edgeB,
                              const phVec4& onA, const phVec4& onB) {
    const phVec4 normal = g_phZeroVector - cut.m_crossingNormal;
    phImpact_Set(pair->next, 0, edgeA, edgeB, cut.m_crossingDepth, &onA, &onB, &normal, 0);
    pair->impacts->m_count++;
    const int removed = phMeshes_RemoveVertexImpacts(pair->bound, pair->impacts, *vertexImpactsEnd, edgeA, edgeB);
    pair->next += 1 - removed;
    pair->remaining += removed - 1;
    *vertexImpactsEnd -= removed;
}

/** Makes the impacts from the crossings that both tables have, each once. */
static void AddCrossingImpacts(MeshPair* pair) {
    int vertexImpactsEnd = kMaxImpacts - pair->remaining;
    pair->impacts->m_count = vertexImpactsEnd;
    const phMeshCut* cutsA = g_phMeshCutsA;
    const phMeshCut* cutsB = g_phMeshCutsB;
    for (int i = 0; i < pair->count[0]; i++) {
        phMeshCut* cut = &g_phMeshCutsA[i];
        if (cut->m_crossing < 0 || (cut->m_flags & PH_CUT_CROSSING_FITS) == 0) {
            continue;
        }
        if (i > 0 && SameEdge(cut[-1], *cut) && cut[-1].m_crossing == cut->m_crossing) {
            continue;
        }
        const phMeshCut& other = cutsB[cut->m_crossing];
        if ((other.m_flags & PH_CUT_NO_EDGE_IMPACT) != 0) {
            continue;
        }
        cut->m_flags2 |= PH_CUT_HAS_IMPACT;
        if (pair->remaining > 0) {
            const phVec4 onB = (cut->m_crossingMiddle - cut->m_position) * 2.0f + cut->m_position;
            AddCrossingImpact(pair, &vertexImpactsEnd, *cut, cut->m_edge, other.m_edge, cut->m_position, onB);
        }
    }
    for (int i = 0; i < pair->count[1]; i++) {
        phMeshCut* cut = &g_phMeshCutsB[i];
        const bool isSecond = i > 0 && SameEdge(cut[-1], *cut);
        const int crossing = cut->m_crossing;
        if (crossing < 0 || (cut->m_flags & PH_CUT_CROSSING_FITS) == 0 ||
            (isSecond && cut[-1].m_crossing == crossing) || (cutsA[crossing].m_flags & PH_CUT_NO_EDGE_IMPACT) != 0) {
            continue;
        }
        cut->m_flags2 |= PH_CUT_HAS_IMPACT;
        const int index = isSecond ? i - 1 : i;  // as CrossEdges stored it
        if (cutsA[crossing].m_crossing == index ||
            (IsPair(cutsA, crossing, pair->count[0]) && cutsA[crossing + 1].m_crossing == index)) {
            continue;  // made above
        }
        if (pair->remaining > 0) {
            const phVec4 onA = cut->m_crossingMiddle - cut->m_position + cut->m_crossingMiddle;
            AddCrossingImpact(pair, &vertexImpactsEnd, *cut, cutsA[crossing].m_edge, cut->m_edge, onA,
                              cut->m_position);
        }
    }
}

/** Inverse of a rotation and translation. The w lanes are not used. */
static phMat44 InverseOf(const phMat44& m) {
    phMat44 inverse;
    inverse.row[0] = {m.row[0].x, m.row[1].x, m.row[2].x, 0.0f};
    inverse.row[1] = {m.row[0].y, m.row[1].y, m.row[2].y, 0.0f};
    inverse.row[2] = {m.row[0].z, m.row[1].z, m.row[2].z, 0.0f};
    inverse.row[3] = {-phDot3(m.row[0], m.row[3]), -phDot3(m.row[1], m.row[3]), -phDot3(m.row[2], m.row[3]), 0.0f};
    return inverse;
}

/** Impacts of the cut edges of one mesh with the edges of the polygons they go through. */
static void AddFaceEdgeImpacts(MeshPair* pair, int side) {
    phMeshCut* cuts = CutsOf(side);
    const int count = pair->count[side];
    const phMat44* faceMatrix = pair->matrix[1 - side];
    const phMat44 inverse = InverseOf(*faceMatrix);
    const uint8_t keep = static_cast<uint8_t>(~PH_CUT_VERTEX_PENDING);

    phVec4 normal, middle;
    for (int i = 0; i < count; i++) {
        phMeshCut* cut = &cuts[i];
        if ((cut->m_flags & (PH_CUT_VERTEX_PATH | PH_CUT_INNER_EDGE)) != 0) {
            continue;
        }
        const bool withNext = IsPair(cuts, i, count);
        if (withNext) {
            i++;
        }
        if ((cut->m_flags & PH_CUT_NO_EDGE_IMPACT) != 0) {
            continue;
        }
        const phVec4 direction = phNormalize3(cut->m_end - cut->m_start);
        int firstEdge = -1;
        for (int which = 0; which <= (withNext ? 1 : 0); which++) {
            const phMeshCut* current = &cut[which];
            if (which == 1 && (current->m_flags & PH_CUT_INNER_EDGE) != 0) {
                break;
            }
            phVec4 moved, faceMoved;
            phMat44_TravelOfPoint(pair->matrix[side], pair->lastMatrix[side], &current->m_position, &moved);
            phMat44_TravelOfPoint(faceMatrix, pair->lastMatrix[1 - side], &current->m_position, &faceMoved);
            const phVec4 velocity = (moved - faceMoved) * g_cm_frameRate;
            int edge = -1;
            if (phMeshCut_FindFaceEdge(current, &velocity, faceMatrix, &inverse, &direction, &normal, &middle,
                                       &pair->depth, &edge, &pair->flag, side == 0 ? 1 : 0)) {
                cut->m_flags2 |= PH_CUT_HAS_IMPACT;
                if (pair->remaining > 0 && (which == 0 || edge != firstEdge)) {
                    const phVec4 fromB = side == 0 ? normal : g_phZeroVector - normal;
                    const phVec4 half = fromB * (pair->depth * 0.5f);
                    const phVec4 onA = middle - half;
                    const phVec4 onB = half + middle;
                    phImpact_Set(pair->next, 0, side == 0 ? cut->m_edge : edge, side == 0 ? edge : cut->m_edge,
                                 pair->depth, &onA, &onB, &fromB, 0);
                    pair->next++;
                    pair->remaining--;
                }
            }
            if (which == 0) {
                firstEdge = edge;
            }
            if (pair->flag != 0) {
                cut->m_flags &= keep;
                if (withNext) {
                    cut[1].m_flags &= keep;
                }
            } else {
                phMeshCuts_ClearPending(cut, nullptr, withNext ? 1 : 0, 0, pair->depth);
            }
        }
    }
}

/** Makes the impacts of the vertices that are still pending. */
static void AddPendingImpacts(MeshPair* pair, int side) {
    phMeshCut* cuts = CutsOf(side);
    const uint8_t mask = PH_CUT_VERTEX_PENDING | PH_CUT_INNER_EDGE | PH_CUT_NO_EDGE_IMPACT;
    for (int i = 0; i < pair->count[side]; i++) {
        if ((cuts[i].m_flags & mask) == PH_CUT_VERTEX_PENDING && (cuts[i].m_flags2 & PH_CUT_HAS_IMPACT) == 0 &&
            pair->remaining > 0) {
            phMeshCut_AddPendingImpact(&cuts[i], &pair->next, &pair->remaining, side == 0 ? 1 : 0);
        }
    }
}

/**
 * @ 0x822B7448 | size: 0x1A88
 *
 * Makes the impacts of two meshes from the tables of cuts, which are in world
 * space: first those of vertices, then those of pairs of edges. Without any,
 * the mesh with fewer cut edges is tested against the edges of the polygons.
 * Returns whether there are impacts.
 */
bool phMeshes_MakeImpacts(phBoundPolyhedron* bound, const phVec4* separation, const phMat44* matrixA, const phMat44* lastMatrixA,
                          const phMat44* matrixB, const phMat44* lastMatrixB, int countA, int countB,
                          phImpactListLayout* impacts) {
    const int first = impacts->m_firstOfPair;
    const int free = kMaxImpacts - first;
    MeshPair pair = {bound,
                     {matrixA, matrixB},
                     {lastMatrixA, lastMatrixB},
                     {countA, countB},
                     impacts,
                     &impacts->m_impacts[first],
                     free,
                     g_cm_frameTime * 1.5f,
                     0.0f,
                     0};
    phMeshCuts_Pair(g_phMeshCutsA, countA);
    phMeshCuts_Pair(g_phMeshCutsB, countB);
    const int edgesOfA = AddVertexImpacts(&pair, 0);
    const int edgesOfB = AddVertexImpacts(&pair, 1);
    ShareResults(g_phMeshCutsA, countA);
    ShareResults(g_phMeshCutsB, countB);

    if (edgesOfA != 0 && edgesOfB != 0) {
        CrossAllEdges(&pair, *separation);
        AddCrossingImpacts(&pair);
        if (pair.remaining == free) {
            AddFaceEdgeImpacts(&pair, edgesOfA <= edgesOfB ? 1 : 0);
        }
    } else if (edgesOfA != 0) {
        AddFaceEdgeImpacts(&pair, 0);
    } else if (edgesOfB != 0) {
        AddFaceEdgeImpacts(&pair, 1);
    }
    AddPendingImpacts(&pair, 0);
    AddPendingImpacts(&pair, 1);
    impacts->m_count = kMaxImpacts - pair.remaining;
    return impacts->m_count > impacts->m_firstOfPair;
}
