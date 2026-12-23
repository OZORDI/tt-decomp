/**
 * grc_vertex_buffer.cpp — Vertex and index buffers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/grc_vertex_buffer.hpp"

#include <cmath>
#include <cstring>
#include <new>

#include "graphics/color.hpp"
#include "graphics/grc_texture.hpp"
#include "platform/host_address.h"
#include "rage/memory/alternate_allocator.hpp"

extern "C" void  sysMemAllocator_Free(void* memory);                      // @ 0x82186228
extern "C" void* sysMemAllocator_Allocate(uint32_t size, uint32_t alignment);  // @ 0x821861A0
extern "C" void* _crt_tls_fiber_setup(void);                              // @ 0x82566B78  returns the current thread id
namespace rage {
extern bool g_bTextureEndianDirty;                                        // @ 0x82606562
}

bool g_bLocksVertexBuffers;  // @ 0x8260640C  wait for the GPU before writing; never set in this build

static inline uint32_t AddressOf(const void* pointer) {
    return HostAddress(pointer);
}
static inline uint8_t* PointerTo(uint32_t address) {
    return HostPointerTo<uint8_t>(address);
}
static inline uint32_t GetThreadId() {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(_crt_tls_fiber_setup()));
}
static inline uint32_t BitsOf(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}
static inline float FloatOf(uint32_t bits) {
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

// ── Packed values ────────────────────────────────────────────────────────────────────────────────

/** One field of a packed vector: the lowest bits of 3 + value * scale, within limits. */
static inline uint32_t PackField(float value, float scale, int32_t lowest, int32_t highest) {
    int32_t field = static_cast<int32_t>(BitsOf(fmaf(value, scale, 3.0f)) - BitsOf(3.0f));
    if (field < lowest) {
        field = lowest;
    } else if (field > highest) {
        field = highest;
    }
    return static_cast<uint32_t>(field);
}

/** Signed normalised 10:10:10, and 2 bits for w, rounded to the nearest. */
static inline uint32_t PackVector(const float* v) {
    return (PackField(v[0], 0.000121831894f, -511, 511) & 0x3FF) |
           (PackField(v[1], 0.000121831894f, -511, 511) & 0x3FF) << 10 |
           (PackField(v[2], 0.000121831894f, -511, 511) & 0x3FF) << 20 | PackField(v[3], 7.1525574e-7f, 0, 3) << 30;
}

static inline float UnpackField(uint32_t field) {
    // Sign extension of 10 bits, then the opposite of PackField.
    const int32_t value = static_cast<int32_t>(field << 22) >> 22;
    return fmaf(FloatOf(BitsOf(3.0f) + value), 8208.031f, -24624.094f);
}

static inline void UnpackVector(float* pOut, uint32_t packed) {
    pOut[0] = UnpackField(packed);
    pOut[1] = UnpackField(packed >> 10);
    pOut[2] = UnpackField(packed >> 20);
    pOut[3] = fmaf(FloatOf(BitsOf(1.0f) + (packed >> 30)), 2796202.8f, -2796202.8f);
}

/** fragDrawable_46D8_2hr @ 0x821546D8 | size: 0x98 - the same format, but rounded down, and w is only a sign */
uint32_t grcPackTangent(const float* v) {
    uint32_t sign;
    if (v[3] > 0.5f) {
        sign = 0x40000000;
    } else if (v[3] < -0.5f) {
        sign = 0xC0000000;
    } else {
        sign = 0;
    }
    const uint32_t z = static_cast<uint32_t>(static_cast<int64_t>(v[2] * 511.0f));
    const uint32_t y = static_cast<uint32_t>(static_cast<int64_t>(v[1] * 511.0f));
    const uint32_t x = static_cast<uint32_t>(static_cast<int64_t>(v[0] * 511.0f));
    return (z & 0x3FF) << 20 | (y & 0x3FF) << 10 | (x & 0x3FF) | sign;
}

/** Without rounding, and without a check of the range. */
static inline uint16_t PackHalf(float value) {
    if (value == 0.0f) {
        return 0;
    }
    const uint32_t bits = BitsOf(value);
    return static_cast<uint16_t>(((bits >> 13) & 0x3FF) | ((((bits >> 23) & 0xFF) - 0x70) << 10) |
                                 ((bits >> 16) & 0x8000));
}

static inline float UnpackHalf(uint16_t half) {
    if (half == 0) {
        return 0.0f;
    }
    // The original extends the sign of the half and shifts it by 16 bits in all.
    const uint32_t bits = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(half)));
    return FloatOf(((bits << 3 & 0xFFFC0000) | (bits & 0x3FF)) << 13 | (((bits >> 10) & 0x1F) + 0x70) << 23);
}

static inline float Dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline void Cross(float* pOut, const float* a, const float* b) {
    pOut[0] = a[1] * b[2] - a[2] * b[1];
    pOut[1] = a[2] * b[0] - a[0] * b[2];
    pOut[2] = a[0] * b[1] - a[1] * b[0];
}

// ── Construction ─────────────────────────────────────────────────────────────────────────────────

