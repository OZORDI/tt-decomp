/**
 * save_game.cpp — loading and saving files on the console's storage devices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/save_game.hpp"

#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in this build

saveGameManager g_saveGameManager;                          // @ 0x825F5CFC
saveGameUser g_saveGameUsers[5];                            // @ 0x8262F378

/** The drives where the packages appear. @ 0x825DEC78 */
static const char* s_drives[5] = {"save0", "save1", "save2", "save3", "save4"};

namespace {

enum : int32_t {
    ERROR_FILE_ALREADY_THERE = 80,
    ERROR_ALREADY_EXISTS     = 183,
    ERROR_FUNCTION_FAILED    = 1627,
};

enum : uint32_t { CONTENT_OPEN = 3, CONTENT_CREATE = 0x14 };   // flags of XContentCreate

/** Copies up to `size` - 1 characters. */
template <typename Char> void CopyText(Char* out, const Char* text, int size) {
    while (--size > 0 && *text != 0) {
        *out++ = *text++;
    }
    *out = 0;
}

void SetFileName(XCONTENT_DATA& content, const char* fileName) {
    CopyText(content.szFileName, fileName, sizeof(content.szFileName));
}

XCONTENT_DATA MakeContent(uint32_t device, uint32_t contentType, const char* fileName) {
    XCONTENT_DATA content = {};
    content.DeviceID = device;
    content.dwContentType = contentType;
    SetFileName(content, fileName);
    return content;
}

}  // namespace

int saveGameUser::GetIndex() const {
    return static_cast<int>(this - g_saveGameUsers);
}

const char* saveGameUser::GetDrive() const {
    return s_drives[GetIndex()];
}

/** The system's number for the user. */
uint32_t saveGameUser::GetUser(uint32_t anyUser) const {
    const int index = GetIndex();
    return index < 4 ? index : anyUser;
}

/** Starts to mount a package of content. */
bool saveGameUser::Mount(const XCONTENT_DATA& content, uint32_t flags) {
    ClearOverlapped();
    const uint32_t error = XContentCreate(GetUser(), GetDrive(), &content, flags, nullptr, nullptr, &m_overlapped);
    if (error != kErrorIoPending) {
        rage_DebugLog("XContentCreate failed (%x).", error);
        m_state = STATE_FAILED;
        return false;
    }
    return true;
}

/** Looks after an operation of one step. */
bool saveGameUser::CheckSimple(State running, State finished, State failed, const char* errorText) {
    if (m_state != running) {
        return false;
    }
    uint32_t result;
    const uint32_t error = XGetOverlappedResult(&m_overlapped, &result, 0);
    if (error == kErrorIoIncomplete) {
        return false;
    }
    if (error == 0) {
        m_state = finished;
    } else {
        rage_DebugLog(errorText, error);
        m_state = failed;
    }
    return true;
}

/** Makes the path of the file in the mounted package. */
void saveGameUser::SetPath(const char* fileName) {
    CopyText(m_path, GetDrive(), PATH_LENGTH);
    int length = static_cast<int>(strlen(m_path));
    CopyText(m_path + length, ":\\", PATH_LENGTH - length);
    length = static_cast<int>(strlen(m_path));
    CopyText(m_path + length, fileName, PATH_LENGTH - length);
}

void saveGameUser::CloseFile() {
    sysIpcHandle_Close(m_file);
    m_file = INVALID_HANDLE_VALUE;
}

// ── Devices ─────────────────────────────────────────────────────────────────

/** saveGameUser::BeginSelectDevice @ 0x822E8D80 | size: 0xE0 — flags and size are not used. */
bool saveGameUser::BeginSelectDevice(uint32_t contentType, uint32_t /*flags*/, uint64_t /*size*/) {
    if (m_state != STATE_IDLE && m_state != STATE_FAILED) {
        rage_DebugLog("Cannot begin device selection, operation already in progress");
        return false;
    }

    ClearOverlapped();
    m_device = 0;
    const uint64_t size = XContentCalculateSize(0, 0);
    if (XShowDeviceSelectorUI(GetUser(0xFF), contentType, 0, size, &m_device, &m_overlapped) != kErrorIoPending) {
        rage_DebugLog("XShowDeviceSelectorUI failed.");
        return false;
    }
    m_state = STATE_SELECTING_DEVICE;
    return true;
}

