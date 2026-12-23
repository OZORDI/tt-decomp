/**
 * ph_mesh_vertex_impacts.cpp — impacts of the vertices of one mesh that are
 * inside another mesh.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_mesh_cuts.hpp"
#include "ph_segment_tests.hpp"
#include "ph_sphere_sweep.hpp"

#include <cfloat>
#include <cmath>

extern "C" float g_cm_frameTime;  // @ 0x825CAEC0
extern "C" float g_cm_frameRate;  // @ 0x825CAEC4

/**
 * @ 0x8228D840 | size: 0x138
 *
 * Turns every edge so that its end is the one inside, and looks for the two
 * cuts of one edge. If they are in the right order the edge goes through the
 * mesh, otherwise it passes the mesh by.
 */
void phMeshCuts_Pair(phMeshCut* cuts, int count) {
    for (int i = 0; i < count; i++) {
        phMeshCut* cut = &cuts[i];
        cut->m_contactTime = FLT_MAX;
        cut->m_crossing = -1;
        cut->m_flags &= 0xE0;
        cut->m_flags2 &= 0x7F;
        if ((cut->m_flags & PH_CUT_INNER_EDGE) != 0) {
            continue;
        }
        if (cut->m_endIsInside == 0) {
            cut->m_endIsInside = 1;
            const int32_t vertex = cut->m_startVertex;
            cut->m_startVertex = cut->m_endVertex;
            cut->m_endVertex = vertex;
            const phVec4 position = cut->m_start;
            cut->m_start = cut->m_end;
            cut->m_end = position;
            cut->m_t = 1.0f - cut->m_t;
        }
        if (i == 0) {
            continue;
        }
        phMeshCut* previous = cut - 1;
        if (previous->m_edge != cut->m_edge || previous->m_endVertex != cut->m_startVertex) {
            continue;
        }
        if (1.03f - previous->m_t < cut->m_t) {
            previous->m_flags |= PH_CUT_NO_EDGE_IMPACT;
            previous->m_flags2 |= PH_CUT_HAS_IMPACT;
            cut->m_flags |= PH_CUT_NO_EDGE_IMPACT;
            cut->m_flags2 |= PH_CUT_HAS_IMPACT;
        } else {
            previous->m_flags |= PH_CUT_GOES_THROUGH;
            cut->m_flags |= PH_CUT_GOES_THROUGH;
        }
    }
}

/**
 * True unless the polygon faces away from the edge that is cut: the normal has
 * to lie between those of the two polygons at the edge.
 */
static bool IsFaceNormalInFold(const phMeshCut& cut, const phMat44& otherMatrix) {
    const int polygonIndex = cut.m_edge >> 2;
    if (polygonIndex == 0xFFFF) {
        return true;
    }
    const int side = cut.m_edge & 3;
    const phBoundGeometryLayout* bound = phGuestPtr<const phBoundGeometryLayout>(cut.m_pBound);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pPolygons);
    const phPolygonLayout& polygon = polygons[polygonIndex];
    const int neighbour = polygon.m_neighbour[side];
    if (neighbour == 0xFFFF) {
        return true;
    }
    const phVec4* corners = phMesh_Corners(bound);
    const phVec4 normal = phPolygonLayout_Normal(polygon);
    const phVec4 neighbourNormal = phMesh_NormalAt(polygons, neighbour);
    const phVec4 fold = phCross3(normal, neighbourNormal);
    const phVec4 edge =
        corners[polygon.m_vertex[(side + 1) % phPolygonLayout_VertexCount(polygon)]] - corners[polygon.m_vertex[side]];
    if (!(phDot3(fold, edge) > 0.0f)) {
        return false;
    }
    const float foldSq = phDot3(fold, fold);
    if (!(foldSq > 1e-6f)) {
        return false;
    }
    const phVec4 faceNormal =
        phUnrotate(cut.m_matrix, phRotate(otherMatrix, *phGuestPtr<const phVec4>(cut.m_pFace)));
    const phVec4 across = faceNormal - fold * (phDot3(fold, faceNormal) / foldSq);
    if (!(phDot3(across, across) > 0.005f)) {
        return true;
    }
    return phEdge_IsNormalBetween(&across, &normal, &neighbourNormal, nullptr, 1, 0.012f);
}

/**
 * True if a line through the vertex, against the normal of the polygon, comes
 * through the polygon. Puts the contact point on the polygon in `*position`.
 */
