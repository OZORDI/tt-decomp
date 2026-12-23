/**
 * grm_geometry.cpp — Vertices and indices of a part of a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/grmodel/grm_geometry.hpp"

#include <cmath>
#include <cstring>
#include <new>

#include "graphics/grc_device.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/mesh/msh_mesh.hpp"

extern "C" void rage_free(void* pointer);    // @ 0x820C00C0
namespace rage {
extern bool g_bTextureEndianDirty;           // @ 0x82606562
}
extern uint32_t g_grmMemExportFrame;         // @ 0x8260634C
extern uint32_t g_grmWriteFrame;             // @ 0x82606348

// Of all models. Nothing in the game reads them.
int32_t g_grmPrimitiveTotal = 0;      // @ 0x825EAB6C
int32_t g_grmVertexTotal = 0;         // @ 0x825EAB74
int32_t g_grmIndexTotal = 0;          // @ 0x825EAB78
int32_t g_grmIndexByteTotal = 0;      // @ 0x825EAB7C
int32_t g_grmVertexByteTotal = 0;     // @ 0x825EAB80

// ── Buffers ──────────────────────────────────────────────────────────────────────────────────────

/** Constructor of a pointer to a vertex buffer in a file @ 0x820EECA8 | size: 0x130 */
static void PlaceVertexBuffer(grcVertexBuffer*& pBuffer) {
    if (!grcResourceMap::IsLoading(pBuffer)) {
        pBuffer = nullptr;
        return;
    }
    grcResourceMap::GetCurrent()->Fixup(pBuffer);
    const grcResourceMap& map = *grcResourceMap::GetCurrent();
    if (pBuffer != nullptr) {
        new (pBuffer) grcVertexBuffer(map);
    }
}

/** Constructor of a pointer to an index buffer in a file @ 0x820EEDD8 | size: 0x194 */
static void PlaceIndexBuffer(grcIndexBuffer*& pBuffer) {
    if (!grcResourceMap::IsLoading(pBuffer)) {
        pBuffer = nullptr;
        return;
    }
    grcResourceMap::GetCurrent()->Fixup(pBuffer);
    const grcResourceMap& map = *grcResourceMap::GetCurrent();
    if (pBuffer != nullptr) {
        grcResourceMap::PlacePointer(pBuffer->m_pMemory);
        map.Fixup(pBuffer->m_pBuffer);
        pBuffer->m_pBuffer->m_address += map.GetOffset(pBuffer->m_pBuffer->m_address);
    }
}

grmGeometryBuffers::grmGeometryBuffers()
    : m_pVertices(), m_pIndices(), m_pSource(nullptr), m_vertexCount(0), m_indexCount(0), m_pBones(nullptr),
      m_stride(0), m_boneCount(0) {
}

grmGeometryBuffers::grmGeometryBuffers(const grcResourceMap& map) {
    for (grcVertexBuffer*& pVertices : m_pVertices) {
        PlaceVertexBuffer(pVertices);
    }
    for (grcIndexBuffer*& pIndices : m_pIndices) {
        PlaceIndexBuffer(pIndices);
    }
    PlaceVertexBuffer(m_pSource);
    map.Fixup(m_pBones);
}

/** grmGeometryBuffers::~grmGeometryBuffers @ 0x820EC5D0 | size: 0x178 - m_pSource stays */
grmGeometryBuffers::~grmGeometryBuffers() {
    for (int i = 0; i < g_grmMemExportFrameCount; ++i) {
        delete m_pVertices[i];
    }
    for (int i = 0; i < g_grmMemExportFrameCount; ++i) {
        delete m_pIndices[i];
    }
    delete[] m_pBones;
}