/** Inlined in 0x8221D640. After an error no device is selected, but the state is the same. */
bool saveGameUser::CheckSelectDevice() {
    return CheckSimple(STATE_SELECTING_DEVICE, STATE_DEVICE_SELECTED, STATE_DEVICE_SELECTED,
                       "Unexpected error (%x) during device select.");
}

/** saveGameUser::BeginEnumeration @ 0x822E8E60 | size: 0x138 — always for 16 entries */
bool saveGameUser::BeginEnumeration(uint32_t contentType, XCONTENT_DATA* contents, uint32_t /*maxCount*/) {
    if (m_state != STATE_IDLE && m_state != STATE_FAILED && m_device != 0) {
        rage_DebugLog("Cannot begin enumeration, operation already in progress");
        return false;
    }

    enum : uint32_t { NO_USER = 0xFE, EXCLUDE_COMMON_CONTENT = 0x1000, COUNT = 16 };
    const uint32_t user = GetUser(NO_USER);
    m_enumerator = INVALID_HANDLE_VALUE;
    uint32_t bufferSize;
    if (XContentCreateEnumerator(user, m_device, contentType, user == NO_USER ? 0 : EXCLUDE_COMMON_CONTENT, COUNT,
                                 &bufferSize, &m_enumerator) != 0) {
        m_state = STATE_FAILED;
        return false;
    }

    ClearOverlapped();
    if (XEnumerate(m_enumerator, contents, bufferSize, nullptr, &m_overlapped) != kErrorIoPending) {
        rage_DebugLog("XEnumerate failed.");
        m_state = STATE_FAILED;
        sysIpcHandle_Close(m_enumerator);
        m_enumerator = INVALID_HANDLE_VALUE;
        return false;
    }
    m_state = STATE_ENUMERATING;
    return true;
}

/** saveGameManager::CheckEnumeration @ 0x822EA2B8 | size: 0xBC */
bool saveGameManager::CheckEnumeration(int32_t userIndex, int32_t& count) {
    saveGameUser& user = g_saveGameUsers[userIndex];
    if (user.m_state != saveGameUser::STATE_ENUMERATING) {
        return false;
    }
    uint32_t result;
    const uint32_t error = XGetOverlappedResult(&user.m_overlapped, &result, 0);
    if (error == kErrorIoIncomplete) {
        return false;
    }
    if (error == 0) {
        user.m_state = saveGameUser::STATE_ENUMERATED;
        count = static_cast<int32_t>(result);
    } else {
        rage_DebugLog("Unexpected error (%x) during enumeration.", error);
        user.m_state = saveGameUser::STATE_FAILED;
        count = -1;
    }
    sysIpcHandle_Close(user.m_enumerator);
    user.m_enumerator = INVALID_HANDLE_VALUE;
    return true;
}

// ── Saving ──────────────────────────────────────────────────────────────────

namespace {
enum TransferPhase : int32_t {
    PHASE_MOUNTING = 1,
    PHASE_TRANSFERRING,
    PHASE_CLOSING,
    PHASE_CLOSING_AFTER_ERROR,
};
}

/** saveGameUser::BeginSave @ 0x822E8F98 | size: 0x2A8 */
bool saveGameUser::BeginSave(uint32_t contentType, const uint16_t* displayName, const char* fileName,
                             const void* data, uint32_t size, bool canOverwrite) {
    if (m_state != STATE_IDLE || size == 0) {
        return false;
    }

    XCONTENT_DATA content = {};
    CopyText(content.szDisplayName, displayName, 128);
    SetFileName(content, fileName);
    content.dwContentType = contentType;
    content.DeviceID = m_device;
    if (!Mount(content, CONTENT_CREATE)) {
        return false;
    }

    m_state = STATE_SAVING;
    m_phase = PHASE_MOUNTING;
    SetPath(fileName);
    m_saveData = data;
    m_saveSize = size;
    m_isSuccessful = false;
    m_didExist = false;
    m_canOverwrite = canOverwrite;
    return true;
}

/**
 * saveGameUser::CheckSave @ 0x822E9240 | size: 0x3E8
 *
 * After the package is mounted this starts to write the file, and after that
 * to close the package.
 */
