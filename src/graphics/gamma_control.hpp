/**
 * gamma_control.hpp — Brightness of the picture
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/data/dat_base.hpp"

/**
 * Turns the brightness option into the gamma ramp of the device. [vtable @ 0x820346E4]
 */
class pongGammaControl : public rage::datBase {
public:
    pongGammaControl();                   // @ 0x8214AD18
    ~pongGammaControl() override = default;   // [0]

    /** Changes the ramp if the option has changed. @ 0x8214AE00 */
    void Update();
    /** Draws the three curves of the ramp as lines. @ 0x8214B028 */
    static void DrawCurves();

    int32_t m_brightness = -1;            // +0x04  option that the ramp is for
    bool    m_drawsCurves = false;        // +0x08
    float   m_gammaDark = 0.9f;           // +0x0C  for option 0
    float   m_gammaBright = 1.6f;         // +0x10  for option 10
    float   m_gammaNormal = 1.0f;         // +0x14  for option 5
    bool    m_bUsesFixedGamma = false;    // +0x18
    float   m_fixedGamma = 1.0f;          // +0x1C
    bool    m_bIsLinear = false;          // +0x20  no correction; the ramp is then sent every time
};