/** grcVertexBuffer::grcVertexBuffer @ 0x82156E80 | size: 0x620 */
grcVertexBuffer::grcVertexBuffer(int count, uint32_t usage, const grcFvf& format, bool isMemExport)
    : m_pCursor(nullptr), m_bLocked(false), m_lockThreadId(0), m_bMemExport(isMemExport), m_unkE1{} {
    if (isMemExport) {
        m_pFormat = CreateMemExportFormat(format);
    } else {
        m_pFormat = new grcFvf(format);
        if (m_pFormat != nullptr) {
            m_pFormat->m_unk13 = 0;
        }
    }
    m_count = count;
    m_usage = usage;
    m_pMemory = nullptr;
    m_stride = m_pFormat->m_stride;
    m_pAdjacency = nullptr;
    if (m_pFormat->m_bAligned && (m_stride & 15) != 0) {
        m_stride += 16 - (m_stride & 15);
    }

    if (IsBuildingResource()) {
        // The header is a block of its own, and the vertices come from the allocator.
        D3DBuffer* const pBuffer = static_cast<D3DBuffer*>(operator new(sizeof(D3DBuffer)));
        const uint32_t size = m_count * m_stride;
        m_pMemory = sysMemAllocator_Allocate(size, 16);
        pBuffer->m_fence = 0;
        pBuffer->m_unk08 = 0xFFFF0000;
        pBuffer->m_common = 0x40010001;
        pBuffer->m_size = size | 2;
        pBuffer->m_address = AddressOf(m_pMemory) | 3;
        m_pBuffer = pBuffer;
    } else {
        m_pBuffer = D3DDevice_CreateVertexBuffer(m_count * m_stride, m_usage | 4);
    }

    for (int channel = 0; channel < grcFvf::kChannelCount; ++channel) {
        m_bHas[channel] = m_pFormat->Has(channel);
        m_sizes[channel] = m_pFormat->Has(channel) ? g_grcDataFormatSizes[m_pFormat->GetFormat(channel)] : 0;
    }
    m_bPackedNormal = m_pFormat->GetFormat(grcFvf::kNormal) == grcdsUbyte4;
    m_bPackedTangent = m_pFormat->GetFormat(grcFvf::kTangent0) == grcdsUbyte4;
    m_bPackedBinormal = m_pFormat->GetFormat(grcFvf::kBinormal0) == grcdsUbyte4;
    ComputeOffsets();
}

/** grcVertexBuffer::CreateMemExportFormat @ 0x82154BE0 | size: 0x3B0 */
grcFvf* grcVertexBuffer::CreateMemExportFormat(const grcFvf& source) const {
    grcFvf* const pFormat = new grcFvf;
    pFormat->m_bAligned = true;
    if (source.Has(grcFvf::kPosition)) {
        pFormat->SetPosition(true, grcdsFloat4);
    }
    if (source.Has(grcFvf::kNormal)) {
        pFormat->SetChannel(grcFvf::kNormal, true, grcdsFloat4);
    }
    // Tangents and texture coordinates that are missing in the source leave no gap.
    int channel = grcFvf::kTangent0;
    for (int i = 0; i < 8; ++i) {
        if (source.Has(grcFvf::kTangent0 + i)) {
            pFormat->SetChannel(channel++, true, grcdsFloat4);
        }
    }
    channel = grcFvf::kTexture0;
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (source.Has(grcFvf::kTexture0 + i)) {
            pFormat->SetChannel(channel++, true, grcdsFloat4);
        }
    }
    if (source.Has(grcFvf::kBlendWeights)) {
        pFormat->SetChannel(grcFvf::kBlendWeights, true, grcdsFloat4);
    }
    if (source.Has(grcFvf::kBlendIndices)) {
        pFormat->SetChannel(grcFvf::kBlendIndices, true, grcdsColor);
    }
    if (source.Has(grcFvf::kDiffuse)) {
        pFormat->SetChannel(grcFvf::kDiffuse, true, grcdsColor);
    }
    if (source.Has(grcFvf::kSpecular)) {
        pFormat->SetChannel(grcFvf::kSpecular, true, grcdsColor);
    }
    return pFormat;
}

/** grcVertexBuffer::ComputeOffsets @ 0x82154F90 | size: 0x484 */
void grcVertexBuffer::ComputeOffsets() {
    if (m_bMemExport) {
        uint8_t offset = 0;
        if (m_pFormat->Has(grcFvf::kPosition)) {
            m_offsets[grcFvf::kPosition] = 0;
            offset = 16;
        }
        if (m_pFormat->Has(grcFvf::kNormal)) {
            m_offsets[grcFvf::kNormal] = offset;
            offset += 16;
        }
        for (int i = 0; i < 8; ++i) {
            if (m_pFormat->Has(grcFvf::kTangent0 + i)) {
                m_offsets[grcFvf::kTangent0 + i] = offset;
                offset += 16;
            }
        }
        for (int i = 0; i < grcFvf::kTextureCount; ++i) {
            if (m_pFormat->Has(grcFvf::kTexture0 + i)) {
                m_offsets[grcFvf::kTexture0 + i] = offset;
                offset += 16;
            }
        }
        if (m_pFormat->Has(grcFvf::kBlendWeights)) {
            m_offsets[grcFvf::kBlendWeights] = offset;
            offset += 16;
        }
        if (m_pFormat->Has(grcFvf::kBlendIndices)) {
            m_offsets[grcFvf::kBlendIndices] = offset;
            offset += 4;
        }
        if (m_pFormat->Has(grcFvf::kDiffuse)) {
            m_offsets[grcFvf::kDiffuse] = offset;
            offset += 4;
        }
        if (m_pFormat->Has(grcFvf::kSpecular)) {
            m_offsets[grcFvf::kSpecular] = offset;
        }
        return;
    }

    for (int channel = 0; channel < grcFvf::kChannelCount; ++channel) {
        int offset = 0;
        for (int i = 0; i < channel; ++i) {
            offset += m_pFormat->GetSize(i);
        }
        m_offsets[channel] = static_cast<uint8_t>(offset);
    }
}