/** grmGeometryBuffers::Build @ 0x820EDF20 | size: 0x6C4 */
void grmGeometryBuffers::Build(const mshMaterial& material, int boneCount, const grcFvf& format, bool isMemExport) {
    static const int kMaxUsedBones = 0x800;
    static const uint8_t kUnused = 0xFF;

    const mshArray<mshPrimitive>& primitives = material.m_primitives;
    const bool isStrip = primitives.m_count != 1 || primitives[0].m_type != mshPrimitive::kTriangles;
    int indexCount;
    if (!isStrip) {
        indexCount = primitives[0].m_indices.m_count;
        m_primitiveType = 4;    // D3DPT_TRIANGLELIST
        m_primitiveCount = static_cast<uint16_t>(indexCount / 3);
    } else {
        // Two more indices between strips.
        indexCount = primitives.m_count * 2 - 2;
        for (int i = 0; i < primitives.m_count; ++i) {
            indexCount += primitives[i].m_indices.m_count;
        }
        m_primitiveCount = static_cast<uint16_t>(indexCount - 2);
        m_primitiveType = static_cast<uint16_t>(rage::g_bTextureEndianDirty + 6);    // 6 = D3DPT_TRIANGLESTRIP
    }
    m_indexCount = static_cast<uint16_t>(indexCount);
    m_vertexCount = static_cast<uint16_t>(material.m_vertices.m_count);
    g_grmPrimitiveTotal += m_primitiveCount;
    g_grmIndexTotal += m_indexCount;
    g_grmIndexByteTotal += m_indexCount * 2;
    g_grmVertexTotal += m_vertexCount;
    g_grmVertexByteTotal += m_vertexCount * format.m_stride;

    uint8_t* pMatrixOfBone = static_cast<uint8_t*>(__builtin_alloca(boneCount));
    if (boneCount != 0) {
        if (boneCount <= kMaxUsedBones) {
            m_boneCount = static_cast<uint8_t>(boneCount);
            m_pBones = new uint16_t[boneCount];
            for (int i = 0; i < boneCount; ++i) {
                pMatrixOfBone[i] = static_cast<uint8_t>(i);
                m_pBones[i] = static_cast<uint16_t>(i);
            }
        } else {
            // Only the bones that a vertex uses.
            memset(pMatrixOfBone, kUnused, boneCount);
            uint16_t* pUsedBones = static_cast<uint16_t*>(__builtin_alloca(kMaxUsedBones * sizeof(uint16_t)));
            int usedCount = 0;
            for (int influence = 0; influence < 4; ++influence) {
                for (int i = 0; i < material.m_vertices.m_count; ++i) {
                    const grcMeshVertex& vertex = material.m_vertices[i];
                    const int bone = vertex.m_binding.m_indices[influence];
                    if (vertex.m_binding.m_weights[influence] != 0.0f && pMatrixOfBone[bone] == kUnused &&
                        usedCount != kMaxUsedBones) {
                        pUsedBones[usedCount] = static_cast<uint16_t>(bone);
                        pMatrixOfBone[bone] = static_cast<uint8_t>(usedCount++);
                    }
                }
            }
            for (int i = 0; i < boneCount; ++i) {
                if (pMatrixOfBone[i] == kUnused) {
                    pMatrixOfBone[i] = 0;
                }
            }
            m_boneCount = static_cast<uint8_t>(usedCount);
            m_pBones = new uint16_t[usedCount];
            for (int i = 0; i < usedCount; ++i) {
                m_pBones[i] = pUsedBones[i];
            }
        }
    }
    m_stride = format.m_stride;

    const bool storesVectors = material.FindChannel(mshChannel::kMemExport) >= 0 || isMemExport;
    m_pVertices[0] = new grcVertexBuffer(material.m_vertices.m_count, 0, format, storesVectors);
    m_pVertices[0]->Lock();
    for (int i = 0; i < material.m_vertices.m_count; ++i) {
        m_pVertices[0]->SetVertex(i, material.m_vertices[i], pMatrixOfBone);
    }
    m_pVertices[0]->Unlock();

    m_pIndices[0] = new grcIndexBuffer(m_indexCount, 2);
    m_pIndices[0]->Lock();
    int position = 0;
    for (int p = 0; p < primitives.m_count; ++p) {
        const mshArray<int32_t>& indices = primitives[p].m_indices;
        for (int i = 0; i < indices.m_count; ++i) {
            uint16_t index = static_cast<uint16_t>(indices[i]);
            if (rage::g_bTextureEndianDirty) {
                index = static_cast<uint16_t>(index << 8 | index >> 8);
            }
            m_pIndices[0]->Lock();
            m_pIndices[0]->Set(position++, index);
            // Between strips: the last index of one and the first of the next twice.
            if (isStrip && ((p != 0 && i == 0) || (p + 1 != primitives.m_count && i + 1 == indices.m_count))) {
                m_pIndices[0]->Lock();
                m_pIndices[0]->Set(position++, index);
            }
        }
    }
    m_pIndices[0]->Unlock();

    if (isMemExport) {
        m_pSource = new grcVertexBuffer(m_pVertices[0]->m_count, 0, *m_pVertices[0]->m_pFormat, true);
        m_pSource->CopyFrom(*m_pVertices[0]);
        m_pSource->Unlock();
        m_pVertices[0]->Unlock();
    }
}