bool saveGameUser::CheckSave(bool& isSaved, bool& didExist) {
    if (m_state != STATE_SAVING) {
        return false;
    }

    // The number of bytes written once the file is being transferred.
    uint32_t result;
    uint32_t error;
    if (m_phase == PHASE_TRANSFERRING) {
        // The function returns 0 or 1, so this error is never seen.
        if (GetOverlappedResult(m_file, &m_fileOverlapped, &result, 0) < 0) {
            error = ERROR_FUNCTION_FAILED;
        } else if (GetLastError() == kErrorIoIncomplete) {
            return false;
        } else {
            error = 0;
        }
    } else {
        error = XGetOverlappedResult(&m_overlapped, &result, 0);
        if (error == kErrorIoIncomplete) {
            return false;
        }
    }
    if (error != 0) {
        rage_DebugLog("Unexpected error (%x) during save.", error);
        if (m_phase != PHASE_TRANSFERRING) {
            isSaved = false;
            didExist = false;
            m_state = STATE_FAILED;
            return true;
        }
        CloseFile();
    }

    bool hasFailed = error != 0;
    if (!hasFailed) switch (m_phase) {
    case PHASE_MOUNTING:
        m_file = CreateFile(m_path, kGenericWrite, kFileShareRead | kFileShareWrite | 4, nullptr,
                            m_canOverwrite ? kCreateAlways : kCreateNew, kFileFlagOverlapped | kFileAttributeNormal,
                            nullptr);
        hasFailed = true;
        if (m_file == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_ALREADY_THERE) {
                rage_DebugLog("File already exists, cannot overwrite it.");
                m_didExist = true;
            } else {
                rage_DebugLog("Unexpected error (%x) in CreateFile during save", GetLastError());
            }
            break;
        }
        m_didExist = GetLastError() == ERROR_ALREADY_EXISTS;
        m_phase = PHASE_TRANSFERRING;
        ClearOverlapped();
        if (WriteFile(m_file, m_saveData, m_saveSize, nullptr, &m_fileOverlapped) != 0 ||
            GetLastError() == kErrorIoPending) {
            return false;
        }
        CloseFile();
        rage_DebugLog("Unexpected error (%x) in WriteFile during save", GetLastError());
        break;

    case PHASE_TRANSFERRING:
        m_isSuccessful = result == m_saveSize;
        if (!m_isSuccessful) {
            m_didExist = false;
            rage_DebugLog("WriteFile error [%d], bytes written [%d] does not match save data bytes [%d]!",
                          GetLastError(), result, m_saveSize);
        }
        CloseFile();
        ReadFileTime();
        break;

    case PHASE_CLOSING:
        isSaved = m_isSuccessful;
        m_state = STATE_SAVED;
        didExist = m_didExist;
        return true;

    case PHASE_CLOSING_AFTER_ERROR:
        m_state = m_didExist ? STATE_SAVED : STATE_FAILED;
        didExist = m_didExist;
        isSaved = false;
        return true;

    default:
        rage_DebugLog("invalid substate in CheckSave");
        return true;
    }

    ClearOverlapped();
    if (XContentClose(GetDrive(), &m_overlapped) != kErrorIoPending) {
        rage_DebugLog("Unexpected error (%x) in XContentClose during save", GetLastError());
        m_state = STATE_FAILED;
        isSaved = false;
        didExist = false;
        return true;
    }
    if (hasFailed) {
        if (m_phase != PHASE_MOUNTING) {
            m_didExist = false;
        }
        m_phase = PHASE_CLOSING_AFTER_ERROR;
    } else {
        m_phase = PHASE_CLOSING;
        m_saveSize = result;
    }
    return false;
}

// ── Loading ─────────────────────────────────────────────────────────────────

/** saveGameUser::BeginLoad @ 0x822E9628 | size: 0x298 */
bool saveGameUser::BeginLoad(uint32_t contentType, const uint16_t* displayName, uint32_t device,
                             const char* fileName, void* data, uint32_t size) {
    if (m_state != STATE_IDLE || size == 0) {
        return false;
    }

    XCONTENT_DATA content = {};
    CopyText(content.szDisplayName, displayName, 128);
    SetFileName(content, fileName);
    content.dwContentType = contentType;
    content.DeviceID = device;
    if (!Mount(content, CONTENT_OPEN)) {
        return false;
    }

    m_phase = PHASE_MOUNTING;
    m_state = STATE_LOADING;
    SetPath(fileName);
    m_loadData = data;
    m_loadSize = size;
    return true;
}

