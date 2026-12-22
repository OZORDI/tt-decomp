/**
 * ph_mesh_cuts.cpp — the cuts between the edges and polygons of two meshes.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_mesh_cuts.hpp"
#include "ph_segment_tests.hpp"
#include "rage/animation/anim_math.hpp"

#include <cfloat>
#include <cstring>

phMeshCut g_phMeshCutsA[kMaxMeshCuts];
phMeshCut g_phMeshCutsB[kMaxMeshCuts];

/** A vertex inside the step: from its place at the start to the one at the end. */
struct VertexPath {
    uint16_t m_vertex;   // +0x00
    uint16_t m_polygon;  // +0x02  first polygon on the path, 0xFFFF for none
    float    m_t;        // +0x04
    float    m_depth;    // +0x08
    uint8_t  m_unk0C[4];
    phVec4   m_start;    // +0x10
};
static_assert(sizeof(VertexPath) == 0x20, "VertexPath");

/** An edge with the first and the last polygon that it goes through. A depth is negative if the start is inside. */
struct EdgeCuts {
    int32_t  m_edge;          // +0x00  polygon * 4 + side
    uint16_t m_firstPolygon;  // +0x04
    uint16_t m_lastPolygon;   // +0x06
    float    m_firstT;        // +0x08
    float    m_lastT;         // +0x0C
    float    m_firstDepth;    // +0x10
    float    m_lastDepth;     // +0x14
};
static_assert(sizeof(EdgeCuts) == 0x18, "EdgeCuts");

const float kMinPathStart = 0.015f;  // a path has to start this far in front of a polygon   @ 0x825C807C

/** The sign bit, so also true for -0. */
static inline bool IsNegative(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return (bits >> 31) != 0;
}

static inline int NextSide(const phPolygonLayout& polygon, int side) {
    return side >= phPolygonLayout_VertexCount(polygon) - 1 ? 0 : side + 1;
}

static inline phVec4 NormalAt(const phPolygonLayout* polygons, int index) {
    return phPolygonLayout_Normal(polygons[index]);
}

static inline const phVec4* CornersOf(const phBoundGeometryLayout* bound) {
    return phGuestPtr<const phVec4>(bound->m_pVertices);
}

// ── Candidates ──────────────────────────────────────────────────────────────

/** @ 0x822B0690 | size: 0xC0. Moves `point` further away from `from`: by 0.015, or to twice the distance. */
static void PushAway(phVec4* point, const phVec4* from) {
    phVec4 offset = *point - *from;
    *point = offset;
    const float lengthSq = phDot3(offset, offset);
    if (lengthSq > 0.015f * 0.015f) {
        offset = offset * (1.0f / sqrtf(lengthSq) * 0.015f + 1.0f);
    } else {
        offset = offset * 2.0f;
    }
    *point = offset + *from;
}

/**
 * @ 0x822B0750 | size: 0xC8
 *
 * How far the mesh reaches along `direction`, over its current and its last
 * position. Also gives the direction in the space of the mesh.
 */
float phBoundGeometry_MaxExtent(const void* self, const phVec4* direction, const phMat44* matrix,
                                const phVec4* lastPosition, phVec4* outLocalDirection) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phVec4 local = phUnrotate(*matrix, *direction);
    *outLocalDirection = local;
    const phVec4* vertices = CornersOf(bound);
    float extent = -FLT_MAX;
    for (int i = static_cast<int>(bound->m_vertexCount) - 1; i >= 0; i--) {
        const float along = phDot3(vertices[i], local);
        extent = along - extent >= 0.0f ? along : extent;
    }
    const float position = phDot3(matrix->row[3], *direction);
    const float last = phDot3(*lastPosition, *direction);
    return (position - last >= 0.0f ? position : last) + extent;
}

/**
 * @ 0x822BA118 | size: 0x418
 *
 * Lists the vertices and edges that come within the radius of the other mesh.
 * `points` are the vertices in the space of that mesh. A vertex is skipped if
 * it lies below `limit` in both directions, and an edge if both ends do.
 */
