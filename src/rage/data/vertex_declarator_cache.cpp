/**
 * vertex_declaration_cache.cpp — Vertex declarations of models, shared by all with the same vertex format
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A chained hash map at 0x82607A5C. The key consists of the vertex formats. Nodes own their key and only refer to
 * the declaration. Allocations come from operator new, which the original inlines.
 */

#include "graphics/grc_device.hpp"
#include "rage/grmodel/grm_geometry.hpp"
#include "rage/memory/alternate_allocator.hpp"

#include <cstdint>
#include <cstring>

extern "C" {
extern "C" int  fiAsciiTokenizer_0030_g(char* text, const char* format, ...);  // @ 0x82430030  sprintf
extern "C" void rage_free(void* ptr);                                 // @ 0x820C00C0 — operator delete
extern "C" char* rage_strDuplicate(const char* str);                  // @ 0x820C29E0
uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);  // @ 0x8223A710
extern "C" void nop_8240E6D0(const char* format, ...);                // @ 0x8240E6D0 — debug print, empty in retail
extern "C" void XMemFree(void* ptr, uint32_t attributes);             // @ 0x820C02D0 (was _locale_register) — frees a physical allocation
}
namespace rage { uint32_t ComputeHash(const char* text); }  // @ 0x8223A818

struct grmDeclarationNode {
    uint32_t m_name;        // +0x00 — owned string
    uint32_t m_declaration;  // +0x04
    uint32_t m_next;        // +0x08
};
static_assert(sizeof(grmDeclarationNode) == 0x0C, "grmDeclarationNode size mismatch");

struct grmDeclarationMap {
    uint32_t m_buckets;      // +0x00
    uint16_t m_bucketCount;  // +0x04
    uint16_t m_count;        // +0x06
};
static_assert(sizeof(grmDeclarationMap) == 0x08, "grmDeclarationMap size mismatch");

grmDeclarationMap g_grmDeclarations;  // @ 0x82607A5C

