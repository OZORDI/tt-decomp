/**
 * mc_memcard.cpp — finding, loading and saving the game's files on storage devices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "mc_memcard.hpp"

#include <cstring>

#include "rage/fiAssetManager.hpp"
#include "rage/fiDevice.hpp"
#include "rage/save_game.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in this build

namespace {

/** Number of contents with the wanted file. Stops at two; `index` is the last one found. */
int FindFile(const mcOperation& operation, int count, int& index) {
    int found = 0;
    index = -1;
    for (int i = 0; i < count && found < 2; ++i) {
        if (strcmp(operation.m_contents[i].szFileName, operation.m_fileName) == 0) {
            ++found;
            index = i;
        }
    }
    return found;
}

/** Base class of the states of mcMemcardControl. mcControlState in the original. */
class mcControlState : public pongnet::State {
protected:
    mcOperation& GetOperation() const {
        return static_cast<mcMemcardControl*>(m_pMachine)->m_operation;
    }
    saveGameUser& GetUser() const { return g_saveGameUsers[GetOperation().m_user]; }

    void Finish(mcOperation::Result result, int nextState = mcMemcardControl::STATE_IDLE) {
        GetOperation().m_result = result;
        m_pMachine->SetNextState(nextState);
    }
};

/** [vtable @ 0x8204D6D4] */
class Idle : public mcControlState {
public:
    const char* GetName() const override { return "Idle"; }             // @ 0x823C9F18
};

/** [vtable @ 0x8204D714] */
class Find : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221D400
    void OnEnter(int previousState) override;                           // @ 0x8221D360
    const char* GetName() const override { return "Find"; }             // @ 0x8221D3F0
};

/** [vtable @ 0x8204D754] */
class Select : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221D640
    void OnEnter(int previousState) override;                           // @ 0x8221D5A8
    const char* GetName() const override { return "Select"; }           // @ 0x8221D630
};

/** [vtable @ 0x8204D794] Makes sure that the device has the file, then loads it. */
class Load : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221D940
    void OnEnter(int /*previousState*/) override {                      // @ 0x8221D7B0
        m_step = STEP_ENUMERATE;
        StartStep();
    }
    const char* GetName() const override { return "Load"; }             // @ 0x8221D930

private:
    enum Step : int32_t { STEP_ENUMERATE, STEP_LOAD };

    void StartStep();                                                   // @ 0x8221D7C0

    int32_t m_step;     // +0x08
};

/** [vtable @ 0x8204D7D4] */
class Save : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221DCA8
    void OnEnter(int previousState) override;                           // @ 0x8221DB98
    const char* GetName() const override { return "Save"; }             // @ 0x8221DC98

private:
    bool m_isFirstTry;  // +0x08  false after the old file was removed
};

/** [vtable @ 0x8204D814] */
class SaveIcon : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221DF28
    void OnEnter(int previousState) override;                           // @ 0x8221DE30
    const char* GetName() const override { return "SaveIcon"; }         // @ 0x8221DF18
};

/** [vtable @ 0x8204D854] Compares the dates of the files with the right name on all devices. */
class Search : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221E0E8
    void OnEnter(int previousState) override;                           // @ 0x8221E040
    const char* GetName() const override { return "Search"; }           // @ 0x8221E0D8

private:
    enum Step : int32_t { STEP_ENUMERATE, STEP_NEXT_FILE, STEP_VERIFY };

    int32_t m_step;     // +0x08
    int32_t m_count;    // +0x0C  contents found
    int32_t m_index;    // +0x10  the one that is looked at
};

/** [vtable @ 0x8204D894] */
class Remove : public mcControlState {
public:
    void OnUpdate() override;                                           // @ 0x8221E498
    void OnEnter(int previousState) override;                           // @ 0x8221E3A0
    const char* GetName() const override { return "Remove"; }           // @ 0x8221E488

private:
    int32_t m_previousState;    // +0x08  entered again at the end
};