/** grmGeometryBuffers::SetExportFormat @ 0x820EE5E8 | size: 0x100 */
void grmGeometryBuffers::SetExportFormat(const grcFvf& format) {
    m_pSource = m_pVertices[0];
    for (int i = 1; i < kMaxFrames; ++i) {
        delete m_pVertices[i];
    }
    for (int i = 0; i < kMaxFrames; ++i) {
        m_pVertices[i] = new grcVertexBuffer(m_pSource->m_count, 0, format, true);
        m_pVertices[i]->Lock();
        m_exportAddresses[i] = m_pVertices[i]->m_bLocked
                                   ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(m_pVertices[i]->m_pLocked))
                                   : 0;
        m_pVertices[i]->Unlock();
    }
    m_exportStride = m_pVertices[0]->m_stride >> 4;
}

/** What the shader constant contains that tells where and how to write. */
struct GpuExportStream {
    uint32_t m_address;    // bits 0-29: physical address / 4; bits 30-31: 1
    float    m_unk04;      // always 2^23
    uint32_t m_format;     // bits 0-2: byte order; 8-13: format; 16-18: number type; 24-31: 0x4B
    uint32_t m_count;      // bits 0-22: number of vectors; 23-31: 0x96
};

/** grmGeometryBuffers::Export @ 0x820EE7D8 | size: 0x138 */
void grmGeometryBuffers::Export(uint32_t /*frame*/) {
    static const int kStreamRegister = 255;

    D3DDevice* const pDevice = g_pD3DDevice;
    const uint32_t frame = g_grmMemExportFrame;
    D3DDevice_SetIndices(pDevice, m_pIndices[frame]->m_pBuffer);
    D3DDevice_SetStreamSource(pDevice, 0, m_pSource->m_pBuffer, 0, m_pSource->m_stride);

    // The game's own memory is mapped with an offset of 0x1000 from 0xE0000000 on.
    const uint32_t address = m_exportAddresses[frame];
    const uint32_t physicalAddress = (((address >> 20) + 0x200) & 0x1000) + (address & 0x1FFFFFFC);
    GpuExportStream& stream = reinterpret_cast<GpuExportStream&>(pDevice->m_vertexConstants[kStreamRegister]);
    stream.m_address = physicalAddress >> 2 | 0x40000000;
    stream.m_unk04 = 8388608.0f;
    stream.m_format = 0x4B072602;    // 4 numbers of 32 bits, the bytes of each swapped
    stream.m_count = (m_exportStride * m_pSource->m_count & 0x7FFFFF) | 0x4B000000;
    pDevice->m_dirtyVertexConstants |= 1ull << (63 - kStreamRegister / 4);

    D3DDevice_BeginExport(pDevice, 0, m_pVertices[frame]->m_pBuffer);
    D3DDevice_DrawIndexedVertices(g_pD3DDevice, m_primitiveType, 0, 0, m_indexCount);
    D3DDevice_EndExport(pDevice, 0, m_pVertices[frame]->m_pBuffer);
}

