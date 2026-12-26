/**
 * fx_light_shaft_tune.hpp — Settings of a shaft of light, from "tune/level/<level>_light_shafts.xml"
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/data/xml_data_node.hpp"
#include "rage/misc/rage_cm_types.hpp"

/** fxLightShaftTune — vtable 0x8206A634, 0xC0 bytes. The names of the fields are those in the file. */
class fxLightShaftTune : public rage::xmlNodeStruct {
public:
    /** The w of the vectors with three values stays as it is. @ 0x823797F0 */
    fxLightShaftTune() {
        m_lookAtPos.x = m_lookAtPos.y = m_lookAtPos.z = 0.0f;
        m_nearSize.x = m_nearSize.y = 0.3f;
        m_nearSize.z = 0.0f;
        m_farSize.x = m_farSize.y = 1.95f;
        m_farSize.z = 7.59f;
    }
    ~fxLightShaftTune() override = default;             // [0]  @ 0x82379590
    bool IsType(uint32_t typeId) const override;        // [20] @ 0x82379920
    void AddValues() override;                     // [21] @ 0x823799E0
    const char* GetTypeName() const override { return "fxLightShaftTune"; }     // [22] @ 0x82379968

    rage::cmVec4 m_lookAtPos;                           // +0x10  "m_lookAtPos"
    /** Its translation is "m_pos_d", where the light is. The axes are not read. */
    rage::Matrix34 m_matrix = {{{1.0f, 0.0f, 0.0f, 0.0f},
                                  {0.0f, 1.0f, 0.0f, 0.0f},
                                  {0.0f, 0.0f, 1.0f, 0.0f},
                                  {0.0f, 9.4f, 0.0f, 0.0f}}};       // +0x20
    float        m_lightFalloffDist = 3.21f;            // +0x60  not used, see m_farSize
    float        m_lightFalloffExp = 2.34f;             // +0x64
    float        m_sampleColorMod = 1.0f;               // +0x68
    rage::cmVec4 m_ptxColorMod = {0.84f, 0.84f, 1.0f, 1.0f};    // +0x70
    float        m_noiseScale = 0.234f;                 // +0x80
    float        m_spotlightWidth = 0.145f;             // +0x84
    float        m_spotlightHeight = 0.145f;            // +0x88
    rage::cmVec4 m_nearSize;                            // +0x90
    rage::cmVec4 m_farSize;                             // +0xA0
    bool         m_fullBillboard = false;               // +0xB0  turned to the camera, not only around the y axis
    bool         m_useSinglePlane = true;               // +0xB1
    bool         m_alignNearClipPlaneToXAxis = false;   // +0xB2
    bool         m_ortho = false;                       // +0xB3  parallel light
    bool         m_useSquareCookie = false;             // +0xB4  else a round one
};