static void ListCandidates(void* self, float radiusSq, VertexPath* paths, EdgeCuts* edges, const phMat44* lastMatrix,
                           float limit, const phVec4* direction, const phVec4* lastDirection, uint8_t* isSkipped,
                           const phVec4* points, int32_t* outPathCount, int32_t* outEdgeCount) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phVec4* vertices = CornersOf(bound);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    for (int i = static_cast<int>(bound->m_vertexCount) - 1; i >= 0; i--) {
        isSkipped[i] = phDot3(*direction, vertices[i]) < limit && phDot3(*lastDirection, vertices[i]) < limit;
    }

    *outPathCount = 0;
    if (paths != nullptr) {
        for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
            if (isSkipped[i] != 0) {
                continue;
            }
            VertexPath* path = &paths[*outPathCount];
            path->m_start = phTransformPoint(*lastMatrix, vertices[i]);
            if (phSegment_ComesNearOrigin(radiusSq, &path->m_start, &points[i])) {
                path->m_t = 2.0f;
                path->m_vertex = static_cast<uint16_t>(i);
                path->m_polygon = 0xFFFF;
                ++*outPathCount;
            }
        }
    }

    *outEdgeCount = 0;
    for (int i = static_cast<int>(bound->m_polygonCount) - 1; i >= 0; i--) {
        const phPolygonLayout& polygon = polygons[i];
        for (int side = phPolygonLayout_VertexCount(polygon) - 1; side >= 0; side--) {
            if (i > polygon.m_neighbour[side]) {
                continue;  // the neighbour lists this edge
            }
            const int vertexA = polygon.m_vertex[side];
            const int vertexB = polygon.m_vertex[NextSide(polygon, side)];
            if (isSkipped[vertexA] != 0 && isSkipped[vertexB] != 0) {
                continue;
            }
            if (phSegment_ComesNearOrigin(radiusSq, &points[vertexA], &points[vertexB])) {
                EdgeCuts* edge = &edges[(*outEdgeCount)++];
                edge->m_edge = i * 4 + side;
                edge->m_firstT = 2.0f;
                edge->m_lastT = -1.0f;
                edge->m_firstPolygon = 0xFFFF;
                edge->m_lastPolygon = 0xFFFF;
                // An end that was skipped is needed after all: 1 becomes 2.
                isSkipped[vertexA] = static_cast<uint8_t>(isSkipped[vertexA] << (isSkipped[vertexA] & 1));
                isSkipped[vertexB] = static_cast<uint8_t>(isSkipped[vertexB] << (isSkipped[vertexB] & 1));
            }

            // The path of a vertex is left out if it runs along one of its edges, away from the other end.
            if (paths == nullptr) {
                continue;
            }
            for (int k = 0; k < *outPathCount; k++) {
                const VertexPath& path = paths[k];
                if (path.m_vertex != vertexA && path.m_vertex != vertexB) {
                    continue;
                }
                const phVec4 along = points[vertexA] - points[vertexB];
                const phVec4 travel = points[path.m_vertex] - path.m_start;
                const float cosine = phDot3(along, travel);
                if (!(cosine * cosine > phDot3(travel, travel) * phDot3(along, along) * 0.70710677f)) {
                    continue;
                }
                if ((cosine > 0.0f && path.m_vertex == vertexB) || (cosine < 0.0f && path.m_vertex == vertexA)) {
                    const int last = --*outPathCount;
                    for (int m = k; m < last; m++) {
                        paths[m].m_vertex = paths[m + 1].m_vertex;
                        paths[m].m_polygon = paths[m + 1].m_polygon;
                        paths[m].m_t = paths[m + 1].m_t;
                        paths[m].m_depth = paths[m + 1].m_depth;
                        paths[m].m_start = paths[m + 1].m_start;
                    }
                }
            }
        }
    }
}