namespace {

template <typename T>
T* GuestPointer(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

uint32_t GuestAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

uint32_t* Buckets() {
    return GuestPointer<uint32_t>(g_grmDeclarations.m_buckets);
}

/**
 * atSingleton_5138_g @ 0x820F5138 | size: 0x128
 *
 * Moves every node to a new bucket array. The original also receives the map
 * and does not read it.
 */
void Resize(uint16_t bucketCount) {
    auto* buckets = new uint32_t[bucketCount];
    for (uint32_t i = 0; i < bucketCount; ++i) {
        buckets[i] = 0;
    }

    for (uint32_t i = 0; i < g_grmDeclarations.m_bucketCount; ++i) {
        uint32_t address = Buckets()[i];
        while (address != 0) {
            auto* node = GuestPointer<grmDeclarationNode>(address);
            const uint32_t next = node->m_next;
            uint32_t& head = buckets[rage::ComputeHash(GuestPointer<const char>(node->m_name)) % bucketCount];
            node->m_next = head;
            head = address;
            address = next;
        }
    }

    g_grmDeclarations.m_bucketCount = bucketCount;
    rage_free(Buckets());
    g_grmDeclarations.m_buckets = GuestAddress(buckets);
}

/**
 * atSingleton_5000 @ 0x820F5000 | size: 0x138
 *
 * Removes and deletes the node called `name`. Returns whether it was found.
 * The original also receives the map and does not read it.
 */
bool Remove(const char* name) {
    if (g_grmDeclarations.m_bucketCount == 0) {
        return false;
    }
    uint32_t* link = &Buckets()[rage::ComputeHash(name) % g_grmDeclarations.m_bucketCount];
    for (; *link != 0; link = &GuestPointer<grmDeclarationNode>(*link)->m_next) {
        auto* node = GuestPointer<grmDeclarationNode>(*link);
        const char* nodeName = GuestPointer<const char>(node->m_name);
        if (name != nodeName && (name == nullptr || nodeName == nullptr || strcmp(name, nodeName) != 0)) {
            continue;
        }
        *link = node->m_next;
        rage_free(GuestPointer<char>(node->m_name));
        rage_free(node);
        --g_grmDeclarations.m_count;
        return true;
    }
    return false;
}

/** First node in bucket `bucket` or a later one, which `bucket` is moved to. */
uint32_t FirstNodeFrom(int32_t& bucket) {
    for (; bucket < g_grmDeclarations.m_bucketCount; ++bucket) {
        if (Buckets()[bucket] != 0) {
            return Buckets()[bucket];
        }
    }
    return 0;
}

/**
 * atSingleton_4E68_g @ 0x820F4E68 | size: 0x198
 *
 * Adds a declaration. The original also receives the map and does not read it. The map starts with 11 buckets and grows when it holds
 * as many nodes as buckets. Returns the new node; if it cannot be allocated,
 * the bucket is emptied and null returned.
 */
grmDeclarationNode* Insert(const char* name, D3DVertexDeclaration* const& pDeclaration) {
    if (g_grmDeclarations.m_bucketCount == 0) {
        g_grmDeclarations.m_bucketCount = 11;
        g_grmDeclarations.m_buckets = GuestAddress(new uint32_t[11]);
        for (uint32_t i = 0; i < g_grmDeclarations.m_bucketCount; ++i) {
            Buckets()[i] = 0;
        }
    }
    if (++g_grmDeclarations.m_count == g_grmDeclarations.m_bucketCount) {
        Resize(atHashMap_ChooseBucketCount(g_grmDeclarations.m_bucketCount));
    }

    const uint32_t bucket = rage::ComputeHash(name) % g_grmDeclarations.m_bucketCount;
    auto* node = new grmDeclarationNode;
    if (node != nullptr) {
        char* key = rage_strDuplicate(name);
        const uint32_t next = Buckets()[bucket];
        node->m_name = GuestAddress(rage_strDuplicate(key));
        node->m_next = next;
        node->m_declaration = GuestAddress(pDeclaration);
        Buckets()[bucket] = GuestAddress(node);
        rage_free(key);
    } else {
        Buckets()[bucket] = 0;
    }
    return GuestPointer<grmDeclarationNode>(Buckets()[bucket]);
}

}  // namespace

/**
 * grmReleaseDeclaration @ 0x820F4B68 | size: 0x188
 *
 * Drops one reference on a declaration. The last one frees it and removes its
 * node from the map.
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

    int32_t bucket = 0;
    uint32_t address = FirstNodeFrom(bucket);
    while (address != 0) {
        const auto* node = GuestPointer<grmDeclarationNode>(address);
        if (node->m_declaration == GuestAddress(declaration)) {
            AlternateAllocatorScope alternateAllocator;
            Remove(GuestPointer<const char>(node->m_name));
            return;
        }
        address = node->m_next;
        if (address == 0) {
            ++bucket;
            address = FirstNodeFrom(bucket);
        }
    }
    nop_8240E6D0("Attempting to delete a declaration not in the cache?");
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

/** How many channels of each type the elements have so far. */
struct ChannelCounts {
    int m_position = 0;
    int m_binormal = 0;
    int m_normal = 0;
    int m_blendWeights = 0;
    int m_blendIndices = 0;
    int m_tangent = 0;
    int m_texture = 0;
    int m_color = 0;
};

/** Every skinned vertex has two more in stream 3, although the buffers of the game do not contain them. */
static void AddSkinningPositions(grcVertexElement*& pElement, ChannelCounts& counts) {
    const int positionCount = counts.m_position;
    counts.m_position = 2;
    for (int i = 0; i < 2; ++i) {
        const bool isSecond = (i & 1) != 0;
        AddElement(pElement, 3, grcvetTransformedPosition, counts.m_position, isSecond ? 12 : 16,
                   isSecond ? grcdsFloat3 : grcdsFloat4);
    }
    counts.m_position = positionCount;
}

/** The elements of vertices that a shader writes: every channel but the colours is a vector. Returns their number.
 *  @ 0x820F3D28 */
static int AddExportElements(grcVertexElement* pElements, const grcFvf& format, int stream, ChannelCounts& counts) {
    static const int kColor = 4;    // 4 bytes
    grcVertexElement* pElement = pElements;
    if (format.Has(grcFvf::kPosition)) {
        AddElement(pElement, stream, grcvetTransformedPosition, counts.m_position, 16, grcdsFloat4);
    }
    if (format.Has(grcFvf::kNormal)) {
        AddElement(pElement, stream, grcvetNormal, counts.m_normal, 16, grcdsFloat4);
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (format.Has(grcFvf::kBinormal0 + i)) {
            AddElement(pElement, stream, grcvetBinormal, counts.m_binormal, 16, grcdsFloat4);
        }
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (format.Has(grcFvf::kTangent0 + i)) {
            AddElement(pElement, stream, grcvetTangent, counts.m_tangent, 16, grcdsFloat4);
        }
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        if (format.Has(grcFvf::kTexture0 + i)) {
            AddElement(pElement, stream, grcvetTexture, counts.m_texture, 16, grcdsFloat4);
        }
    }
    if (format.Has(grcFvf::kBlendWeights)) {
        AddElement(pElement, stream, grcvetBlendWeights, counts.m_blendWeights, 16, grcdsFloat4);
    }
    if (format.Has(grcFvf::kBlendIndices)) {
        AddElement(pElement, stream, grcvetBlendIndices, counts.m_blendIndices, 16, kColor);
    }
    if (format.Has(grcFvf::kDiffuse)) {
        AddElement(pElement, stream, grcvetColor, counts.m_color, 4, kColor);
    }
    if (format.Has(grcFvf::kSpecular)) {
        AddElement(pElement, stream, grcvetColor, counts.m_color, 4, kColor);
    }
    if (format.Has(grcFvf::kBlendIndices)) {
        AddSkinningPositions(pElement, counts);
    }
    return static_cast<int>(pElement - pElements);
}

/** The elements of vertices in the format of a mesh. Returns their number. @ 0x820F4190 */
static int AddElements(grcVertexElement* pElements, const grcFvf& format, int stream, ChannelCounts& counts) {
    grcVertexElement* pElement = pElements;
    const auto add = [&](int channel, grcVertexElementType type, int& count) {
        if (format.Has(channel)) {
            AddElement(pElement, stream, type, count, format.GetSize(channel), format.GetFormat(channel));
        }
    };
    add(grcFvf::kPosition, grcvetTransformedPosition, counts.m_position);
    add(grcFvf::kBlendWeights, grcvetBlendWeights, counts.m_blendWeights);
    add(grcFvf::kBlendIndices, grcvetBlendIndices, counts.m_blendIndices);
    add(grcFvf::kNormal, grcvetNormal, counts.m_normal);
    add(grcFvf::kDiffuse, grcvetColor, counts.m_color);
    add(grcFvf::kSpecular, grcvetColor, counts.m_color);
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        add(grcFvf::kTexture0 + i, grcvetTexture, counts.m_texture);
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        add(grcFvf::kTangent0 + i, grcvetTangent, counts.m_tangent);
    }
    for (int i = 0; i < grcFvf::kTextureCount; ++i) {
        add(grcFvf::kBinormal0 + i, grcvetBinormal, counts.m_binormal);
    }
    if (format.Has(grcFvf::kBlendIndices)) {
        AddSkinningPositions(pElement, counts);
    }
    return static_cast<int>(pElement - pElements);
}

