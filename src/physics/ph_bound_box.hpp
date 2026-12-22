/**
 * ph_bound_box.hpp — tables and helpers shared by the ph_bound_box*.cpp files.
 * Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

extern const phVec4 kBoxFaceNormals[6];  // @ 0x825CBAE0
extern const phVec4 kBoxCornerSigns[8];  // @ 0x825CBC00
extern const int16_t kBoxEdgeFaces[12][2];    // @ 0x8202CE80
extern const int16_t kBoxEdgeCorners[12][2];  // @ 0x8202CEE0

void phBox_NearestFeature(const phVec4* half, const phVec4* point, int* outFeature, int* outIndex);  // @ 0x822A6A40
int  phBox_NearestFace(const phVec4* half, const phVec4* point);                                     // @ 0x822A6D70
void phBox_CutSpherePath(float t, int face, const phVec4* half, float radius, phVec4* from, phVec4* to, phVec4* delta,
                         int* outFeature, int* outIndex, uint8_t firstContact);                      // @ 0x822A6E20