/** grmGeometryBuffers::Draw @ 0x820EE6E8 | size: 0xF0 */
void grmGeometryBuffers::Draw(int frame, const grcVertexBuffer* pSecondStream, bool usesSource) {
    D3DDevice* const pDevice = g_pD3DDevice;
    const grcVertexBuffer* const pVertices = usesSource ? m_pSource : m_pVertices[frame];
    D3DDevice_SetIndices(pDevice, m_pIndices[frame]->m_pBuffer);
    D3DDevice_SetStreamSource(pDevice, 0, pVertices->m_pBuffer, 0, pVertices->m_stride);
    if (pSecondStream != nullptr) {
        D3DDevice_SetStreamSource(pDevice, 1, pSecondStream->m_pBuffer, 0, pSecondStream->m_stride);
    } else {
        pDevice->Unbind(pDevice->m_aStreams[1].m_pBuffer);
        pDevice->m_aStreams[1].m_offset = 0;
        pDevice->m_aStreamStrides[1] = 0;
    }
    D3DDevice_DrawIndexedVertices(g_pD3DDevice, m_primitiveType, 0, 0, m_indexCount);
}

// ── Geometry ─────────────────────────────────────────────────────────────────────────────────────

/** grmGeometry::grmGeometry @ 0x820F0E00 | size: 0x78 */
grmGeometry::grmGeometry() : m_pBuffers(nullptr), m_pDeclaration(nullptr), m_bUsesFrames(false) {
    grcResourceMap::PlacePointer(m_pSecondStream);
}

grmGeometry::grmGeometry(const grcResourceMap& fileMap) : m_format(fileMap) {
    if (grcResourceMap::IsLoading(m_pBuffers)) {    // the constructor of the pointer is at 0x820EEB18
        grcResourceMap::GetCurrent()->Fixup(m_pBuffers);
        const grcResourceMap& map = *grcResourceMap::GetCurrent();
        if (m_pBuffers != nullptr) {
            new (m_pBuffers) grmGeometryBuffers(map);
        }
    } else {
        m_pBuffers = nullptr;
    }
    grcResourceMap::PlacePointer(m_pSecondStream);
    m_pDeclaration = grmGetDeclaration(&m_format, nullptr);
}

grmGeometry::~grmGeometry() {
    grmReleaseDeclaration(m_pDeclaration);
    delete m_pBuffers;
}

/** grmGeometry::GetFormat @ 0x820ED838 | size: 0x49C */
void grmGeometry::GetFormat(const mshMaterial& material, int boneCount, grcFvf& format) {
    const grmVertexOptions& options = g_grmVertexOptions;
    const int kPacked = 5;    // 10, 11 and 11 bits
    const bool hasBones = boneCount != 0;

    format.m_channels = 0;
    format.m_stride = 0;
    format.SetChannel(grcFvf::kPosition, true, grcdsFloat3);
    format.m_flags &= ~1;
    format.SetChannel(grcFvf::kBlendWeights, hasBones, 4);
    format.SetChannel(grcFvf::kBlendIndices, hasBones, 4);
    format.SetChannel(grcFvf::kNormal, !options.IsSet(grmVertexOptions::kNoNormals),
                      options.HasPackedNormals() ? kPacked : grcdsFloat3);
    format.SetChannel(grcFvf::kDiffuse, !hasBones, 4);
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        const bool isUsed = !options.IsSet(grmVertexOptions::kNoTexCoords0 + i) && material.m_texCoordCount > i;
        format.SetChannel(grcFvf::kTexture0 + i, isUsed, options.HasHalfTexCoords() ? 6 : grcdsFloat2);
    }

    const bool hasTangents = !options.IsSet(grmVertexOptions::kNoTangents0) && material.m_tangentCount > 0;
    const bool hasBinormals = !options.IsSet(grmVertexOptions::kNoBinormals0) && material.m_tangentCount > 0;
    const int tangentFormat = options.IsSet(grmVertexOptions::kNoBinormals0) ? grcdsFloat4 : grcdsFloat3;
    format.SetTangent(0, hasTangents, options.HasPackedNormals() ? kPacked : tangentFormat);
    format.SetChannel(grcFvf::kBinormal0, hasBinormals, options.HasPackedNormals() ? kPacked : grcdsFloat3);
}