/** grmGetDeclaration @ 0x820F48B0 | size: 0x2B4 */
D3DVertexDeclaration* grmGetDeclaration(const grcFvf* pFormat0, const grcFvf* pFormat1) {
    static const int kMaxElements = 63;
    const grcFvf* const formats[4] = {pFormat0, pFormat1, nullptr, nullptr};

    char name[64];
    char* pEnd = name;
    for (int stream = 0; stream < 4; ++stream) {
        if (formats[stream] != nullptr) {
            pEnd += formats[stream]->WriteName(pEnd);
        } else {
            fiAsciiTokenizer_0030_g(pEnd, "no%d", stream);
            pEnd += 3;
        }
    }
    *pEnd = '\0';

    if (g_grmDeclarations.m_bucketCount != 0) {
        uint32_t address = Buckets()[rage::ComputeHash(name) % g_grmDeclarations.m_bucketCount];
        while (address != 0) {
            const grmDeclarationNode* pNode = GuestPointer<grmDeclarationNode>(address);
            if (strcmp(name, GuestPointer<const char>(pNode->m_name)) == 0) {
                auto* pDeclaration = GuestPointer<D3DVertexDeclaration>(pNode->m_declaration);
                ++reinterpret_cast<int32_t*>(pDeclaration)[1];
                return pDeclaration;
            }
            address = pNode->m_next;
        }
    }

    AlternateAllocatorScope alternateAllocator;
    ChannelCounts counts;
    grcVertexElement elements[kMaxElements];
    int count = 0;
    for (int stream = 0; stream < 4; ++stream) {
        if (formats[stream] != nullptr) {
            count += formats[stream]->m_bAligned
                         ? AddExportElements(&elements[count], *formats[stream], stream, counts)
                         : AddElements(&elements[count], *formats[stream], stream, counts);
        }
    }
    D3DVertexDeclaration* const pDeclaration = grcDevice_CreateVertexDeclaration(elements, count);
    Insert(name, pDeclaration);
    return pDeclaration;
}

/** grmClearDeclarations @ 0x820F4D38 | size: 0x12C */
void grmClearDeclarations() {
    for (int i = 0; i < g_grmDeclarations.m_bucketCount; ++i) {
        uint32_t address = Buckets()[i];
        while (address != 0) {
            auto* pNode = GuestPointer<grmDeclarationNode>(address);
            address = pNode->m_next;
            rage_free(GuestPointer<char>(pNode->m_name));
            rage_free(pNode);
        }
    }
    rage_free(Buckets());
    g_grmDeclarations.m_buckets = 0;
    g_grmDeclarations.m_count = 0;
    g_grmDeclarations.m_bucketCount = 0;
}

bool grmHasDeclarations() {
    return g_grmDeclarations.m_count != 0;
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
