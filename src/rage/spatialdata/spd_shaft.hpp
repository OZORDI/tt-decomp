/**
 * spd_shaft.hpp — what a rectangle of the screen shows: rage::spdApical, and with its planes rage::spdShaft
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Structures have the layout of the original, with 32-bit pointers.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"

struct cameraViewport;

namespace rage {

/** rage::spdApical [vtable @ 0x82032F48]: a rectangle of the screen and its camera. */
struct spdApicalLayout {
    uint32_t m_pVtable;          // +0x00
    uint8_t  m_unk04[0x0C];      // +0x04
    float    m_left;             // +0x10  in pixels, like the other three
    float    m_right;            // +0x14
    float    m_top;              // +0x18
    float    m_bottom;           // +0x1C
    phMat44  m_view;             // +0x20  inverse of m_camera if that is a rotation
    phMat44  m_viewProjection;   // +0x60
    phMat44  m_worldToCamera;    // +0xA0  inverse of m_camera, without the fourth column
    phMat44  m_camera;           // +0xE0
};
static_assert(sizeof(spdApicalLayout) == 0x120, "spdApicalLayout");

/** rage::spdShaft [vtable @ 0x82032F68]. A plane is a normal and its distance from the origin along the normal. */
struct spdShaftLayout : spdApicalLayout {
    enum Plane { kLeft = 2, kRight = 3, kTop = 4, kBottom = 5, kPlaneCount = 6 };  // the first two are unknown

    phVec4  m_nearPlane;                // +0x120  in the world
    float   m_distance;                 // +0x130  of the rectangle that the planes are made from
    float   m_unk134;                   // +0x134
    float   m_tanHalfHorizontal;        // +0x138
    float   m_tanHalfVertical;          // +0x13C
    float   m_unk140;                   // +0x140
    float   m_unk144;                   // +0x144
    float   m_width;                    // +0x148  of the screen, in pixels
    float   m_height;                   // +0x14C
    phVec4  m_localPlanes[kPlaneCount];  // +0x150  of the camera, which looks along -z
    phVec4  m_planes[kPlaneCount];      // +0x1B0  in the world
    phVec4  m_unk210[8];                // +0x210
    phVec4  m_unk290[2];                // +0x290
    float   m_unk2B0;                   // +0x2B0
    uint8_t m_unk2B4[0x0C];             // +0x2B4
    uint8_t m_unk2C0;                   // +0x2C0  cleared when a plane changes
    uint8_t m_unk2C1;                   // +0x2C1
    uint8_t m_isParallel;               // +0x2C2  no perspective
    uint8_t m_unk2C3[0x0D];             // +0x2C3
};
static_assert(sizeof(spdShaftLayout) == 0x2D0, "spdShaftLayout");

void* spdApical_Delete(spdApicalLayout* apical, uint32_t flags);                        // slot 0 @ 0x82122750
void  spdApical_SetCamera(spdApicalLayout* apical, const cameraViewport* viewport,  // slot 1 @ 0x821226A8
                          const phMat44* camera);
void  spdApical_SetLeft(spdApicalLayout* apical, float left);                           // slot 2 @ 0x82122730
void  spdApical_SetRight(spdApicalLayout* apical, float right);                         // slot 3 @ 0x82122738
void  spdApical_SetTop(spdApicalLayout* apical, float top);                             // slot 4 @ 0x82122740
void  spdApical_SetBottom(spdApicalLayout* apical, float bottom);                       // slot 5 @ 0x82122748

void  spdShaft_Constructor(spdShaftLayout* shaft);                                      // @ 0x82122798
void  spdShaft_SetCamera(spdShaftLayout* shaft, const cameraViewport* viewport,  // slot 1 @ 0x821228B8
                         const phMat44* camera);
void  spdShaft_SetLeft(spdShaftLayout* shaft, float left);                              // slot 2 @ 0x823D4B68
void  spdShaft_SetRight(spdShaftLayout* shaft, float right);                            // slot 3 @ 0x823D4CE8
void  spdShaft_SetTop(spdShaftLayout* shaft, float top);                                // slot 4 @ 0x823D4E68
void  spdShaft_SetBottom(spdShaftLayout* shaft, float bottom);                          // slot 5 @ 0x823D4FE8

} // namespace rage
