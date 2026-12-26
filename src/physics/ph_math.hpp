/**
 * ph_math.hpp — scalar, vector and matrix helpers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Matrices are rows of four floats.
 */
#pragma once

struct phMat44;
struct phVec4;

/** atan2f, but zero when both arguments are zero. @ 0x820D0550 */
float ph_Atan2fSafe(float y, float x);
/** Quarter of a sine: 0 up to t = 0, 1 from t = 1 on. @ 0x820CB6A0 */
float ph_ClampAndSin(float t);
void ph_SinCos(float* outCos, float* outSin, float angle);    // @ 0x820D04F0

void phVec4Zero(void* vector);                 // @ 0x820C3AB0
float phVec3MagSquared(const float* vector);   // @ 0x820C3AC0
void ph_MoveTowardTarget2D(void* position, const float* target, float speed, float timeStep);    // @ 0x820C9CF8
/** Raises components smaller than 1/20 of the largest one to that value. @ 0x824119A0 */
void phVec3_LimitAspectRatio(float* vector);
void phVec3_InvertSafe(float* out, const float* vector);    // @ 0x82296CA8

// Rotations about one axis. They write the 3x3 part only.
void ph_BuildRotationMatrixX(void* outMatrix, float angle);    // @ 0x820C3F10
void ph_BuildRotationMatrixY(void* outMatrix, float angle);    // @ 0x820C3F98
void ph_BuildRotationMatrixZ(void* outMatrix, float angle);    // @ 0x820C4020

void phMatrix33_Multiply(float* out, const float* a, const float* b);                        // @ 0x820D4F88  out = a * b
void phMatrix33TransposeMultiply(float* out, const float* a, const float* b);                // @ 0x82296D20
void phMatrix34TransposeMultiply(float* matrix, const float* parent);                        // @ 0x821181C8
void phMatrix34_MultiplyTranspose(float* out, const float* matrix, const float* parent);     // @ 0x8211CC88
void phMatrix33_ScaleInFrame(const float* matrix, const float* scale, float* out);           // @ 0x82411A68
bool phMatrix33_IsOrthonormal(const phMat44* matrix, float unusedTolerance);                 // @ 0x820FE710
void phMatrix33_TurnTowards(phMat44* matrix, const phVec4* from, const phVec4* to);          // @ 0x820FE860

extern phVec4 g_zeroVector;  // @ 0x8261A0C0  used here as the zero vector
