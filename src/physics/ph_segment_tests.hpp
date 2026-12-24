/**
 * ph_segment_tests.hpp — segments, lines, polygons and boxes against each other.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A segment is given as start + t * delta with t in 0..1.
 */
#pragma once

#include "ph_bound_layout.hpp"

// ── Segments and lines ──────────────────────────────────────────────────────

float phSegment_NearestToOrigin(const phVec4* start, const phVec4* delta);                   // @ 0x8223C858

float phLine_DistanceToOrigin(const phVec4* point, const phVec4* direction, phVec4* outNormal);  // @ 0x8223C460
float phLines_Distance(const phVec4* pointA, const phVec4* directionA, const phVec4* pointB, const phVec4* directionB,
                       phVec4* outNormal, float parallelTolerance);                          // @ 0x8223C5B8
bool phSegments_Nearest(const phVec4* startA, const phVec4* deltaA, const phVec4* startB, const phVec4* deltaB,
                        float* outA, float* outB);                                           // @ 0x8223C8B8
bool phSegment_NearestToYAxis(const phVec4* start, const phVec4* delta, float y0, float y1, float* outSegment,
                              float* outAxis);                                               // @ 0x8223CD70
bool phLines_Nearest(const phVec4* startA, const phVec4* deltaA, const phVec4* startB, const phVec4* deltaB,
                     float* outA, float* outB);                                              // @ 0x8223D1C0
bool phLine_NearestToYAxis(const phVec4* start, const phVec4* delta, float y0, float y1, float* outSegment,
                           float* outAxis);                                                  // @ 0x8223D350
bool phSegment_ComesNearOrigin(float radiusSq, const phVec4* start, const phVec4* end);       // @ 0x8228D788

bool phEdges_TestMoving(const phVec4* startA, const phVec4* endA, const phVec4* deltaA, const phVec4* startB,
                        const phVec4* endB, const phVec4* deltaB, const phVec4* travelB, phVec4* outA,
                        phVec4* outB);                                                       // @ 0x8223D588
void phEdges_Overlap(const phVec4* startA, const phVec4* endA, const phVec4* deltaA, const phVec4* startB,
                     const phVec4* endB, const phVec4* deltaB, phVec4* outNormal, phVec4* outA, phVec4* outB,
                     float* outDepth, uint8_t* outCrosses, const phVec4* fixedNormal);       // @ 0x822B4960

// ── Polygons ────────────────────────────────────────────────────────────────

/** What part of a polygon a sphere touches. */
enum phPolygonFeature : int {
    PH_POLYGON_VERTEX = 0,
    PH_POLYGON_EDGE = 1,
    PH_POLYGON_FACE = 2,
    PH_POLYGON_NONE = 3,
};

int phPolygon_TestSphere(const phVec4* center, float radius, const phVec4* vertices, int vertexCount,
                         const phVec4* normal, phVec4* outOnSphere, phVec4* outOnPolygon, int* outIndex,
                         phVec4* outNormal, float* outDepth);                                // @ 0x8223BED0
int phTriangle_TestSegment(const phVec4* start, const phVec4* delta, const phVec4* end, const phVec4* normal,
                           const phVec4* v0, const phVec4* v1, const phVec4* v2, float* outStartHeight,
                           float* outEndHeight, float* outT);                                // @ 0x8223DBC8
int phPolygon_TestSegmentTwoSided(const phVec4* start, const phVec4* delta, const phVec4* end, const phVec4* normal,
                                  const phVec4* v0, const phVec4* v1, const phVec4* v2, const phVec4* v3,
                                  float* outStartHeight, float* outEndHeight, float* outT);  // @ 0x8223DD28
bool phPolygonLayout_TestSegment(const phPolygonLayout* polygon, const phVec4* vertices, const phSegment* segment,
                                 phSegmentHit* hit, float maxT);                             // @ 0x822200C0
