/**
 * pong_save_file.hpp — the save file: the descriptions of four profiles and of the settings
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stdint.h>

#include "game/match/pong_context.hpp"
#include "game/save/mc_file_segment.hpp"
#include "rage/at_array.hpp"
#include "rage/par_structure.hpp"

/** mcSegmentContainer  [vtable @ 0x8204D9B0] */
class mcSegmentContainer : public mcFileSegment {
public:
    ~mcSegmentContainer() override = default;               // [0] @ 0x8221EDC8
    /** A container adds nothing of its own. */
    int AddProfileTo(rage::parRTStructure* /*list*/, int /*controller*/) override { return 0; }     // [3]

    /**
     * Writes the structure into the buffer, in the RBF format, after telling the segments about it.
     * Returns the size, or -1 on failure.
     */
    int Save(rage::parStructure& structure, int slot, void* buffer, int bufferSize);    // @ 0x8221EE40

protected:
    atArray<mcFileSegment*> m_segments;     // +0x04
};

/** Base class of pongSaveFile in the original, which has no table for it. What it declares itself is not known. */
class mcFile : public mcSegmentContainer {};

/** Loads and saves the profiles of four users and the settings.
 *  [vtables @ 0x8203CB18 (+0x00) and 0x8203CB30 (+0x0C)], 0x127F4 bytes */
class pongSaveFile : public mcFile, public msgMsgSink {
public:
    /** What the game asks for; done by Update when nothing else is going on. */
    enum Request : int32_t {
        REQUEST_NONE,
        REQUEST_LOAD,
        REQUEST_SAVE,               // asks the user if the file has not been loaded or saved before
        REQUEST_SAVE_IF_LOADED,     // for saving without a word
        REQUEST_CHOOSE_AND_SAVE,    // lets the user choose the device first
        REQUEST_CHOOSE_AND_LOAD,
    };

    static constexpr int USER_COUNT = 4;
    static constexpr int SLOT_SETTINGS = USER_COUNT;
    static constexpr int SLOT_COUNT = USER_COUNT + 1;
    static constexpr int NAME_LENGTH = 129;

    pongSaveFile();                                         // @ 0x821C5090
    ~pongSaveFile() override = default;                     // [0] @ 0x821C5210, body @ 0x821C5260; [0] of the sink @ 0x821C7720
    void Process(const pongMessage* message) override;    // [1] of the sink @ 0x821C7680

    /** Adds the data of the game that belongs into the file. @ 0x822BC440 */
    void AddGameData();
    /** Goes on with the current operation, or starts one that was asked for. @ 0x821C52F0 */
    void Update();

    /** Asks for something to be done with a profile, or with the settings. Expanded inline in the original. */
    void SetRequest(int slot, Request request) { m_slots[slot].m_request = request; }
    /** The profile or the settings have been loaded or saved. */
    bool IsKnown(int slot) const { return m_slots[slot].m_isKnown; }
    void SetSilent(bool isSilent) { m_isSilent = isSilent; }
    /** Something is loaded or saved, or will be. @ 0x821045D0 */
    bool HasWork() const;

private:
    /** One of the parts that are loaded and saved on their own, 0x3AC4 bytes. */
    struct Slot {
        Request m_request = REQUEST_NONE;       // +0x00  cleared when the user signs in or out, like the flags
        bool m_isKnown = false;                 // +0x04  has been loaded or saved
        bool m_isGuestTold = false;             // +0x05  the user knows that guests cannot save
        rage::parRTStructure m_structure;       // +0x08
    };

    /** What Update waits for: the memory card, or from ASK_LOAD_NOT_FOUND on the answer to a dialog. */
    enum Operation : int32_t {
        OPERATION_NONE,
        OPERATION_FIND,
        OPERATION_CHOOSE_TO_LOAD,
        OPERATION_CHOOSE_TO_SAVE,
        OPERATION_LOAD,
        OPERATION_SAVE,
        OPERATION_SAVE_KNOWN,           // the same for a slot that has been loaded or saved before
        OPERATION_SEARCH,
        ASK_NOT_FOUND,
        ASK_FOUND_ON_MANY,
        ASK_NO_DEVICE_TO_LOAD,
        ASK_NO_DEVICE_TO_SAVE,
        ASK_FILE_DAMAGED,
        ASK_LOAD_FAILED,
        ASK_NOT_FOUND_ON_DEVICE,
        ASK_SAVE_FAILED,
        ASK_WHERE_TO_SAVE = 18,
        ASK_DEVICE_LOST,
        ASK_OVERWRITE,
        TELL_SAVED,
    };

    /** Numbers of a dialog: the text for users and for the settings, and the buttons for each. */
    struct Question;

    void CheckRequest(int slot);                            // @ 0x821C5828
    bool IsBusy() const;
    void UpdateFind();
    void UpdateLoad();
    void UpdateSave();

    void StartFind();                                       // @ 0x821C5B40
    void StartChooseToLoad();                               // @ 0x821C5BC8
    void StartChooseToSave();                               // @ 0x821C5C20
    void StartLoad();                                       // @ 0x821C5C88
    void StartSave(bool isKnown, bool canOverwrite);        // @ 0x821C5D80
    void StartSearch();                                     // @ 0x821C5ED8
    void SetFile();
    void SetFileWithName();
    void SetBuffer(int32_t size);
    void HideStatus();                                      // @ 0x821C4FB0

    void Ask(const Question& question, void (*onAnswer)(pongSaveFile*), Operation operation);
    static void ShowDialog(struct dialogRequest& dialog, int slot);
    void AskNotFound();                                     // @ 0x821C5F60
    void AskFoundOnMany();                                  // @ 0x821C6140
    void AskNoDeviceToLoad();                               // @ 0x821C6320
    void AskNoDeviceToSave();                               // @ 0x821C64D0
    void AskFileDamaged();                                  // @ 0x821C6680
    void AskLoadFailed();                                   // @ 0x821C6840
    void AskNotFoundOnDevice();                             // @ 0x821C6A00
    void AskSaveFailed();                                   // @ 0x821C6BF8
    void TellSaved();                                       // @ 0x821C6DA8
    void AskWhereToSave();                                  // @ 0x821C6F50
    void AskDeviceLost();                                   // @ 0x821C7128
    void AskOverwrite();                                    // @ 0x821C7320
    void TellGuest(int slot);                               // @ 0x821C7530

    // Called when a dialog has been closed.
    static void OnNotFoundAnswer(pongSaveFile* file);       // @ 0x821C6108
    static void OnChooseToLoadAnswer(pongSaveFile* file);   // @ 0x821C62F0
    static void OnLoadProblemAnswer(pongSaveFile* file);    // @ 0x821C6BC0
    static void OnSavedSeen(pongSaveFile* file);            // @ 0x821C6F38
    static void OnChooseToSaveAnswer(pongSaveFile* file);   // @ 0x821C70F8
    static void OnDeviceLostAnswer(pongSaveFile* file);     // @ 0x821C72E8
    static void OnOverwriteAnswer(pongSaveFile* file);      // @ 0x821C74C8

    char16_t m_gameName[NAME_LENGTH];       // +0x00010  shown by the console for the slots of users
    char16_t m_settingsName[NAME_LENGTH];   // +0x00112  the same for the settings
    int32_t m_currentSlot = 0;              // +0x00214
    Slot m_slots[SLOT_COUNT];               // +0x00218
    Operation m_operation = OPERATION_NONE; // +0x127EC
    bool m_isSilent = false;                // +0x127F0  no messages, and most problems are ignored
};

extern pongSaveFile* g_pSaveFile;  // @ 0x8271A350  a pongSaveFile
