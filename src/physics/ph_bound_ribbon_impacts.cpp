/**
 * ph_bound_ribbon_impacts.cpp — impacts of rage::phBoundRibbon with spheres,
 * capsules and meshes (slots 28, 29 and 31).
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * For a mesh the edges are cut with the strip as in ph_mesh_cuts.cpp: first
 * the paths of the vertices, then the edges that go through the surface, then
 * the edges that are below it at both ends.
 */

#include "ph_bound_ribbon.hpp"

#include "ph_archetype_internal.hpp"
#include "ph_mesh_cuts.hpp"
#include "ph_segment_tests.hpp"
#include "ph_sphere_sweep.hpp"

#include <cmath>
#include <cstring>

namespace {

// State word of a vertex: segment in the low 10 bits, and
const uint32_t kNotOnStrip = 0xC00;     // both bits; 0x400 alone: the segment is known
const uint32_t kHasCut = 0x1000;        // an impact of the vertex exists
const uint32_t kIsInside = 0x2000;      // below the surface

const float kNormalTolerance = 0.003f;  // @ 0x82079F84
const float kMinSpeedShare = 0.707f;    // @ 0x8207A008
const uint32_t kReportFullList = 0x200;  // in g_phCollisionFlags

/** `offset` of a bound in world axes. The w lane gets the x of the result. */
phVec4 RotatedOffset(const phMat44& matrix, const phVec4& offset) {
    return phRotate(matrix, offset);
}

/** Both ends of a mesh edge with the strip at each of them. */
struct phRibbonEdge {
    phVec4 m_strip[2][2];   // end of the edge; point on the left and right curve
    float  m_along[2];      // place across the strip, 0..m_widthSq
    float  m_widthSq[2];
    int    m_side[2];       // phLine_SideOfEdge: beyond the left (0) or right (1) border, 2 between them
    int    m_deeper;        // end that is further below the surface

    float Across(int end) const { return m_along[end] / m_widthSq[end]; }
};

void Edge_FindSides(phRibbonEdge* edge, const phVec4& start, const phVec4& end, float startDepth, float endDepth) {
    edge->m_side[0] = phLine_SideOfEdge(&start, &edge->m_strip[0][0], &edge->m_strip[0][1], &edge->m_along[0],
                                        &edge->m_widthSq[0]);
    edge->m_side[1] = phLine_SideOfEdge(&end, &edge->m_strip[1][0], &edge->m_strip[1][1], &edge->m_along[1],
                                        &edge->m_widthSq[1]);
    edge->m_deeper = startDepth > endDepth ? 0 : 1;
}

/** Cut with the left (0) or right (1) border curve, taken as a straight line. */
bool Edge_CutBorder(const phRibbonEdge& edge, const void* self, const phVec4& start, const phVec4& end, int border,
                    float maxDepth, phMeshCut* cut, float startDepth) {
    return phBoundRibbon_CutBorder(self, &start, &end, &edge.m_strip[0][border], &edge.m_strip[1][border], maxDepth,
                                   cut, startDepth);
}

/** Where on the edge the given border is reached. */
float Edge_BorderT(const phRibbonEdge& edge, int border) {
    const float limit = border == 0 ? 0.0f : 1.0f;
    const float startAcross = edge.Across(0);
    return (limit - startAcross) / (edge.Across(1) - startAcross);
}

void Cut_SetSurface(phMeshCut* cut, const void* self, float t, float depth, float endDepth, const phVec4& position,
                    const phVec4& normal) {
    cut->m_t = t;
    cut->m_depth = depth;
    cut->m_endIsInside = endDepth > 0.0f;
    cut->m_position = position;
    cut->m_faceNormal = normal;
    cut->m_feature = PH_POLYGON_FACE;
    cut->m_unk46 = -1;
    cut->m_unk3C = -1;
    cut->m_face = 0;
    cut->m_materialId = phLayout<phBoundRibbonLayout>(self)->m_materialId;
}

/** Sum of the normals on both sides of a mesh edge. False if the normal of the cut is not between them. */
bool Cut_SetEdgeNormal(phMeshCut* cut, const phPolygonLayout* polygons, const phPolygonLayout* polygon, int neighbour,
                       const phMat44* matrix) {
    cut->m_edgeNormal = phPolygonLayout_Normal(*polygon);
    if (neighbour == 0xFFFF) {
        return !(phDot3(cut->m_faceNormal, cut->m_edgeNormal) > 0.0f);
    }
    const phVec4 otherNormal = phPolygonLayout_Normal(polygons[neighbour]);
    const phVec4 normal = phPolygonLayout_Normal(*polygon);
    if (!phEdge_IsNormalBetween(&cut->m_faceNormal, &normal, &otherNormal, matrix, 1, kNormalTolerance)) {
        return false;
    }
    cut->m_edgeNormal = cut->m_edgeNormal + otherNormal;
    return true;
}

void Cut_SetEdge(phMeshCut* cut, void* self, void* mesh, int edge, int startVertex, int endVertex,
                 const phVec4* points, const phMat44* matrix, uint8_t flags) {
    cut->m_start = points[startVertex];
    cut->m_end = points[endVertex];
    cut->m_pOther = phGuestAddress(self);
    cut->m_pBound = phGuestAddress(mesh);
    cut->m_pFace = 0;
    cut->m_face = 0;
    cut->m_edge = edge;
    cut->m_startVertex = startVertex;
    cut->m_endVertex = endVertex;
    cut->m_flags = static_cast<uint8_t>((cut->m_flags & 0x3F) | flags);
    cut->m_matrix = *matrix;
}

}  // namespace

