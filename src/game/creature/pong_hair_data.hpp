/**
 * pong_hair_data.hpp - look of a creature's hair
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/grmodel/grm_shader_group.hpp"
#include "rage/parFileIO.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

class pongDrawable;
struct grcVertexBuffer;
namespace rage { struct cmMatrix34; }

/** Vtable @ 0x820284F4. The values are in "$/tune/character/<name>.hairTune". */
struct pongHairData : rage::parFileIO {
    /** For an object that was loaded as a resource. @ 0x820D03E8 */
    explicit pongHairData(const rage::ResourceMap& map);
    ~pongHairData() override = default;            // [0] @ 0x820CFC08
    void RegisterFields(void* parser) override;    // [3] @ 0x820CFC68
    const char* GetDirectory() const override { return "$/tune/character"; }  // [6] @ 0x820CFBE8
    const char* GetFileType() const override { return "hairTune"; }           // [7] @ 0x820CFBF8

    /** Gives the values to the shaders of a creature. @ 0x820CFE20 */
    void SetShaderVars(grmShaderGroup& shaders) const;
    /** Draws a creature with hair for one of the buckets of its shaders. @ 0x820CFF60 */
    void Draw(pongDrawable& drawable, const rage::cmMatrix34& matrix, int bucket, int unused) const;

    uint32_t m_reservedAtStart;          // +0x08  only cleared, purpose unknown
    bool     m_drawsTwice;               // +0x0C  long hair: first its depth, then its color
    float    m_primaryShift;             // +0x10
    float    m_secondaryShift;           // +0x14
    float    m_midTanShiftScale;         // +0x18
    float    m_tanShiftScale;            // +0x1C
    float    m_noiseScale;               // +0x20
    FXLConstant m_diffuseColor;          // +0x30
    FXLConstant m_specularColor1;        // +0x40
    FXLConstant m_specularColor2;        // +0x50
    float    m_specExp1;                 // +0x60
    float    m_specExp2;                 // +0x64
    uint8_t  m_reservedAfterSpecExp[0x0C];  // +0x68  purpose unknown
    float    m_normalShift;              // +0x74

    // The parameters of the shaders for the values above; 0 = none.
    grmShaderGroupVar m_primaryShiftVar;      // +0x78
    grmShaderGroupVar m_secondaryShiftVar;    // +0x7C
    grmShaderGroupVar m_midTanShiftScaleVar;  // +0x80
    grmShaderGroupVar m_tanShiftScaleVar;     // +0x84
    grmShaderGroupVar m_noiseScaleVar;        // +0x88
    grmShaderGroupVar m_diffuseColorVar;      // +0x8C
    grmShaderGroupVar m_specularColor1Var;    // +0x90
    grmShaderGroupVar m_specularColor2Var;    // +0x94
    grmShaderGroupVar m_specExp1Var;          // +0x98
    grmShaderGroupVar m_specExp2Var;          // +0x9C
    uint8_t           m_reservedAfterSpecExpVars[0x0C];  // +0xA0  purpose unknown
    grmShaderGroupVar m_normalShiftVar;       // +0xAC

    // The hair is drawn as a number of shells around the head. These change for each shell.
    grmShaderGroupVar m_shellOffsetVar;       // +0xB0
    grmShaderGroupVar m_shellOpacityVar;      // +0xB4  1 at the head, falling with the third power
    grmShaderGroupVar m_shellFractionVar;     // +0xB8  0 at the head, 1 at the last shell
    uint32_t          m_reservedAfterShellVars;  // +0xBC  purpose unknown
    grmShaderGroupVar m_shellFraction2Var;    // +0xC0  gets the same
    grmShaderGroupVar m_hasVerticesVar;       // +0xC4  1 if m_vertices are used, otherwise 0
    int32_t  m_shellCount;               // +0xC8  near the camera
    int32_t  m_shellPixelRegisters;      // +0xCC  see pongGraphicsManager::SetPixelRegisters
    float    m_hairShellScale;           // +0xD0  thickness of the hair in thousandths
    uint32_t m_reservedAfterShellScale;  // +0xD4  purpose unknown
    bool     m_drawsShells;              // +0xD8
    bool     m_drawsOtherBuckets;        // +0xD9
    grcVertexBuffer* m_vertices;         // +0xDC  second stream of the model with the hair
    void*    m_pReservedAfterVertices;   // +0xE0  only moved to its new address, purpose unknown
};
