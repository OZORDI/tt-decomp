/**
 * ph_bound_tree.hpp — the bounds that keep a mesh in a phPolytree. Private to
 * src/physics.
 *
 * A search in the tree lists the polygons near the other object; the rest is
 * the work of phBoundPolyhedron. The original has all of this twice, for the
 * octree and for the quadtree; ph_bound_octree.cpp and ph_bound_quadtree.cpp
 * have the two instances of the template.
 */
#pragma once

#include "ph_mesh_cuts.hpp"
#include "ph_polytree.hpp"

extern "C" uint32_t g_phCollisionFlags;                                      // @ 0x825C48E8
void phMatrix33TransposeMultiply(float* out, const float* a, const float* b);  // @ 0x82296D20
void phMatrix34_MultiplyTranspose(float* out, const float* matrix, const float* parent);  // @ 0x8211CC88

/** `Bound` is phBoundOctree or phBoundQuadtree. */
template <class Bound> struct phBoundTreeCode {
    typedef typename Bound::Tree Tree;

    static phPolytree* GetTree(const Bound* bound) {
        return phGuestPtr<phPolytree>(bound->m_pTree);
    }

    /** For the destructors. */
    static void FreeTree(Bound* bound) {
        if (bound->m_pTree == 0) {
            return;
        }
        phPolytree* tree = GetTree(bound);
        phPolytreeCell* root = phGuestPtr<phPolytreeCell>(tree->m_pRoot);
        if (root != nullptr) {
            Bound::FreeRoot(root);
            rage_free(root);
        }
        if (tree->m_pIndices != 0) {
            rage_free(phGuestPtr(tree->m_pIndices));
        }
        rage_free(tree);
    }

    /** Lists the polygons that a sphere touches. */
    static bool TestSphere(Bound* bound, const phVec4* center, float radius, phSegmentHit* hit) {
        Tree::FindInSphere(GetTree(bound), center, radius, reinterpret_cast<int32_t*>(&bound->m_listedPolygonCount),
                           &bound->m_pListedPolygons);
        return phBoundGeometry_FindSphereContact(center, radius, bound, hit);
    }

    static bool TestMovingSphere(Bound* bound, const phVec4* start, const phVec4* travel, float radius,
                                 float travelLength, phSegmentHit* hit, bool firstContact) {
        const phVec4 end = *travel + *start;
        phMat44 box;
        phVec4 delta;
        float length;
        phSegment_MakeCapsuleFrame(start, &end, &box, &delta, &length);
        const phVec4 middle = box.row[3];
        const float reach = travelLength * 0.5f + radius;
        box.row[3].x = radius;
        box.row[3].y = reach;
        box.row[3].z = radius;
        int32_t* polygonCount = reinterpret_cast<int32_t*>(&bound->m_listedPolygonCount);
        if (firstContact) {
            Tree::FindWithVertices(GetTree(bound), &middle, reach, &box, &middle, polygonCount,
                                   &bound->m_pListedPolygons, reinterpret_cast<int32_t*>(&bound->m_listedVertexCount),
                                   &bound->m_pListedVertices, 1);
        } else {
            Tree::FindInBox(GetTree(bound), &middle, reach, &box, &middle, polygonCount, &bound->m_pListedPolygons);
        }
        return phBoundGeometry_FindMovingSphereContact(start, travel, radius, travelLength, bound, hit, firstContact);
    }

    // ── Pairs ───────────────────────────────────────────────────────────────

    /**
     * Lists the polygons near another bound, which was at `otherLastMatrix`
     * before this step. `center` is that of its sphere in the space of this
     * bound. With `withBox` the polygons have to touch its box as well, made
     * longer to hold the way that it went.
     */
    static void ListNear(Bound* bound, const phMat44* otherMatrix, const phMat44* otherLastMatrix,
                         const phBound* other, const phMat44* matrix, const phVec4* center, bool withBox) {
        phMat44 box = {};
        box.row[0].x = 1.0f;
        box.row[1].y = 1.0f;
        box.row[2].z = 1.0f;
        phVec4 boxCenter = phSplat(0.0f);
        float radius = other->m_radiusAboutCentroid;
        if (withBox) {
            phMatrix33TransposeMultiply(&box.row[0].x, &otherMatrix->row[0].x, &matrix->row[0].x);
            box.row[3] = (other->m_boxMax - other->m_boxMin) * 0.5f;
            const phVec4 middle = phScale3(other->m_boxMin + other->m_boxMax, 0.5f);
            boxCenter = phTree_ToLocal(*matrix, phTransformPoint(*otherMatrix, middle));
            const phVec4 travel = otherMatrix->row[3] - otherLastMatrix->row[3];
            const float travelSq = phDot3(travel, travel);
            if (travelSq > 1e-6f) {
                float* halfSize = &box.row[3].x;
                for (int axis = 0; axis < 3; axis++) {
                    const float along = phDot3(travel, otherMatrix->row[axis]);
                    if (fabsf(along) > halfSize[axis]) {
                        halfSize[axis] = fabsf(along * 0.5f) + halfSize[axis];
                        boxCenter = phSubtractScaled(boxCenter, box.row[axis], along * 0.5f);
                    }
                }
                radius = sqrtf(travelSq) + radius;
            }
        }
        Tree::FindWithVertices(GetTree(bound), center, radius, &box, &boxCenter,
                               reinterpret_cast<int32_t*>(&bound->m_listedPolygonCount), &bound->m_pListedPolygons,
                               reinterpret_cast<int32_t*>(&bound->m_listedVertexCount), &bound->m_pListedVertices,
                               withBox);
    }

    /** Lists the polygons near object B of an impact list. Returns false if there are none. */
    static bool ListNearOther(Bound* bound, phImpactListLayout* impacts, bool withBox) {
        const phBound* other = phGuestPtr<phBound>(impacts->m_pBound[1]);
        const phMat44* matrix = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
        const phMat44* otherMatrix = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
        phVec4 center = otherMatrix->row[3] - matrix->row[3];
        if (other->m_hasCentroidOffset) {
            center = center + phRotate(*otherMatrix, other->m_centroidOffset);
        }
        center = phUnrotate(*matrix, center);
        bound->ListNear(otherMatrix, &impacts->m_lastMatrix[1], other, matrix, &center, withBox);
        return bound->m_listedPolygonCount != 0;
    }

    static bool FindImpactsToSphere(Bound* bound, phImpactListLayout* impacts) {
        return ListNearOther(bound, impacts, false) && bound->phBoundPolyhedron::FindImpactsToSphere(impacts);
    }

    static bool FindImpactsToCapsule(Bound* bound, phImpactListLayout* impacts) {
        return ListNearOther(bound, impacts, true) && bound->phBoundPolyhedron::FindImpactsToCapsule(impacts);
    }

    // ── Cuts with another mesh ──────────────────────────────────────────────

    /**
     * Cuts of the edges of the listed polygons through another mesh, by slot 20
     * of that mesh: the first and the last polygon of each edge. Positions are in
     * the space of the other mesh. An edge belongs to the polygon with the higher
     * number unless its neighbor is higher still, so with a neighbor that is
     * not listed it may be missing. Returns the number of cuts.
     */
    static int CutOwnEdges(Bound* bound, phBoundPolyhedron* other, const phMat44* otherMatrix, const phMat44* matrix,
                           phMeshCut* cuts, int maxCount, int32_t* outCount) {
        const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
        const phVec4* vertices = phMesh_Corners(bound);
        const phPolygonLayout* otherPolygons =
            phGuestPtr<const phPolygonLayout>(other->m_pPolygons);
        phMat44 toOther;
        phMatrix34_MultiplyTranspose(&toOther.row[0].x, &matrix->row[0].x, &otherMatrix->row[0].x);
        int left = maxCount;
        for (int i = static_cast<int>(bound->m_listedPolygonCount) - 1; i >= 0; i--) {
            if (Bound::kStopsWhenFull && left <= 0) {
                break;
            }
            const int index = phGuestPtr<const uint16_t>(bound->m_pListedPolygons)[i];
            const phPolygonLayout& polygon = polygons[index];
            for (int side = phPolygonLayout_VertexCount(polygon) - 1; side >= 0; side--) {
                if (Bound::kStopsWhenFull && left <= 0) {
                    break;
                }
                const int neighbor = polygon.m_neighbor[side];
                if (index > neighbor) {
                    continue;
                }
                const int next = phMesh_NextSide(polygon, side);
                const int startVertex = polygon.m_vertex[side];
                const int endVertex = polygon.m_vertex[next];
                const phSegment edge = {phTransformPoint(toOther, vertices[startVertex]),
                                        phTransformPoint(toOther, vertices[endVertex])};
                phMeshCut* cut = cuts + (maxCount - left);
                const int hitCount = other->TestSegmentBothWays(&edge, cut, left > 1 ? cut + 1 : nullptr, 2.0f,
                                                                -1.0f);
                if (hitCount <= 0) {
                    continue;
                }
                phVec4 edgeNormal = phPolygonLayout_Normal(polygon);
                if (neighbor != 0xFFFF) {
                    edgeNormal = edgeNormal + phPolygonLayout_Normal(polygons[neighbor]);
                }
                const phVec4 along = edge.end - edge.start;
                for (int k = 0; k < hitCount && left != 0; k++, cut++, left--) {
                    cut->m_pOther = phGuestAddress(other);
                    cut->m_start = edge.start;
                    cut->m_end = edge.end;
                    cut->m_edge = index * 4 + side;
                    cut->m_pBound = phGuestAddress(bound);
                    cut->m_flags &= 0x3F;
                    cut->m_pFace = phGuestAddress(otherPolygons + cut->m_part);
                    cut->m_startsOutside = phDot3(cut->m_normal, along) < 0.0f;
                    cut->m_startVertex = startVertex;
                    cut->m_endVertex = endVertex;
                    cut->m_edgeNormal = edgeNormal;
                    cut->m_matrix = *matrix;
                }
            }
        }
        *outCount = maxCount - left;
        return *outCount;
    }

    /**
     * Cuts of the edges of another mesh through the listed polygons, and with
     * `withPaths` also of the paths of its vertices. `toLocal` and `lastToLocal`
     * take its points to the space of this bound. As phBoundPolyhedron::FindCuts,
     * but without a choice of edges first. Returns the number of cuts.
     */
    static int CutOtherEdges(Bound* bound, phBoundPolyhedron* other, const phMat44* toLocal, const phMat44* lastToLocal,
                             bool withPaths, phMeshCut* cuts, int maxCount, int32_t* outCount) {
        const phVec4* otherVertices = phMesh_Corners(other);
        const phPolygonLayout* otherPolygons = phGuestPtr<const phPolygonLayout>(other->m_pPolygons);
        const int vertexCount = static_cast<int>(other->m_vertexCount);
        const uint32_t roundedCount = (other->m_vertexCount + 3) & ~3u;
        phVec4* points = static_cast<phVec4*>(__builtin_alloca(roundedCount * sizeof(phVec4)));
        float* heights = static_cast<float*>(__builtin_alloca(roundedCount * sizeof(float)));
        const int edgeCount = static_cast<int>(other->m_polygonCount) * 4;
        phMeshEdgeCuts* edges = static_cast<phMeshEdgeCuts*>(__builtin_alloca(edgeCount * sizeof(phMeshEdgeCuts)));
        const int pathCount = withPaths ? vertexCount : 0;
        phMeshPath* paths = static_cast<phMeshPath*>(__builtin_alloca(pathCount * sizeof(phMeshPath)));
        for (int i = edgeCount - 1; i >= 0; i--) {
            edges[i].m_edge = i;
            edges[i].m_firstT = 2.0f;
            edges[i].m_lastT = -1.0f;
            edges[i].m_firstPolygon = 0xFFFF;
            edges[i].m_lastPolygon = 0xFFFF;
        }
        phMat44_TransformPoints(toLocal, otherVertices, points, static_cast<int>(roundedCount));
        for (int i = pathCount - 1; i >= 0; i--) {
            paths[i].m_vertex = static_cast<uint16_t>(i);
            paths[i].m_polygon = 0xFFFF;
            paths[i].m_t = 2.0f;
            paths[i].m_start = phTransformPoint(*lastToLocal, otherVertices[i]);
        }

        const phVec4* vertices = phMesh_Corners(bound);
        for (int n = static_cast<int>(bound->m_listedPolygonCount) - 1; n >= 0; n--) {
            const int face = phGuestPtr<const uint16_t>(bound->m_pListedPolygons)[n];
            const phPolygonLayout& polygon = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons)[face];
            const phVec4 normal = phPolygonLayout_Normal(polygon);
            const phVec4 corner = vertices[polygon.m_vertex[0]];
            for (int i = vertexCount - 1; i >= 0; i--) {
                heights[i] = phDot3(points[i] - corner, normal);
            }
            for (int i = pathCount - 1; i >= 0; i--) {
                phMeshPath_TestPolygon(&paths[i], points[i], heights[i], face, polygon, normal, corner, vertices);
            }
            for (int i = edgeCount - 1; i >= 0; i--) {
                const phPolygonLayout& edgePolygon = otherPolygons[i >> 2];
                const int side = i & 3;
                if (side >= phPolygonLayout_VertexCount(edgePolygon) || (i >> 2) > edgePolygon.m_neighbor[side]) {
                    continue;
                }
                const int startVertex = edgePolygon.m_vertex[side];
                const int endVertex = edgePolygon.m_vertex[phMesh_NextSide(edgePolygon, side)];
                phMeshEdge_TestPolygon(&edges[i], points[startVertex], points[endVertex], heights[startVertex],
                                       heights[endVertex], face, polygon, vertices);
            }
        }

        int count = 0;
        for (int i = 0; i < pathCount && !(Bound::kStopsWhenFull && count >= maxCount); i++) {
            if (paths[i].m_polygon != 0xFFFF) {
                phMeshCut_SetPath(&cuts[count++], other, bound, paths[i], points[i]);
            }
        }
        for (int i = 0; i < edgeCount && !(Bound::kStopsWhenFull && count >= maxCount); i++) {
            const phMeshEdgeCuts& edge = edges[i];
            if (edge.m_firstPolygon != 0xFFFF) {
                phMeshCut_SetEdge(&cuts[count++], other, bound, i, edge.m_firstPolygon, edge.m_firstT,
                                  edge.m_firstDepth, points, toLocal);
            }
            if (edge.m_lastPolygon != 0xFFFF && edge.m_lastPolygon != edge.m_firstPolygon &&
                !(Bound::kStopsWhenFull && count >= maxCount)) {
                phMeshCut_SetEdge(&cuts[count++], other, bound, i, edge.m_lastPolygon, edge.m_lastT, edge.m_lastDepth,
                                  points, toLocal);
            }
        }
        *outCount = count;
        return count;
    }

    /**
     * Fills both tables of cuts for a pair of meshes. The second one stays empty
     * if the other mesh has more than 32 vertices.
     */
    static bool FindCuts(Bound* bound, phImpactListLayout* impacts, phMeshCut* ownCuts, int maxOwnCuts,
                         int32_t* outOwnCount, phMeshCut* otherCuts, int maxOtherCuts, int32_t* outOtherCount) {
        phBoundPolyhedron* other = phGuestPtr<phBoundPolyhedron>(impacts->m_pBound[1]);
        const phMat44* matrix = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
        const phMat44* otherMatrix = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
        const phMat44* otherLastMatrix = &impacts->m_lastMatrix[1];
        const bool withPaths = impacts->m_withPaths != 0;
        const phVec4 center =
            phTree_ToLocal(*matrix, phTransformPoint(*otherMatrix, other->m_centroidOffset));
        bound->ListNear(otherMatrix, otherLastMatrix, other, matrix, &center, true);
        if (bound->m_listedPolygonCount == 0) {
            return false;
        }
        bound->CutOwnEdges(other, otherMatrix, &center, matrix, ownCuts, maxOwnCuts, outOwnCount);
        if (static_cast<int32_t>(other->m_vertexCount) <= 32) {
            phMat44 toLocal = *otherMatrix;
            phMatrix34TransposeMultiply(&toLocal.row[0].x, &matrix->row[0].x);
            phMat44 lastToLocal = *otherLastMatrix;
            phMatrix34TransposeMultiply(&lastToLocal.row[0].x, &matrix->row[0].x);
            bound->CutOtherEdges(other, &toLocal, &lastToLocal, withPaths, otherCuts, maxOtherCuts,
                                 outOtherCount);
        } else if ((g_phCollisionFlags & 0x200) != 0) {
            rage_DebugLog("Colliding bound has too many vertices (v %d, p %d)", other->m_vertexCount,
                          other->m_polygonCount);
        }
        return *outOwnCount + *outOtherCount > 0;
    }

    static bool FindImpactsFromCuts(Bound* bound, phImpactListLayout* impacts, int32_t* ownCount, int32_t* otherCount) {
        const phVec4 separation = phGuestPtr<phMat44>(impacts->m_pMatrix[1])->row[3] -
                                  phGuestPtr<phMat44>(impacts->m_pMatrix[0])->row[3];
        return phMeshes_AddImpactsFromCuts(bound, impacts, &separation, ownCount, otherCount);
    }
};