// ── Spheres and capsules ────────────────────────────────────────────────────

/** Slot 28 @ 0x822A09E0 | size: 0x210. The strip is object A. Its present matrix is used for the last position too. */
bool phBoundRibbon_FindImpactsToSphere(void* self, phImpactListLayout* list) {
    const phMat44& matrixA = *phGuestPtr<const phMat44>(list->m_pMatrix[0]);
    const phMat44& matrixB = *phGuestPtr<const phMat44>(list->m_pMatrix[1]);
    const phMat44& lastMatrixB = list->m_lastMatrix[1];
    const phBoundLayout* sphere = phGuestPtr<const phBoundLayout>(list->m_pBound[1]);

    phVec4 centre = matrixB.row[3] - matrixA.row[3];
    phVec4 lastCentre = lastMatrixB.row[3] - matrixA.row[3];
    if (sphere->m_hasCentroidOffset != 0) {
        centre = centre + RotatedOffset(matrixB, sphere->m_centroidOffset);
        lastCentre = lastCentre + RotatedOffset(lastMatrixB, sphere->m_centroidOffset);
    }
    centre = phUnrotate(matrixA, centre);
    lastCentre = phUnrotate(matrixA, lastCentre);

    phVec4 onStrip;
    phVec4 onSphere;
    phVec4 normal;
    float depth;
    int32_t segment;
    if (!phBoundRibbon_FindSphereContact(self, &lastCentre, &centre, sphere->m_radiusAboutCentroid, &onStrip,
                                         &onSphere, &depth, &normal, &segment)) {
        return false;
    }
    phImpactList_AddCulled(list, 0, PH_CULL_ALL, &onStrip, &onSphere, &normal, depth, PH_IMPACT_FACE_ON_A, segment, 0,
                           1, &g_phZeroVector, &g_phZeroVector);
    return true;
}

/**
 * Slot 29 @ 0x822A0BF0 | size: 0x320
 *
 * Tests the spheres at both ends of the capsule. The last positions of the
 * ends are taken with the present direction of the capsule. True if the list
 * has any impact, also one from an earlier pair.
 */
