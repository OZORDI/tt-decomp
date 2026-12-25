/**
 * grc_texture_dictionary.cpp — textures by the hash of their name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class is rage::pgDictionary<rage::grcTexture> (vtable @ 0x82027824).
 */

#include "grc_texture_xenon.hpp"
#include "rage/rage_allocator.h"
#include "rage/misc/rage_cm_name_table.hpp"
#include "graphics/grc_texture.hpp"

grcTextureDictionary* g_pTextureDictionary = nullptr;  // @ 0x8271A378

namespace rage {
}

/** Restores a texture that can be a part of the resource being loaded; else there is none. @ 0x820C38A8 | size: 0x130 */
static void PlaceTexture(grcTexture*& texture) {
    if (!grcResourceMap::IsLoading(texture)) {
        texture = nullptr;
        return;
    }
    grcResourceMap::GetCurrent()->Fixup(texture);
    const grcResourceMap* map = grcResourceMap::GetCurrent();
    if (texture != nullptr) {
        new (texture) grcTextureXenon(*map);
    }
}

/** grcTextureDictionary::grcTextureDictionary @ 0x820C32B8 | size: 0xF0 */
grcTextureDictionary::grcTextureDictionary(uint32_t capacity)
    : m_pParent(nullptr), m_refCount(1), m_pHashes(capacity != 0 ? new uint32_t[capacity] : nullptr), m_count(0),
      m_capacity(static_cast<uint16_t>(capacity)),
      m_ppTextures(capacity != 0 ? new grcTexture*[capacity] : nullptr), m_textureCount(0),
      m_textureCapacity(static_cast<uint16_t>(capacity)) {
    if (m_ppTextures != nullptr) {
        for (uint32_t i = 0; i < capacity; ++i) {
            PlaceTexture(m_ppTextures[i]);
        }
    }
}

/** grcTextureDictionary::grcTextureDictionary(map) @ 0x820C39D8 | size: 0xD8 */
grcTextureDictionary::grcTextureDictionary(const grcResourceMap& map) {
    rage::RelocateOrClear(m_pParent);
    map.Fixup(m_pHashes);
    map.Fixup(m_ppTextures);
    for (int i = 0; i < m_textureCount; ++i) {
        PlaceTexture(m_ppTextures[i]);
    }
}

/** grcTextureDictionary::~grcTextureDictionary @ 0x820C33A8 | size: 0x140 (deleting: 0x820C3658) */
grcTextureDictionary::~grcTextureDictionary() {
    if (m_pParent != nullptr) {
        m_pParent->Release();
    }
    m_pParent = nullptr;
    for (int i = 0; i < m_textureCount; ++i) {
        m_ppTextures[i]->Release();
    }
    if (m_textureCapacity != 0) {
        rage_free(m_ppTextures);
    }
    if (m_capacity != 0) {
        rage_free(m_pHashes);
    }
}

/** grcTextureDictionary::SetCurrent @ 0x820C34E8 | size: 0x58 */
grcTextureDictionary* grcTextureDictionary::SetCurrent(grcTextureDictionary* pDictionary) {
    grcTextureDictionary* const pPrevious = g_pTextureDictionary;
    g_pTextureDictionary = pDictionary;
    if (pDictionary != nullptr) {
        pDictionary->AddRef();
    }
    if (pPrevious != nullptr) {
        pPrevious->Release();
    }
    return pPrevious;
}

/** grcTextureDictionary::Add @ 0x820C3540 | size: 0x118 */
bool grcTextureDictionary::Add(const char* pName, grcTexture* pTexture) {
    const uint32_t hash = rage::cmHashName(pName, 0);
    int index = 0;
    while (index < m_count && m_pHashes[index] <= hash) {
        if (m_pHashes[index] == hash) {
            return false;
        }
        ++index;
    }

    for (int i = m_count; i > index; --i) {
        m_pHashes[i] = m_pHashes[i - 1];
    }
    ++m_count;
    m_pHashes[index] = hash;
    for (int i = m_textureCount; i > index; --i) {
        m_ppTextures[i] = m_ppTextures[i - 1];
    }
    ++m_textureCount;
    m_ppTextures[index] = pTexture;
    return true;
}

int grcTextureDictionary::Find(uint32_t hash) const {
    int low = 0;
    int high = m_count - 1;
    while (low <= high) {
        const int middle = (low + high) >> 1;
        if (m_pHashes[middle] == hash) {
            return middle;
        }
        if (hash < m_pHashes[middle]) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return -1;
}