/** Constructor of a pointer that a resource file filled in. Outside of such a resource it becomes null. */
template <class T>
static inline bool PlacePointer(T*& pointer) {
    if (!grcResourceMap::IsLoading(pointer)) {
        pointer = nullptr;
        return false;
    }
    grcResourceMap::GetCurrent()->Fixup(pointer);
    return true;
}

/** grcVertexBuffer::grcVertexBuffer @ 0x821574A0 | size: 0xD4 */
grcVertexBuffer::grcVertexBuffer(const grcResourceMap& map) {
    if (PlacePointer(m_pFormat)) {    // the constructor of the pointer is at 0x82157DF0
        grcResourceMap::GetCurrent();    // for the constructor of the format, which does nothing
    }
    grcResourceMap::PlacePointer(m_pMemory);
    if (PlacePointer(m_pAdjacency)) {    // the constructor of the pointer is at 0x82157F08
        const grcResourceMap& currentMap = *grcResourceMap::GetCurrent();
        if (m_pAdjacency != nullptr) {
            new (m_pAdjacency) grcVertexAdjacency(currentMap);
        }
    }
    m_bLocked = false;
    m_pCursor = nullptr;
    m_lockThreadId = 0;
    map.Fixup(m_pBuffer);
    const uint32_t offset = map.GetOffset(m_pBuffer->m_address & ~3u);
    m_pBuffer->m_address = ((offset & ~3u) + m_pBuffer->m_address & ~3u) | (m_pBuffer->m_address & 3);
}

// ── Access ───────────────────────────────────────────────────────────────────────────────────────

/** grcVertexBuffer::Lock @ 0x82157578 | size: 0xB0 */
bool grcVertexBuffer::Lock() {
    if (!m_bLocked && m_pBuffer != nullptr) {
        const uint32_t address = m_pBuffer->m_address & ~3u;
        if (g_bLocksVertexBuffers) {
            m_pLocked = static_cast<uint8_t*>(D3DBuffer_Lock(m_pBuffer, m_pBuffer->m_fence, 46, 0, address, 0, address,
                                                             m_pBuffer->m_size & 0x3FFFFFC, 0, 0x3000000));
        } else {
            m_pLocked = PointerTo(address);
        }
        m_bLocked = true;
        m_lockThreadId = GetThreadId();
    }
    return m_bLocked;
}

/** Releases a buffer, unless it is a part of a resource file. */
static void ReleaseBuffer(D3DBuffer* pBuffer) {
    if (pBuffer != nullptr && (pBuffer->m_common & D3DResource::kD3DCreated) != 0) {
        D3DResource_Release(pBuffer->AsResource());
    }
}

/** grcVertexBuffer::~grcVertexBuffer @ 0x820EC748 | size: 0x8C - also frees the object */
grcVertexBuffer::~grcVertexBuffer() {
    delete m_pFormat;
    if (m_pMemory != nullptr) {
        sysMemAllocator_Free(m_pMemory);
    }
    ReleaseBuffer(m_pBuffer);
    delete m_pAdjacency;
}

/** grcVertexBuffer::Unlock @ 0x82157628 | size: 0xB8 - returns whether the buffer is not locked any more */
bool grcVertexBuffer::Unlock() {
    if (m_bLocked) {
        if (m_pBuffer != nullptr) {
            if (!rage::g_bTextureEndianDirty && g_bLocksVertexBuffers) {
                D3D_UnlockResource(m_pBuffer->AsResource(), m_pBuffer->m_address & ~3u, 0);
            }
#if defined(__powerpc__)
            // The GPU reads the memory, not the cache of the processor.
            const uint32_t last = (AddressOf(m_pLocked) + m_count * m_stride - 1) & ~127u;
            uint32_t line = AddressOf(m_pLocked) & ~127u;
            do {
                __asm__ volatile("dcbst 0,%0" : : "r"(line));
                line += 128;
            } while (line <= last);
#endif
        }
        m_bLocked = false;
    }
    return !m_bLocked;
}

/** Copies a value to the end of a vertex and moves the end on. */
template <class T>
static inline void Append(uint8_t*& pEnd, const T& value, int size = sizeof(T)) {
    memcpy(pEnd, &value, sizeof(T));
    pEnd += size;
}

