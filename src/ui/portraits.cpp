/**
 * portraits.cpp — pictures of the characters and the level for the loading screen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "portraits.hpp"

#include <cstdio>

#include "game/data/gd_char_data.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "hud_internal.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "rage/resource_map.hpp"
#include "rage/resource_memory.hpp"

extern void rage_debugLog(const void* format, ...);         // @ 0x8240E6D0, no-op in the shipped game

void* pgFileLoad_Start(const char* name, pgFileLoad* load, void* buffer);   // @ 0x820F8C38
bool pgFileLoad_Finish(pgFileLoad* load, bool isWaiting);                   // @ 0x820F9178
extern "C" void XMemFree(void* memory, uint32_t attributes);                // @ 0x820C02D0
extern "C" void pgStreamer_Drain();                                         // @ 0x820F8B00

PortraitManager* g_pPortraits = nullptr;    // @ 0x8271A7D8

namespace {

const uint32_t kPortraitBufferSize = 0xB71B0;
const uint32_t kPhysicalMemory = 0xE0010000;

/** Start of every resource file. */
struct ResourceHeader {
    uint32_t m_unk00[2];        // +0x00
    uint32_t m_fileBase;        // +0x08  address the file was saved for
    uint32_t m_unk0C;           // +0x0C
    uint32_t m_unk10[4];        // +0x10
};

const char* GetFolder(int slot) {
    return slot == PortraitManager::SLOT_LEVEL ? "levels" : "characters";
}

/** Waits for a file and moves its pointers. @ 0x822FB948 | size: 0xF0 */
bool FinishPortraitFile(PortraitResource*& resource, pgFileLoad* load) {
    if (!pgFileLoad_Finish(load, true)) {
        return false;
    }
    ResourceHeader* const header = static_cast<ResourceHeader*>(load->m_buffer);
    resource = reinterpret_cast<PortraitResource*>(header + 1);

    const rage::datResourceMap map(resource, header->m_fileBase + sizeof(ResourceHeader), header->m_unk0C);
    if (resource != nullptr) {
        map.Fix(resource->m_pPortraits[0]);
        if (resource->m_pPortraits[0] != nullptr) {
            g_pGrcTextureFactory->PlaceTexture(reinterpret_cast<const grcResourceMap&>(map),
                                               resource->m_pPortraits[0]->m_pTextures, PortraitTextures::COUNT);
        }
    }
    return true;
}

}  // namespace

/** PortraitTextures::Release @ 0x82316BF8 | size: 0x78 */
void PortraitTextures::Release() {
    for (grcTexture*& texture : m_pTextures) {
        if (texture != nullptr) {
            if (--texture->m_refCount == 0) {
                delete texture;
            }
            texture = nullptr;
        }
    }
}

/** PortraitResource::Release @ 0x82316C70 | size: 0x68 */
void PortraitResource::Release() {
    if (m_pPortraits[0] != nullptr) {
        m_pPortraits[0]->Release();
        delete m_pPortraits[0];
        m_pPortraits[0] = nullptr;
    }
}

void PortraitManager::CreateBuffers() {
    for (Slot& slot : m_slots) {
        slot.m_pBuffer = rage_AllocateResourceMemory(kPortraitBufferSize);
    }
}

void PortraitManager::Free() {
    for (Slot& slot : m_slots) {
        if (slot.m_pBuffer != nullptr) {
            rage_UntrackMemory(slot.m_pBuffer);
            XMemFree(slot.m_pBuffer, kPhysicalMemory);
            slot.m_pBuffer = nullptr;
        }
        if (slot.m_pResource != nullptr) {
            slot.m_pResource->Release();
            delete slot.m_pResource;
            slot.m_pResource = nullptr;
        }
    }
}