// ── Cuts of one mesh ────────────────────────────────────────────────────────

static inline void SetFace(phMeshCut* cut, const phBoundGeometryLayout* other, int face) {
    const phPolygonLayout* polygon = phGuestPtr<const phPolygonLayout>(other->m_pPolygons) + face;
    cut->m_face = static_cast<uint16_t>(face);
    cut->m_pFace = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(polygon));
    cut->m_faceNormal = phPolygonLayout_Normal(*polygon);
}

static inline void SetEdgeCut(phMeshCut* cut, void* self, void* other, int edge, int face, float t, float depth,
                              const phVec4* points, const phMat44* matrix) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    const phPolygonLayout& polygon = polygons[edge >> 2];
    const int side = edge & 3;
    cut->m_t = t;
    if (depth <= 0.0f) {
        cut->m_depth = -depth;
        cut->m_endIsInside = 0;
    } else {
        cut->m_depth = depth;
        cut->m_endIsInside = 1;
    }
    const int startVertex = polygon.m_vertex[side];
    const int endVertex = polygon.m_vertex[NextSide(polygon, side)];
    cut->m_start = points[startVertex];
    cut->m_end = points[endVertex];
    cut->m_pOther = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(other));
    cut->m_position = (cut->m_end - cut->m_start) * cut->m_t + cut->m_start;
    SetFace(cut, phLayout<phBoundGeometryLayout>(other), face);
    cut->m_edge = edge;
    cut->m_pBound = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self));
    cut->m_flags &= 0x3F;
    cut->m_startVertex = startVertex;
    cut->m_endVertex = endVertex;
    const int neighbour = polygon.m_neighbour[side];
    cut->m_edgeNormal = neighbour != 0xFFFF ? NormalAt(polygons, neighbour) + phPolygonLayout_Normal(polygon)
                                            : phPolygonLayout_Normal(polygon);
    cut->m_matrix = *matrix;
}

/**
 * Slot 39 @ 0x822BA530 | size: 0xAE8
 *
 * Finds where the edges of this mesh go through the polygons of the other one,
 * and with `withPaths` also where the vertices came through them during the
 * step. An edge gives at most two cuts: the first and the last polygon.
 * Positions and face normals are in the space of the other mesh.
 */
