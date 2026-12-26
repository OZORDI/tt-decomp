/**
 * grc_vertex_buffer.hpp — Vertex and index buffers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "graphics/d3d_device.hpp"
#include "graphics/grc_vertex_format.hpp"
#include "platform/platform.h"
#include "rage/at_array.hpp"
#include "rage/resource_pointer.hpp"

using grcResourceMap = rage::ResourceMap;

struct grcVector2 {
    float x, y;
};
struct grcVector3 {
    float x, y, z;
};
struct alignas(16) grcVector4 {
    float x, y, z, w;
};

class mshSerializer;

/** The bones that move a vertex. 32 bytes. */
struct grcMeshBinding {
    int32_t m_indices[4];    // +0x00
    float   m_weights[4];    // +0x10

    void Serialize(mshSerializer& s);    // @ 0x82131D10
};

struct alignas(16) grcMeshTangents {
    float m_tangent[4];     // +0x00
    float m_binormal[4];    // +0x10
};

/** A vertex of a mesh, before it is packed for the GPU. 224 bytes. */
struct alignas(16) grcMeshVertex {
    float           m_position[4];      // +0x00
    grcMeshBinding  m_binding;          // +0x10
    float           m_normal[4];        // +0x30
    float           m_diffuse[4];       // +0x40
    int32_t         m_texCoordCount;    // +0x50
    int32_t         m_tangentCount;     // +0x54
    float           m_texCoords[8][2];  // +0x58
    grcMeshTangents m_tangents[1];      // +0xA0  there is room for one, although the counts allow more
    int32_t         m_reservedNumber;     // +0xC0  in mesh files from version 7 on, purpose unknown
    float           m_reservedVector[4];  // +0xC4  the same

    grcMeshVertex();                                         // @ 0x8212B5B0
    grcMeshVertex& operator=(const grcMeshVertex& other);    // @ 0x8212B750

    void Serialize(mshSerializer& s);    // @ 0x82130B68
};

struct grcVertexBuffer;

/** For each vertex, the others at the same position. */
struct grcVertexAdjacency : atArray<atArray<int32_t>> {
    grcVertexAdjacency() {}
    /** @ 0x82156DD8 */
    explicit grcVertexAdjacency(const grcResourceMap& map);
    ~grcVertexAdjacency();    // @ 0x82156160

    /** Positions count as the same if no coordinate differs by more than the tolerance. @ 0x82154770 */
    void Build(grcVertexBuffer& buffer, float tolerance);
    /** After two vertices have changed places. @ 0x82154A90 */
    void Swap(int a, int b);
};

/** Vertices that the GPU reads. 228 bytes. */
struct grcVertexBuffer {
    int32_t             m_count;          // +0x00
    uint32_t            m_usage;          // +0x04  D3DUSAGE flags
    rage::ResourceOwner<grcFvf> m_pFormat;    // +0x08
    rage::ResourcePointer<void> m_pMemory;    // +0x0C  only while a resource file is built
    D3DBuffer*          m_pBuffer;        // +0x10
    rage::ResourceOwner<grcVertexAdjacency> m_pAdjacency;    // +0x14
    uint8_t*            m_pCursor;        // +0x18  the vertex that GetCursorNormal and SetCursorTangent work on
    uint8_t*            m_pLocked;        // +0x1C  the vertices while the buffer is locked
    uint8_t             m_offsets[30];    // +0x20  of each channel in a vertex
    bool                m_bHas[30];       // +0x3E
    int32_t             m_sizes[30];      // +0x5C
    int32_t             m_stride;         // +0xD4
    bool                m_bPackedNormal;     // +0xD8  stored in 32 bits, as the next two
    bool                m_bPackedTangent;    // +0xD9
    bool                m_bPackedBinormal;   // +0xDA
    bool                m_bLocked;        // +0xDB
    uint32_t            m_lockThreadId;   // +0xDC
    bool                m_bMemExport;     // +0xE0  every channel is a vector, for a shader that writes to memory
    uint8_t             m_padding[3];       // +0xE1

    /** @ 0x82156E80 */
    grcVertexBuffer(int count, uint32_t usage, const grcFvf& format, bool isMemExport);
    /** @ 0x821574A0 */
    explicit grcVertexBuffer(const grcResourceMap& map);
    ~grcVertexBuffer();    // @ 0x820EC748

