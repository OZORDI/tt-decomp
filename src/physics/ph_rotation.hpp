/**
 * ph_rotation.hpp — rotations of vectors and matrices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

struct phMat44;

// These two write the 3x3 part only.
void Matrix_FromUnitAxisAngle(phMat44* matrix, const float* axis, float angle);    // @ 0x820C40A8
void Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);        // @ 0x820C3DA0  axis of any length

// Turn a matrix about its own axis.
void Matrix_RotateLocalX(phMat44* matrix, float angle);    // @ 0x820D05A0
void Matrix_RotateLocalY(phMat44* matrix, float angle);    // @ 0x82111EA0
void Matrix_RotateLocalZ(phMat44* matrix, float angle);    // @ 0x82175D88

void Vector_RotateX(float* vector, float angle);    // @ 0x8223AB00
void Vector_RotateY(float* vector, float angle);    // @ 0x8223AB70

void Matrix_GetEulers(const phMat44* matrix, float* outAngles);    // @ 0x820D0658