void phBoundGeometry_FindCuts(void* self, void* other, const phMat44* matrix, const phMat44* lastMatrix,
                              const phMat44* otherMatrix, const phMat44* otherLastMatrix, phMeshCut* cuts,
                              int32_t* outCount, float limit, const phVec4* direction, const phVec4* lastDirection,
                              uint8_t withPaths) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phBoundGeometryLayout* otherBound = phLayout<phBoundGeometryLayout>(other);
    const int vertexCount = static_cast<int>(bound->m_vertexCount);
    const uint32_t roundedCount = (bound->m_vertexCount + 3) & ~3u;
    uint8_t* isSkipped = static_cast<uint8_t*>(__builtin_alloca(bound->m_vertexCount));
    phVec4* points = static_cast<phVec4*>(__builtin_alloca(roundedCount * sizeof(phVec4)));
    float* heights = static_cast<float*>(__builtin_alloca(roundedCount * sizeof(float)));
    EdgeCuts* edges = static_cast<EdgeCuts*>(__builtin_alloca(bound->m_polygonCount * 4 * sizeof(EdgeCuts)));

    phMat44 toOther;
    phMat44 relative;
    phMat44 lastRelative;
    Matrix_InvertOrthonormal(&toOther.row[0].x, &otherMatrix->row[0].x);
    Matrix_Multiply(&relative, const_cast<phMat44*>(matrix), &toOther);
    VertexPath* paths = nullptr;
    if (withPaths) {
        paths = static_cast<VertexPath*>(__builtin_alloca(bound->m_vertexCount * sizeof(VertexPath)));
        Matrix_InvertOrthonormal(&toOther.row[0].x, &otherLastMatrix->row[0].x);
        Matrix_Multiply(&lastRelative, const_cast<phMat44*>(lastMatrix), &toOther);
    }
    phMat44_TransformPoints(&relative, CornersOf(bound), points, static_cast<int>(roundedCount));
    int32_t pathCount;
    int32_t edgeCount;
    ListCandidates(self, otherBound->m_radiusAboutOrigin * otherBound->m_radiusAboutOrigin, paths, edges,
                   &lastRelative, limit, direction, lastDirection, isSkipped, points, &pathCount, &edgeCount);

    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    const phVec4* otherVertices = CornersOf(otherBound);
    for (int face = static_cast<int>(otherBound->m_polygonCount) - 1; face >= 0; face--) {
        const phPolygonLayout* polygon = phGuestPtr<const phPolygonLayout>(otherBound->m_pPolygons) + face;
        const phVec4 normal = phPolygonLayout_Normal(*polygon);
        const phVec4 corner = otherVertices[polygon->m_vertex[0]];
        for (int i = vertexCount - 1; i >= 0; i--) {
            if (isSkipped[i] != 1) {
                heights[i] = phDot3(points[i] - corner, normal);
            }
        }

        for (int i = pathCount - 1; i >= 0; i--) {
            VertexPath& path = paths[i];
            const float endHeight = heights[path.m_vertex];
            if (!(endHeight < 0.0f)) {
                continue;
            }
            float startHeight = phDot3(path.m_start - corner, normal);
            bool isInFront = startHeight > 0.0f;
            if (!isInFront && !(startHeight <= -kMinPathStart)) {
                PushAway(&path.m_start, &points[path.m_vertex]);
                startHeight = phDot3(path.m_start - corner, normal);
                isInFront = startHeight > 0.0f;
            }
            const float drop = startHeight - endHeight;
            if (!isInFront || drop == 0.0f) {
                continue;
            }
            const float t = startHeight / drop;
            if (t < path.m_t &&
                phPolygonLayout_LineEnters(polygon, otherVertices, &path.m_start, &points[path.m_vertex])) {
                path.m_t = t;
                path.m_depth = -endHeight;
                path.m_polygon = static_cast<uint16_t>(face);
            }
        }

        for (int i = edgeCount - 1; i >= 0; i--) {
            EdgeCuts& edge = edges[i];
            const phPolygonLayout& edgePolygon = polygons[edge.m_edge >> 2];
            const int side = edge.m_edge & 3;
            const int startVertex = edgePolygon.m_vertex[side];
            const int endVertex = edgePolygon.m_vertex[NextSide(edgePolygon, side)];
            const float startHeight = heights[startVertex];
            const float endHeight = heights[endVertex];
            if (IsNegative(startHeight) == IsNegative(endHeight)) {
                continue;
            }
            const float drop = startHeight - endHeight;
            if (drop == 0.0f) {
                continue;
            }
            const float t = startHeight / drop;
            if (!(t > edge.m_lastT) && !(t < edge.m_firstT)) {
                continue;
            }
            if (!phPolygonLayout_LineCrosses(polygon, otherVertices, &points[startVertex], &points[endVertex])) {
                continue;
            }
            const float depth = startHeight >= 0.0f ? -endHeight : startHeight;
            if (t < edge.m_firstT || (t == edge.m_firstT && startHeight > 0.0f)) {
                edge.m_firstT = t;
                edge.m_firstPolygon = static_cast<uint16_t>(face);
                edge.m_firstDepth = depth;
            }
            if (t > edge.m_lastT || (t == edge.m_lastT && startHeight < 0.0f)) {
                edge.m_lastT = t;
                edge.m_lastPolygon = static_cast<uint16_t>(face);
                edge.m_lastDepth = depth;
            }
        }
    }

    int count = 0;
    for (int i = 0; i < pathCount && (paths[i].m_polygon == 0xFFFF || count < kMaxMeshCuts); i++) {
        const VertexPath& path = paths[i];
        if (path.m_polygon == 0xFFFF) {
            continue;
        }
        phMeshCut* cut = &cuts[count++];
        cut->m_t = path.m_t;
        cut->m_depth = path.m_depth;
        cut->m_endIsInside = 1;
        cut->m_start = path.m_start;
        cut->m_end = points[path.m_vertex];
        cut->m_pOther = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(other));
        cut->m_position = (cut->m_end - cut->m_start) * path.m_t + cut->m_start;
        SetFace(cut, otherBound, path.m_polygon);
        cut->m_edge = path.m_vertex;
        cut->m_pBound = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self));
        cut->m_startVertex = -1;
        cut->m_endVertex = path.m_vertex;
        cut->m_flags = static_cast<uint8_t>((cut->m_flags & 0x3F) | PH_CUT_VERTEX_PATH);
    }
    for (int i = 0; i < edgeCount; i++) {
        const EdgeCuts& edge = edges[i];
        if (edge.m_firstPolygon != 0xFFFF) {
            if (count >= kMaxMeshCuts) {
                break;
            }
            SetEdgeCut(&cuts[count++], self, other, edge.m_edge, edge.m_firstPolygon, edge.m_firstT, edge.m_firstDepth,
                       points, matrix);
        }
        if (edge.m_lastPolygon != 0xFFFF && edge.m_lastPolygon != edge.m_firstPolygon) {
            if (count >= kMaxMeshCuts) {
                break;
            }
            SetEdgeCut(&cuts[count++], self, other, edge.m_edge, edge.m_lastPolygon, edge.m_lastT, edge.m_lastDepth,
                       points, matrix);
        }
    }
    *outCount = count;
}