/** saveGameUser::CheckLoad @ 0x822E98C0 | size: 0x318 — the size is 0 after an error */
bool saveGameUser::CheckLoad(uint32_t& size) {
    if (m_state != STATE_LOADING) {
        return false;
    }

    uint32_t result;
    uint32_t error;
    if (m_phase == PHASE_TRANSFERRING) {
        // The function returns 0 or 1, so this error is never seen.
        if (GetOverlappedResult(m_file, &m_fileOverlapped, &result, 0) < 0) {
            error = ERROR_FUNCTION_FAILED;
        } else if (GetLastError() == kErrorIoIncomplete) {
            return false;
        } else {
            error = 0;
        }
    } else {
        error = XGetOverlappedResult(&m_overlapped, &result, 0);
        if (error == kErrorIoIncomplete) {
            return false;
        }
    }
    if (error != 0) {
        rage_DebugLog("Unexpected error (%x) during load.", error);
        if (m_phase != PHASE_TRANSFERRING) {
            size = 0;
            m_state = STATE_FAILED;
            return true;
        }
        CloseFile();
    }

    bool hasFailed = error != 0;
    if (!hasFailed) switch (m_phase) {
    case PHASE_MOUNTING:
        m_file = CreateFile(m_path, static_cast<uint32_t>(kGenericRead), kFileShareRead | kFileShareWrite | 4, nullptr,
                            kOpenExisting, kFileFlagOverlapped | kFileAttributeNormal, nullptr);
        hasFailed = true;
        if (m_file == INVALID_HANDLE_VALUE) {
            rage_DebugLog("Unexpected error (%x) in CreateFile during load", GetLastError());
            break;
        }
        m_phase = PHASE_TRANSFERRING;
        ClearOverlapped();
        if (ReadFile(m_file, m_loadData, m_loadSize, nullptr, &m_fileOverlapped) != 0 ||
            GetLastError() == kErrorIoPending) {
            return false;
        }
        CloseFile();
        rage_DebugLog("Unexpected error (%x) in ReadFile during load", GetLastError());
        break;

    case PHASE_TRANSFERRING:
        CloseFile();
        ReadFileTime();
        break;

    case PHASE_CLOSING:
        size = m_loadSize;
        m_state = STATE_LOADED;
        return true;

    case PHASE_CLOSING_AFTER_ERROR:
        m_state = STATE_FAILED;
        size = 0;
        return true;

    default:
        rage_DebugLog("invalid substate in CheckLoad");
        return true;
    }

    ClearOverlapped();
    if (XContentClose(GetDrive(), &m_overlapped) != kErrorIoPending) {
        rage_DebugLog("Unexpected error (%x) in XContentClose during load", GetLastError());
        m_state = STATE_FAILED;
        size = 0;
        return true;
    }
    if (hasFailed) {
        m_phase = PHASE_CLOSING_AFTER_ERROR;
    } else {
        m_phase = PHASE_CLOSING;
        m_loadSize = result;
    }
    return false;
}

/** saveGameUser::ReadFileTime @ 0x822EA240 | size: 0x78 — remembers which file was loaded or saved */
void saveGameUser::ReadFileTime() {
    void* const file = CreateFile(m_path, static_cast<uint32_t>(kGenericRead), kFileShareRead | kFileShareWrite | 4,
                                  nullptr, kOpenExisting, kFileAttributeNormal, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        GetFileTime(file, &m_fileTime, nullptr, nullptr);
        sysIpcHandle_Close(file);
    }
}

// ── Other operations ────────────────────────────────────────────────────────

