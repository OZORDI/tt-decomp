/**
 * mc_memcard.hpp — finding, loading and saving the game's files on storage devices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_state_machine.hpp"
#include "rage/data/dat_base.hpp"
#include "xam/content.h"

/** The picture of the saved game, a file in the folder "icons". */
struct mcMemcardIcon {
    const char* m_name;         // +0x00
    const char* m_extension;    // +0x04
    void*       m_data;         // +0x08
    uint32_t    m_size;         // +0x0C
};

/** mcMemcardControl  [vtable @ 0x8204D684] */
class mcMemcardControl : public fsmMachine {
public:
    enum StateIndex : int {
        STATE_IDLE,
        STATE_FIND,             // looks for the file on all devices, selects the device if there is only one
        STATE_SELECT,           // lets the user choose a device
        STATE_LOAD,
        STATE_SAVE,
        STATE_SAVE_ICON,
        STATE_SEARCH,           // looks for the device with the file that was last loaded or saved
        STATE_REMOVE,
        STATE_GET_FREE_SPACE,   // does nothing
        STATE_FORMAT,           // does nothing
        STATE_UNFORMAT,         // not possible in this build
        STATE_COUNT,
    };

    // The states, by StateIndex. Defined in mc_memcard.cpp.
    class mcControlState;       // base class of the others
    class Idle;
    class Find;
    class Select;
    class Load;
    class Save;
    class SaveIcon;
    class Search;
    class Remove;
    class GetFreeSpace;
    class Format;
    class Unformat;

    /** What the next operation works on, and how the last one ended. */
    struct mcMemcardStatus : rage::datBase {
        enum Result : int32_t {
            RESULT_NONE           = 0,
            RESULT_RUNNING        = 1,
            RESULT_SUCCEEDED      = 2,
            RESULT_ICON_SAVED     = 3,      // after a save that includes the icon
            RESULT_NO_DEVICE      = 4,
            RESULT_NOT_FOUND      = 7,
            RESULT_ALREADY_EXISTS = 8,
            RESULT_FOUND_ON_MANY  = 9,      // the user must choose a device
            RESULT_FAILED         = 14,
        };
        static constexpr int MAX_CONTENTS = 16;

        ~mcMemcardStatus() override = default;

        int32_t m_reservedAtStart = -1;  // +0x0004  only set to -1, purpose unknown
        int32_t m_reservedBeforeResult = 0;  // +0x0008  only cleared, purpose unknown
        Result m_result = RESULT_NONE;              // +0x000C
        int32_t m_user;                             // +0x0010  index in g_saveGameUsers
        uint32_t m_contentType;                     // +0x0014
        XCONTENT_DATA m_contents[MAX_CONTENTS];     // +0x0018  filled by STATE_FIND, STATE_LOAD and STATE_SEARCH
        char m_fileName[43] = {};                   // +0x1358
        uint16_t m_displayName[130];                // +0x1384
        void* m_data;                               // +0x1488  what is saved, or where the file is loaded to
        uint32_t m_size;                            // +0x148C  bytes at m_data; after loading, bytes in the file
        bool m_savesIcon;                           // +0x1490  STATE_SAVE goes on with STATE_SAVE_ICON for a new file
        bool m_canOverwrite;                        // +0x1491
    };

    void CreateStates(void* argument) override;                   // [8]  @ 0x8221E628
    void DestroyStates() override;                  // [9]  @ 0x8221EAB0
    void onReset() override;                        // [10] @ 0x8221EC80
    bool onIsStateChangeOK(int state) override;     // [13] @ 0x8221ECC8
    void OnTransition() override;                   // [14] @ 0x8221ED20

    int32_t m_reservedAtStart = -1;  // +0x14  only set to -1, purpose unknown
    int32_t m_reservedBeforeIcon = -1;  // +0x18  only set to -1, purpose unknown
    mcMemcardIcon m_icon;                           // +0x1C
    mcMemcardStatus m_operation;                    // +0x2C
};