/** @ 0x822B2A50 | size: 0x250. Fills both tables of cuts. Returns false if there are none. */
bool phMeshes_FindCuts(void* self, phImpactListLayout* impacts, const phVec4* separation, int32_t* outCountA,
                       int32_t* outCountB) {
    void* other = phGuestPtr<void>(impacts->m_pBound[1]);
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phMat44* lastA = &impacts->m_lastMatrix[0];
    const phMat44* lastB = &impacts->m_lastMatrix[1];
    const phVec4 opposite = -*separation;

    phVec4 directionA;
    phVec4 directionB;
    const float extentA = phBoundGeometry_MaxExtent(self, separation, matrixA, &lastA->row[3], &directionA);
    const float startB = -phBoundGeometry_MaxExtent(other, &opposite, matrixB, &lastB->row[3], &directionB);
    if (extentA < startB) {
        return false;
    }
    const float positionA = phDot3(matrixA->row[3], *separation);
    const float lastPositionA = phDot3(lastA->row[3], *separation);
    const float positionB = phDot3(matrixB->row[3], *separation);
    const float lastPositionB = phDot3(lastB->row[3], *separation);
    const phVec4 lastDirectionA = phUnrotate(*lastA, lastB->row[3] - lastA->row[3]);
    const phVec4 lastDirectionB = phUnrotate(*lastB, lastA->row[3] - lastB->row[3]);
    const uint8_t withPaths = impacts->m_unk08[0];

    phGuestVCall<39>(self, other, matrixA, lastA, matrixB, lastB, &g_phMeshCutsA[0], outCountA,
                     startB - (positionA - lastPositionA >= 0.0f ? positionA : lastPositionA),
                     static_cast<const phVec4*>(&directionA), static_cast<const phVec4*>(&lastDirectionA), withPaths);
    phGuestVCall<39>(other, self, matrixB, lastB, matrixA, lastA, &g_phMeshCutsB[0], outCountB,
                     (positionB - lastPositionB >= 0.0f ? lastPositionB : positionB) - extentA,
                     static_cast<const phVec4*>(&directionB), static_cast<const phVec4*>(&lastDirectionB), withPaths);
    return *outCountA + *outCountB > 0;
}

// ── Edges between two vertices that are inside ──────────────────────────────

