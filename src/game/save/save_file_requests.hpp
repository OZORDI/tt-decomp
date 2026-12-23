/**
 * save_file_requests.hpp — asking for the profiles to be saved
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The part of pongSaveFile that takes orders. Slot 4 is for the options of the console. */
struct SaveFileRequests {
    enum Request : int32_t {
        REQUEST_NONE = 0,
        REQUEST_SAVE = 2,           // asks the gamer if the file is not known
        REQUEST_SAVE_IF_LOADED = 3,
    };
    enum { SLOT_SETTINGS = 4, SLOT_COUNT = 5 };
    struct Slot {
        Request m_request;          // +0x0000
        uint8_t m_unk0004[0x3AC0];  // +0x0004
    };

    uint8_t m_unk00000[0x218];
    Slot m_slots[SLOT_COUNT];       // +0x00218
    int32_t m_operation;            // +0x127EC  0 while nothing is loaded or saved
};
extern SaveFileRequests* g_pSaveFile;           // @ 0x8271A350

/** Something is saved or loaded, or will be. @ 0x821045D0 | size: 0x60 */
inline bool IsSaveFileBusy(const SaveFileRequests& file) {
    if (file.m_operation != 0) {
        return true;
    }
    for (const SaveFileRequests::Slot& slot : file.m_slots) {
        if (slot.m_request != SaveFileRequests::REQUEST_NONE) {
            return true;
        }
    }
    return false;
}