bool phBoundRibbon_FindImpactsToCapsule(void* self, phImpactListLayout* list) {
    const phMat44& matrixA = *phGuestPtr<const phMat44>(list->m_pMatrix[0]);
    const phMat44& matrixB = *phGuestPtr<const phMat44>(list->m_pMatrix[1]);
    const phMat44& lastMatrixB = list->m_lastMatrix[1];
    const phBoundCapsuleLayout* capsule = phGuestPtr<const phBoundCapsuleLayout>(list->m_pBound[1]);

    phVec4 centre = matrixB.row[3] - matrixA.row[3];
    phVec4 lastCentre = lastMatrixB.row[3] - matrixA.row[3];
    if (capsule->m_hasCentroidOffset != 0) {
        centre = centre + RotatedOffset(matrixB, capsule->m_centroidOffset);
        lastCentre = lastCentre + RotatedOffset(lastMatrixB, capsule->m_centroidOffset);
    }
    const phVec4 toEnd = matrixB.row[1] * (capsule->m_length.x * 0.5f);
    const phVec4 ends[2] = {phUnrotate(matrixA, centre - toEnd), phUnrotate(matrixA, centre + toEnd)};
    const phVec4 lastEnds[2] = {phUnrotate(matrixA, lastCentre - toEnd), phUnrotate(matrixA, lastCentre + toEnd)};

    for (int end = 0; end < 2; end++) {
        phVec4 onStrip;
        phVec4 onSphere;
        phVec4 normal;
        float depth;
        int32_t segment;
        if (phBoundRibbon_FindSphereContact(self, &lastEnds[end], &ends[end], capsule->m_radius.x, &onStrip, &onSphere,
                                            &depth, &normal, &segment)) {
            phImpactList_AddCulled(list, 0, PH_CULL_ALL, &onStrip, &onSphere, &normal, depth, PH_IMPACT_FACE_ON_A,
                                   segment, end, 1, &g_phZeroVector, &g_phZeroVector);
        }
    }
    return list->m_count > 0;
}

// ── Mesh edges ──────────────────────────────────────────────────────────────

/**
 * @ 0x8229F1D0 | size: 0x190
 *
 * A mesh edge against a border of the strip. The normal is square to both and
 * points from the mesh edge to the border.
 */
bool phBoundRibbon_CutBorder(const void* /* unused */, const phVec4* start, const phVec4* end,
                             const phVec4* borderStart, const phVec4* borderEnd, float maxDepth, phMeshCut* cut,
                             float startDepth) {
    const phVec4 border = *borderEnd - *borderStart;
    const phVec4 edge = *end - *start;
    phVec4 normal = phNormalize3(phCross3(border, edge));
    float depth = phDot3(*borderStart - *start, normal);
    if (depth < 0.0f) {
        depth = -depth;
        normal = -normal;
    }
    if (depth >= maxDepth) {
        return false;
    }

    const phVec4 across = phCross3(normal, border);
    const float endSide = phDot3(*end - *borderStart, across);
    const float startSide = phDot3(*start - *borderStart, across);
    if (endSide * startSide > 0.0f) {
        return false;
    }
    const float t = -startSide / (endSide - startSide);
    cut->m_position = edge * t + *start;
    cut->m_t = t;
    cut->m_depth = depth;
    cut->m_face = 0;
    cut->m_endIsInside = startDepth < 0.0f;
    cut->m_materialId = 0;
    cut->m_faceNormal = normal;
    cut->m_unk46 = -1;
    cut->m_unk3C = -1;
    cut->m_feature = PH_POLYGON_EDGE;
    return true;
}

/**
 * @ 0x8229F360 | size: 0x530
 *
 * An edge from one side of the surface to the other. The cut is put at the
 * end that is deeper below the surface, or where the edge leaves the strip.
 * With `withBorders` a contact with a border is preferred. Returns the number
 * of cuts, 0 or 1. Fills normals, depths and tangents of both vertices.
 */