/**
 * @ 0x822B3790 | size: 0x438
 *
 * Looks at the edge that joins `vertex` in this polygon, other than the edge of
 * cut `index`. If a cut shows that its other end is inside too, the edge is
 * added behind the cuts, unless it is there already. The neighbour for the edge
 * normal is that of the side after the vertex, whichever edge it is.
 */
static bool AddInnerEdge(void* self, int vertex, phMeshCut* cuts, int count, int added, int index,
                         const phMat44* matrix, int polygonIndex, const phPolygonLayout* polygon) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    const int last = phPolygonLayout_VertexCount(*polygon) - 1;
    int previous = -1;
    int side = -1;
    int next = -1;
    if (vertex == polygon->m_vertex[0]) {
        previous = last;
        side = 0;
        next = 1;
    } else if (vertex == polygon->m_vertex[1]) {
        previous = 0;
        side = 1;
        next = 2;
    } else if (vertex == polygon->m_vertex[2]) {
        previous = 1;
        side = 2;
        next = polygon->m_vertex[3] != 0 ? 3 : 0;
    } else if (polygon->m_vertex[3] != 0 && vertex == polygon->m_vertex[3]) {
        previous = 2;
        side = 3;
        next = 0;
    }

    const phMeshCut& source = cuts[index];
    int corner = previous;
    if (polygon->m_vertex[previous] == (source.m_endIsInside ? source.m_startVertex : source.m_endVertex)) {
        corner = next;
    }
    const int otherVertex = polygon->m_vertex[corner];

    int found = 0;
    for (; found < count; found++) {
        const phMeshCut& cut = cuts[found];
        if (found != index && (cut.m_flags & (PH_CUT_VERTEX_PATH | PH_CUT_FLAG_04)) == 0 &&
            (cut.m_endIsInside ? cut.m_endVertex : cut.m_startVertex) == otherVertex) {
            break;
        }
    }
    if (found >= count) {
        return false;
    }
    int slot = count;
    for (; slot < count + added; slot++) {
        const phMeshCut& cut = cuts[slot];
        if (phGuestPtr<void>(cut.m_pBound) == self && cut.m_endVertex == vertex && cut.m_startVertex == otherVertex) {
            break;
        }
    }
    if (slot != count + added) {
        return false;
    }

    phMeshCut* cut = &cuts[slot];
    cut->m_flags = static_cast<uint8_t>((cut->m_flags & 0x3F) | PH_CUT_INNER_EDGE);
    if (corner != previous) {
        corner = next > 0 ? next - 1 : last;
    }
    cut->m_endVertex = vertex;
    cut->m_startVertex = otherVertex;
    cut->m_edge = polygonIndex * 4 + corner;
    cut->m_t = 0.0f;
    cut->m_start = CornersOf(bound)[otherVertex];
    cut->m_end = CornersOf(bound)[vertex];
    cut->m_edgeNormal = phPolygonLayout_Normal(*polygon);
    const int neighbour = polygon->m_neighbour[side];
    if (neighbour != 0xFFFF) {
        cut->m_edgeNormal = phNormalize3(cut->m_edgeNormal + NormalAt(polygons, neighbour));
    }
    cut->m_matrix = *matrix;
    cut->m_pBound = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self));
    cut->m_pOther = cuts[found].m_pOther;
    cut->m_face = cuts[found].m_face;
    cut->m_pFace = cuts[found].m_pFace;
    cut->m_depth = source.m_depth;
    cut->m_faceNormal = *phGuestPtr<const phVec4>(cuts[found].m_pFace);
    cut->m_flags &= 0xE0;
    cut->m_unkDC = FLT_MAX;
    cut->m_flags2 &= 0x7F;
    cut->m_position = {0.0f, 0.0f, 0.0f, 0.0f};
    cut->m_unkE0 = -1;
    return true;
}