/** grcVertexBuffer::ConvertToMemExport @ 0x821576E0 | size: 0x710 */
void grcVertexBuffer::ConvertToMemExport() {
    grcFvf* const pFormat = CreateMemExportFormat(*m_pFormat);
    int stride = pFormat->m_stride;
    if ((stride & 15) != 0) {
        stride += 16 - (stride & 15);
    }

    D3DBuffer* pBuffer;
    const uint32_t usage = m_usage | 4;
    if (IsBuildingResource()) {
        pBuffer = static_cast<D3DBuffer*>(operator new(sizeof(D3DBuffer)));
        const uint32_t size = m_count * stride;
        void* const pMemory = sysMemAllocator_Allocate(size, 16);
        XGSetVertexBufferHeader(size, 4, 1, 0, pBuffer);
        pBuffer->m_common |= D3DResource::kPhysicalMemory;
        XGOffsetResourceAddress(pBuffer->AsResource(), pMemory);
    } else {
        pBuffer = D3DDevice_CreateVertexBuffer(m_count * stride, usage);
    }
    const uint32_t address = pBuffer->m_address & ~3u;
    uint8_t* pVertex = static_cast<uint8_t*>(
        D3DBuffer_Lock(pBuffer, pBuffer->m_fence, 46, 0, address, 0, address, pBuffer->m_size & 0x3FFFFFC, 0, 0x3000000));

    Lock();
    for (int i = 0; i < m_count; ++i) {
        uint8_t* pEnd = pVertex;
        if (m_pFormat->Has(grcFvf::kPosition)) {
            const grcVector3 position = GetPosition(i);
            Append(pEnd, position, 16);
        }
        if (m_pFormat->Has(grcFvf::kNormal)) {
            Append(pEnd, GetNormal(i));
        }
        for (int j = 0; j < 8; ++j) {
            if (m_pFormat->Has(grcFvf::kTangent0 + j)) {
                Append(pEnd, GetTangent(i, j));
            }
        }
        for (int j = 0; j < grcFvf::kTextureCount; ++j) {
            if (m_pFormat->Has(grcFvf::kTexture0 + j)) {
                grcVector2 texCoord = GetTexCoord(i, j);
                texCoord.y = 1.0f - texCoord.y;
                Append(pEnd, texCoord, 16);
            }
        }
        if (m_pFormat->Has(grcFvf::kBlendWeights)) {
            Append(pEnd, GetBlendWeights(i));
        }
        if (m_pFormat->Has(grcFvf::kBlendIndices)) {
            Append(pEnd, GetPacked(i, grcFvf::kBlendIndices));
        }
        if (m_pFormat->Has(grcFvf::kDiffuse)) {
            Append(pEnd, GetPacked(i, grcFvf::kDiffuse));
        }
        if (m_pFormat->Has(grcFvf::kSpecular)) {
            Append(pEnd, GetPacked(i, grcFvf::kSpecular));
        }
        pVertex += stride;
    }
    Unlock();
    D3D_UnlockResource(pBuffer->AsResource(), pBuffer->m_address & ~3u, 0);

    m_stride = stride;
    delete m_pFormat;
    m_pFormat = pFormat;

    D3DBuffer* const pOldBuffer = m_pBuffer;
    m_pBuffer = pBuffer;
    if (IsBuildingResource()) {
        operator delete(pOldBuffer);
    } else if (pOldBuffer != nullptr) {
        D3DResource_Release(pOldBuffer->AsResource());
    }

    for (int channel = 0; channel < grcFvf::kChannelCount; ++channel) {
        m_bHas[channel] = m_pFormat->Has(channel);
        m_sizes[channel] = m_pFormat->Has(channel) ? g_grcDataFormatSizes[m_pFormat->GetFormat(channel)] : 0;
    }
    m_bPackedNormal = false;
    m_bPackedTangent = false;
    m_bPackedBinormal = false;
    m_bMemExport = true;
    ComputeOffsets();
}

/** grcVertexBuffer::CopyFrom @ 0x82156008 | size: 0x158 */
void grcVertexBuffer::CopyFrom(grcVertexBuffer& other) {
    if (!m_bLocked) {
        Lock();
    }
    other.Lock();
    m_bMemExport = other.m_bMemExport;
    if (m_bMemExport) {
        memcpy(m_offsets, other.m_offsets, sizeof(m_offsets));
    }
    memcpy(m_pLocked, other.m_pLocked, m_count * m_stride);

    if (other.m_pAdjacency != nullptr) {
        delete m_pAdjacency;
        const grcVertexAdjacency& source = *other.m_pAdjacency;
        grcVertexAdjacency* const pCopy = new grcVertexAdjacency;
        if (pCopy != nullptr) {
            const int count = source.GetCount();
            pCopy->Resize(static_cast<uint16_t>(count));
            for (int i = 0; i < count; ++i) {
                const int neighbourCount = source[i].GetCount();
                (*pCopy)[i].Resize(static_cast<uint16_t>(neighbourCount));
                for (int j = 0; j < neighbourCount; ++j) {
                    (*pCopy)[i][j] = source[i][j];
                }
            }
        }
        m_pAdjacency = pCopy;
    }
}

