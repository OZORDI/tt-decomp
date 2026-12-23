/**
 * ph_bound_geometry.hpp — helpers of the polygon mesh bounds. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1

bool phBoundGeometry_FindSphereContact(const phVec4* centre, float radius, const phBoundPolyhedron* bound,
                                       phSegmentHit* hit);  // @ 0x822B4D20
bool phBoundGeometry_FindMovingSphereContact(const phVec4* start, const phVec4* travel, float radius,
                                             float travelLength, const phBoundPolyhedron* bound, phSegmentHit* hit,
                                             uint8_t firstContact);  // @ 0x822B4F90

void phBoundPolyhedron_CopyFields(phBoundPolyhedron* bound, const void* source);         // @ 0x82294100

/** Copies the vertices and polygons into arrays that are already there. */
inline void phBoundPolyhedron_CopyArrays(phBoundPolyhedron* bound, const phBoundPolyhedron* source) {
    memcpy(phGuestPtr<phVec4>(bound->m_pVertices), phGuestPtr<const phVec4>(source->m_pVertices),
           static_cast<int>(bound->m_vertexCount) > 0 ? bound->m_vertexCount * sizeof(phVec4) : 0);
    memcpy(phGuestPtr<phPolygonLayout>(bound->m_pPolygons), phGuestPtr<const phPolygonLayout>(source->m_pPolygons),
           static_cast<int>(bound->m_polygonCount) > 0 ? bound->m_polygonCount * sizeof(phPolygonLayout) : 0);
}


inline phVec4 phPolygonLayout_Normal(const phPolygonLayout& polygon) {
    return *reinterpret_cast<const phVec4*>(polygon.m_normal);
}

inline int phPolygonLayout_VertexCount(const phPolygonLayout& polygon) {
    return polygon.m_vertex[3] == 0 ? 3 : 4;
}

/** The polygons that a test has to look at: all of them, or the ones that a tree listed. */
struct phPolygonSelection {
    const phPolygonLayout* polygons;
    const phVec4* vertices;
    const uint16_t* listed;  // null for all
    int count;

    explicit phPolygonSelection(const phBoundPolyhedron* bound)
        : polygons(phGuestPtr<const phPolygonLayout>(bound->m_pPolygons)),
          vertices(phGuestPtr<const phVec4>(bound->m_pVertices)),
          listed(bound->m_isCulled ? phGuestPtr<const uint16_t>(bound->m_pListedPolygons) : nullptr),
          count(static_cast<int>(bound->m_isCulled ? bound->m_listedPolygonCount : bound->m_polygonCount)) {}

    int Index(int i) const { return listed != nullptr ? listed[i] : i; }

    int CopyCorners(const phPolygonLayout& polygon, phVec4* corners) const {
        const int cornerCount = phPolygonLayout_VertexCount(polygon);
        for (int i = 0; i < cornerCount; i++) {
            corners[i] = vertices[polygon.m_vertex[i]];
        }
        return cornerCount;
    }
};