    bool Lock();      // @ 0x82157578
    bool Unlock();    // @ 0x82157628
    void MoveCursorToStart();                 // @ 0x821554B0
    void SwapVertices(int a, int b);          // @ 0x821559E8
    void CreateAdjacency(float tolerance);    // @ 0x82155418
    /** @ 0x82154B68 */
    static grcVertexBuffer* Create(int count, uint32_t usage, const grcFvf& format, bool isMemExport);
    /** @ 0x82156008 */
    void CopyFrom(grcVertexBuffer& other);
    /** Stores the vertices the way a shader writes them to memory: every vector takes 16 bytes. @ 0x821576E0 */
    void ConvertToMemExport();

    /** Packs a vertex. The remap turns a bone of the skeleton into one of the matrices of the shader. @ 0x82156228 */
    void SetVertex(int index, const grcMeshVertex& vertex, const uint8_t* pBoneRemap);
    void SetPosition(int index, const float* pPosition);    // @ 0x821569C0
    void SetNormal(int index, const float* pNormal);        // @ 0x82156A40
    /** The normal may be null: then it is taken from the buffer. channel is not read: it is always 0. @ 0x82156C00 */
    void SetTangent(int index, int channel, const float* pTangent, const float* pBinormal, const float* pNormal);
    /** channel is not read: it is always 0. @ 0x82156B20 */
    void SetCursorTangent(int channel, const float* pTangent);

    // The result is not set if the vertices do not have the channel.
    grcVector3 GetPosition(int index);                 // @ 0x82155A98
    grcVector4 GetNormal(int index);                   // @ 0x82155B08
    grcVector4 GetCursorNormal();                      // @ 0x82155BD8
    grcVector4 GetTangent(int index, int channel);     // @ 0x82155DE8
    grcVector2 GetTexCoord(int index, int channel);    // @ 0x82155CA0
    grcVector4 GetBlendWeights(int index);             // @ 0x82155ED8

    /**
     * Transforms the first `count` vertices by the matrices of their bones and stores them in pTarget, or in this
     * buffer if that is null. pBones has the matrix for each bone index of a vertex. @ 0x82155510
     */
    void Skin(const float (*pMatrices)[16], int matrixCount, const uint16_t* pBones, int unused, int count,
              grcVertexBuffer* pTarget);

    uint8_t* GetChannel(int index, int channel) { return m_pLocked + m_stride * index + m_offsets[channel]; }

private:
    /** A channel of 32 bits; all bits are set if the vertices do not have it. */
    uint32_t GetPacked(int index, int channel) {
        if (!m_pFormat->Has(channel)) {
            return 0xFFFFFFFF;
        }
        if (!m_bLocked) {
            Lock();
        }
        return *reinterpret_cast<const uint32_t*>(GetChannel(index, channel));
    }
    /** A new format with the same channels, stored as a shader writes them to memory. @ 0x82154BE0 */
    grcFvf* CreateMemExportFormat(const grcFvf& source) const;
    void ComputeOffsets();    // @ 0x82154F90
};

/** Indices that the GPU reads. 24 bytes. */
struct grcIndexBuffer {
    int32_t    m_count;        // +0x00
    int32_t    m_indexSize;    // +0x04  2 or 4 bytes
    void*      m_pMemory;      // +0x08  only while a resource file is built
    D3DBuffer* m_pBuffer;      // +0x0C
    void*      m_pLocked;      // +0x10
    bool       m_bLocked;      // +0x14
    bool       m_padding[3];     // +0x15

    /** @ 0x821589B8 */
    grcIndexBuffer(int count, int indexSize);
    ~grcIndexBuffer();
    /** @ 0x82158BD0 */
    static grcIndexBuffer* Create(int count, int indexSize);

    bool Lock();      // @ 0x82158AD0
    bool Unlock();    // @ 0x82158B58
    /** Of a buffer that is locked. */
    void Set(int position, uint32_t index) {
        if (m_indexSize == 2) {
            static_cast<uint16_t*>(m_pLocked)[position] = static_cast<uint16_t>(index);
        } else {
            static_cast<uint32_t*>(m_pLocked)[position] = index;
        }
    }
};

#if TT_PLATFORM_XBOX360
static_assert(sizeof(grcMeshVertex) == 224, "size of grcMeshVertex");
static_assert(sizeof(grcVertexBuffer) == 228, "size of grcVertexBuffer");
static_assert(sizeof(grcIndexBuffer) == 24, "size of grcIndexBuffer");
#endif