/** grcVertexBuffer::SetVertex @ 0x82156228 | size: 0x798 */
void grcVertexBuffer::SetVertex(int index, const grcMeshVertex& vertex, const uint8_t* pBoneRemap) {
    if (!m_bLocked) {
        Lock();
    }
    uint8_t* const pVertex = m_pLocked + m_stride * index;
    memcpy(pVertex, vertex.m_position, m_sizes[grcFvf::kPosition]);

    if (m_pFormat->Has(grcFvf::kBlendIndices)) {
        // Bones without weight become the first one, so that the shader needs fewer matrices. The first weight is
        // what the others leave.
        uint8_t* const pWeights = pVertex + m_offsets[grcFvf::kBlendWeights];
        const uint32_t bone0 = pBoneRemap[vertex.m_binding.m_indices[0]];
        uint32_t bone1 = pBoneRemap[vertex.m_binding.m_indices[1]];
        uint32_t bone2 = pBoneRemap[vertex.m_binding.m_indices[2]];
        uint32_t bone3 = pBoneRemap[vertex.m_binding.m_indices[3]];
        if (m_bMemExport) {
            const float weight1 = vertex.m_binding.m_weights[1];
            const float weight2 = vertex.m_binding.m_weights[2];
            const float weight3 = vertex.m_binding.m_weights[3];
            float* const pOut = reinterpret_cast<float*>(pWeights);
            pOut[1] = weight1;
            pOut[2] = weight2;
            pOut[3] = weight3;
            pOut[0] = 1.0f - weight1 - weight2 - weight3;
            if (weight3 < 0.0001f) {
                bone3 = bone0;
            }
            if (weight2 < 0.0001f) {
                bone2 = bone0;
            }
            if (weight1 < 0.0001f) {
                bone1 = bone0;
            }
            *reinterpret_cast<uint32_t*>(pVertex + m_offsets[grcFvf::kBlendIndices]) =
                bone3 << 24 | bone0 << 16 | bone1 << 8 | bone2;
        } else {
            const int weight1 = static_cast<int>(vertex.m_binding.m_weights[1] * 255.0f);
            const int weight2 = static_cast<int>(vertex.m_binding.m_weights[2] * 255.0f);
            const int weight3 = static_cast<int>(vertex.m_binding.m_weights[3] * 255.0f);
            uint32_t* const pOut = reinterpret_cast<uint32_t*>(pWeights);
            const int weight0 = 255 - weight3 - weight2 - weight1;
            pOut[0] = static_cast<uint32_t>(weight3 & 0xFF) << 24 | static_cast<uint32_t>(weight0 & 0xFF) << 16 |
                      static_cast<uint32_t>(weight1 & 0xFF) << 8 | static_cast<uint32_t>(weight2 & 0xFF);
            if (weight3 == 0) {
                bone3 = bone0;
            }
            if (weight2 == 0) {
                bone2 = bone0;
            }
            if (weight1 == 0) {
                bone1 = bone0;
            }
            pOut[1] = bone3 << 24 | bone0 << 16 | bone1 << 8 | bone2;
        }
    }

    if (m_pFormat->Has(grcFvf::kNormal)) {
        if (!m_bMemExport && m_pFormat->GetFormat(grcFvf::kNormal) == grcdsUbyte4) {
            int offset = 0;
            for (int channel = 0; channel < grcFvf::kNormal; ++channel) {
                offset += m_pFormat->GetSize(channel);
            }
            *reinterpret_cast<uint32_t*>(pVertex + offset) = PackVector(vertex.m_normal);
        } else {
            memcpy(pVertex + m_offsets[grcFvf::kNormal], vertex.m_normal, m_sizes[grcFvf::kNormal]);
        }
    }

    if (m_pFormat->Has(grcFvf::kDiffuse)) {
        uint32_t color;
        util_PackColorRGBA(&color, vertex.m_diffuse);
        memcpy(pVertex + m_offsets[grcFvf::kDiffuse], &color, m_sizes[grcFvf::kDiffuse]);
    }

    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (!m_pFormat->Has(grcFvf::kTexture0 + i)) {
            continue;
        }
        // The first row of a texture is the top one. All coordinates have the format of the first.
        uint8_t* const pOut = pVertex + m_offsets[grcFvf::kTexture0 + i];
        if (m_pFormat->GetFormat(grcFvf::kTexture0) == grcdsHalf2) {
            reinterpret_cast<uint16_t*>(pOut)[0] = PackHalf(vertex.m_texCoords[i][0]);
            reinterpret_cast<uint16_t*>(pOut)[1] = PackHalf(1.0f - vertex.m_texCoords[i][1]);
        } else {
            reinterpret_cast<float*>(pOut)[0] = vertex.m_texCoords[i][0];
            reinterpret_cast<float*>(pOut)[1] = 1.0f - vertex.m_texCoords[i][1];
        }
    }

    const grcMeshTangents* const pTangents = vertex.m_tangents;    // the formats of the game have one
    for (int i = 0; i < 8; ++i) {
        const int channel = grcFvf::kTangent0 + i;
        if (!m_pFormat->Has(channel)) {
            continue;
        }
        const float* const pTangent = pTangents[i].m_tangent;
        if (m_pFormat->Has(grcFvf::kBinormal0 + i)) {
            if (m_pFormat->GetFormat(channel) == grcdsUbyte4) {
                *reinterpret_cast<uint32_t*>(pVertex + m_offsets[channel]) = PackVector(pTangent);
            } else {
                memcpy(pVertex + m_offsets[channel], pTangent, m_sizes[channel]);
            }
        } else {
            // Without a binormal, w says on which side it is.
            float cross[3];
            Cross(cross, pTangent, vertex.m_normal);
            const float tangent[4] = {pTangent[0], pTangent[1], pTangent[2],
                                      Dot3(cross, pTangents[i].m_binormal) >= 0.0f ? -1.0f : 1.0f};
            if (m_pFormat->GetFormat(channel) == grcdsUbyte4) {
                *reinterpret_cast<uint32_t*>(pVertex + m_offsets[channel]) = grcPackTangent(tangent);
            } else {
                memcpy(pVertex + m_offsets[channel], tangent, m_sizes[channel]);
            }
        }
    }

    for (int i = 0; i < 8; ++i) {
        const int channel = grcFvf::kBinormal0 + i;
        if (m_pFormat->Has(channel)) {
            const float* const pBinormal = pTangents[i].m_binormal;
            if (m_pFormat->GetFormat(channel) == grcdsUbyte4) {
                *reinterpret_cast<uint32_t*>(pVertex + m_offsets[channel]) = PackVector(pBinormal);
            } else {
                memcpy(pVertex + m_offsets[channel], pBinormal, m_sizes[channel]);
            }
        }
    }
}