/** [vtable @ 0x8204D8D4] */
class GetFreeSpace : public mcControlState {
public:
    void OnEnter(int /*previousState*/) override { m_reservedValue = 0; }       // @ 0x8221E5A8
    const char* GetName() const override { return "GetFreeSpace"; }     // @ 0x8221E5B8

private:
    int32_t m_reservedValue;  // +0x08
};

/** [vtable @ 0x8204D914] */
class Format : public mcControlState {
public:
    const char* GetName() const override { return "Format"; }           // @ 0x8221E5C8
};

/** [vtable @ 0x8204D954] */
class Unformat : public mcControlState {
public:
    void OnEnter(int previousState) override;                           // @ 0x8221E5D8
    const char* GetName() const override { return "Unformat"; }         // @ 0x8221E618
};

// ── Find ────────────────────────────────────────────────────────────────────

/** Find::OnEnter @ 0x8221D360 | size: 0x90 */
void Find::OnEnter(int /*previousState*/) {
    mcOperation& operation = GetOperation();
    rage_DebugLog("Looking for saved games, userIndex[%d], content[%d]...", operation.m_user,
                  operation.m_contentType);
    GetUser().SetDevice(0);
    if (!GetUser().BeginEnumeration(operation.m_contentType, operation.m_contents, mcOperation::MAX_CONTENTS)) {
        rage_DebugLog("Could not begin enumerate storage devices!");
        Finish(mcOperation::RESULT_FAILED);
    }
}

/** Find::OnUpdate @ 0x8221D400 | size: 0x1A8 */
void Find::OnUpdate() {
    saveGameUser& user = GetUser();
    int32_t count;
    if (!g_saveGameManager.CheckEnumeration(GetOperation().m_user, count)) {
        return;
    }
    user.EndEnumeration();
    if (user.GetState() != saveGameUser::STATE_IDLE) {
        rage_DebugLog("Enumeration ended in non-idle state!");
        Finish(mcOperation::RESULT_FAILED);
        return;
    }

    int index;
    const int found = FindFile(GetOperation(), count, index);
    if (found == 1) {
        const uint32_t device = GetOperation().m_contents[index].DeviceID;
        rage_DebugLog("Savegame found on 1 device[%d]", device);
        user.SetDevice(device);
        Finish(mcOperation::RESULT_SUCCEEDED);
    } else if (found > 1) {
        rage_DebugLog("Savegames found on %d devices", found);
        Finish(mcOperation::RESULT_FOUND_ON_MANY);
    } else {
        rage_DebugLog("No savegames found on any devices");
        Finish(mcOperation::RESULT_NOT_FOUND);
    }
}

// ── Select ──────────────────────────────────────────────────────────────────

/** Select::OnEnter @ 0x8221D5A8 | size: 0x88 — gives the size of the file as the type of content */
void Select::OnEnter(int /*previousState*/) {
    const mcOperation& operation = GetOperation();
    rage_DebugLog("Selecting storage device, userIndex[%d], fileSize[%d]...", operation.m_user, operation.m_size);
    if (!GetUser().BeginSelectDevice(operation.m_size, 0, 0)) {
        rage_DebugLog("Could not begin device select!");
        Finish(mcOperation::RESULT_FAILED);
    }
}

/** Select::OnUpdate @ 0x8221D640 | size: 0x170 */
void Select::OnUpdate() {
    saveGameUser& user = GetUser();
    if (!user.CheckSelectDevice()) {
        return;
    }
    user.EndSelectDevice();
    if (user.GetState() != saveGameUser::STATE_IDLE) {
        rage_DebugLog("Select ended in a non-idle state!");
        Finish(mcOperation::RESULT_FAILED);
    } else if (user.GetDevice() != 0) {
        rage_DebugLog("Device[%x] selected", user.GetDevice());
        Finish(mcOperation::RESULT_SUCCEEDED);
    } else {
        rage_DebugLog("No valid storage device selected!");
        Finish(mcOperation::RESULT_FAILED);
    }
}

// ── Load ────────────────────────────────────────────────────────────────────