/** @ 0x822B3658 | size: 0x138. Returns the number of edges added after the first `count` cuts. */
int phMeshCuts_AddInnerEdges(void* self, phMeshCut* cuts, int count, const phMat44* matrix) {
    const phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    int added = 0;
    for (int i = 0; i < count && count + added < kMaxMeshCuts; i++) {
        const phMeshCut& cut = cuts[i];
        if ((cut.m_flags & PH_CUT_VERTEX_PATH) != 0) {
            continue;
        }
        const int vertex = cut.m_endIsInside ? cut.m_endVertex : cut.m_startVertex;
        const int polygon = cut.m_edge >> 2;
        const int side = cut.m_edge & 3;
        if (AddInnerEdge(self, vertex, cuts, count, added, i, matrix, polygon, &polygons[polygon])) {
            added++;
        }
        const int neighbour = polygons[polygon].m_neighbour[side];
        if (count + added < kMaxMeshCuts && neighbour != 0xFFFF &&
            AddInnerEdge(self, vertex, cuts, count, added, i, matrix, neighbour, &polygons[neighbour])) {
            added++;
        }
    }
    return added;
}

// ── World space ─────────────────────────────────────────────────────────────

/** As phTransformPoint and phRotate, but w is left alone. */
static inline void TransformInPlace(const phMat44& m, phVec4* v) {
    const phVec4 p = phTransformPoint(m, *v);
    v->x = p.x;
    v->y = p.y;
    v->z = p.z;
}

static inline void RotateInPlace(const phMat44& m, phVec4* v) {
    const phVec4 p = phRotate(m, *v);
    v->x = p.x;
    v->y = p.y;
    v->z = p.z;
}

/**
 * @ 0x822B66A8 | size: 0x348
 *
 * `matrix` is that of the space the cuts are in; an inner edge is in the space
 * of its own mesh, and only its face normal belongs to `otherMatrix`.
 */
void phMeshCuts_ToWorld(const phMat44* matrix, const phMat44* otherMatrix, phMeshCut* cuts, int count) {
    for (int i = 0; i < count; i++) {
        phMeshCut* cut = &cuts[i];
        TransformInPlace(*matrix, &cut->m_start);
        TransformInPlace(*matrix, &cut->m_end);
        if ((cut->m_flags & PH_CUT_INNER_EDGE) != 0) {
            RotateInPlace(*matrix, &cut->m_edgeNormal);
            RotateInPlace(*otherMatrix, &cut->m_faceNormal);
            cut->m_position = cut->m_faceNormal * cut->m_depth + cut->m_end;
        } else {
            RotateInPlace(*matrix, &cut->m_faceNormal);
            TransformInPlace(*matrix, &cut->m_position);
        }
    }
}

/**
 * @ 0x822B69F0 | size: 0x130
 *
 * Completes the tables of cuts, moves them to world space and makes the impacts.
 */
bool phMeshes_AddImpactsFromCuts(void* self, phImpactListLayout* impacts, const phVec4* separation, int32_t* countA,
                                 int32_t* countB) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const int addedA = phMeshCuts_AddInnerEdges(self, g_phMeshCutsA, *countA, matrixA);
    const int addedB =
        phMeshCuts_AddInnerEdges(phGuestPtr<void>(impacts->m_pBound[1]), g_phMeshCutsB, *countB, matrixB);
    phMeshCuts_ToWorld(matrixA, matrixB, g_phMeshCutsB, *countB);
    phMeshCuts_ToWorld(matrixB, matrixA, g_phMeshCutsA, *countA);
    if (addedA != 0) {
        phMeshCuts_ToWorld(matrixA, matrixB, &g_phMeshCutsA[*countA], addedA);
        *countA += addedA;
    }
    if (addedB != 0) {
        phMeshCuts_ToWorld(matrixB, matrixA, &g_phMeshCutsB[*countB], addedB);
        *countB += addedB;
    }
    return phMeshes_MakeImpacts(self, separation, matrixA, &impacts->m_lastMatrix[0], matrixB,
                                &impacts->m_lastMatrix[1], *countA, *countB, impacts);
}
