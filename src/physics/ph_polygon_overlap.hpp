/**
 * ph_polygon_overlap.hpp — common area of two convex quads in a plane.
 * Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

/** What a corner of the common area is. */
enum phOverlapPointType : int {
    PH_OVERLAP_CROSSING = 0,  // of side m_indexA of A with side m_indexB of B
    PH_OVERLAP_CORNER_A = 1,  // corner m_indexA of A
    PH_OVERLAP_CORNER_B = 2,  // corner m_indexB of B
};

struct phPolygonOverlapPoint {
    int32_t m_type;    // +0x00  phOverlapPointType
    int32_t m_indexA;  // +0x04  only set if m_type uses it
    int32_t m_indexB;  // +0x08
    float   m_t[2];    // +0x0C  how far along the sides of A and B a crossing lies
};
static_assert(sizeof(phPolygonOverlapPoint) == 0x14, "phPolygonOverlapPoint");

int phPolygons_Overlap(int countA, const float (*outlineA)[2], int countB, const float (*outlineB)[2],
                       phPolygonOverlapPoint* out);                        // @ 0x82411E38
void phBox_ProjectOnFace(const float* point, uint32_t face, float* out);  // @ 0x8223AA50
