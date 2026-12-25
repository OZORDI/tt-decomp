/**
 * save_game.hpp — loading and saving files on the console's storage devices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A saved game is a package of content with one file in it. Every operation
 * runs in the background: Begin... starts it, Check... is then called until it
 * returns true, and End... makes room for the next one.
 *
 * The class names are descriptive; the program contains none.
 */
#pragma once

#include <cstdint>

#include "xam/content.h"
#include "xam/xapi.h"

/** What one user's saved games are doing (0x80 bytes). */
class saveGameUser {
public:
    enum State : int32_t {
        STATE_IDLE,
        STATE_FAILED,
        STATE_SELECTING_DEVICE,
        STATE_DEVICE_SELECTED,
        STATE_ENUMERATING,
        STATE_ENUMERATED,
        STATE_SAVING,
        STATE_SAVED,
        STATE_LOADING,
        STATE_LOADED,
        STATE_SETTING_ICON,
        STATE_ICON_SET,
        STATE_VERIFYING,
        STATE_VERIFIED,
        STATE_DELETING,
        STATE_DELETED,
    };

    State GetState() const { return m_state; }
    uint32_t GetDevice() const { return m_device; }
    void SetDevice(uint32_t device) { m_device = device; }

    /** The Begin functions return false if the operation cannot be started now. */
    bool BeginSelectDevice(uint32_t contentType, uint32_t flags, uint64_t size);            // @ 0x822E8D80
    /** Looks for content on the selected device, or on all without one. The array must have room for 16 entries. */
    bool BeginEnumeration(uint32_t contentType, XCONTENT_DATA* contents, uint32_t maxCount);    // @ 0x822E8E60
    bool BeginSave(uint32_t contentType, const uint16_t* displayName, const char* fileName, const void* data,
                   uint32_t size, bool canOverwrite);                                       // @ 0x822E8F98
    bool BeginLoad(uint32_t contentType, const uint16_t* displayName, uint32_t device, const char* fileName,
                   void* data, uint32_t size);                                              // @ 0x822E9628
    bool BeginSetIcon(uint32_t contentType, const char* fileName, const void* image, uint32_t imageSize);   // @ 0x822E9BD8
    /** Finds out whether the file is the one that was last loaded or saved here. */
    bool BeginVerify(uint32_t contentType, uint32_t device, const char* fileName);          // @ 0x822E9CF8
    bool BeginDelete(uint32_t contentType, const char* fileName);                           // @ 0x822EA128

    /** The Check functions return true when the operation has ended, also if it failed. */
    bool CheckSelectDevice();
    bool CheckSave(bool& isSaved, bool& didExist);                                          // @ 0x822E9240
    bool CheckLoad(uint32_t& size);                                                         // @ 0x822E98C0
    bool CheckSetIcon();
    bool CheckVerify(bool& isSame);                                                         // @ 0x822E9F48
    bool CheckDelete();

    /** Back to idle after a success; a failed operation stays failed. All are inlined by the original. */
    void EndSelectDevice() { End(STATE_DEVICE_SELECTED); }
    void EndEnumeration() { End(STATE_ENUMERATED); }
    void EndSave() { End(STATE_SAVED); }
    void EndLoad() { End(STATE_LOADED); }
    void EndSetIcon() { End(STATE_ICON_SET); }
    void EndVerify() { End(STATE_VERIFIED); }
    void EndDelete() { End(STATE_DELETED); }
    void ForgetDevice() { m_device = 0; }

private:
    friend class saveGameManager;

    enum { PATH_LENGTH = 32 };

    void End(State finished) {
        if (m_state == finished) {
            m_state = STATE_IDLE;
        }
    }

    int GetIndex() const;
    const char* GetDrive() const;
    uint32_t GetUser(uint32_t anyUser = 0xFE) const;
    void ClearOverlapped() { m_overlapped = {}; }
    bool CheckSimple(State running, State finished, State failed, const char* errorText);
    bool Mount(const XCONTENT_DATA& content, uint32_t flags);
    void SetPath(const char* fileName);
    void CloseFile();
    void ReadFileTime();                                                                    // @ 0x822EA240

    State m_state;                      // +0x00
    int32_t m_phase;                    // +0x04  step of saving, loading or verifying, from 1
    XOVERLAPPED m_overlapped;           // +0x08
    OVERLAPPED m_fileOverlapped;        // +0x24
    uint32_t m_device;                  // +0x38  0: none selected
    void* m_enumerator;                 // +0x3C
    char m_path[PATH_LENGTH];           // +0x40  "save0:\name"
    void* m_file;                       // +0x60
    const void* m_saveData;             // +0x64
    uint32_t m_saveSize;                // +0x68
    bool m_isSuccessful;                // +0x6C
    bool m_canOverwrite;                // +0x6D
    bool m_didExist;                    // +0x6E
    void* m_loadData;                   // +0x70
    uint32_t m_loadSize;                // +0x74
    int64_t m_fileTime;                 // +0x78  creation of the file last loaded or saved
};

/** One for each controller, and one for no certain user. */
extern saveGameUser g_saveGameUsers[5];     // @ 0x8262F378

/** An object without data that the game calls for all users. Only this function is not expanded inline in the original. */
class saveGameManager {
public:
    /** Returns true when looking for content has ended; count is -1 if it failed. @ 0x822EA2B8 */
    bool CheckEnumeration(int32_t userIndex, int32_t& count);
};
extern saveGameManager g_saveGameManager;   // @ 0x825F5CFC