bool phPolygonLayout_TestSegmentTwoSided(const phPolygonLayout* polygon, const phVec4* vertices,
                                         const phSegment* segment, phSegmentHit* hit, float firstT,
                                         float lastT);                                       // @ 0x82220248

bool phPolygonLayout_LineEnters(const phPolygonLayout* polygon, const phVec4* vertices, const phVec4* start,
                                const phVec4* end);                                          // @ 0x822203C8
bool phPolygonLayout_LineCrosses(const phPolygonLayout* polygon, const phVec4* vertices, const phVec4* start,
                                 const phVec4* end);                                         // @ 0x822205B0

/** What phEdge_TestCapsule found; the two "crossing" values touch an edge from the side. */
enum phEdgeContact : int {
    PH_EDGE_VERTEX = 0,       // an end of the edge
    PH_EDGE_CROSSING = 1,     // the inside of both
    PH_EDGE_NONE = 3,
    PH_EDGE_CAPSULE_END = 4,  // an end of the capsule; nothing but the point is written
};

int phEdge_TestCapsule(const phVec4* capsuleStart, const phVec4* capsuleEnd, const phVec4* edgeStart,
                       const phVec4* edgeEnd, float radius, int* outVertex, phVec4* outNormal, float* outDepth,
                       phVec4* outOnAxis, float* outAlong);                                  // @ 0x8223E190

// ── Planes ──────────────────────────────────────────────────────────────────

/** Normal and distance of the plane through three points. */
void phPlane_FromPoints(phVec4* outPlane, const phVec4* v0, const phVec4* v1, const phVec4* v2);     // @ 0x821330C0
bool phPlane_IntersectRay(const phVec4* start, const phVec4* direction, const phVec4* plane, float* outDistance,
                          bool unused);                                                      // @ 0x8223E120

// ── Boxes ───────────────────────────────────────────────────────────────────

bool phRectangle_ClipLine(const phVec4* point, const phVec4* delta, const phVec4* faceNormal,
                          const phVec4* halfExtents, float* outFirst, float* outLast, int* outFirstEdge,
                          int* outLastEdge);                                                 // @ 0x8223D8A8
bool phPolygon_TouchesBox(const phVec4* v0, const phVec4* v1, const phVec4* v2, const phVec4* v3,
                          const phVec4* normal, const phVec4* boxCenter, const phMat44* boxAxes,
                          const float* halfExtents);                                         // @ 0x8223E4A0
bool phBox_ClipLine(const float* start, const float* delta, const float* halfExtents, float* outEnter,
                    float* outLeave);                                                        // @ 0x8223E778
int phBox_TestSegment(const phVec4* start, const phVec4* delta, const phVec4* boxMin, const phVec4* boxMax,
                      float* outFirst, phVec4* outFirstNormal, int* outFirstSide, float* outLast,
                      phVec4* outLastNormal, int* outLastSide);                              // @ 0x8223EA10
int phCenteredBox_TestSegment(const phVec4* start, const phVec4* delta, const phVec4* halfExtents, float* outFirst,
                             phVec4* outFirstNormal, int* outFirstSide, float* outLast, phVec4* outLastNormal,
                             int* outLastSide);                                              // @ 0x8223EA90

// ── Matrices ────────────────────────────────────────────────────────────────

void phSegment_MakeCapsuleFrame(const phVec4* start, const phVec4* end, phMat44* outFrame, phVec4* outDelta,
                                float* outLength);                                           // @ 0x82411410
void phMat44_TransformPoints(const phMat44* matrix, const phVec4* points, phVec4* out, int count);  // @ 0x82296DB8
void phMat44_TransformPoint(const phMat44* matrix, phVec4* point);                           // @ 0x820D2038
float phMat44_Determinant(const phMat44* matrix);                                            // @ 0x8223F008
void phMat44_Inverse(phMat44* out, const phMat44* matrix);                                   // @ 0x8223F140
void phMat44_TravelOfPoint(const phMat44* matrix, const phMat44* lastMatrix, const phVec4* point,
                           phVec4* outTravel);                                               // @ 0x822B65E0