/** grmGeometry::Build @ 0x820EDCD8 | size: 0x248 */
void grmGeometry::Build(const mshMaterial& material, int boneCount, int /*index*/, int /*unused*/, bool isMemExport,
                        const grcFvf* pExportFormat) {
    m_pBuffers = new grmGeometryBuffers;
    m_bMemExport = isMemExport;
    m_bHasExportFormat = pExportFormat != nullptr;
    m_exportFrame = 0xFF;
    m_pSecondStream = nullptr;
    GetFormat(material, boneCount, m_format);
    m_pBuffers->Build(material, boneCount, m_format, isMemExport);
    if (isMemExport) {
        m_bUsesFrames = true;
        CreateFrames();
    }
    if (pExportFormat != nullptr) {
        m_bUsesFrames = m_bHasExportFormat;
        m_pBuffers->SetExportFormat(*pExportFormat);
        m_pExportDeclaration = grmGetDeclaration(pExportFormat, nullptr);
    }
    if (material.FindChannel(mshChannel::kMemExport) >= 0) {
        m_format = *m_pBuffers->m_pVertices[0]->m_pFormat;
    }
    grmReleaseDeclaration(m_pDeclaration);
    m_pDeclaration = g_pD3DDevice != nullptr ? grmGetDeclaration(&m_format, nullptr) : nullptr;
}

/** grmGeometry::CreateFrames @ 0x820EC880 | size: 0x170 */
void grmGeometry::CreateFrames() {
    for (int i = 1; i < g_grmMemExportFrameCount; ++i) {
        if (m_pBuffers->m_pVertices[i] == nullptr) {
            const grcVertexBuffer& first = *m_pBuffers->m_pVertices[0];
            m_pBuffers->m_pVertices[i] = new grcVertexBuffer(first.m_count, first.m_usage, *first.m_pFormat, false);
        }
        m_pBuffers->m_pVertices[i]->CopyFrom(*m_pBuffers->m_pVertices[0]);
        m_pBuffers->m_pVertices[0]->Unlock();
        m_pBuffers->m_pVertices[i]->Unlock();

        if (m_pBuffers->m_pIndices[i] == nullptr) {
            const grcIndexBuffer& first = *m_pBuffers->m_pIndices[0];
            m_pBuffers->m_pIndices[i] = grcIndexBuffer::Create(first.m_count, first.m_indexSize);
        }
        grcIndexBuffer& source = *m_pBuffers->m_pIndices[0];
        grcIndexBuffer& copy = *m_pBuffers->m_pIndices[i];
        if (!copy.m_bLocked) {
            copy.Lock();
        }
        source.Lock();
        memcpy(copy.m_pLocked, source.m_pLocked, copy.m_indexSize * copy.m_count);
        copy.Unlock();
        m_pBuffers->m_pIndices[0]->Unlock();
        m_pBuffers->m_pIndices[i]->Unlock();
    }
}