/** Load::StartStep @ 0x8221D7C0 | size: 0x170 */
void Load::StartStep() {
    mcOperation& operation = GetOperation();
    saveGameUser& user = GetUser();
    if (user.GetDevice() == 0) {
        rage_DebugLog("No device selected for loading!");
        Finish(mcOperation::RESULT_NO_DEVICE);
        return;
    }

    if (m_step == STEP_ENUMERATE) {
        rage_DebugLog("Load: Looking for saved games, userIndex[%d], content[%d]...", operation.m_user,
                      operation.m_contentType);
        if (!user.BeginEnumeration(operation.m_contentType, operation.m_contents, mcOperation::MAX_CONTENTS)) {
            rage_DebugLog("Load: Could not begin enumerate storage devices!");
            Finish(mcOperation::RESULT_FAILED);
        }
    } else if (m_step == STEP_LOAD) {
        rage_DebugLog("Loading save game, userIndex[%d], content[%d], device[%x], size[%d]...", operation.m_user,
                      operation.m_contentType, user.GetDevice(), operation.m_size);
        if (!user.BeginLoad(operation.m_contentType, operation.m_displayName, user.GetDevice(), operation.m_fileName,
                            operation.m_data, operation.m_size)) {
            rage_DebugLog("Could begin load from storage device!");
            Finish(mcOperation::RESULT_FAILED);
        }
    } else {
        rage_DebugLog("Unsupported sub state %d in Load", m_step);
    }
}

/** Load::OnUpdate @ 0x8221D940 | size: 0x258 */
void Load::OnUpdate() {
    mcOperation& operation = GetOperation();
    saveGameUser& user = GetUser();
    if (m_step == STEP_ENUMERATE) {
        int32_t count;
        if (!g_saveGameManager.CheckEnumeration(operation.m_user, count)) {
            return;
        }
        user.EndEnumeration();
        if (user.GetState() != saveGameUser::STATE_IDLE) {
            rage_DebugLog("Load: Enumeration ended in non-idle state!");
            Finish(mcOperation::RESULT_NOT_FOUND);
            return;
        }
        int index;
        if (FindFile(operation, count, index) != 0) {
            rage_DebugLog("This device contains a valid file, proceeding to load...");
            m_step = STEP_LOAD;
            StartStep();
        } else {
            rage_DebugLog("Load: no savegames found on any devices");
            Finish(mcOperation::RESULT_NOT_FOUND);
        }
    } else if (m_step == STEP_LOAD) {
        uint32_t size;
        if (!user.CheckLoad(size)) {
            return;
        }
        user.EndLoad();
        if (user.GetState() != saveGameUser::STATE_IDLE) {
            rage_DebugLog("Load ended in a non-idle state!");
            Finish(mcOperation::RESULT_FAILED);
        } else if (size != 0) {
            rage_DebugLog("Load complete - (%u bytes read)", size);
            operation.m_size = size;
            Finish(mcOperation::RESULT_SUCCEEDED);
        } else {
            rage_DebugLog("Load failed!");
            Finish(mcOperation::RESULT_FAILED);
        }
    } else {
        rage_DebugLog("Unsupported sub state %d in Load", m_step);
    }
}

// ── Save ────────────────────────────────────────────────────────────────────

/** Save::OnEnter @ 0x8221DB98 | size: 0x100 */
void Save::OnEnter(int previousState) {
    m_isFirstTry = previousState == mcMemcardControl::STATE_IDLE;
    const mcOperation& operation = GetOperation();
    saveGameUser& user = GetUser();
    rage_DebugLog("Saving save game, userIndex[%d], content[%d], size[%d]...", operation.m_user,
                  operation.m_contentType, operation.m_size);
    if (user.GetDevice() == 0) {
        rage_DebugLog("No device selected for saving!");
        Finish(mcOperation::RESULT_NO_DEVICE);
        return;
    }
    if (!user.BeginSave(operation.m_contentType, operation.m_displayName, operation.m_fileName, operation.m_data,
                        operation.m_size, operation.m_canOverwrite)) {
        rage_DebugLog("Could not begin save on storage device[%d]!", user.GetDevice());
        Finish(mcOperation::RESULT_FAILED);
    }
}