int phBoundRibbon_CutEdge(const void* self, int startVertex, int endVertex, const phVec4* points, phVec4* normals,
                          float* depths, phVec4* tangents, uint32_t* states, phMeshCut* cut, uint8_t withBorders) {
    if ((states[startVertex] & kNotOnStrip) == kNotOnStrip || (states[endVertex] & kNotOnStrip) == kNotOnStrip) {
        return 0;
    }
    const phVec4& start = points[startVertex];
    const phVec4& end = points[endVertex];
    int32_t startSegment;
    int32_t endSegment;
    if (!phBoundRibbon_FindVertexSegment(self, startVertex, points, states, &startSegment) ||
        !phBoundRibbon_FindVertexSegment(self, endVertex, points, states, &endSegment) ||
        !phBoundRibbon_MayTouchSlabs(self, &start, &end, startSegment, endSegment, 0)) {
        return 0;
    }

    // The original could skip these if the vertex was done already, but nothing sets the flag (0x800) for that.
    phRibbonEdge edge;
    phBoundRibbon_DepthAt(self, phBoundRibbon_FindCurveT(self, &start, startSegment), &start, &tangents[startVertex],
                          &normals[startVertex], &depths[startVertex], edge.m_strip[0]);
    phBoundRibbon_DepthAt(self, phBoundRibbon_FindCurveT(self, &end, endSegment), &end, &tangents[endVertex],
                          &normals[endVertex], &depths[endVertex], edge.m_strip[1]);
    const float startDepth = depths[startVertex];
    const float endDepth = depths[endVertex];
    if (!(endDepth * startDepth <= 0.0f)) {
        return 0;
    }

    Edge_FindSides(&edge, start, end, startDepth, endDepth);
    const int deeper = edge.m_deeper;
    const int deeperVertex = deeper == 0 ? startVertex : endVertex;
    const int deeperSide = edge.m_side[deeper];
    const int otherSide = edge.m_side[1 - deeper];
    float t = static_cast<float>(deeper);
    float depth = depths[deeperVertex];
    phVec4 position = points[deeperVertex];
    phVec4 normal = normals[deeperVertex];

    if (edge.m_side[0] == 2 && edge.m_side[1] == 2) {
        const int border = edge.Across(deeper) < edge.Across(1 - deeper) ? 0 : 1;
        if (withBorders != 0 && Edge_CutBorder(edge, self, start, end, border, depth, cut, startDepth)) {
            return 1;
        }
    } else if (otherSide == deeperSide) {
        return 0;
    } else if (deeperSide != 2) {
        // The deeper end is beyond a border: use the point over that border, if it is below the surface
        t = Edge_BorderT(edge, deeperSide);
        depth = (1.0f - t) * startDepth + endDepth * t;
        if (depth <= 0.0f) {
            return 0;
        }
        if (withBorders != 0 && Edge_CutBorder(edge, self, start, end, deeperSide, depth, cut, startDepth)) {
            return 1;
        }
        normal = phNormalize3((normals[endVertex] - normals[startVertex]) * t + normals[startVertex]);
        position = (end - start) * t + start;
    } else {
        const float borderT = Edge_BorderT(edge, otherSide);
        if ((1.0f - borderT) * startDepth + endDepth * borderT >= 0.0f) {
            return 0;
        }
        // Tests the border on the other side of the strip, unlike the case above
        const int border = otherSide == 0 ? 1 : 0;
        if (withBorders != 0 && Edge_CutBorder(edge, self, start, end, border, depth, cut, startDepth)) {
            return 1;
        }
    }
    Cut_SetSurface(cut, self, t, depth, endDepth, position, normal);
    return 1;
}

