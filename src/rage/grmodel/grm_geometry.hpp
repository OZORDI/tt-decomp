/**
 * grm_geometry.hpp — Vertices and indices of a part of a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "graphics/d3d_device.hpp"
#include "graphics/grc_vertex_buffer.hpp"
#include "platform/layout.h"
#include "rage/resource_pointer.hpp"

namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;
struct mshMaterial;

/**
 * Settings for vertices that are made from a mesh, one bit each. The original has 8 sets of 27 bits, which are always
 * changed together; only the first is read.
 */
class grmVertexOptions {
public:
    enum Option {
        kNoNormals = 0,
        kPackedNormals = 1,         // 32 bits instead of 3 numbers; tangents and binormals too
        kHalfTexCoords = 2,         // 16-bit numbers
        kNoTexCoords0 = 3,          // 8, one for each channel
        kNoTangents0 = 11,          // 8
        kNoBinormals0 = 19,         // 8; then the tangent has a fourth number
        kCount = 27,
    };
    static constexpr int kSetCount = 8;

    /** Without binormals and with packed normals. @ 0x8257BDD8 */
    grmVertexOptions();

    /** Changes option first + index. @ 0x820F3AB0 */
    void Set(int first, int index, bool isOn);
    bool IsSet(int option) const { return (m_sets[0][option >> 5] & 1u << (option & 31)) != 0; }
    bool HasPackedNormals() const { return IsSet(kPackedNormals); }    // @ 0x820F3C10
    bool HasHalfTexCoords() const { return IsSet(kHalfTexCoords); }    // @ 0x820F3C30

private:
    uint32_t m_sets[kSetCount][1];
};
extern grmVertexOptions g_grmVertexOptions;    // @ 0x82607A64

/**
 * A declaration for vertices whose channels come from one or two streams. Declarations are shared: release
 * it with grmReleaseDeclaration. @ 0x820F48B0
 */
D3DVertexDeclaration* grmGetDeclaration(const grcFvf* pFormat0, const grcFvf* pFormat1);
/** @ 0x820F4B68 */
void grmReleaseDeclaration(D3DVertexDeclaration* pDeclaration);
/** Forgets all declarations. @ 0x820F4D38 */
void grmClearDeclarations();
/** Whether all of them were released. */
bool grmHasDeclarations();

/** Index buffers have no constructor of their own for resources. */
void ConstructInResource(grcIndexBuffer* pBuffer, const grcResourceMap& map);

/** The buffers of a part of a model. 72 bytes. */
struct grmGeometryBuffers {
    static constexpr int kMaxFrames = 4;

    // If a shader transforms the vertices and writes them to memory, there is one for each frame that the GPU may be
    // working on. Otherwise only the first is used.
    rage::ResourceOwner<grcVertexBuffer> m_pVertices[kMaxFrames];          // +0x00
    rage::ResourceOwner<grcIndexBuffer>  m_pIndices[kMaxFrames];           // +0x10
    uint32_t                             m_exportAddresses[kMaxFrames];    // +0x20  of the vertices, for that shader
    rage::ResourceOwner<grcVertexBuffer> m_pSource;                        // +0x30  the vertices that it reads
    uint16_t                             m_vertexCount;                    // +0x34
    uint16_t                             m_indexCount;                     // +0x36
    uint16_t*                            m_pBones;            // +0x38  the bone for each matrix of the shader
    uint16_t                             m_stride;            // +0x3C
    uint16_t                             m_boneCount;         // +0x3E
    uint16_t                             m_primitiveType;     // +0x40  D3DPRIMITIVETYPE
    uint16_t                             m_primitiveCount;    // +0x42
    int32_t                              m_exportStride;      // +0x44  vectors that the shader writes for a vertex

    grmGeometryBuffers();
    /** For an object that a resource file already filled in. */
    explicit grmGeometryBuffers(const grcResourceMap& map) { map.Fixup(m_pBones); }
    ~grmGeometryBuffers();    // @ 0x820EC5D0

    /** Packs the vertices of a mesh and makes one strip of all its strips. @ 0x820EDF20 */
    void Build(const mshMaterial& material, int boneCount, const grcFvf& format, bool isMemExport);
    /** The vertices that a shader writes have this format, not that of the mesh. @ 0x820EE5E8 */
    void SetExportFormat(const grcFvf& format);

    /** Transforms the vertices for the current frame. The parameter is not used. @ 0x820EE7D8 */
    void Export(uint32_t frame);
    /** @ 0x820EE6E8 */
    void Draw(int frame, const grcVertexBuffer* pSecondStream, bool usesSource);
};

/** Part of a model that is drawn with one shader. 40 bytes. */
struct grmGeometry {
    rage::ResourceOwner<grmGeometryBuffers> m_pBuffers;    // +0x00
    D3DVertexDeclaration*                   m_pDeclaration;          // +0x04
    D3DVertexDeclaration*                   m_pExportDeclaration;    // +0x08  for what a shader writes, if it differs
    grcFvf                                  m_format;                // +0x0C
    rage::ResourcePointer<grcVertexBuffer>  m_pSecondStream;         // +0x20
    uint8_t                                 m_exportFrame;         // +0x24  frame of the last transformation
    bool                                    m_bUsesFrames;         // +0x25  those of g_grmMemExportFrame are drawn
    bool                                    m_bMemExport;          // +0x26
    bool                                    m_bHasExportFormat;    // +0x27

    grmGeometry();                                  // @ 0x820F0E00
    explicit grmGeometry(const grcResourceMap& map);
    ~grmGeometry();

    /** boneCount 0 = not skinned. pExportFormat is null if it is that of the mesh. @ 0x820EDCD8 */
    void Build(const mshMaterial& material, int boneCount, int index, int unused, bool isMemExport,
               const grcFvf* pExportFormat);
    void Draw() const;    // @ 0x820EE910
    /** Does without a shader what grmGeometryBuffers::Export does with one. @ 0x820EC7D8 */
    void SkinOnCpu(const float (*pMatrices)[16], int matrixCount);

    /** The channels that a mesh has, in the usual formats. @ 0x820ED838 */
    static void GetFormat(const mshMaterial& material, int boneCount, grcFvf& format);

    /** Copies the buffers of the first frame for the others. @ 0x820EC880 */
    void CreateFrames();
    /** Makes normals and tangents that fit the positions. The vertices stay locked. @ 0x820EC9F0 */
    void ComputeNormals();
};

extern int32_t g_grmMemExportFrameCount;  // @ 0x825C9A6C  copies of the vertices that shaders write to memory

TT_ASSERT_SIZE(grmGeometryBuffers, 72);
TT_ASSERT_SIZE(grmGeometry, 40);

extern uint32_t g_grmMemExportFrame;  // @ 0x8260634C
extern uint32_t g_grmWriteFrame;  // @ 0x82606348  the frame whose vertices the CPU writes; the next g_grmMemExportFrame