/**
 * Save::OnUpdate @ 0x8221DCA8 | size: 0x188
 *
 * If saving fails in a bad way, the file is removed and saved once more.
 */
void Save::OnUpdate() {
    saveGameUser& user = GetUser();
    bool isSaved = false;
    bool didExist = false;
    if (!user.CheckSave(isSaved, didExist)) {
        return;
    }
    user.EndSave();
    if (user.GetState() != saveGameUser::STATE_IDLE) {
        rage_DebugLog("Save ended in a non-idle state");
        if (m_isFirstTry) {
            m_pMachine->SetNextState(mcMemcardControl::STATE_REMOVE);
        } else {
            Finish(mcOperation::RESULT_FAILED);
        }
        return;
    }

    rage_DebugLog("Save complete - %s, saved to existing file - %s", isSaved ? "SUCCESS!" : "failed",
                  didExist ? "YES" : "NO");
    if (isSaved) {
        if (GetOperation().m_savesIcon && !didExist) {
            m_pMachine->SetNextState(mcMemcardControl::STATE_SAVE_ICON);
        } else {
            Finish(mcOperation::RESULT_SUCCEEDED);
        }
    } else if (didExist) {
        rage_DebugLog("Save file already exists and could not be overwritten!");
        Finish(mcOperation::RESULT_ALREADY_EXISTS);
    } else {
        Finish(mcOperation::RESULT_FAILED);
    }
}

// ── SaveIcon ────────────────────────────────────────────────────────────────

/** SaveIcon::OnEnter @ 0x8221DE30 | size: 0xE8 */
void SaveIcon::OnEnter(int /*previousState*/) {
    const mcOperation& operation = GetOperation();
    saveGameUser& user = GetUser();
    rage_DebugLog("Saving icon, userIndex[%d], content[%d]...", operation.m_user, operation.m_contentType);
    if (user.GetDevice() == 0) {
        rage_DebugLog("No device selected for saving icon!");
        Finish(mcOperation::RESULT_NO_DEVICE);
        return;
    }
    const mcMemcardIcon& icon = static_cast<mcMemcardControl*>(m_pMachine)->m_icon;
    if (!user.BeginSetIcon(operation.m_contentType, operation.m_fileName, icon.m_data, icon.m_size)) {
        rage_DebugLog("Could not begin icon save on storage device[%d]!", user.GetDevice());
        Finish(mcOperation::RESULT_FAILED);
    }
}

/** SaveIcon::OnUpdate @ 0x8221DF28 | size: 0x118 */
void SaveIcon::OnUpdate() {
    saveGameUser& user = GetUser();
    if (!user.CheckSetIcon()) {
        return;
    }
    user.EndSetIcon();
    if (user.GetState() != saveGameUser::STATE_IDLE) {
        rage_DebugLog("Icon save ended in a non-idle state!");
        Finish(mcOperation::RESULT_FAILED);
    } else {
        rage_DebugLog("Icon save complete");
        Finish(mcOperation::RESULT_ICON_SAVED);
    }
}

// ── Search ──────────────────────────────────────────────────────────────────

/** Search::OnEnter @ 0x8221E040 | size: 0x98 */
void Search::OnEnter(int /*previousState*/) {
    mcOperation& operation = GetOperation();
    rage_DebugLog("Searching for current saved games, userIndex[%d], content[%d]...", operation.m_user,
                  operation.m_contentType);
    GetUser().SetDevice(0);
    m_step = STEP_ENUMERATE;
    m_count = 0;
    if (!GetUser().BeginEnumeration(operation.m_contentType, operation.m_contents, mcOperation::MAX_CONTENTS)) {
        rage_DebugLog("Could not begin enumerate storage devices!");
        Finish(mcOperation::RESULT_FAILED);
    }
}

