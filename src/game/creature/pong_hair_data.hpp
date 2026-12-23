/**
 * pong_hair_data.hpp - look of a creature's hair
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/parFileIO.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

struct grcVertexBuffer;

/** Vtable @ 0x820284F4. The values are in "$/tune/character/<name>.hairTune". */
struct pongHairData : rage::parFileIO {
    /** For an object that was loaded as a resource. @ 0x820D03E8 */
    explicit pongHairData(const rage::ResourceMap& map);
    ~pongHairData() override = default;            // [0] @ 0x820CFC08
    void RegisterFields(void* parser) override;    // [3] @ 0x820CFC68
    const char* GetDirectory() const override { return "$/tune/character"; }  // [6] @ 0x820CFBE8
    const char* GetFileType() const override { return "hairTune"; }           // [7] @ 0x820CFBF8

    uint32_t m_unk08;                    // +0x08
    uint8_t  m_pad0C[4];                 // +0x0C
    float    m_primaryShift;             // +0x10
    float    m_secondaryShift;           // +0x14
    float    m_midTanShiftScale;         // +0x18
    float    m_tanShiftScale;            // +0x1C
    float    m_noiseScale;               // +0x20
    uint8_t  m_pad24[0x0C];              // +0x24
    alignas(16) float m_diffuseColor[4];  // +0x30
    float    m_specularColor1[4];        // +0x40
    float    m_specularColor2[4];        // +0x50
    float    m_specExp1;                 // +0x60
    float    m_specExp2;                 // +0x64
    uint8_t  m_pad68[0x0C];              // +0x68
    float    m_normalShift;              // +0x74
    uint8_t  m_pad78[0x58];              // +0x78
    float    m_hairShellScale;           // +0xD0
    uint8_t  m_padD4[8];                 // +0xD4
    grcVertexBuffer* m_vertices;                 // +0xDC
    void*    m_unkE0;                    // +0xE0
};
