/**
 * grc_texture_dictionary.cpp — textures by the hash of their name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The members of rage::pgDictionary, which only the textures use.
 */

#include "grc_texture_xenon.hpp"
#include "rage/rage_allocator.h"
#include "rage/misc/rage_cm_name_table.hpp"
#include "graphics/grc_texture.hpp"

grcTextureDictionary* g_pTextureDictionary = nullptr;  // @ 0x8271A378

namespace rage {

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

/** pgDictionary::pgDictionary @ 0x820C32B8 | size: 0xF0 */
template <class T> pgDictionary<T>::pgDictionary(uint32_t capacity)
    : m_pParent(nullptr), m_refCount(1), m_pHashes(capacity != 0 ? new uint32_t[capacity] : nullptr), m_count(0),
      m_capacity(static_cast<uint16_t>(capacity)),
      m_ppEntries(capacity != 0 ? new T*[capacity] : nullptr), m_entryCount(0),
      m_entryCapacity(static_cast<uint16_t>(capacity)) {
    if (m_ppEntries != nullptr) {
        // Counted down as a signed number, like every array of objects that the original's compiler constructs.
        T** ppEntry = m_ppEntries;
        for (int last = static_cast<int>(capacity - 1); last >= 0; --last) {
            PlaceTexture(*ppEntry++);
        }
    }
}

/** pgDictionary::pgDictionary(map) @ 0x820C39D8 | size: 0xD8 */
template <class T> pgDictionary<T>::pgDictionary(const grcResourceMap& map) {
    rage::RelocateOrClear(m_pParent);
    map.Fixup(m_pHashes);
    map.Fixup(m_ppEntries);
    for (int i = 0; i < m_entryCount; ++i) {
        PlaceTexture(m_ppEntries[i]);
    }
}

/** pgDictionary::~pgDictionary @ 0x820C33A8 | size: 0x140 (deleting: 0x820C3658) */
template <class T> pgDictionary<T>::~pgDictionary() {
    if (m_pParent != nullptr) {
        m_pParent->Release();
    }
    m_pParent = nullptr;
    for (int i = 0; i < m_entryCount; ++i) {
        m_ppEntries[i]->Release();
    }
    if (m_entryCapacity != 0) {
        rage_free(m_ppEntries);
    }
    if (m_capacity != 0) {
        rage_free(m_pHashes);
    }
}

/** pgDictionary::SetCurrent @ 0x820C34E8 | size: 0x58 */
template <class T> pgDictionary<T>* pgDictionary<T>::SetCurrent(pgDictionary* pDictionary) {
    pgDictionary* const pPrevious = g_pTextureDictionary;
    g_pTextureDictionary = pDictionary;
    if (pDictionary != nullptr) {
        pDictionary->AddRef();
    }
    if (pPrevious != nullptr) {
        pPrevious->Release();
    }
    return pPrevious;
}

/** pgDictionary::Add @ 0x820C3540 | size: 0x118 */
template <class T> bool pgDictionary<T>::Add(const char* pName, T* pEntry) {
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
    for (int i = m_entryCount; i > index; --i) {
        m_ppEntries[i] = m_ppEntries[i - 1];
    }
    ++m_entryCount;
    m_ppEntries[index] = pEntry;
    return true;
}

template <class T> int pgDictionary<T>::Find(uint32_t hash) const {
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

template class pgDictionary<grcTexture>;

}  // namespace rage
