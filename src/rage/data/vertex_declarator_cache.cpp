/**
 * vertex_declaration_cache.cpp — Vertex declarations of models, shared by all with the same vertex format
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names consist of the vertex formats. The map only refers to the declarations.
 */

#include "graphics/grc_device.hpp"
#include "rage/at_map.hpp"
#include "rage/debug_log.h"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/memory/alternate_allocator.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" void XMemFree(void* ptr, uint32_t attributes);             // @ 0x820C02D0 — frees a physical allocation

/**
 * grmModelFactory::sm_DeclMap in the messages of the original. Its functions there:
 * Insert @ 0x820F4E68, Remove @ 0x820F5000, Rehash @ 0x820F5138, Clear @ 0x820F4D38.
 */
using grmDeclarationMap = rage::atMap<const char*, D3DVertexDeclaration*>;
grmDeclarationMap g_grmDeclarations;  // @ 0x82607A5C

/**
 * grmReleaseDeclaration @ 0x820F4B68 | size: 0x188
 *
 * Drops one reference on a declaration. The last one frees it and removes its
 * entry from the map.
 */
void grmReleaseDeclaration(D3DVertexDeclaration* declaration) {
    if (declaration == nullptr) {
        return;
    }
    int32_t& references = reinterpret_cast<int32_t*>(declaration)[1];
    if (--references != 0) {
        return;
    }
    XMemFree(declaration, 0x24800000);

    for (grmDeclarationMap::Iterator it(g_grmDeclarations); !it.IsAtEnd(); it.Next()) {
        if (it->m_value == declaration) {
            AlternateAllocatorScope alternateAllocator;
            g_grmDeclarations.Remove(it->m_key);
            return;
        }
    }
    rage_DebugLog("Attempting to delete a declarator not in the cache?");
}

/** Adds a D3DVertexDeclaration element. */
static void AddElement(grcVertexElement*& pElement, int stream, grcVertexElementType type, int& channel, int size,
                       int format) {
    pElement->m_stream = stream;
    pElement->m_type = type;
    pElement->m_channel = channel++;
    pElement->m_size = size;
    pElement->m_format = format;
    ++pElement;
}

/** Every skinned vertex has two more in stream 3, although the buffers of the game do not contain them. */
static void AddSkinningPositions(grcVertexElement*& pElement, int& position) {
    const int positionCount = position;
    position = 2;
    for (int i = 0; i < 2; ++i) {
        const bool isSecond = (i & 1) != 0;
        AddElement(pElement, 3, grcvetTransformedPosition, position, isSecond ? 12 : 16,
                   isSecond ? grcdsFloat3 : grcdsFloat4);
    }
    position = positionCount;
}

/** The elements of vertices that a shader writes: every channel but the colours is a vector. Returns their number.
 *  @ 0x820F3D28 | size: 0x468 */
static int AddExportElements(grcVertexElement* pElements, const grcFvf& format, int stream, int& position,
                             int& normal, int& binormal, int& tangent, int& texture, int& blendWeights,
                             int& blendIndices, int& color) {
    static const int kColor = 4;    // 4 bytes
    grcVertexElement* pElement = pElements;
    if (format.Has(grcFvf::kPosition)) {
        AddElement(pElement, stream, grcvetTransformedPosition, position, 16, grcdsFloat4);
    }
    if (format.Has(grcFvf::kNormal)) {
        AddElement(pElement, stream, grcvetNormal, normal, 16, grcdsFloat4);
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (format.Has(grcFvf::kBinormal0 + i)) {
            AddElement(pElement, stream, grcvetBinormal, binormal, 16, grcdsFloat4);
        }
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (format.Has(grcFvf::kTangent0 + i)) {
            AddElement(pElement, stream, grcvetTangent, tangent, 16, grcdsFloat4);
        }
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (format.Has(grcFvf::kTexture0 + i)) {
            AddElement(pElement, stream, grcvetTexture, texture, 16, grcdsFloat4);
        }
    }
    if (format.Has(grcFvf::kBlendWeights)) {
        AddElement(pElement, stream, grcvetBlendWeights, blendWeights, 16, grcdsFloat4);
    }
    if (format.Has(grcFvf::kBlendIndices)) {
        AddElement(pElement, stream, grcvetBlendIndices, blendIndices, 16, kColor);
    }
    if (format.Has(grcFvf::kDiffuse)) {
        AddElement(pElement, stream, grcvetColor, color, 4, kColor);
    }
    if (format.Has(grcFvf::kSpecular)) {
        AddElement(pElement, stream, grcvetColor, color, 4, kColor);
    }
    if (format.Has(grcFvf::kBlendIndices)) {
        AddSkinningPositions(pElement, position);
    }
    return static_cast<int>(pElement - pElements);
}

