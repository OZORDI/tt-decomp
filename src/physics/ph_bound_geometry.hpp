/**
 * ph_bound_geometry.hpp — helpers of the polygon mesh bounds. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1

bool phBoundGeometry_FindSphereContact(const phVec4* centre, float radius, const void* self,
                                       phSegmentHit* hit);  // @ 0x822B4D20
bool phBoundGeometry_FindMovingSphereContact(const phVec4* start, const phVec4* travel, float radius,
                                             float travelLength, const void* self, phSegmentHit* hit,
                                             uint8_t firstContact);  // @ 0x822B4F90

void phBoundGeometry_Allocate(void* self, uint32_t vertexCount, uint8_t materialCount,
                              uint32_t polygonCount);                      // @ 0x822910D0
void phBoundPolyhedron_CopyFields(void* self, const void* source);         // @ 0x82294100

/** Copies the vertices and polygons into arrays that are already there. */
inline void phBoundPolyhedron_CopyArrays(phBoundGeometryLayout* bound, const phBoundGeometryLayout* source) {
    memcpy(phGuestPtr<phVec4>(bound->m_pVertices), phGuestPtr<const phVec4>(source->m_pVertices),
           static_cast<int>(bound->m_vertexCount) > 0 ? bound->m_vertexCount * sizeof(phVec4) : 0);
    memcpy(phGuestPtr<phPolygonLayout>(bound->m_pPolygons), phGuestPtr<const phPolygonLayout>(source->m_pPolygons),
           static_cast<int>(bound->m_polygonCount) > 0 ? bound->m_polygonCount * sizeof(phPolygonLayout) : 0);
}

void phBoundGeometry_FindNeighbours(void* self, const char* fileName);  // @ 0x822B02A0
bool phBoundGeometry_LoadFile(void* self, const char* name, const float* scale);  // @ 0x822920D0