/** @ 0x8229F890 | size: 0x4C0. As phBoundRibbon_CutEdge for an edge that is below the surface at both ends. */
int phBoundRibbon_CutInnerEdge(const void* self, int startVertex, int endVertex, const phVec4* points,
                               phVec4* normals, float* depths, phVec4* tangents, uint32_t* states, phMeshCut* cut) {
    if ((states[startVertex] & kNotOnStrip) == kNotOnStrip || (states[endVertex] & kNotOnStrip) == kNotOnStrip) {
        return 0;
    }
    const phVec4& start = points[startVertex];
    const phVec4& end = points[endVertex];
    int32_t startSegment;
    int32_t endSegment;
    if (!phBoundRibbon_FindVertexSegment(self, startVertex, points, states, &startSegment) ||
        !phBoundRibbon_FindVertexSegment(self, endVertex, points, states, &endSegment) ||
        !phBoundRibbon_MayTouchSlabs(self, &start, &end, startSegment, endSegment, 1)) {
        return 0;
    }

    phRibbonEdge edge;
    phBoundRibbon_DepthAt(self, phBoundRibbon_FindCurveT(self, &start, startSegment), &start, &tangents[startVertex],
                          &normals[startVertex], &depths[startVertex], edge.m_strip[0]);
    if (depths[startVertex] < 0.0f) {
        return 0;
    }
    phBoundRibbon_DepthAt(self, phBoundRibbon_FindCurveT(self, &end, endSegment), &end, &tangents[endVertex],
                          &normals[endVertex], &depths[endVertex], edge.m_strip[1]);
    if (!(depths[endVertex] >= 0.0f)) {
        return 0;
    }
    const float startDepth = depths[startVertex];
    const float endDepth = depths[endVertex];

    Edge_FindSides(&edge, start, end, startDepth, endDepth);
    const int deeper = edge.m_deeper;
    const int deeperVertex = deeper == 0 ? startVertex : endVertex;
    const int deeperSide = edge.m_side[deeper];
    const int otherSide = edge.m_side[1 - deeper];
    float t = static_cast<float>(deeper);
    float depth = depths[deeperVertex];
    phVec4 position = points[deeperVertex];
    phVec4 normal = normals[deeperVertex];
    int border;

    if (edge.m_side[0] == 2 && edge.m_side[1] == 2) {
        border = edge.Across(deeper) < edge.Across(1 - deeper) ? 0 : 1;
    } else if (otherSide == deeperSide) {
        return 0;
    } else if (deeperSide != 2) {
        border = deeperSide;
        t = Edge_BorderT(edge, deeperSide);
        depth = (1.0f - t) * startDepth + endDepth * t;
        // The original mixes up two arrays here: it goes from the start point to the end normal
        position = (normals[endVertex] - start) * t + start;
        normal = phNormalize3((normals[endVertex] - normals[startVertex]) * t + normals[startVertex]);
    } else {
        border = otherSide == 0 ? 1 : 0;
    }
    if (Edge_CutBorder(edge, self, start, end, border, depth, cut, startDepth)) {
        return 1;
    }
    Cut_SetSurface(cut, self, t, depth, endDepth, position, normal);
    return 1;
}

// ── Meshes ──────────────────────────────────────────────────────────────────

/**
 * @ 0x822A0F10 | size: 0x288
 *
 * Whether a bound comes near any part of the strip. If its box is smaller than
 * a cube on its radius, the corners of the box are used too.
 */
bool phBoundRibbon_TouchesMesh(const void* self, const void* mesh, const phMat44* matrix) {
    const phBoundLayout* bound = phLayout<phBoundLayout>(mesh);
    const phVec4 centre = phTransformPoint(*matrix, bound->m_centroidOffset);
    const float radius = bound->m_radiusAboutCentroid;
    const phVec4& low = bound->m_boxMin;
    const phVec4& high = bound->m_boxMax;

    phVec4 corners[8];
    const phVec4* boxCorners = nullptr;
    if ((high.z - low.z) * (high.y - low.y) * (high.x - low.x) < radius * radius * radius) {
        for (int i = 0; i < 8; i++) {
            const phVec4 corner = {(i & 4) != 0 ? high.x : low.x, (i & 2) != 0 ? high.y : low.y,
                                   (i & 1) != 0 ? high.z : low.z, 0.0f};
            corners[i] = phTransformPoint(*matrix, corner);
        }
        boxCorners = corners;
    }
    return phBoundRibbon_NodeTouchesSphere(self, &centre, radius, 0, 1, boxCorners) ||
           phBoundRibbon_NodeTouchesSphere(self, &centre, radius, 1, 1, boxCorners);
}

/**
 * @ 0x822A1230 | size: 0x9E8
 *
 * Cuts of a polygon mesh with the strip, written to g_phMeshCutsA whatever `cuts` says.
 * There is room for kMaxMeshCuts of them, but the number is not checked. The
 * last polygon of the mesh is left out of the edge searches; its border edges
 * are never tested.
 */