/** Search::OnUpdate @ 0x8221E0E8 | size: 0x2B8 */
void Search::OnUpdate() {
    const mcOperation& operation = GetOperation();
    saveGameUser& user = GetUser();
    switch (m_step) {
    case STEP_ENUMERATE:
        if (!g_saveGameManager.CheckEnumeration(operation.m_user, m_count)) {
            return;
        }
        user.EndEnumeration();
        if (user.GetState() != saveGameUser::STATE_IDLE) {
            rage_DebugLog("Enumeration during search ended in non-idle state!");
            Finish(mcOperation::RESULT_FAILED);
        }
        m_index = -1;
        m_step = STEP_NEXT_FILE;
        break;

    case STEP_NEXT_FILE:
        ++m_index;
        while (m_index < m_count && strcmp(operation.m_fileName, operation.m_contents[m_index].szFileName) != 0) {
            ++m_index;
        }
        if (m_index >= m_count || m_index == -1) {
            rage_DebugLog("Current save file not found on any of the [%d] storage devices!", m_count);
            Finish(mcOperation::RESULT_NOT_FOUND);
            return;
        }
        if (!user.BeginVerify(operation.m_contentType, operation.m_contents[m_index].DeviceID, operation.m_fileName)) {
            rage_DebugLog("Could not begin content verify!");
            Finish(mcOperation::RESULT_FAILED);
            return;
        }
        m_step = STEP_VERIFY;
        break;

    case STEP_VERIFY: {
        bool isSame = false;
        if (!user.CheckVerify(isSame)) {
            return;
        }
        user.EndVerify();
        if (user.GetState() != saveGameUser::STATE_IDLE) {
            rage_DebugLog("Content verify ended in a non-idle state!");
            Finish(mcOperation::RESULT_FAILED);
        } else if (isSame) {
            user.SetDevice(operation.m_contents[m_index].DeviceID);
            Finish(mcOperation::RESULT_SUCCEEDED);
        } else {
            m_step = STEP_NEXT_FILE;
        }
        break;
    }

    default:
        rage_DebugLog("Invalid Search sub-state[%d]!", m_step);
        break;
    }
}

// ── Remove, Unformat ────────────────────────────────────────────────────────

/** Remove::OnEnter @ 0x8221E3A0 | size: 0xE8 */
void Remove::OnEnter(int previousState) {
    m_previousState = previousState;
    const mcOperation& operation = GetOperation();
    saveGameUser& user = GetUser();
    rage_DebugLog("Removing save game, userIndex[%d], content[%d]...", operation.m_user, operation.m_contentType);
    if (user.GetDevice() == 0) {
        rage_DebugLog("No device selected for removing!");
        Finish(mcOperation::RESULT_NO_DEVICE, m_previousState);
        return;
    }
    if (!user.BeginDelete(operation.m_contentType, operation.m_fileName)) {
        rage_DebugLog("Could not begin remove on storage device[%d]!", user.GetDevice());
        Finish(mcOperation::RESULT_FAILED, m_previousState);
    }
}

/** Remove::OnUpdate @ 0x8221E498 | size: 0x110 */
void Remove::OnUpdate() {
    saveGameUser& user = GetUser();
    if (!user.CheckDelete()) {
        return;
    }
    user.EndDelete();
    if (user.GetState() != saveGameUser::STATE_IDLE) {
        rage_DebugLog("Delete ended in a non-idle state");
        Finish(mcOperation::RESULT_FAILED, m_previousState);
    } else {
        rage_DebugLog("Delete completed successfully");
        Finish(mcOperation::RESULT_SUCCEEDED, m_previousState);
    }
}

/** Unformat::OnEnter @ 0x8221E5D8 | size: 0x40 */
void Unformat::OnEnter(int /*previousState*/) {
    rage_DebugLog("mcMemcardControl: cannot unformat memory cards in non-dev builds!  returning to idle state.");
    m_pMachine->SetNextState(mcMemcardControl::STATE_IDLE);
}

}  // namespace

