/**
 * pong_save_file.cpp — the save file: the descriptions of four profiles and of the settings
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: the functions that load and save, 0x821C52F0 to 0x821C6320, are not written.
 */

#include "pong_save_file.hpp"

#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/par_manager.hpp"

extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...);     // @ 0x820C0B40
extern "C" int32_t MultiByteToWideChar(uint32_t codePage, uint32_t flags, const char* text, int length, char16_t* out,
                                   int outLength);                                    // @ 0x82566FA8
extern "C" void rage_atStringCopy(const char* stringId, char* out, int outSize);      // @ 0x82228990  a text by its name
namespace rage {
// Reads an event's arguments into the pointers that follow, as format describes.
void NotifyObservers(void* event, void* format, unsigned int* outValue);            // @ 0x8225E998
}

// The receivers of messages, see pong_context.cpp.
extern "C" {
extern uint32_t g_messageSinkCount;         // @ 0x825F3864
extern void* g_messageSinks[256];           // @ 0x825F3868
extern uint32_t g_messageSinkGroups[256];   // @ 0x825F3968
extern uint8_t g_messageSinkTargets[64];    // @ 0x825F3A68
}

namespace {

/** Reads a text of the language as UTF-16. Inlined by the original. */
void GetWideText(const char* stringId, char16_t (&out)[pongSaveFile::NAME_LENGTH]) {
    constexpr uint32_t UTF8_CODE_PAGE = 65001;
    char text[pongSaveFile::NAME_LENGTH];
    rage_atStringCopy(stringId, text, sizeof(text));
    MultiByteToWideChar(UTF8_CODE_PAGE, 0, text, -1, out, pongSaveFile::NAME_LENGTH);
}

} // namespace

/**
 * mcSegmentContainer::Save @ 0x8221EE40 | size: 0x178
 *
 * The compiler gave the original the buffer of its only caller, 0x4000 bytes at 0x825EE698,
 * as a constant.
 */
int mcSegmentContainer::Save(rage::parStructure& structure, int slot, void* buffer, int bufferSize) {
    for (int i = 0; i < m_segments.GetCount(); ++i) {
        m_segments[i]->StoreProfile(slot);
    }

    char fileName[0x80];
    rage_snprintf(fileName, sizeof(fileName), "memory:$%p,%d,%d:%s", buffer, bufferSize, 0, "SAVEFILE");
    fiStreamBuf* const stream = fiAssetManager_Create(&g_assetManager, fileName, "");

    rage::parTree* const tree = new rage::parTree;
    tree->m_root = structure.BuildTree();
    const bool isSaved = g_parManager->SaveTree(stream, tree, rage::parManager::TYPE_RBF);
    delete tree;

    const int size = isSaved ? static_cast<int>(stream->m_basePosition) + stream->m_cursor : -1;
    if (stream != nullptr) {
        fiStreamBuf_Close(stream);
    }
    return size;
}

/** pongSaveFile::pongSaveFile @ 0x821C5090 | size: 0x180 */
pongSaveFile::pongSaveFile() {
    const uint32_t index = g_messageSinkCount++;
    g_messageSinkTargets[index] = 0x80;
    g_messageSinks[index] = static_cast<pongSaveMessageSink*>(this);
    g_messageSinkGroups[index] = 16;

    GetWideText("savegame_displayname", m_gameName);
    GetWideText("settings_displayname", m_settingsName);
}

/**
 * pongSaveFile::HandleEvent @ 0x821C7680 | size: 0x9C
 *
 * Resets the state of the slot named by a save or load event.
 */
void pongSaveFile::HandleEvent(const uint16_t* event) {
    if (*event != EVENT_SAVE_WRITE && *event != EVENT_SAVE_LOAD) {
        return;
    }

    unsigned int slotIndex = 0;      // the original leaves this uninitialised
    char format[] = "i";
    rage::NotifyObservers(const_cast<uint16_t*>(event), format, &slotIndex);

    pongSaveSlot& slot = m_slots[slotIndex];
    slot.m_state = 0;
    slot.m_unk04 = false;
    slot.m_unk05 = false;
}