/** saveGameUser::BeginSetIcon @ 0x822E9BD8 | size: 0x120 */
bool saveGameUser::BeginSetIcon(uint32_t contentType, const char* fileName, const void* image, uint32_t imageSize) {
    if (m_state != STATE_IDLE || imageSize == 0) {
        return false;
    }

    const XCONTENT_DATA content = MakeContent(m_device, contentType, fileName);
    ClearOverlapped();
    const uint32_t error = XContentSetThumbnail(GetUser(), &content, image, imageSize, &m_overlapped);
    if (error != kErrorIoPending) {
        rage_DebugLog("XContentSetThumbnail failed (%x).", error);
        m_state = STATE_FAILED;
        return false;
    }
    m_state = STATE_SETTING_ICON;
    return true;
}

/** Inlined in 0x8221DF28. */
bool saveGameUser::CheckSetIcon() {
    return CheckSimple(STATE_SETTING_ICON, STATE_ICON_SET, STATE_FAILED, "Unexpected error (%x) during icon save.");
}

namespace {
enum VerifyPhase : int32_t { PHASE_VERIFY_MOUNTING = 1, PHASE_VERIFY_CLOSING };
}

/** saveGameUser::BeginVerify @ 0x822E9CF8 | size: 0x250 */
bool saveGameUser::BeginVerify(uint32_t contentType, uint32_t device, const char* fileName) {
    if (m_state != STATE_IDLE) {
        return false;
    }

    if (!Mount(MakeContent(device, contentType, fileName), CONTENT_OPEN)) {
        return false;
    }
    m_isSuccessful = false;
    m_state = STATE_VERIFYING;
    m_phase = PHASE_VERIFY_MOUNTING;
    SetPath(fileName);
    return true;
}

/** saveGameUser::CheckVerify @ 0x822E9F48 | size: 0x1E0 — `isSame` is not set if the package cannot be closed */
bool saveGameUser::CheckVerify(bool& isSame) {
    if (m_state != STATE_VERIFYING) {
        return false;
    }
    uint32_t result;
    const uint32_t error = XGetOverlappedResult(&m_overlapped, &result, 0);
    if (error == kErrorIoIncomplete) {
        return false;
    }
    if (error != 0) {
        rage_DebugLog("Unexpected error (%x) during content verify.", error);
        isSame = false;
        m_state = STATE_VERIFIED;
        return true;
    }

    switch (m_phase) {
    case PHASE_VERIFY_MOUNTING: {
        void* const file = CreateFile(m_path, static_cast<uint32_t>(kGenericRead),
                                      kFileShareRead | kFileShareWrite | 4, nullptr, kOpenExisting,
                                      kFileAttributeNormal, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            int64_t fileTime;
            if (GetFileTime(file, &fileTime, nullptr, nullptr) != 0) {
                m_isSuccessful = fileTime == m_fileTime;
            }
            sysIpcHandle_Close(file);
        } else {
            rage_DebugLog("Unexpected error (%x) in CreateFile during content verify", GetLastError());
        }

        ClearOverlapped();
        if (XContentClose(GetDrive(), &m_overlapped) != kErrorIoPending) {
            rage_DebugLog("Unexpected error (%x) in XContentClose during content verify", GetLastError());
            m_state = STATE_FAILED;
            return true;
        }
        m_phase = PHASE_VERIFY_CLOSING;
        return false;
    }

    case PHASE_VERIFY_CLOSING:
        isSame = m_isSuccessful;
        m_state = STATE_VERIFIED;
        return true;

    default:
        rage_DebugLog("invalid substate in ContentVerify");
        return true;
    }
}

/** saveGameUser::BeginDelete @ 0x822EA128 | size: 0x118 */
bool saveGameUser::BeginDelete(uint32_t contentType, const char* fileName) {
    if (m_state != STATE_IDLE && m_state != STATE_FAILED) {
        return false;
    }

    const XCONTENT_DATA content = MakeContent(m_device, contentType, fileName);
    ClearOverlapped();
    const uint32_t error = XContentDelete(GetUser(), &content, &m_overlapped);
    if (error != kErrorIoPending) {
        rage_DebugLog("XContentDelete failed (%x).", error);
        m_state = STATE_FAILED;
        return false;
    }
    m_state = STATE_DELETING;
    m_phase = 1;
    return true;
}

/** Inlined in 0x8221E498. */
bool saveGameUser::CheckDelete() {
    return CheckSimple(STATE_DELETING, STATE_DELETED, STATE_FAILED, "Unexpected error (%x) during delete.");
}
