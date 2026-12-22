/**
 * camera_viewport.hpp — Projection and matrices of one view
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <cstdint>

#include "rage/misc/rage_cm_types.hpp"

struct cameraMatrix44 {
    float m[4][4];
};

/**
 * cameraViewport — what a camera writes and the renderer reads. The original class
 * name is not known. Constructor at 0x82152BC0, not decompiled.
 *
 * Vectors are rows, so a point is transformed by world, view, projection, screen in
 * that order.
 */
struct cameraViewport {
    ~cameraViewport();                           // inlined in the original

    rage::cmMatrix34 m_unk000;                   // +0x000
    rage::cmMatrix34 m_camera;                   // +0x040
    cameraMatrix44   m_world;                    // +0x080
    cameraMatrix44   m_unk0C0;                   // +0x0C0
    cameraMatrix44   m_worldView;                // +0x100
    cameraMatrix44   m_worldViewProjection;      // +0x140
    cameraMatrix44   m_cameraToWorld;            // +0x180  m_camera with a (0, 0, 0, 1) column
    cameraMatrix44   m_view;                     // +0x1C0  the inverse of m_cameraToWorld
    cameraMatrix44   m_viewFlippedZ;             // +0x200  m_view with z negated
    cameraMatrix44   m_projection;               // +0x240
    cameraMatrix44   m_worldToScreen;            // +0x280
    cameraMatrix44   m_screen;                   // +0x2C0
    float            m_unk300[2];                // +0x300
    float            m_widthFraction;            // +0x308  part of m_width that is used
    float            m_heightFraction;           // +0x30C  part of m_height that is used
    float            m_unk310[4];                // +0x310
    float            m_unk320;                   // +0x320  part of the derived aspect ratio
    float            m_unk324;                   // +0x324  part of the derived aspect ratio
    uint8_t          m_unk328[8];
    int32_t          m_width;                    // +0x330
    int32_t          m_height;                   // +0x334
    float            m_fieldOfView;              // +0x338  vertical, degrees
    float            m_aspectRatio;              // +0x33C  0 = derive it, see GetAspectRatio
    float            m_nearClip;                 // +0x340
    float            m_farClip;                  // +0x344
    float            m_tanHalfVertical;          // +0x348
    float            m_tanHalfHorizontal;        // +0x34C
    float            m_scaleX;                   // +0x350
    float            m_scaleY;                   // +0x354
    float            m_offsetX;                  // +0x358
    float            m_offsetY;                  // +0x35C
    bool             m_unk360;                   // +0x360  set by everything that sets a perspective
    uint8_t          m_unk361[3];
    float            m_sideNormals[2][2];        // +0x364  (±cos, -sin) of half the horizontal angle
    float            m_topBottomNormals[2][2];   // +0x374  the same for the vertical angle
    uint8_t          m_unk384[0xC];

    float GetAspectRatio() const;                              // @ 0x82143E98
    void  UpdatePerspective();                                 // @ 0x82153598
    void  UpdateMatrices();                                    // @ 0x82153070
    void  SetCameraMatrix(const rage::cmMatrix34* pMatrix);    // @ 0x821539F0

    /** Sets the four values and updates the projection. Inlined in the original. */
    void SetPerspective(float fieldOfView, float aspectRatio, float nearClip, float farClip);
};
static_assert(sizeof(cameraViewport) == 0x390, "cameraViewport size");

/** The part of the gameLoop object (rage/game_loop_types.h) that is read here. */
struct displaySettings {
    uint8_t m_unk000[0x200];
    int32_t m_aspectMode;    // +0x200  0 = 1:1, 1 = 4:3, 2 = 8:7, 3 = 16:9
    float   m_aspectScale;   // +0x204
};

/** Aspect ratio of the display. @ 0x82228EA0 */
float GetDisplayAspectRatio(const displaySettings* pSettings);