/** grcVertexBuffer::SetPosition @ 0x821569C0 | size: 0x80 */
void grcVertexBuffer::SetPosition(int index, const float* pPosition) {
    if (m_pFormat->Has(grcFvf::kPosition)) {
        if (!m_bLocked) {
            Lock();
        }
        memcpy(GetChannel(index, grcFvf::kPosition), pPosition, m_sizes[grcFvf::kPosition]);
    }
}

/** grcVertexBuffer::SetNormal @ 0x82156A40 | size: 0xDC */
void grcVertexBuffer::SetNormal(int index, const float* pNormal) {
    if (m_pFormat->Has(grcFvf::kNormal)) {
        if (!m_bLocked) {
            Lock();
        }
        uint8_t* const pOut = GetChannel(index, grcFvf::kNormal);
        if (m_pFormat->GetFormat(grcFvf::kNormal) == grcdsUbyte4) {
            *reinterpret_cast<uint32_t*>(pOut) = PackVector(pNormal);
        } else {
            memcpy(pOut, pNormal, m_sizes[grcFvf::kNormal]);
        }
    }
}

/** grcVertexBuffer::SetCursorTangent @ 0x82156B20 | size: 0xDC */
void grcVertexBuffer::SetCursorTangent(int, const float* pTangent) {
    if (m_pFormat->Has(grcFvf::kTangent0)) {
        if (!m_bLocked) {
            Lock();
        }
        uint8_t* const pOut = m_pCursor + m_offsets[grcFvf::kTangent0];
        if (m_bPackedTangent) {
            *reinterpret_cast<uint32_t*>(pOut) = PackVector(pTangent);
        } else {
            memcpy(pOut, pTangent, m_sizes[grcFvf::kTangent0]);
        }
    }
}

/** grcVertexBuffer::SetTangent @ 0x82156C00 | size: 0x1D4 */
void grcVertexBuffer::SetTangent(int index, int, const float* pTangent, const float* pBinormal, const float* pNormal) {
    if (!m_pFormat->Has(grcFvf::kTangent0)) {
        return;
    }
    if (!m_bLocked) {
        Lock();
    }
    uint8_t* const pOut = GetChannel(index, grcFvf::kTangent0);
    if (!m_pFormat->Has(grcFvf::kBinormal0)) {
        float cross[3];
        if (pNormal != nullptr) {
            Cross(cross, pTangent, pNormal);
        } else {
            const grcVector4 normal = GetNormal(index);
            Cross(cross, pTangent, &normal.x);
        }
        float* const pVector = reinterpret_cast<float*>(pOut);
        pVector[0] = pTangent[0];
        pVector[1] = pTangent[1];
        pVector[2] = pTangent[2];
        pVector[3] = 0.0f > Dot3(pBinormal, cross) ? 1.0f : -1.0f;
    } else if (m_bPackedTangent) {
        *reinterpret_cast<uint32_t*>(pOut) = PackVector(pTangent);
    } else {
        memcpy(pOut, pTangent, m_sizes[grcFvf::kTangent0]);
    }
}

/** grcVertexBuffer::GetNormal @ 0x82155B08 | size: 0xCC */
grcVector4 grcVertexBuffer::GetNormal(int index) {
    grcVector4 result;
    if (m_pFormat->Has(grcFvf::kNormal)) {
        if (!m_bLocked) {
            Lock();
        }
        const uint8_t* const pNormal = GetChannel(index, grcFvf::kNormal);
        if (m_bPackedNormal) {
            UnpackVector(&result.x, *reinterpret_cast<const uint32_t*>(pNormal));
        } else {
            memcpy(&result, pNormal, 16);
        }
    }
    return result;
}

