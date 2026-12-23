/**
 * grc_texture_dictionary.cpp - loading and freeing of a texture dictionary
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class is rage::pgDictionary<rage::grcTexture> (vtable @ 0x82027824).
 */

#include "grc_texture_xenon.hpp"

extern "C" void rage_free(void* ptr);  // @ 0x820C00C0

/** Restores a texture that can be a part of the resource being loaded; else there is none. @ 0x820C38A8 */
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