static bool IsVertexUnderFace(const phMeshCut& cut, const phMat44& otherMatrix, const phBoundGeometryLayout* other,
                              phVec4* position) {
    phVec4 start, end;
    if ((cut.m_flags & PH_CUT_INNER_EDGE) == 0) {
        const phVec4 toEnd = cut.m_end - cut.m_position;
        *position = cut.m_position + (toEnd - cut.m_faceNormal * phDot3(toEnd, cut.m_faceNormal));
        const phVec4 offset = *position - cut.m_end;
        if (phDot3(offset, offset) > 0.01f) {
            start = cut.m_end;
            end = offset * 2.0f + start;
        } else {
            start = cut.m_end - cut.m_faceNormal * 0.05f;
            end = cut.m_faceNormal * 0.2f + start;
        }
    } else {
        start = cut.m_end;
        end = cut.m_faceNormal * (phSelect(cut.m_depth - 0.1f, cut.m_depth, 0.1f) * 2.0f) + start;
    }

    // Stored with the ends exchanged: the test runs from outside to the vertex.
    phSegment segment;
    segment.start = phUnrotate(otherMatrix, end - otherMatrix.row[3]);
    segment.end = phUnrotate(otherMatrix, start - otherMatrix.row[3]);
    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(other->m_pPolygons);
    return phPolygonLayout_TestSegment(&polygons[cut.m_face], phMesh_Corners(other), &segment, &hit, 2.0f);
}

/** The best cut of a vertex so far. */
struct BestCut {
    int index;
    float time;
    float depth;
};

/**
 * @ 0x822B3BC8 | size: 0xC30
 *
 * Makes one impact for a vertex from all the cuts of edges that end in it. The
 * polygon that the vertex went through last is preferred, then the least depth.
 * If one of the edges goes on to the outside, only the pending flag is set and
 * the slot in the list stays free.
 *
 * The speed is that of the end of the first cut in the table, whatever the
 * vertex is.
 */
