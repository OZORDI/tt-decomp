/**
 * glsl_translator.hpp — turns the shaders of the console into GLSL
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. XenosRecomp (tools/XenosRecomp) writes a shader as HLSL; its expressions are read here with
 * their types and written again as GLSL, which has fewer conversions and other comparisons. That happens while the game runs:
 * the graphics driver compiles the text, so there is no library of shaders to make before.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace opengl {

/** Binding points in the shaders. */
constexpr uint32_t kVertexConstantsBinding = 0, kPixelConstantsBinding = 1, kSharedConstantsBinding = 2;
constexpr uint32_t kIndexedVerticesUnit = 32;       // of texture buffers: 8, by usage index of the position

/** The uniform block SharedConstants, in the layout std140. */
struct SharedConstants {
    struct IndexedVertices {
        uint32_t m_first, m_stride;     // in words of the storage buffer; stride 0: there are none
        uint32_t m_reserved[2];
    };
    uint32_t        m_alphaTest;        // 0: none, else 8 + D3DCMPFUNC: less, equal and greater are its bits
    uint32_t        m_booleans;
    uint32_t        m_integerTexCoords, m_integerNormals;       // bits by usage index, see swapFloats
    uint32_t        m_integerBinormals, m_integerTangents, m_integerBlendWeights;
    uint32_t        m_isClipPlaneEnabled;
    float           m_positionOffset[2];                        // times w
    float           m_positionScale[2];
    float           m_clipPlane[4];
    float           m_alphaThreshold;
    uint32_t        m_reserved[3];
    IndexedVertices m_indexedVertices[8];                       // by usage index of the position
};
static_assert(sizeof(SharedConstants) == 208, "the layout in the shaders");

enum class SamplerKind : uint8_t { k2D, k3D, kCube };

struct GlslShader {
    struct Sampler {
        uint8_t     m_slot;             // also the binding point
        SamplerKind m_kind;
    };
    std::string          m_text;
    std::vector<Sampler> m_samplers;
    uint32_t             m_indexedVertices;             // that it reads: a bit for each usage index
    std::vector<uint8_t> m_inputs;      // of a vertex shader: by location, the number in USAGE_LOCATIONS of XenosRecomp
};

/** Throws std::runtime_error if the shader has something that is not known. */
GlslShader TranslateShader(const void* pContainer, size_t size);

}  // namespace opengl