/** The elements of vertices in the format of a mesh. Returns their number.
 *  @ 0x820F4190 | size: 0x720 */
static int AddElements(grcVertexElement* pElements, const grcFvf& format, int stream, int& position,
                       int& normal, int& binormal, int& tangent, int& texture, int& blendWeights,
                       int& blendIndices, int& color) {
    grcVertexElement* pElement = pElements;
    const auto add = [&](int channel, grcVertexElementType type, int& count) {
        if (format.Has(channel)) {
            AddElement(pElement, stream, type, count, format.GetSize(channel), format.GetFormatInline(channel));
        }
    };
    const auto addVector = [&](int channel, grcVertexElementType type, int& count) {
        if (format.Has(channel)) {
            AddElement(pElement, stream, type, count, format.GetSizeInline(channel), format.GetFormatInline(channel));
        }
    };
    add(grcFvf::kPosition, grcvetTransformedPosition, position);
    add(grcFvf::kBlendWeights, grcvetBlendWeights, blendWeights);
    add(grcFvf::kBlendIndices, grcvetBlendIndices, blendIndices);
    add(grcFvf::kNormal, grcvetNormal, normal);
    add(grcFvf::kDiffuse, grcvetColor, color);
    add(grcFvf::kSpecular, grcvetColor, color);
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        add(grcFvf::kTexture0 + i, grcvetTexture, texture);
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        addVector(grcFvf::kTangent0 + i, grcvetTangent, tangent);
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        addVector(grcFvf::kBinormal0 + i, grcvetBinormal, binormal);
    }
    if (format.Has(grcFvf::kBlendIndices)) {
        AddSkinningPositions(pElement, position);
    }
    return static_cast<int>(pElement - pElements);
}

/** grmGetDeclaration @ 0x820F48B0 | size: 0x2B4 */
D3DVertexDeclaration* grmGetDeclaration(const grcFvf* pFormat0, const grcFvf* pFormat1) {
    static const int kMaxElements = 64;
    const grcFvf* const formats[4] = {pFormat0, pFormat1, nullptr, nullptr};

    char name[48];
    char* pEnd = name;
    for (int stream = 0; stream < 4; ++stream) {
        if (formats[stream] != nullptr) {
            pEnd += formats[stream]->WriteName(pEnd);
        } else {
            std::sprintf(pEnd, "no%d", stream);
            pEnd += 3;
        }
    }
    *pEnd = '\0';

    if (D3DVertexDeclaration* const* const pKnown = g_grmDeclarations.Find(static_cast<const char*>(name))) {
        ++reinterpret_cast<int32_t*>(*pKnown)[1];
        return *pKnown;
    }

    AlternateAllocatorScope alternateAllocator;
    int position = 0, normal = 0, binormal = 0, tangent = 0, texture = 0, blendWeights = 0, blendIndices = 0, color = 0;
    grcVertexElement elements[kMaxElements];
    int count = 0;
    for (int stream = 0; stream < 4; ++stream) {
        if (formats[stream] != nullptr) {
            count += formats[stream]->m_bAligned
                         ? AddExportElements(&elements[count], *formats[stream], stream, position, normal, binormal,
                                             tangent, texture, blendWeights, blendIndices, color)
                         : AddElements(&elements[count], *formats[stream], stream, position, normal, binormal,
                                       tangent, texture, blendWeights, blendIndices, color);
        }
    }
    D3DVertexDeclaration* const pDeclaration = grcDevice_CreateVertexDeclaration(elements, count);
    g_grmDeclarations.Insert(static_cast<const char*>(name), pDeclaration);
    return pDeclaration;
}

/** grmClearDeclarations — the original calls the function of the map, 0x820F4D38. */
void grmClearDeclarations() {
    g_grmDeclarations.Clear();
}

bool grmHasDeclarations() {
    return g_grmDeclarations.GetCount() != 0;
}

// ── Vertices made from meshes ────────────────────────────────────────────────────────────────────

grmVertexOptions g_grmVertexOptions;

/** grmVertexOptions::grmVertexOptions @ 0x8257BDD8 | size: 0xB8 */
grmVertexOptions::grmVertexOptions() : m_sets() {
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        Set(kNoBinormals0, i, true);
    }
    Set(kPackedNormals, 0, true);
}

/** grmVertexOptions::Set @ 0x820F3AB0 | size: 0x160 */
void grmVertexOptions::Set(int first, int index, bool isOn) {
    const int option = first + index;
    const uint32_t bit = 1u << (option & 31);
    for (auto& set : m_sets) {
        if (isOn) {
            set[option >> 5] |= bit;
        } else {
            set[option >> 5] &= ~bit;
        }
    }
}
