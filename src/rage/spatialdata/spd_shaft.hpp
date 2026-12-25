/**
 * spd_shaft.hpp — what a rectangle of the screen shows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "physics/ph_bound_layout.hpp"

struct cameraViewport;

namespace rage {

/** A rectangle of the screen and its camera. [vtable @ 0x82032F48] */
class spdApical {
public:
    spdApical();
    virtual ~spdApical() = default;                                                 // [0] @ 0x82122750
    virtual void SetCamera(const cameraViewport& viewport, const phMat44& camera);  // [1] @ 0x821226A8
    virtual void SetLeft(float left);                                               // [2] @ 0x82122730
    virtual void SetRight(float right);                                             // [3] @ 0x82122738
    virtual void SetTop(float top);                                                 // [4] @ 0x82122740
    virtual void SetBottom(float bottom);                                           // [5] @ 0x82122748

    alignas(16) float m_left;    // +0x10  in pixels, like the other three
    float   m_right;             // +0x14
    float   m_top;               // +0x18
    float   m_bottom;            // +0x1C
    phMat44 m_view;              // +0x20  inverse of m_camera if that is a rotation
    phMat44 m_viewProjection;    // +0x60
    phMat44 m_worldToCamera;     // +0xA0  inverse of m_camera, without the fourth column
    phMat44 m_camera;            // +0xE0
    phVec4  m_nearPlane;         // +0x120  in the world

private:
    void UpdateMatrices(const cameraViewport& viewport);    // @ 0x823D5160
};
static_assert(sizeof(spdApical) == 0x130, "spdApical");

/** With its planes. A plane is a normal and its distance from the origin along the normal. [vtable @ 0x82032F68] */
class spdShaft : public spdApical {
public:
    enum Plane { kLeft = 2, kRight = 3, kTop = 4, kBottom = 5, kPlaneCount = 6 };  // the first two are unknown

    spdShaft();                                                                      //     @ 0x82122798
    void SetCamera(const cameraViewport& viewport, const phMat44& camera) override;  // [1] @ 0x821228B8
    void SetLeft(float left) override;                                               // [2] @ 0x823D4B68
    void SetRight(float right) override;                                             // [3] @ 0x823D4CE8
    void SetTop(float top) override;                                                 // [4] @ 0x823D4E68
    void SetBottom(float bottom) override;                                           // [5] @ 0x823D4FE8

    float  m_distance;                  // +0x130  of the rectangle that the planes are made from
    float  m_reservedAfterDistance;     // +0x134  purpose unknown
    float  m_tanHalfHorizontal;         // +0x138
    float  m_tanHalfVertical;           // +0x13C
    float  m_reservedAfterTangents;     // +0x140  purpose unknown
    float  m_reservedBeforeWidth;       // +0x144  purpose unknown
    float  m_width;                     // +0x148  of the screen, in pixels
    float  m_height;                    // +0x14C
    phVec4 m_localPlanes[kPlaneCount];  // +0x150  of the camera, which looks along -z
    phVec4 m_planes[kPlaneCount];       // +0x1B0  in the world
    phVec4 m_reservedAfterPlanes[8];    // +0x210  purpose unknown
    phVec4 m_reservedVectors[2];        // +0x290  purpose unknown
    float  m_reservedAfterVectors;      // +0x2B0  purpose unknown
    alignas(16) bool m_isCacheValid;    // +0x2C0  cleared when a plane changes; named by that
    bool   m_reservedFlag;              // +0x2C1  purpose unknown
    bool   m_isParallel;                // +0x2C2  no perspective

private:
    void SetPlane(Plane index, const phVec4& point, const phVec4& parallelNormal, const phVec4& axis);
};
static_assert(sizeof(spdShaft) == 0x2D0, "spdShaft");

} // namespace rage
