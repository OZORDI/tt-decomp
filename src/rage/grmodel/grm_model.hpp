/**
 * grm_model.hpp — Models: geometry and which shader draws which part
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "graphics/d3d_device.hpp"

extern "C" void rage_free(void* pointer);    // @ 0x820C00C0

struct grmMatrixSet;
struct grmMemExportBuffers;

/** Part of a model that is drawn with one shader. 40 bytes. */
struct grmGeometry {
    grmMemExportBuffers*  m_pMemExport;             // +0x00  null = the vertices are transformed for each pass
    D3DVertexDeclaration* m_pDeclaration;           // +0x04
    D3DVertexDeclaration* m_pMemExportDeclaration;  // +0x08  for the transformed vertices
    uint32_t              m_unk0C;                  // +0x0C
    uint16_t              m_unk10[6];               // +0x10
    uint8_t               m_unk1C[4];               // +0x1C
    uint32_t              m_unk20;                  // +0x20
    uint8_t               m_memExportFrame;         // +0x24  buffer that was filled last
    bool                  m_bUsesMemExport;         // +0x25
};

/** [vtable @ 0x8202F3B4] */
class grmModel {
public:
    virtual ~grmModel() { rage_free(m_pShaderIndices); }                                          // [0] @ 0x820F0E78
    virtual void Draw(int geometry) const = 0;                                                    // [1]
    /** Sends the matrices of the bones that a part uses. */
    virtual void SetMatrices(int geometry, const grmMatrixSet* pMatrices, int matrixCount) const = 0;  // [2]
    virtual void vfn_3() = 0;                                                                     // [3]

    grmGeometry* m_pGeometries;     // +0x04
    float      (*m_pSpheres)[4];    // +0x08  bounding spheres: of everything, then of each part
    uint16_t*    m_pShaderIndices;  // +0x0C  for each part, index in the shader group
};
