/**
 * ph_mesh_inertia.hpp — mass and inertia of a closed polygon mesh.
 */
#pragma once

#include "ph_bound_layout.hpp"

void phTriangle_Inertia(phVec4* corners, float* xx, float* yy, float* zz, float* xy, float* xz,
                        float* yz);  // @ 0x82411730
void phMesh_MassAndInertia(float density, const phVec4* vertices, const phPolygonLayout* polygons, int polygonCount,
                           const phVec4* center, float* outMass, float* outInertia);  // @ 0x82411C18