// ── mcMemcardControl ────────────────────────────────────────────────────────

/** mcMemcardControl::CreateStates @ 0x8221E628 | size: 0x488 — also loads the icon */
void mcMemcardControl::CreateStates(void* /*argument*/) {
    m_stateCount = STATE_COUNT;
    m_pStates = new pongnet::State*[STATE_COUNT]();
    m_pStates[STATE_IDLE] = new Idle;
    m_pStates[STATE_FIND] = new Find;
    m_pStates[STATE_SELECT] = new Select;
    m_pStates[STATE_LOAD] = new Load;
    m_pStates[STATE_SAVE] = new Save;
    m_pStates[STATE_SAVE_ICON] = new SaveIcon;
    m_pStates[STATE_SEARCH] = new Search;
    m_pStates[STATE_REMOVE] = new Remove;
    m_pStates[STATE_GET_FREE_SPACE] = new GetFreeSpace;
    m_pStates[STATE_FORMAT] = new Format;
    m_pStates[STATE_UNFORMAT] = new Unformat;

    fiAssetManager_PushFolder(&g_assetManager, "$/icons");
    m_icon.m_data = nullptr;
    m_icon.m_size = 0;
    m_icon.m_name = "icon_saveGame";
    m_icon.m_extension = "png";
    fiStreamBuf* const stream = fiStreamBuf_OpenAll(&g_assetManager, m_icon.m_name, m_icon.m_extension, 0, true);
    // The original reads without a check whether the file is there.
    if (stream != nullptr) {
        m_icon.m_size = static_cast<uint32_t>(stream->m_pDevice->Size(stream->m_handle));
        m_icon.m_data = new uint8_t[m_icon.m_size];
        fiStreamBuf_Read(stream, m_icon.m_data, static_cast<int32_t>(m_icon.m_size));
        fiStreamBuf_Close(stream);
    }
    rage_DebugLog("icon loaded: %s.%s %d bytes", m_icon.m_name, m_icon.m_extension, m_icon.m_size);
    --g_assetManager.m_folderDepth;
}

/** mcMemcardControl::DestroyStates @ 0x8221EAB0 | size: 0x1D0 */
void mcMemcardControl::DestroyStates() {
    if (m_pStates == nullptr) {
        return;
    }
    static const StateIndex kOrder[STATE_COUNT] = {
        STATE_UNFORMAT,  STATE_FORMAT, STATE_GET_FREE_SPACE, STATE_REMOVE, STATE_SAVE, STATE_SAVE_ICON,
        STATE_SEARCH,    STATE_LOAD,   STATE_SELECT,         STATE_FIND,   STATE_IDLE,
    };
    for (const StateIndex state : kOrder) {
        delete m_pStates[state];
    }
    delete[] m_pStates;
    m_pStates = nullptr;
}

/** mcMemcardControl::onReset @ 0x8221EC80 | size: 0x44 */
void mcMemcardControl::onReset() {
    m_reservedAtStart = -1;
    m_reservedBeforeIcon = -1;
    m_operation.m_reservedAtStart = -1;
    m_operation.m_reservedBeforeResult = 0;
    m_operation.m_result = mcOperation::RESULT_NONE;
    memset(m_operation.m_fileName, 0, sizeof(m_operation.m_fileName));
}

/** mcMemcardControl::onIsStateChangeOK @ 0x8221ECC8 | size: 0x54 */
bool mcMemcardControl::onIsStateChangeOK(int state) {
    return m_currentState == STATE_IDLE || state == STATE_IDLE ||
           (m_currentState == STATE_SAVE && (state == STATE_SAVE_ICON || state == STATE_REMOVE)) ||
           (m_currentState == STATE_REMOVE && state == STATE_SAVE);
}

/** mcMemcardControl::OnTransition @ 0x8221ED20 | size: 0x18 */
void mcMemcardControl::OnTransition() {
    if (m_currentState == STATE_IDLE) {
        m_operation.m_result = mcOperation::RESULT_RUNNING;
    }
}
