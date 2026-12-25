/**
 * grc_sprite.hpp — pictures that always face the camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * They are drawn between grcBegin(grcdmQuads, 4 * count) and grcEnd. The names are ours.
 */
#pragma once

#include <cstdint>

/** Part of a texture. */
struct grcSpriteFrame {
    float m_left, m_top, m_right, m_bottom;    // texture coordinates
};

/** State of a particle from a point in time on. All values change at a constant rate. */
struct grcSpriteKey {
    float m_time;                  // +0x00
    float m_padding[3];
    float m_color[4];              // +0x10
    float m_colorRate[4];          // +0x20
    float m_halfWidth;             // +0x30
    float m_halfHeight;            // +0x34
    float m_angle;                 // +0x38
    float m_reservedAfterAngle;    // +0x3C  not drawn, purpose unknown
    float m_halfWidthRate;         // +0x40
    float m_halfHeightRate;        // +0x44
    float m_angleRate;             // +0x48
    float m_reservedAfterAngleRate;  // +0x4C  1 in the keys of rmPtxBirth; not drawn, purpose unknown
};
static_assert(sizeof(grcSpriteKey) == 0x50, "grcSpriteKey");

extern grcSpriteFrame        g_grcWholeTexture[1];      // @ 0x825C2ADC
/** The frames of textures with n * n of them, for n from 1 to 8. */
extern const grcSpriteFrame* const g_grcGridFrames[8];  // @ 0x825C2AF0
/** The frames of the current texture. */
extern const grcSpriteFrame* g_grcSpriteFrames;         // @ 0x825C2B10
/** The keys of the particles that are being drawn. How many there can be is not known; the next object leaves room for nine. */
extern grcSpriteKey          g_grcSpriteKeys[9];        // @ 0x82719FE0

/** Takes the directions from the current viewport. Has to be called when the camera has moved. @ 0x8240FE58 */
void grcSprite_SetCamera();
/** @ 0x82410058 */
void grcSprite_Draw(int frame, float angle, float x, float y, float z, float halfWidth, float halfHeight, uint32_t color);
/** With the values that a key gives at a time. @ 0x82410328 */
void grcSprite_DrawKey(int frame, int key, float time, float x, float y, float z);