/** PortraitManager::LoadAll @ 0x822FB470 | size: 0xF0 */
void PortraitManager::LoadAll() {
    rage_debugLog("----- Loading All Portraits ------");
    const int characterCount = g_pCharDataMgr->m_count;
    for (int i = 0; i < characterCount; ++i) {
        for (int j = 0; j < g_pCharDataMgr->m_ppCharacters[i]->m_pCreature->m_variationCount; ++j) {
            Load(0, i, j);
        }
    }
    const int levelCount = g_pLevelDataManager->m_levelCount;
    for (int i = 0; i < levelCount; ++i) {
        Load(SLOT_LEVEL, i, 0);
    }
    rage_debugLog("----- Portrait Load Complete -----");
}

/** PortraitManager::LoadForMatch @ 0x822FB560 | size: 0x80 */
void PortraitManager::LoadForMatch() {
    for (int i = 0; i < g_pGameData->m_playerCount; ++i) {
        Load(i, g_pGameData->m_players[i].m_character, g_pGameData->m_players[i].m_variation);
    }
    Load(SLOT_LEVEL, g_pGameData->m_level, 0);
}

/** PortraitManager::Load @ 0x822FB5E0 | size: 0xD0 */
void PortraitManager::Load(int slot, int id, int variation) {
    fiAssetManager_PushFolder(&g_assetManager, "$/portraits");
    fiAssetManager_PushFolder(&g_assetManager, GetFolder(slot));
    fiAssetManager_PushFolder(&g_assetManager, GetName(slot, id, variation));
    StartLoad(slot, id, variation);
    g_assetManager.m_folderDepth -= 3;

    if (!m_slots[slot].m_bLoaded) {
        FinishLoad(slot);
    }
}

/** PortraitManager::StartLoad @ 0x822FB6B0 | size: 0x108 */
void PortraitManager::StartLoad(int slot, int id, int variation) {
    Slot& entry = m_slots[slot];
    if (id == entry.m_id && variation == entry.m_variation) {
        rage_debugLog("already loaded portrait player[%d], character[%d], variation[%d]", slot, id, variation);
        return;
    }
    entry.m_id = id;
    entry.m_variation = variation;
    rage_debugLog("loading portrait player[%d], character[%d], variation[%d]", slot, id, variation);

    char fileName[0x100];
    const char* const name = GetName(slot, id, variation);
    snprintf(fileName, sizeof(fileName), "%s/%s/%s", "$/resource/portraits", GetFolder(slot), name);
    if (entry.m_pResource != nullptr) {
        entry.m_pResource->Release();
        entry.m_pResource = nullptr;
    }
    entry.m_bLoaded = false;
    pgFileLoad_Start(fileName, &entry.m_load, entry.m_pBuffer);
}

/** PortraitManager::FinishLoad @ 0x822FB7B8 | size: 0xA0 */
void PortraitManager::FinishLoad(int slot) {
    Slot& entry = m_slots[slot];
    const bool isPlaced = entry.m_pResource != nullptr && !entry.m_bLoaded;
    if (isPlaced || FinishPortraitFile(entry.m_pResource, &entry.m_load)) {
        pgStreamer_Drain();
        entry.m_bLoaded = true;
        rage_debugLog("finished portrait load for player[%d]", slot);
    }
}

/** PortraitManager::GetTexture @ 0x822FB858 | size: 0x80 */
grcTexture* PortraitManager::GetTexture(int slot, int index) const {
    const Slot& entry = m_slots[slot];
    if (entry.m_pResource == nullptr || !entry.m_bLoaded || entry.m_id < 0) {
        return nullptr;
    }
    const PortraitTextures* const portrait = entry.m_pResource->m_pPortraits[index];
    return portrait->m_pTextures[g_pShell->m_nDisplayModeIdx != 1 ? PortraitTextures::WIDE : PortraitTextures::NORMAL];
}

/** PortraitManager::GetName @ 0x822FB8D8 | size: 0x70 */
const char* PortraitManager::GetName(int slot, int id, int variation) const {
    if (slot == SLOT_LEVEL) {
        return g_pLevelDataManager->GetLevel(id)->m_pName;
    }
    return g_pCharDataMgr->m_ppCharacters[id]->m_pCreature->m_modelNames[0][variation];
}