/** grcVertexBuffer::GetCursorNormal @ 0x82155BD8 | size: 0xC8 */
grcVector4 grcVertexBuffer::GetCursorNormal() {
    grcVector4 result;
    if (m_pFormat->Has(grcFvf::kNormal)) {
        if (!m_bLocked) {
            Lock();
        }
        const uint8_t* const pNormal = m_pCursor + m_offsets[grcFvf::kNormal];
        if (m_bPackedNormal) {
            UnpackVector(&result.x, *reinterpret_cast<const uint32_t*>(pNormal));
        } else {
            memcpy(&result, pNormal, 16);
        }
    }
    return result;
}

/** grcVertexBuffer::GetTangent @ 0x82155DE8 | size: 0xF0 */
grcVector4 grcVertexBuffer::GetTangent(int index, int channel) {
    grcVector4 result;
    if (m_pFormat->Has(grcFvf::kTangent0 + channel)) {
        if (!m_bLocked) {
            Lock();
        }
        const uint8_t* const pTangent = GetChannel(index, grcFvf::kTangent0 + channel);
        if (m_bPackedTangent) {
            UnpackVector(&result.x, *reinterpret_cast<const uint32_t*>(pTangent));
        } else {
            memcpy(&result, pTangent, 16);
        }
    }
    return result;
}

/** grcVertexBuffer::GetTexCoord @ 0x82155CA0 | size: 0x148 */
grcVector2 grcVertexBuffer::GetTexCoord(int index, int channel) {
    grcVector2 result;
    if (m_pFormat->Has(grcFvf::kTexture0 + channel)) {
        if (!m_bLocked) {
            Lock();
        }
        const uint8_t* const pTexCoord = GetChannel(index, grcFvf::kTexture0 + channel);
        if (m_pFormat->GetFormat(grcFvf::kTexture0) == grcdsHalf2) {
            result.x = UnpackHalf(reinterpret_cast<const uint16_t*>(pTexCoord)[0]);
            result.y = UnpackHalf(reinterpret_cast<const uint16_t*>(pTexCoord)[1]);
        } else {
            memcpy(&result, pTexCoord, 8);
        }
        result.y = 1.0f - result.y;
    }
    return result;
}

/** grcVertexBuffer::GetBlendWeights @ 0x82155ED8 | size: 0x130 */
grcVector4 grcVertexBuffer::GetBlendWeights(int index) {
    grcVector4 result;
    result.x = result.y = result.z = result.w = 0.0f;
    if (m_pFormat->Has(grcFvf::kBlendWeights)) {
        if (!m_bLocked) {
            Lock();
        }
        const uint8_t* const pWeights = GetChannel(index, grcFvf::kBlendWeights);
        if (m_bMemExport) {
            memcpy(&result, pWeights, 16);
        } else {
            const uint32_t packed = *reinterpret_cast<const uint32_t*>(pWeights);
            result.x = static_cast<float>((packed >> 16) & 0xFF) * 0.0039215684f;
            result.y = static_cast<float>((packed >> 8) & 0xFF) * 0.0039215684f;
            result.z = static_cast<float>(packed & 0xFF) * 0.0039215684f;
            result.w = static_cast<float>(packed >> 24) * 0.0039215684f;
        }
    }
    return result;
}

/** grcVertexBuffer::GetPosition @ 0x82155A98 | size: 0x6C */
grcVector3 grcVertexBuffer::GetPosition(int index) {
    grcVector3 result;
    if (m_bHas[grcFvf::kPosition]) {
        if (!m_bLocked) {
            Lock();
        }
        memcpy(&result, m_pLocked + m_stride * index, sizeof(result));
    }
    return result;
}

/** grcVertexBuffer::MoveCursorToStart @ 0x821554B0 | size: 0x5C */
void grcVertexBuffer::MoveCursorToStart() {
    if (!m_bLocked) {
        Lock();
    }
    m_pCursor = m_pLocked;
}

/** grcVertexBuffer::SwapVertices @ 0x821559E8 | size: 0xB0 */
void grcVertexBuffer::SwapVertices(int a, int b) {
    if (!m_bLocked) {
        Lock();
    }
    uint8_t* const pA = m_pLocked + m_stride * a;
    uint8_t* const pB = m_pLocked + m_stride * b;
    uint8_t* const pTemporary = static_cast<uint8_t*>(__builtin_alloca(m_stride));
    memcpy(pTemporary, pA, m_stride);
    memcpy(pA, pB, m_stride);
    memcpy(pB, pTemporary, m_stride);
    if (m_pAdjacency != nullptr) {
        m_pAdjacency->Swap(a, b);
    }
}

/** grcVertexBuffer::Create @ 0x82154B68 | size: 0x74 */
grcVertexBuffer* grcVertexBuffer::Create(int count, uint32_t usage, const grcFvf& format, bool isMemExport) {
    return new grcVertexBuffer(count, usage, format, isMemExport);
}

// ── Vertices at the same position ────────────────────────────────────────────────────────────────

/** grcVertexBuffer::CreateAdjacency @ 0x82155418 | size: 0x94 */
void grcVertexBuffer::CreateAdjacency(float tolerance) {
    m_pAdjacency = new grcVertexAdjacency;
    m_pAdjacency->Build(*this, tolerance);
}

