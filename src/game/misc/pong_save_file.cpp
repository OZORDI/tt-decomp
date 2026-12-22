/**
 * pong_save_file.cpp — Save file holding five profile slots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_save_file.hpp"

#include <stddef.h>

extern "C" void rage_free(void* ptr);                                                          // @ 0x820C00C0
extern "C" void parStructure_ReleaseInstances(void* node) __asm__("_util_CE30");    // @ 0x8234CE30 - destructor
namespace rage {
// Reads an event's arguments into the pointers that follow, as format describes.
void NotifyObservers(void* event, void* format, unsigned int* outValue);            // @ 0x8225E998
}

pongSaveSlot::~pongSaveSlot() {
    parStructure_ReleaseInstances(m_node);
}

pongSaveFileBase::~pongSaveFileBase() {
    if (m_entryCapacity != 0) {
        rage_free(m_pEntries);
    }
}

/**
 * pongSaveFile::~pongSaveFile @ 0x821C5260 | size: 0x90
 *
 * Destroys the slots, last first, then the base class's array; both happen
 * after this body. The deleting destructor @ 0x821C5210 is this plus freeing
 * the object.
 */
pongSaveFile::~pongSaveFile() {}

/**
 * pongSaveFile::HandleEvent @ 0x821C7680 | size: 0x9C
 *
 * Resets the state of the slot named by a save or load event. The original is
 * entered with `this` pointing at the secondary base (+0x0C).
 */
void pongSaveFile::HandleEvent(const uint16_t* event) {
    if (*event != EVENT_SAVE_WRITE && *event != EVENT_SAVE_LOAD) {
        return;
    }

    unsigned int slotIndex = 0;      // the original leaves this uninitialised
    char format[] = "i";
    rage::NotifyObservers(const_cast<uint16_t*>(event), format, &slotIndex);

    pongSaveSlot& slot = m_slots[slotIndex];
    slot.m_unk00 = 0;
    slot.m_unk04 = 0;
    slot.m_unk05 = 0;
}

/** pongSaveFile::DestructorThunk @ 0x821C7720 | size: 0x8 — destroys through the secondary base. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
void pongSaveFile::DestructorThunk(void* secondaryBase) {
    const uintptr_t offset = offsetof(pongSaveFile, m_secondaryVtable);  // 0xC in the original
    reinterpret_cast<pongSaveFile*>(reinterpret_cast<uintptr_t>(secondaryBase) - offset)->~pongSaveFile();
}
#pragma clang diagnostic pop
