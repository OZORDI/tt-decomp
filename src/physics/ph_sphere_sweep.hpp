/**
 * ph_sphere_sweep.hpp — a moving sphere against the edges and corners of a
 * polygon. Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * "Depth" is the length of the path that is left after the first contact. The
 * tests only accept a contact that is deeper than the one found so far.
 */
#pragma once

#include "ph_bound_layout.hpp"

int phQuadratic_Solve(float b, float c, float* outA, float* outB);                           // @ 0x823DA510

bool phEdge_IsNormalBetween(const phVec4* normal, const phVec4* normalA, const phVec4* normalB, const phMat44* matrix,
                            uint8_t reversed, float tolerance);                              // @ 0x8229D6D0

bool phVertex_IsFirstOnEdge(const phVec4* start, const phVec4* direction, float radiusSq, const phVec4* vertex,
                            const phVec4* edge);                                             // @ 0x822B5B28
bool phVertex_TestMovingSphere(const phVec4* start, const phVec4* direction, const phVec4* end, float radiusSq,
                               const phVec4* vertex, float* depth, phVec4* outPoint, phVec4* outNormal);  // @ 0x822B63F8
bool phEdge_TestMovingSphere(const phVec4* start, const phVec4* travel, const phVec4* end, const phVec4* edgeStart,
                             const phVec4* edgeDelta, float radius, float travelLength, const phVec4* normalA,
                             const phVec4* normalB, float* depth, phVec4* outPoint, phVec4* outNormal);   // @ 0x822B6000
bool phOpenEdge_TestMovingSphere(const phVec4* start, const phVec4* travel, const phVec4* end, const phVec4* edgeStart,
                                 const phVec4* edgeDelta, float radius, float travelLength, const phVec4* normal,
                                 float unused, float* depth, phVec4* outPoint, phVec4* outNormal);        // @ 0x822B5C20