bool phBoundRibbon_FindMeshCuts(void* self, void* mesh, const phMat44* matrix, const phMat44* lastMatrix,
                                float /* unused */, phMeshCut* /* cuts */, int32_t* outCount, uint8_t isMoving) {
    const phBoundGeometryLayout* geometry = phLayout<phBoundGeometryLayout>(mesh);
    const phVec4* vertices = phGuestPtr<const phVec4>(geometry->m_pVertices);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(geometry->m_pPolygons);
    const int vertexCount = static_cast<int>(geometry->m_vertexCount);
    const int lastPolygon = static_cast<int>(geometry->m_polygonCount) - 1;

    // The second half is for the last positions. Without movement the original has no second half, but the search for
    // inner edges reads behind the array all the same; here it finds zeros.
    const int pointCount = vertexCount * 2;
    phVec4* points = static_cast<phVec4*>(__builtin_alloca(pointCount * sizeof(phVec4)));
    phVec4* normals = static_cast<phVec4*>(__builtin_alloca(pointCount * sizeof(phVec4)));
    float* depths = static_cast<float*>(__builtin_alloca(pointCount * sizeof(float)));
    phVec4* tangents = static_cast<phVec4*>(__builtin_alloca(pointCount * sizeof(phVec4)));
    uint32_t* states = static_cast<uint32_t*>(__builtin_alloca(pointCount * sizeof(uint32_t)));
    memset(states, 0, pointCount * sizeof(uint32_t));
    for (int i = 0; i < vertexCount; i++) {
        points[i] = phTransformPoint(*matrix, vertices[i]);
        points[vertexCount + i] = isMoving != 0 ? phTransformPoint(*lastMatrix, vertices[i]) : phSplat(0.0f);
    }

    phMeshCut* cut = g_phMeshCutsA;

    // Paths of the vertices from above to below the surface
    for (int i = 0; isMoving != 0 && i < vertexCount; i++) {
        const int count =
            phBoundRibbon_CutEdge(self, vertexCount + i, i, points, normals, depths, tangents, states, cut, 0);
        if (count != 1 || cut->m_endIsInside == 0) {
            continue;
        }
        states[i] |= kHasCut;
        if (cut->m_depth == 0.0f) {
            continue;
        }
        cut->m_start = points[vertexCount + i];
        cut->m_end = points[i];
        cut->m_pOther = phGuestAddress(self);
        cut->m_pBound = phGuestAddress(self);
        cut->m_pFace = 0;
        cut->m_face = 0;
        cut->m_edge = i;
        cut->m_startVertex = -1;
        cut->m_endVertex = i;
        cut->m_flags = static_cast<uint8_t>((cut->m_flags & 0x3F) | PH_CUT_VERTEX_PATH);
        cut++;
    }

    // Edges through the surface
    for (int p = 0; p < lastPolygon; p++) {
        const phPolygonLayout* polygon = &polygons[p];
        for (int side = 0; side < phPolygonLayout_VertexCount(*polygon); side++) {
            const int neighbour = polygon->m_neighbour[side];
            const int startVertex = polygon->m_vertex[side];
            const int endVertex = polygon->m_vertex[phMesh_NextSide(*polygon, side)];
            if (p > neighbour || ((states[startVertex] & kHasCut) != 0 && (states[endVertex] & kHasCut) != 0) ||
                phBoundRibbon_CutEdge(self, startVertex, endVertex, points, normals, depths, tangents, states, cut,
                                      1) == 0) {
                continue;
            }
            if (depths[startVertex] > 0.0f) {
                states[startVertex] |= kIsInside;
            }
            if (depths[endVertex] > 0.0f) {
                states[endVertex] |= kIsInside;
            }
            if (cut->m_depth == 0.0f || !Cut_SetEdgeNormal(cut, polygons, polygon, neighbour, matrix)) {
                continue;
            }
            // A cut at a vertex is taken once for all edges of the vertex
            if (cut->m_t == 0.0f || cut->m_t == 1.0f) {
                uint32_t* state = &states[cut->m_t == 0.0f ? startVertex : endVertex];
                if ((*state & kHasCut) != 0) {
                    continue;
                }
                *state |= kHasCut;
            }
            Cut_SetEdge(cut, self, mesh, p * 4 + side, startVertex, endVertex, points, matrix, 0);
            cut++;
        }
    }

    // Edges below the surface that move down fast enough
    for (int p = 0; p < lastPolygon; p++) {
        const phPolygonLayout* polygon = &polygons[p];
        for (int side = 0; side < phPolygonLayout_VertexCount(*polygon); side++) {
            const int neighbour = polygon->m_neighbour[side];
            const int startVertex = polygon->m_vertex[side];
            const int endVertex = polygon->m_vertex[phMesh_NextSide(*polygon, side)];
            if (p > neighbour) {
                continue;
            }
            const uint32_t startState = states[startVertex];
            const uint32_t endState = states[endVertex];
            if (((startState & kHasCut) != 0 && (endState & kHasCut) != 0) ||
                ((startState & kIsInside) == 0 && (endState & kIsInside) == 0) ||
                phBoundRibbon_CutInnerEdge(self, startVertex, endVertex, points, normals, depths, tangents, states,
                                           cut) == 0 ||
                cut->m_depth == 0.0f || (cut->m_t == 0.0f && (states[startVertex] & kHasCut) != 0) ||
                (cut->m_t == 1.0f && (states[endVertex] & kHasCut) != 0) ||
                !Cut_SetEdgeNormal(cut, polygons, polygon, neighbour, matrix)) {
                continue;
            }
            const phVec4 startTravel = points[startVertex] - points[vertexCount + startVertex];
            const phVec4 endTravel = points[endVertex] - points[vertexCount + endVertex];
            const phVec4 travel = (endTravel - startTravel) * cut->m_t + startTravel;
            if (-phDot3(travel, cut->m_faceNormal) < cut->m_depth * kMinSpeedShare) {
                continue;
            }
            Cut_SetEdge(cut, self, mesh, p * 4 + side, startVertex, endVertex, points, matrix, PH_CUT_INNER_EDGE);
            cut++;
        }
    }
    *outCount = static_cast<int32_t>(cut - g_phMeshCutsA);
    return *outCount > 0;
}

