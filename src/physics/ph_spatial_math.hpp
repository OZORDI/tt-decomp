/**
 * ph_spatial_math.hpp — six-dimensional vectors and matrices of the
 * articulated bodies.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A motion (velocity, change of velocity) holds the angular part first, a
 * force or impulse the linear part. Row n of one is thus multiplied with row n
 * of the other to get a power, and all functions below work on both kinds.
 */
#pragma once

#include <stdint.h>

#include "ph_collider_math.hpp"

namespace rage {

/** Motion: angular and linear part of a velocity. */
struct phSpatialVector {
    phVec4 m_angular;  // +0x00
    phVec4 m_linear;   // +0x10
};

/** Force, impulse or momentum on a link; the moment is about the collider's position. */
struct phLinkForce {
    phVec4 m_linear;   // +0x00
    phVec4 m_angular;  // +0x10
};

/**
 * Symmetric 6x6 matrix of 3x3 blocks, each with its columns in the vectors'
 * lanes. The fourth row of a block has no meaning.
 *
 *     first'  = transpose(m_cross) * first + m_upper * second
 *     second' = m_lower * first + m_cross * second
 *
 * An inertia turns a motion into a force, its inverse a force into a motion.
 */
struct phSpatialMatrix {
    phMat44 m_upper;  // +0x00  mass in an inertia
    phMat44 m_cross;  // +0x40
    phMat44 m_lower;  // +0x80  angular inertia in an inertia

    void Copy(const phSpatialMatrix& other);                                 // @ 0x82255F10
    void Add(const phSpatialMatrix& other);                                  // @ 0x82255478
    void SubtractFrom(const phSpatialMatrix& other);                         // @ 0x82255558
    void SetOuterProduct(const phLinkForce& force, float scale);             // @ 0x8225B710
    void GetTranslated(phSpatialMatrix* out, const phVec4* offset) const;    // @ 0x82254568
    void GetInverse(phSpatialMatrix* out) const;                             // @ 0x8225B498
    void Multiply(const phVec4* in, phVec4* out) const;                      // @ 0x822556E0

    void Transform(const phSpatialVector& in, phLinkForce* out) const { Multiply(&in.m_angular, &out->m_linear); }
    void Transform(const phLinkForce& in, phSpatialVector* out) const { Multiply(&in.m_linear, &out->m_angular); }
};
static_assert(sizeof(phSpatialMatrix) == 0xC0, "phSpatialMatrix");

inline phSpatialVector operator+(const phSpatialVector& a, const phSpatialVector& b) {
    return {a.m_angular + b.m_angular, a.m_linear + b.m_linear};
}

inline phSpatialVector operator-(const phSpatialVector& a, const phSpatialVector& b) {
    return {a.m_angular - b.m_angular, a.m_linear - b.m_linear};
}

inline phSpatialVector operator*(const phSpatialVector& v, float s) {
    return {v.m_angular * s, v.m_linear * s};
}

inline phLinkForce operator+(const phLinkForce& a, const phLinkForce& b) {
    return {a.m_linear + b.m_linear, a.m_angular + b.m_angular};
}

inline phLinkForce operator-(const phLinkForce& a, const phLinkForce& b) {
    return {a.m_linear - b.m_linear, a.m_angular - b.m_angular};
}

inline phLinkForce operator*(const phLinkForce& v, float s) {
    return {v.m_linear * s, v.m_angular * s};
}

inline phSpatialVector phZeroMotion() {
    return {phSplat(0.0f), phSplat(0.0f)};
}

inline phLinkForce phZeroForce() {
    return {phSplat(0.0f), phSplat(0.0f)};
}

/** Power of a force along a motion. */
inline float phSpatialDot(const phSpatialVector& motion, const phLinkForce& force) {
    return phDot3(motion.m_angular, force.m_angular) + phDot3(motion.m_linear, force.m_linear);
}

/** The matrix m with m * u = u x v. */
inline phMat44 phCrossMatrix(const phVec4& v) {
    return {{{0.0f, v.z, -v.y, 0.0f}, {-v.z, 0.0f, v.x, 0.0f}, {v.y, -v.x, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}}};
}

/** Exchanges rows and columns of the 3x3 part in place; the fourth row stays. */
inline void phTranspose3(phMat44* m) {
    phTransposeRotation(m, phMat44(*m));
}

void phSpatialVector_Cross(phSpatialVector* inOut, const phVec4* other);  // @ 0x822553B8

} // namespace rage

void Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);    // @ 0x820C3BC8  matrix = matrix * right
void phMatrix33_Multiply(float* out, const float* a, const float* b);  // @ 0x820D4F88  out = a * b
void phMat44_InvertOrthonormalInPlace(phMat44* matrix);                // @ 0x8233ED10  rotation and translation
void phMatrix33_InvertSymmetric(const phMat44* in, phMat44* out);      // @ 0x8225B7E0
void phMatrix33_InvertPositive(float* matrix, int stride);             // @ 0x82350808
bool phMatrix33_SolveRows(const phMat44* rows, const phVec4* target, phVec4* out);  // @ 0x822509B0
void Matrix_RotationBetween(phMat44* out, const phVec4* from, const phVec4* to);    // @ 0x8225B1F8
void Vector_GetPerpendicular(const phVec4* axis, phVec4* out);          // @ 0x8225B128
void Vector_GetPerpendicularPair(const phVec4* axis, phVec4* outFirst, phVec4* outSecond);  // @ 0x8225AFF8
void Vector_GetTangents(const phVec4* axis, phVec4* outFirst, phVec4* outSecond);         // @ 0x8223A978