/** grcVertexAdjacency::grcVertexAdjacency @ 0x82156DD8 | size: 0xA4 */
grcVertexAdjacency::grcVertexAdjacency(const grcResourceMap& map) : atArray(map) {
    for (int i = 0; i < GetCount(); ++i) {
        new (&(*this)[i]) atArray<int32_t>(map);
    }
}

/** grcVertexAdjacency::~grcVertexAdjacency @ 0x82156160 | size: 0xC8 - also frees the object */
grcVertexAdjacency::~grcVertexAdjacency() {
    for (int i = 0; i < GetCount(); ++i) {
        (*this)[i].Reset();
    }
    Reset();
}

static bool IsNear(const grcVector3& a, const grcVector3& b, float tolerance) {
    return a.x >= b.x - tolerance && a.y >= b.y - tolerance && a.z >= b.z - tolerance && b.x + tolerance >= a.x &&
           b.y + tolerance >= a.y && b.z + tolerance >= a.z;
}

/** grcVertexAdjacency::Build @ 0x82154770 | size: 0x31C */
void grcVertexAdjacency::Build(grcVertexBuffer& buffer, float tolerance) {
    const int count = buffer.m_count;
    Resize(static_cast<uint16_t>(count));
    for (int i = 0; i < count; ++i) {
        const grcVector3 position = buffer.GetPosition(i);
        int neighbourCount = 0;
        for (int j = 0; j < count; ++j) {
            if (j != i && IsNear(position, buffer.GetPosition(j), tolerance)) {
                ++neighbourCount;
            }
        }
        atArray<int32_t>& neighbours = (*this)[i];
        neighbours.Resize(static_cast<uint16_t>(neighbourCount));
        neighbourCount = 0;
        for (int j = 0; j < count; ++j) {
            if (j != i && IsNear(position, buffer.GetPosition(j), tolerance)) {
                (*this)[i][neighbourCount++] = j;
            }
        }
    }
}

/** grcVertexAdjacency::Swap @ 0x82154A90 | size: 0xD4 */
void grcVertexAdjacency::Swap(int a, int b) {
    (*this)[a].Swap((*this)[b]);
    for (int i = 0; i < GetCount(); ++i) {
        for (int j = 0; j < (*this)[i].GetCount(); ++j) {
            int32_t& neighbour = (*this)[i][j];
            if (neighbour == a) {
                neighbour = b;
            } else if (neighbour == b) {
                neighbour = a;
            }
        }
    }
}

// ── Index buffers ────────────────────────────────────────────────────────────────────────────────

/** grcIndexBuffer::grcIndexBuffer @ 0x821589B8 | size: 0x118 */
grcIndexBuffer::grcIndexBuffer(int count, int indexSize)
    : m_count(count), m_indexSize(indexSize), m_pMemory(nullptr), m_bLocked(false), m_unk15{} {
    if (IsBuildingResource()) {
        D3DBuffer* const pBuffer = static_cast<D3DBuffer*>(operator new(sizeof(D3DBuffer)));
        const uint32_t size = m_count * m_indexSize;
        m_pMemory = sysMemAllocator_Allocate(size, 16);
        pBuffer->m_common = 0x40020001;
        if (m_indexSize == 4) {
            pBuffer->m_common = 0xC0020001;
        }
        pBuffer->m_fence = 0;
        pBuffer->m_address = AddressOf(m_pMemory);
        pBuffer->m_size = size;
        pBuffer->m_unk08 = 0xFFFF0000;
        m_pBuffer = pBuffer;
    } else {
        m_pBuffer = D3DDevice_CreateIndexBuffer(m_count * m_indexSize, 0, m_indexSize == 2 ? 0 : 1);
    }
}

/** grcIndexBuffer::Create @ 0x82158BD0 | size: 0x78 */
grcIndexBuffer* grcIndexBuffer::Create(int count, int indexSize) {
    return new grcIndexBuffer(count, indexSize);
}

/** grcIndexBuffer::Lock @ 0x82158AD0 | size: 0x84 */
bool grcIndexBuffer::Lock() {
    if (!m_bLocked && m_pBuffer != nullptr) {
        m_pLocked = D3DBuffer_Lock(m_pBuffer, m_pBuffer->m_fence, 47, 0, m_pBuffer->m_address, 0, m_pBuffer->m_address,
                                   m_pBuffer->m_size, 2, 0);
        m_bLocked = true;
    }
    return m_bLocked;
}

/** grcIndexBuffer::Unlock @ 0x82158B58 | size: 0x74 - returns whether the buffer is not locked any more */
bool grcIndexBuffer::Unlock() {
    if (m_bLocked) {
        if (m_pBuffer != nullptr && !rage::g_bTextureEndianDirty) {
            D3D_UnlockResource(m_pBuffer->AsResource(), m_pBuffer->m_address, 0);
        }
        m_bLocked = false;
    }
    return !m_bLocked;
}

/** Inlined in the original. */
grcIndexBuffer::~grcIndexBuffer() {
    if (m_pMemory != nullptr) {
        sysMemAllocator_Free(m_pMemory);
    }
    ReleaseBuffer(m_pBuffer);
}