void phMeshCuts_AddVertexImpact(int vertex, phMeshCut* cuts, int count, const phImpactListLayout* list,
                                phImpactLayout** impact, int* remaining, uint8_t isA) {
    const int otherSide = isA != 0 ? 1 : 0;
    const phMat44& otherMatrix = *phGuestPtr<const phMat44>(list->m_pMatrix[otherSide]);
    const phBoundGeometryLayout* other = phGuestPtr<const phBoundGeometryLayout>(list->m_pBound[otherSide]);
    const float timeLimit = g_cm_frameTime * 1.5f;

    phVec4 travelA, travelB;
    phMat44_TravelOfPoint(phGuestPtr<const phMat44>(list->m_pMatrix[0]), &list->m_lastMatrix[0], &cuts->m_end, &travelA);
    phMat44_TravelOfPoint(phGuestPtr<const phMat44>(list->m_pMatrix[1]), &list->m_lastMatrix[1], &cuts->m_end, &travelB);
    phVec4 velocity = travelB * g_cm_frameRate - travelA * g_cm_frameRate;  // of the other mesh
    if (isA == 0) {
        velocity = g_phZeroVector - velocity;
    }

    phImpactLayout* target = *impact;
    BestCut best = {-1, FLT_MAX, FLT_MAX};
    BestCut second = {-1, FLT_MAX, FLT_MAX};
    int bestEdge = 0;
    bool found = false;
    bool reachesOutside = false;
    bool isCovered = true;
    for (int i = 0; i < count; i++) {
        phMeshCut* cut = &cuts[i];
        if (cut->m_startVertex == vertex && (cut->m_flags2 & PH_CUT_HAS_IMPACT) == 0 &&
            (cut->m_flags & PH_CUT_INNER_EDGE) == 0) {
            reachesOutside = true;
        }
        if (cut->m_endVertex != vertex) {
            continue;
        }
        if ((cut->m_flags & PH_CUT_GOES_THROUGH) != 0) {
            reachesOutside = true;
        }

        const float depth = cut->m_depth;
        const bool isPath = (cut->m_flags & PH_CUT_VERTEX_PATH) != 0;
        float time;
        if (isPath) {
            time = (1.0f - cut->m_t) * g_cm_frameTime * 0.9f;
            cut->m_flags |= PH_CUT_APPROACHES;
        } else {
            const float speed = phDot3(velocity, cut->m_faceNormal);
            if (speed > 0.0f) {
                time = phSelect(depth, depth, 0.0f) / speed;
                cut->m_flags &= static_cast<uint8_t>(~PH_CUT_APPROACHES);
                if (time < timeLimit) {
                    cut->m_flags |= PH_CUT_APPROACHES;
                }
            } else {
                const phBoundLayout* own = phGuestPtr<const phBoundLayout>(list->m_pBound[isA != 0 ? 0 : 1]);
                if (speed * timeLimit < -own->m_radiusAboutCentroid) {
                    continue;
                }
                if (depth >= 0.0f) {
                    cut->m_flags &= static_cast<uint8_t>(~PH_CUT_APPROACHES);
                    time = FLT_MAX;
                } else {
                    cut->m_flags |= PH_CUT_APPROACHES;
                    time = 0.0f;
                }
            }
        }

        const bool approaches = (cut->m_flags & PH_CUT_APPROACHES) != 0;
        const bool isLater = isPath || (approaches && time < best.time) ||
                             (best.time > timeLimit && depth < best.depth &&
                              (cut->m_flags & PH_CUT_GOES_THROUGH) == 0 && !reachesOutside &&
                              (cut->m_t > 0.001f || (cut->m_flags & PH_CUT_INNER_EDGE) != 0));
        if (isLater) {
            const phVec4 end = cut->m_end;
            phVec4 position = cut->m_position;
            if (isPath || (IsFaceNormalInFold(*cut, otherMatrix) &&
                           IsVertexUnderFace(*cut, otherMatrix, other, &position))) {
                second = best;
                best = {i, time, depth};
                bestEdge = isPath ? -1 : cut->m_edge;
                found = true;
                cut->m_flags |= PH_CUT_VERTEX_DONE;
                phImpact_Set(target, 1, vertex, cut->m_face, depth, &end, &position, &cut->m_faceNormal, 0);
                if (isPath) {
                    isCovered = false;
                } else {
                    isCovered = time > 1e-5f ? (cut->m_flags2 & PH_CUT_HAS_IMPACT) != 0 : true;
                }
            }
        } else {
            cut->m_flags |= PH_CUT_VERTEX_DONE;
            const bool isSecond = (approaches && time < second.time) ||
                                  (second.time > timeLimit && depth < second.depth && cut->m_t > 0.001f &&
                                   !reachesOutside);
            if (isSecond && found && cut->m_face != target->m_element[1]) {
                second = {i, time, depth};
            }
        }
        cut->m_contactTime = time;
    }
    if (!found) {
        return;
    }
    if (reachesOutside) {
        if (!isCovered) {
            cuts[best.index].m_flags |= PH_CUT_VERTEX_PENDING;
        }
        return;
    }

    // Edges that come from under the polygon are covered; if one comes from above, a second impact may be needed.
    bool needsSecond = false;
    for (int i = 0; i < count; i++) {
        phMeshCut* cut = &cuts[i];
        if ((cut->m_flags & PH_CUT_INNER_EDGE) != 0) {
            continue;
        }
        phVec4 edge;
        if (cut->m_endVertex == vertex) {
            if (cut->m_face == target->m_element[1]) {
                cut->m_flags |= PH_CUT_NO_EDGE_IMPACT;
                continue;
            }
            if (i == best.index || ((cut->m_flags & PH_CUT_VERTEX_PATH) == 0 && cut->m_edge == bestEdge)) {
                continue;
            }
            edge = cut->m_end - cut->m_start;
        } else {
            if (cut->m_startVertex != vertex || (cuts[best.index].m_flags & PH_CUT_VERTEX_PATH) == 0) {
                continue;
            }
            if (cut->m_face == target->m_element[1]) {
                cut->m_flags |= PH_CUT_NO_EDGE_IMPACT;
                continue;
            }
            if (i == best.index) {
                continue;
            }
            edge = cut->m_start - cut->m_end;
        }
        const float along = phDot3(edge, target->m_normal);
        if (!(along * along > phDot3(edge, edge) * 0.04f)) {
            continue;
        }
        if (along < 0.0f) {
            cut->m_flags |= PH_CUT_NO_EDGE_IMPACT;
        } else if (along > 0.0f) {
            needsSecond = true;
        }
    }
    if (needsSecond && second.index != -1) {
        cuts[second.index].m_flags |= PH_CUT_VERTEX_PENDING;
    }
    if (isA == 0) {
        phImpact_Reverse(target);
    }
    (*remaining)--;
    (*impact)++;
}

/**
 * @ 0x822B47F8 | size: 0x100
 *
 * The impact of a vertex that no edge impact covers. The depth was meant to be
 * compared with the length of the edge, but the original subtracts the start
 * from itself, so that only the first two conditions count.
 */
void phMeshCut_AddPendingImpact(phMeshCut* cut, phImpactLayout** impact, int* remaining, uint8_t isA) {
    if (*remaining <= 0) {
        return;
    }
    const phVec4 edge = cut->m_start - cut->m_start;
    if ((cut->m_flags & PH_CUT_APPROACHES) == 0 && !(cut->m_t > 0.75f) &&
        !(cut->m_depth * cut->m_depth < phDot3(edge, edge) * 0.04f)) {
        return;
    }
    phImpact_Set(*impact, 1, cut->m_endVertex, cut->m_face, cut->m_depth, &cut->m_end, &cut->m_position,
                 &cut->m_faceNormal, 0);
    if (isA == 0) {
        phImpact_Reverse(*impact);
    }
    (*remaining)--;
    (*impact)++;
}
