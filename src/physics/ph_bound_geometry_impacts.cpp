/**
 * ph_bound_geometry_impacts.cpp — contacts of a polygon mesh with other bounds.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The mesh is object A of the impact list. All tests are done in its space.
 */

#include "ph_bound_geometry.hpp"
#include "ph_impact_list.hpp"
#include "ph_mesh_cuts.hpp"
#include "ph_segment_tests.hpp"

/**
 * Slot 28 @ 0x822B08A8 | size: 0x4D0
 *
 * The other bound counts as a sphere. A polygon that it does not touch is also
 * tested against the path of the center during this step.
 */
bool phBoundPolyhedron::FindImpactsToSphere(phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phBound* other = phGuestPtr<phBound>(impacts->m_pBound[1]);
    const float radius = other->m_radiusAboutCentroid;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 center = phUnrotate(*matrixA, separation);
    if (other->m_hasCentroidOffset) {
        center = center + phUnrotate(*matrixA, phRotate(*matrixB, other->m_centroidOffset));
    }
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);
    const phVec4 localTravel = phUnrotate(*matrixA, travel);

    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    const phPolygonSelection selection(this);
    bool found = false;
    for (int i = 0; i < selection.count; i++) {
        const int index = selection.Index(i);
        const phPolygonLayout& polygon = selection.polygons[index];
        phVec4 corners[4];
        const int cornerCount = selection.CopyCorners(polygon, corners);
        const phVec4 polygonNormal = phPolygonLayout_Normal(polygon);
        phVec4 onSphere, onPolygon, normal;
        float depth;
        int element;
        uint32_t kind;
        const int feature = phPolygon_TestSphere(&center, radius, corners, cornerCount, &polygonNormal, &onSphere,
                                                 &onPolygon, &element, &normal, &depth);
        if (feature == PH_POLYGON_VERTEX) {
            normal = -normal;
            element = polygon.m_vertex[element];
            kind = PH_IMPACT_FACE_ON_B;
        } else if (feature == PH_POLYGON_EDGE) {
            normal = -normal;
            element = index * 4 + element;
            kind = PH_IMPACT_GENERAL;
        } else if (feature == PH_POLYGON_FACE) {
            normal = -normal;
            element = index;
            kind = PH_IMPACT_FACE_ON_A;
        } else {
            if (!(phDot3(polygonNormal, localTravel) < 0.0f)) {
                continue;
            }
            const phSegment path = {center - localTravel, center};
            if (!phPolygonLayout_TestSegment(&polygon, phGuestPtr<const phVec4>(m_pVertices), &path, &hit,
                                             2.0f)) {
                continue;
            }
            normal = -polygonNormal;
            onSphere = phSubtractScaled(center, polygonNormal, radius);
            depth = phDot3(corners[0] - onSphere, polygonNormal);
            onPolygon = phAddScaled(onSphere, polygonNormal, depth);
            element = index;
            kind = PH_IMPACT_FACE_ON_A;
        }
        found = true;
        if (phImpactList_AddCulled(impacts, 0, PH_CULL_ALL, &onPolygon, &onSphere, &normal, depth, kind, element, 0, 1,
                                   &g_phZeroVector, &g_phZeroVector)) {
            break;
        }
    }
    phImpactList_CullBackFacing(impacts, &travel);
    return found;
}

/** Slot 30 @ 0x822AD8C8 | size: 0x10. A box is tested like any other mesh. */
bool phBoundPolyhedron::FindImpactsToBox(phImpactListLayout* impacts) {
    return FindImpactsToGeometry(impacts);
}

/** Slot 31 @ 0x822B29B0 | size: 0xA0 */
bool phBoundPolyhedron::FindImpactsToGeometry(phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    int32_t countA = 0;
    int32_t countB = 0;
    return phMeshes_FindCuts(this, impacts, &separation, &countA, &countB) &&
           phMeshes_AddImpactsFromCuts(this, impacts, &separation, &countA, &countB);
}