/** grmGeometry::SkinOnCpu @ 0x820EC7D8 | size: 0xA8 */
void grmGeometry::SkinOnCpu(const float (*pMatrices)[16], int matrixCount) {
    if (m_bMemExport) {
        grcVertexBuffer* const pTarget = m_pBuffers->m_pVertices[m_bUsesFrames ? g_grmWriteFrame : 0];
        m_pBuffers->m_pSource->Skin(pMatrices, matrixCount, m_pBuffers->m_pBones, 0, m_pBuffers->m_vertexCount,
                                    pTarget);
        m_pBuffers->m_pSource->Unlock();
        pTarget->Unlock();
    }
}

// ── Normals of moving vertices ───────────────────────────────────────────────────────────────────

/** An estimate with one more step. Of 0 it is not a number. */
static inline float Reciprocal(float value) {
    const float estimate = 1.0f / value;
    return estimate + estimate * (1.0f - value * estimate);
}

static inline float Dot(const grcVector4& a, const grcVector4& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

/** A null vector stays as it is. */
static inline void Normalize(grcVector4& v) {
    const float square = Dot(v, v);
    const float estimate = square == 0.0f ? 0.0f : 1.0f / sqrtf(square);
    const float scale = estimate + 0.5f * estimate * (1.0f - square * estimate * estimate);
    v = {v.x * scale, v.y * scale, v.z * scale, 0.0f};
}

static inline void Accumulate(grcVector4& sum, const grcVector4& v) {
    sum.x += v.x;
    sum.y += v.y;
    sum.z += v.z;
}

/**
 * grmGeometry::ComputeNormals @ 0x820EC9F0 | size: 0xE48
 *
 * The original reads positions and texture coordinates as whole vectors, so both have to be aligned as in a buffer
 * that shaders write.
 */
void grmGeometry::ComputeNormals() {
    grcVertexBuffer& vertices = *m_pBuffers->m_pVertices[m_bUsesFrames ? g_grmWriteFrame : 0];
    const int count = vertices.m_count;
    const grcVertexAdjacency* const pAdjacency = vertices.m_pAdjacency;
    vertices.Lock();

    const size_t size = count * sizeof(grcVector4);
    grcVector4* const tangents = static_cast<grcVector4*>(__builtin_alloca(size));
    grcVector4* const binormals = static_cast<grcVector4*>(__builtin_alloca(size));
    grcVector4* const normals = static_cast<grcVector4*>(__builtin_alloca(size));
    grcVector4* const positions = static_cast<grcVector4*>(__builtin_alloca(size));
    grcVector4* const texCoords = static_cast<grcVector4*>(__builtin_alloca(size));
    memset(tangents, 0, size);
    memset(binormals, 0, size);
    memset(normals, 0, size);
    for (int i = 0; i < count; ++i) {
        // Without the channel, the original uses values that were never set.
        positions[i] = {};
        if (vertices.m_bHas[grcFvf::kPosition]) {
            vertices.Lock();
            memcpy(&positions[i], vertices.m_pLocked + vertices.m_stride * i, sizeof(grcVector3));
        }
        texCoords[i] = {};
        if (vertices.m_pFormat->Has(grcFvf::kTexture0)) {
            vertices.Lock();
            const float* const pTexCoord = reinterpret_cast<const float*>(vertices.GetChannel(i, grcFvf::kTexture0));
            texCoords[i].x = -pTexCoord[0];
            texCoords[i].y = 1.0f - pTexCoord[1];
        }
    }

    grcIndexBuffer& indices = *m_pBuffers->m_pIndices[m_bUsesFrames ? g_grmWriteFrame : 0];
    indices.Lock();
    // The last triangle is left out.
    const uint16_t* pTriangle = static_cast<const uint16_t*>(indices.m_pLocked);
    for (int i = 0; i < indices.m_count - 3; i += 3, pTriangle += 3) {
        const grcVector4& position0 = positions[pTriangle[0]];
        const grcVector4& position1 = positions[pTriangle[1]];
        const grcVector4& position2 = positions[pTriangle[2]];
        const grcVector4 edge1 = {position1.x - position0.x, position1.y - position0.y, position1.z - position0.z, 0.0f};
        const grcVector4 edge2 = {position2.x - position0.x, position2.y - position0.y, position2.z - position0.z, 0.0f};
        const grcVector4& texCoord0 = texCoords[pTriangle[0]];
        const float u1 = texCoords[pTriangle[1]].x - texCoord0.x;
        const float v1 = texCoords[pTriangle[1]].y - texCoord0.y;
        const float u2 = texCoords[pTriangle[2]].x - texCoord0.x;
        const float v2 = texCoords[pTriangle[2]].y - texCoord0.y;

        const float scale = Reciprocal(u1 * v2 - u2 * v1);
        const grcVector4 normal = {edge1.y * edge2.z - edge1.z * edge2.y, edge1.z * edge2.x - edge1.x * edge2.z,
                                   edge1.x * edge2.y - edge1.y * edge2.x, 0.0f};
        const grcVector4 tangent = {(edge1.x * v2 - edge2.x * v1) * scale, (edge1.y * v2 - edge2.y * v1) * scale,
                                    (edge1.z * v2 - edge2.z * v1) * scale, 0.0f};
        const grcVector4 binormal = {(edge2.x * u1 - edge1.x * u2) * scale, (edge2.y * u1 - edge1.y * u2) * scale,
                                     (edge2.z * u1 - edge1.z * u2) * scale, 0.0f};

        // Vertices at the same position get the same normal, but tangents of their own.
        if (pAdjacency != nullptr) {
            for (int corner = 0; corner < 3; ++corner) {
                const atArray<int32_t>& neighbours = (*pAdjacency)[pTriangle[corner]];
                for (int j = 0; j < neighbours.GetCount(); ++j) {
                    Accumulate(normals[neighbours[j]], normal);
                }
            }
        }
        for (int corner = 0; corner < 3; ++corner) {
            Accumulate(normals[pTriangle[corner]], normal);
            Accumulate(tangents[pTriangle[corner]], tangent);
            Accumulate(binormals[pTriangle[corner]], binormal);
        }
    }

    for (int i = 0; i < count; ++i) {
        grcVector4& normal = normals[i];
        Normalize(normal);

        grcVector4 source = tangents[i];
        if (source.x == 0.0f && source.y == 0.0f && source.z == 0.0f) {
            // The cosine is compared with an angle of 90 degrees, so this is always the y axis.
            if (fabsf(normal.y) >= 3.14159274f * 0.5f) {
                source = {1.0f, 0.0f, 0.0f, 0.0f};
            } else {
                source = {0.0f, 1.0f, 0.0f, 0.0f};
            }
        }
        const float projection = Dot(source, normal);
        grcVector4 tangent = {source.x - normal.x * projection, source.y - normal.y * projection,
                              source.z - normal.z * projection, 0.0f};
        Normalize(tangent);

        grcVector4 binormal = {normal.y * source.z - normal.z * source.y, normal.z * source.x - normal.x * source.z,
                               normal.x * source.y - normal.y * source.x, 0.0f};
        const float side = Dot(binormals[i], binormal) < 0.0f ? 1.0f : -1.0f;
        binormal = {binormal.x * side, binormal.y * side, binormal.z * side, 0.0f};
        Normalize(binormal);

        vertices.SetNormal(i, &normal.x);
        vertices.SetTangent(i, 0, &tangent.x, &binormal.x, &normal.x);
    }
}

/** grmGeometry::Draw @ 0x820EE910 | size: 0x74 */
void grmGeometry::Draw() const {
    grcDevice_SetVertexDeclaration(m_pDeclaration);
    m_pBuffers->Draw(m_bUsesFrames ? g_grmMemExportFrame : 0, m_pSecondStream, m_bHasExportFormat);
}