/**
 * @ 0x822A1C18 | size: 0x230
 *
 * One impact for each cut. They are written from the first impact of the pair
 * on, over impacts that the pair has already, and may go past the end of the
 * list. Each impact has the point on the mesh edge for both objects.
 */
bool phBoundRibbon_AddImpactsFromCuts(void* /* self */, phMeshCut* /* cuts */, phImpactListLayout* impacts,
                                      int count) {
    const int room = kMaxImpacts - impacts->m_count - count;
    phMeshCuts_Pair(g_phMeshCutsA, count);
    phImpactLayout* impact = &impacts->m_impacts[impacts->m_firstOfPair];
    for (int i = 0; i < count; i++, impact++) {
        phMeshCut& cut = g_phMeshCutsA[i];
        cut.m_faceNormal = -cut.m_faceNormal;
        if (cut.m_feature == PH_POLYGON_EDGE) {
            phImpact_Set(impact, PH_IMPACT_GENERAL, 0, cut.m_edge, cut.m_depth, &cut.m_position, &cut.m_position,
                         &cut.m_faceNormal, 0);
        } else {
            phImpact_Set(impact, PH_IMPACT_FACE_ON_A, 0, cut.m_endVertex, cut.m_depth, &cut.m_position,
                         &cut.m_position, &cut.m_faceNormal, 0);
        }
    }
    if (room <= 0 && (g_phCollisionFlags & kReportFullList) != 0) {
        nop_8240E6D0("FindImpacts: Completely filled impact list");
    }
    if (count > 0) {
        impacts->m_count += count;
    }
    return impacts->m_count > impacts->m_firstOfPair;
}

/** Slot 31 @ 0x822A1198 | size: 0x98 */
bool phBoundRibbon_FindImpactsToGeometry(void* self, phImpactListLayout* list) {
    void* mesh = phGuestPtr(list->m_pBound[1]);
    const phMat44* matrix = phGuestPtr<const phMat44>(list->m_pMatrix[1]);
    int32_t count;
    return phBoundRibbon_TouchesMesh(self, mesh, matrix) &&
           phBoundRibbon_FindMeshCuts(self, mesh, matrix, &list->m_lastMatrix[1], 0.007f, g_phMeshCutsA, &count,
                                      list->m_unk08[0]) &&
           phBoundRibbon_AddImpactsFromCuts(self, g_phMeshCutsA, list, count);
}
