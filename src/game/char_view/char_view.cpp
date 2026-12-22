/**
 * char_view.cpp — character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The attract screen, which used to be in this file, is in attract_state.cpp.
 * char_view.hpp lists the other parts of the viewer.
 */

#include "game/char_view.hpp"

#include <cstdio>
#include <cstring>

#include "char_view_camera.hpp"
#include "char_view_internal.hpp"
#include "char_view_types.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/data/player_slots.hpp"
#include "hud_char_view.hpp"
#include "physics/ph_archetype_internal.hpp"
#include "rage/audio/aud_control.hpp"

extern float lbl_825CAEB8[];            // @ 0x825CAEB8  frame timer; [2] is the step in seconds
extern void* g_pCameraMgr;              // @ 0x8260641C  pongCameraMgr
extern void* g_pAudioManager;           // @ 0x82606410  the sound manager
extern void* g_phSimulatorPtr;          // @ 0x825F5BD0
extern void* g_pGameData;               // @ 0x825EAB28  the characters picked for a match
extern void* g_charViewData_ptr;        // @ 0x8271A2F0  see MatchFlowView
extern void* g_pLevelMgr;               // @ 0x82606564  holds the backgrounds
extern void* g_pUnlockMgr;              // @ 0x8271A34C  what has been unlocked
extern void* lbl_8271A398;              // @ 0x8271A398
extern int g_charViewScreenVersion;     // @ 0x82606534  "CharViewScreen" in versions.xml
extern const char* g_optionNoPlayerDraw[4];  // @ 0x825C9F28  [1] is the value; if set the players stay hidden
extern uint8_t lbl_825C5EC8[];          // @ 0x825C5EC8  options; meaning of [0x40] unknown

extern uint32_t g_charViewSelectCounter;    // @ 0x82606490
extern uint32_t g_charViewSelectFlag;       // @ 0x82606494
extern int32_t g_selectedCharacterIndex;    // @ 0x825C76B8

extern "C" {
extern "C" char* rage_strDuplicate(const char* text);  // @ 0x820C29E0
extern "C" void rage_free(void* block);                // @ 0x820C00C0
void gdGameData_CalculateVariation(void* gdData, uint32_t playerIndex, uint32_t character, uint32_t variant,
                                   int32_t costume);    // @ 0x821C95A8
extern "C" int SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);     // @ 0x8225E408
void ResetViewBound(void* unused, const float* angle);  // @ 0x8230C2C8  turns the scenery
}

/** Stack of folder names. */
struct fiAssetManager {
    char m_folders[12][0x80];
    int32_t m_folderDepth;              // +0x600
};
extern fiAssetManager g_assetManager;   // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder); // @ 0x822E2E60
namespace rage { class phSimulator; void phSimulator_1CB0_p45(phSimulator* simulator, float timeStep); }    // @ 0x822C1CB0
extern void CameraMachine_SetActive(void* manager, int camera);                     // @ 0x821665B8
extern void Matrix_FromAxisAngle(phMat44* matrix, float angle, const float* axis);  // @ 0x820C3DA0, 3x3 only
extern void PostGameMessagef(int messageId, int targets, const char* format, ...);  // @ 0x8225E480 (was pg_E480)
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0 (was pg_E6E0_msg)
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);           // @ 0x821C9C00 (was pg_9C00_g)
extern void audManager_PlayByName(void* manager, const char* name, void* bank, int unk, float unkF1,
                                  float unkF2);                                     // @ 0x821B5ED8
namespace rage { void audMsgSink_Release(void* player); }       // @ 0x821B8598  stops the music
extern void audControl_SetGroup(rage::audControl* control, rage::audControlGroup* group);  // @ 0x821621B8 (was pg_21B8_g)  sets the group

// Not decompiled.
extern bool pg_E630_g(void* unlocks, int kind, const char* name, int unk);          // @ 0x821EE630  is it still locked?
extern rage::audControl* pg_8310_g(void* pool, int unk0, int unk1);                 // @ 0x823F8310  a free control

namespace {

constexpr int kMessageCharViewEntered = 0x811;
constexpr int kMessageCharViewLeft = 0x812;
constexpr int kMessageCharacterRequested = 0x814;
constexpr uint16_t kMessageAnimationEnded = 0x1010;
constexpr uint16_t kMessageUnlocksChanged = 0x2028;
constexpr int kMessageStartIdle1 = 0x2805;
constexpr int kMessageStartIdle2 = 0x2806;

// Buttons, as indices into ControllerRecord::m_pButtons.
constexpr int kButtonAccept = 2;
constexpr int kButtonCostume = 3;
constexpr int kButtonBack = 4;
constexpr int kButtonHelp = 11;
constexpr int kButtonPrevious = 20;
constexpr int kButtonNext = 21;

enum UnlockKind {
    UNLOCK_CHARACTER = 0,
    UNLOCK_COSTUME = 2,
};

struct SoundManagerView {
    uint8_t                m_unk00[8];
    rage::audControlGroup* m_pMusicGroup;   // +0x08
    uint8_t                m_unk0C[0x2C];   // +0x0C
    void*                  m_pUnk38;        // +0x38  passed back to it with every sound
    uint8_t                m_unk3C[0x0C];   // +0x3C
    void*                  m_pControlPool;  // +0x48
    uint8_t                m_unk4C[0x40];   // +0x4C
    struct MusicPlayer {
        rage::audControl*  m_pControl;
        int32_t            m_unk04;
    }* m_pMusicPlayer;                      // +0x8C
};

/** Only what the viewer reads of the picked characters. */
struct PickedCharactersView {
    uint8_t m_unk00[0x4C];
    int32_t m_character;                    // +0x4C  of the first player
};

/** What the first word of g_charViewData_ptr's object is for is not known. 0x34 bytes are used here. */
struct MatchFlowView {
    uint32_t m_unk00;
    struct Player {
        int32_t m_unk00[2];
        float   m_unk08;                    // +0x0C of the object for the first player
        float   m_unk0C;
    } m_players[2];                         // +0x04
    float m_unk24[4];                       // +0x24
};
static_assert(sizeof(MatchFlowView) == 0x34, "MatchFlowView");

struct BackgroundsView {
    uint8_t m_unk00[0x40];
    void*   m_pBackground40;                // +0x40
    uint8_t m_unk44[8];                     // +0x44
    void*   m_pBackground4C;                // +0x4C  used while the game loop clears the colour buffer
};

SoundManagerView* GetSoundManager() {
    return static_cast<SoundManagerView*>(g_pAudioManager);
}

void PlayMenuSound(const char* name) {
    audManager_PlayByName(g_pAudioManager, name, GetSoundManager()->m_pUnk38, 0, 1.0f, 0.0f);
}

/** Plays a piece of music in a loop in place of the current one. The original has this inline. */
void PlayMusic(const char* name) {
    char soundName[0x80];
    snprintf(soundName, sizeof(soundName), "%s:%s", "MUSIC", name);

    SoundManagerView::MusicPlayer* const player = GetSoundManager()->m_pMusicPlayer;
    void* const pool = GetSoundManager()->m_pControlPool;
    rage::audControl* const control = pool != nullptr ? pg_8310_g(pool, 0, 1) : nullptr;
    if (control == nullptr) {
        rage_debugLog("[pongMusicPlayer] Cannot get control from pool!");
        return;
    }

    struct EffectView {
        uint8_t m_unk00[0x40];
        int32_t m_effect;                   // +0x40
    };
    audControl_SetGroup(control, GetSoundManager()->m_pMusicGroup);
    control->m_unk38 = 5;
    control->m_effect = static_cast<const EffectView*>(lbl_8271A398)->m_effect;
    control->m_isEffectEnabled = true;
    control->m_changes |= rage::kAudChangeEffect;

    if (control->SetSound(soundName)) {
        control->Play();
        player->m_pControl = control;
        player->m_unk04 = 10;
        return;
    }
    rage_debugLog("[pongMusicPlayer] Can't find music: %s", soundName);
    if (player->m_pControl != nullptr) {
        player->m_pControl->Stop();
    }
}

pongCameraMgr* GetCameraManager() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr);
}

/** The camera of the viewer, which has to be the active one. */
charViewCS* GetCamera() {
    return static_cast<charViewCS*>(GetCameraManager()->m_pView->m_pCamera);
}

/** Next number from 0 to count - 1 in the given direction, starting again at the other end. */
int StepIndex(int index, int step, int count) {
    index += step;
    if (count == 1) {
        return 0;
    }
    if (count > 1) {
        const int offset = index < 0 ? count : 0;
        index = index % count + offset;
    }
    return index;
}

void SetPlayerShown(PlayerView* player, bool isShown) {
    player->m_pUnk1C4->m_unkD4 = isShown;
    if (g_optionNoPlayerDraw[1] != nullptr) {
        player->m_pUnk1C4->m_unkD4 = 0;
    }
    player->m_pUnk30->m_unk120 = isShown;
}

/** Clears the byte after the one that shows a drawable. What it does is not known. */
void ClearPlayerFlags(PlayerView* player) {
    if (player->m_pUnk1C4 != nullptr) {
        (&player->m_pUnk1C4->m_unkD4)[1] = 0;
    }
    if (player->m_pUnk30 != nullptr) {
        (&player->m_pUnk30->m_unk120)[1] = 0;
    }
}

/**
 * SinglesNetworkClient_82F0_g @ 0x821882F0 | size: 0xBC
 *
 * Whether a character is loaded into a stream of a slot, in the given costume.
 */
bool IsCharacterLoaded(const PlayerManagerView* manager, int slot, int character, int costume, int stream) {
    if (!IsPlayerStreamReady(manager, slot, stream)) {
        return false;
    }
    const PlayerManagerView::CharacterStream& entry = manager->m_streams[manager->m_slotPlayers[slot]][stream];
    return entry.m_character == character && static_cast<int32_t>(entry.m_unk08) == costume;
}

xmlDataNode* CreateSettings() {     // @ 0x8230A598
    return new charViewData;
}

xmlDataNode* CreateCharSettings() { // @ 0x8230A508
    return new charViewCharData;
}

void AddNodeType(XmlTree& tree, const char* name, xmlDataNode* (*create)()) {
    XmlNodeType* const type = xmlTree_AddNodeType(&tree.m_pNodeTypes, 16);
    char* const copy = rage_strDuplicate(name);
    rage_free(type->m_pName);
    type->m_pName = copy;
    type->m_pCreate = create;
    type->m_unk08 = nullptr;
}

/**
 * pongCharViewState_A570 @ 0x8240A570 | size: 0x8C
 *
 * Resets the object at 0x8271A2F0, except for its first word, and what is
 * remembered about the last selection. The original writes every field twice.
 */
void ResetSelection(MatchFlowView* flow) {
    for (MatchFlowView::Player& player : flow->m_players) {
        player = {};
    }
    for (float& value : flow->m_unk24) {
        value = 0.0f;
    }
    g_charViewSelectCounter = 0;
    g_charViewSelectFlag = 0;
    g_selectedCharacterIndex = -1;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCharViewContext: the hooks of the base class
// ─────────────────────────────────────────────────────────────────────────────

/** pongCharViewContext::~pongCharViewContext @ 0x8230A600 | size: 0xAC */
pongCharViewContext::~pongCharViewContext() {
    delete m_pHud;
    m_pHud = nullptr;
    xmlTree_Destroy(&m_settingsTree);
}

/** pongCharViewContext::OnActivate @ 0x8230A898 | size: 0x60 */
bool pongCharViewContext::OnActivate() {
    RegisterMessageSink(this, 0x14);
    return true;
}

/** pongCharViewContext::OnDeactivate @ 0x8230AB50 | size: 0x54 */
bool pongCharViewContext::OnDeactivate() {
    delete m_pHud;
    m_pHud = nullptr;
    return true;
}

/**
 * pongCharViewContext::Load @ 0x8230A8F8 | size: 0x254
 *
 * Loads the movie and the settings. The first Settings element of the file is
 * used and the rest is ignored.
 */
void pongCharViewContext::Load() {
    rage_debugLog("Loading character viewer menu...");
    m_pHud = new hudCharViewScreen;
    m_pHud->hudFlashBase::Load(g_charViewScreenVersion + 50);
    rage_debugLog("Character viewer menu loaded.");

    AddNodeType(m_settingsTree, "Settings", CreateSettings);
    AddNodeType(m_settingsTree, "CharSettings", CreateCharSettings);

    rage_debugLog("Loading character viewer settings...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/charviewer");
    xmlTree_Load(&m_settingsTree, "settings.xml", nullptr, 1);
    --g_assetManager.m_folderDepth;

    // As in the original, a file that could not be read is not handled.
    for (xmlDataNode* node = m_settingsTree.m_pRoot->m_pFirstChild; node != nullptr && m_pSettings == nullptr;
         node = node->m_pNextSibling) {
        if (node->IsType(charViewData::kTypeId)) {
            m_pSettings = static_cast<charViewData*>(node);
        } else {
            rage_debugLog("unknown node type found in %s: %s", "settings.xml", node->GetName());
        }
    }
    rage_debugLog("Character viewer settings load done...");
}

/** pongCharViewContext::OnUpdate @ 0x8230AC90 | size: 0x2BC */
void pongCharViewContext::OnUpdate() {
    if (IsScreenBlocked()) {
        return;
    }

    if (m_isUnlockChanged) {
        m_isUnlockChanged = 0;
        m_pHud->SetArrowsHidden(FindCharacter(1) == m_character);
    }
    m_pHud->Update();

    const ControllerRecord* const controller = &g_pInputDataMgr->m_records[m_controller];
    if (m_view == VIEW_FAR) {
        HandleFarInput(controller);
    } else if (m_view == VIEW_NEAR) {
        HandleNearInput(controller);
    }
    if (m_view == VIEW_FAR) {
        UpdateLoadTimers();
    }

    const float rotation = GetCamera()->m_values[CHAR_VIEW_ROTATION];
    ResetViewBound(this, &rotation);

    // The detailed model is only looked at once the coarse one is there.
    std::memset(m_isSlotVisible, 0, sizeof(m_isSlotVisible));
    for (int i = 0; i < SLOT_COUNT; ++i) {
        UpdateSlotState(i);
        if (m_slotStates[i] == SLOT_EMPTY) {
            break;
        }
        UpdateSlotPlayer(i);
        m_isSlotVisible[i] = IsSlotInView(i) || m_slotStates[i] == SLOT_LOADED;
    }
    PlayerManagerView* const players = GetPlayerManager();
    using UpdatePlayers = void (*)(PlayerManagerView*, const uint8_t* visibleSlots, int slotCount);
    reinterpret_cast<UpdatePlayers>(players->m_pVtable[31])(players, m_isSlotVisible, SLOT_COUNT);

    // The camera looks at the origin. The original points it to a matrix on the stack.
    static const rage::cmMatrix34 kTarget = {
        {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}};
    GetCamera()->m_pTarget = &kTarget;
    GetCameraManager()->Update();

    FinishViewChange();

    const float timeStep = lbl_825CAEB8[2];
    using UpdateSimulator = void (*)(void*, float);
    reinterpret_cast<UpdateSimulator>((*static_cast<void***>(g_phSimulatorPtr))[1])(g_phSimulatorPtr, timeStep);
    rage::phSimulator_1CB0_p45(static_cast<rage::phSimulator*>(g_phSimulatorPtr), timeStep);
}

/** pongCharViewContext::OnPostUpdate @ 0x8230AF50 | size: 0xAC */
void pongCharViewContext::OnPostUpdate() {
    if (IsScreenBlocked()) {
        return;
    }
    for (int i = 0; i < SLOT_COUNT; ++i) {
        if (m_isSlotVisible[i]) {
            PlayerView* const player = GetSlotPlayer(i);
            using PostUpdate = void (*)(PlayerView*, int, int);
            reinterpret_cast<PostUpdate>(player->m_pVtable[6])(player, 1, 1);
        }
    }
}

/**
 * pongCharViewContext::OnDraw @ 0x8230C0A8 | size: 0x220
 *
 * Draws the movie, the background and at most one of the two players.
 */
void pongCharViewContext::OnDraw() {
    if (IsScreenBlocked()) {
        return;
    }
    if (m_pHud != nullptr) {
        m_pHud->Draw();
    }

    const BackgroundsView* const backgrounds = static_cast<const BackgroundsView*>(g_pLevelMgr);
    void* const background =
        g_pShell->m_bClearColor ? backgrounds->m_pBackground4C : backgrounds->m_pBackground40;
    using DrawBackground = void (*)(void*);
    reinterpret_cast<DrawBackground>((*static_cast<void***>(background))[29])(background);

    bool isDrawn = false;
    for (int i = 0; i < SLOT_COUNT; ++i) {
        PlayerView* const player = GetSlotPlayer(i);
        if (!isDrawn && m_isSlotVisible[i] && IsSlotInView(i) && m_slotStates[i] == SLOT_READY) {
            SetPlayerShown(player, true);
            plrPlayerMgr_DrawPlayerConditional(reinterpret_cast<plrPlayerMgr*>(GetPlayerManager()), i);
            isDrawn = true;
        } else if (player != nullptr) {
            SetPlayerShown(player, false);
        }
    }
}

/** pongCharViewContext::OnMessage @ 0x8230ABA8 | size: 0xE8 */
void pongCharViewContext::OnMessage(const pongMessage* message) {
    if (!IsVisible()) {
        return;
    }
    if (message->m_id == kMessageAnimationEnded) {
        const int slot = SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1);
        if (m_slotStates[slot] == SLOT_READY) {
            StartIdleAnimation(slot, false);
        }
    } else if (message->m_id == kMessageUnlocksChanged) {
        m_isUnlockChanged = 1;
    } else if (message->m_id == kMessageCloseMenus) {
        Leave();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCharViewContext: selection
// ─────────────────────────────────────────────────────────────────────────────

/**
 * pongCharViewContext::Enter @ 0x8230A6B0 | size: 0x1E4
 *
 * Starts at the character of the first player, which is why the selection is
 * set one lower first.
 */
void pongCharViewContext::Enter() {
    m_controller = g_pInputDataMgr->m_activeIndex;
    m_pHud->OnEnter();
    m_pHud->SetActiveController(m_controller);

    m_view = VIEW_ZOOMING_OUT;
    m_slotStates[0] = SLOT_EMPTY;
    m_slotStates[1] = SLOT_EMPTY;
    m_musicCharacter = -1;
    m_character = static_cast<const PickedCharactersView*>(g_pGameData)->m_character - 1;
    ChangeSelection(1, false, true);

    m_pHud->SetArrowsHidden(FindCharacter(1) == m_character);
    m_isUnlockChanged = 0;

    CameraMachine_SetActive(g_pCameraMgr, 1);
    charViewCS* const camera = GetCamera();
    camera->m_controller = m_controller;
    if (camera->m_pSettings == nullptr) {
        camera->m_pSettings = m_pSettings;
    }
    camera->SetView(charViewCS::VIEW_FAR);
}

/** pongCharViewContext::Leave @ 0x8230C400 | size: 0x8C */
void pongCharViewContext::Leave() {
    fsmMachine_SetNextState(g_pShell, GAME_STATE_FRONTEND);
    StartScreenFade(2, 1);
}

/** The first slot is seen from afar, the second from close by. */
bool pongCharViewContext::IsSlotInView(int slot) const {
    return (slot == 0 && (m_view == VIEW_FAR || m_view == VIEW_ZOOMING_IN)) ||
           (slot == 1 && (m_view == VIEW_NEAR || m_view == VIEW_ZOOMING_OUT));
}

PlayerView* pongCharViewContext::GetSlotPlayer(int slot) const {
    const PlayerManagerView* const manager = GetPlayerManager();
    return manager->m_pPlayers[manager->m_slotPlayers[slot]];
}

/**
 * pongCharViewContext::FindCharacter @ 0x8230BCE8 | size: 0xC4
 *
 * Next character in the given direction that is not locked; the current one if
 * there is no other.
 */
int pongCharViewContext::FindCharacter(int step) const {
    const GameCharacters* const game = GetGameCharacters();
    int character = m_character;
    do {
        character = StepIndex(character, step, game->m_characterCount);
    } while (pg_E630_g(g_pUnlockMgr, UNLOCK_CHARACTER,
                       game->m_ppCharacters[character]->m_pInfo->m_costumeNames[0], 1) &&
             character != m_character);
    return character;
}

/** pongCharViewContext::FindCostume @ 0x8230BDB0 | size: 0xD0. The same for the character's costumes. */
int pongCharViewContext::FindCostume(int step) const {
    const CharacterInfo* const info = GetGameCharacters()->m_ppCharacters[m_character]->m_pInfo;
    int costume = m_costume;
    do {
        costume = StepIndex(costume, step, info->m_costumeCount);
    } while (pg_E630_g(g_pUnlockMgr, UNLOCK_COSTUME, info->m_costumeNames[costume], 1) &&
             costume != m_costume);
    return costume;
}

/**
 * pongCharViewContext::ChangeSelection @ 0x8230BC00 | size: 0xE4
 *
 * Goes to the next character, in its first costume, or to the next costume.
 * Without delayLoad the timer of the coarse model starts at 0, and with it
 * at its end.
 */
void pongCharViewContext::ChangeSelection(int step, bool costumeOnly, bool delayLoad) {
    StopAllCharacterLoad(GetPlayerManager());
    m_loadTimers[0] = delayLoad ? m_pSettings->m_lowResTimer : 0.0f;
    m_loadTimers[1] = -1.0f;

    if (!costumeOnly) {
        m_character = FindCharacter(step);
        m_costume = -1;
        m_musicCharacter = -1;
        step = 1;
        rage::audMsgSink_Release(GetSoundManager()->m_pMusicPlayer);
    }
    m_costume = FindCostume(step);

    m_pHud->SetPartShown("CMD_SHOW_CONFIRM", false);
    m_pHud->SetPartShown("CMD_SHOW_FADE", true);
    m_pHud->ShowCharacter(m_character);
}

/** pongCharViewContext::HandleFarInput @ 0x8230B138 | size: 0x284 */
void pongCharViewContext::HandleFarInput(const ControllerRecord* controller) {
    ButtonState* const buttons = controller->m_pButtons;
    if (CheckButtonPressed(&buttons[kButtonPrevious])) {
        if (FindCharacter(-1) != m_character) {
            ChangeSelection(-1, false, false);
            PlayMenuSound("HUD:MENU_SCROLL");
        }
    } else if (CheckButtonPressed(&buttons[kButtonNext])) {
        if (FindCharacter(1) != m_character) {
            ChangeSelection(1, false, false);
            PlayMenuSound("HUD:MENU_SCROLL");
        }
    } else if (CheckButtonPressed(&buttons[kButtonCostume])) {
        ChangeSelection(1, true, false);
        PlayMenuSound("HUD:MENU_SCROLL");
    } else if (CheckButtonPressed(&buttons[kButtonAccept])) {
        const bool isLoadPending = m_loadTimers[0] >= 0.0f || m_loadTimers[1] >= 0.0f;
        if (isLoadPending || m_slotStates[0] != SLOT_READY || m_slotStates[1] != SLOT_READY) {
            return;
        }
        m_view = VIEW_ZOOMING_IN;
        GetCamera()->StartTransition(charViewCS::VIEW_TO_NEAR);
        m_pHud->GoToView(VIEW_ZOOMING_IN);
        m_pHud->SetPartShown("CMD_SHOW_BACK", false);
        m_pHud->SetPartShown("CMD_SHOW_X", false);
        m_pHud->SetPartShown("CMD_SHOW_CONFIRM", false);
        m_pHud->SetPartShown("CMD_SHOW_FADE", true);
        PlayMenuSound("HUD:SELECT");
        PlayMenuSound("HUD:CHARVIEW_ZOOMIN");
    } else if (CheckButtonPressed(&buttons[kButtonBack])) {
        Leave();
        PlayMenuSound("HUD:BACK");
    }
}

/** pongCharViewContext::HandleNearInput @ 0x8230B3C0 | size: 0x12C */
void pongCharViewContext::HandleNearInput(const ControllerRecord* controller) {
    ButtonState* const buttons = controller->m_pButtons;
    if (CheckButtonPressed(&buttons[kButtonBack])) {
        m_view = VIEW_ZOOMING_OUT;
        GetCamera()->StartTransition(charViewCS::VIEW_TO_FAR);
        m_pHud->GoToView(VIEW_ZOOMING_OUT);
        m_pHud->SetPartShown("CMD_SHOW_CONFIRM", false);
        m_pHud->SetPartShown("CMD_SHOW_FADE", true);
        m_pHud->SetPartShown("CMD_SHOW_HELP", false);
        m_pHud->m_isHelpShown = 0;
        PlayMenuSound("HUD:CHARVIEW_ZOOMOUT");
    } else if (CheckButtonPressed(&buttons[kButtonHelp])) {
        const bool isShown = !m_pHud->m_isHelpShown;
        m_pHud->SetPartShown("CMD_SHOW_HELP", isShown);
        m_pHud->m_isHelpShown = isShown;
        PlayMenuSound("HUD:SELECT");
    }
}

/**
 * pongCharViewContext::FinishViewChange @ 0x8230B000 | size: 0x134
 *
 * Ends a change of view when both the movie and the camera are done with it.
 */
void pongCharViewContext::FinishViewChange() {
    if (m_view == VIEW_ZOOMING_IN) {
        if (m_pHud->m_movieState == VIEW_NEAR && GetCamera()->m_view == charViewCS::VIEW_NEAR) {
            m_view = VIEW_NEAR;
            m_pHud->SetPartShown("CMD_SHOW_FADE", false);
        }
    } else if (m_view == VIEW_ZOOMING_OUT) {
        if (m_pHud->m_movieState != VIEW_FAR || GetCamera()->m_view != charViewCS::VIEW_FAR) {
            return;
        }
        m_view = VIEW_FAR;
        m_pHud->SetPartShown("CMD_SHOW_BACK", true);
        m_pHud->SetPartShown("CMD_SHOW_X", true);
        if (m_slotStates[0] == SLOT_READY) {
            m_pHud->SetPartShown("CMD_SHOW_FADE", false);
        }
        if (m_slotStates[1] == SLOT_READY && m_slotStates[0] == SLOT_READY) {
            m_pHud->SetPartShown("CMD_SHOW_CONFIRM", true);
            m_pHud->SetPartShown("CMD_SHOW_LOADING", false);
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCharViewContext: loading of the two players
// ─────────────────────────────────────────────────────────────────────────────

/**
 * pongCharViewContext::UpdateLoadTimers @ 0x8230B4F0 | size: 0x1F4
 *
 * Asks for a character once its timer has run out. The coarse model also waits
 * until the movie has faded the old character out. Only one is handled per
 * frame.
 */
void pongCharViewContext::UpdateLoadTimers() {
    constexpr float kFrameTime = 1.0f / 60.0f;  // @ 0x825CAF0C, writable in the original

    int slot = 0;
    for (; slot < SLOT_COUNT; ++slot) {
        float& timer = m_loadTimers[slot];
        if (timer < 0.0f) {
            continue;
        }
        timer += kFrameTime;

        const bool isAllowed = slot != 0 || m_pHud->IsFadedOut();
        const float limit = slot == 0 ? m_pSettings->m_lowResTimer : m_pSettings->m_highResTimer;
        if (timer >= limit && isAllowed) {
            break;
        }
    }
    if (slot == SLOT_COUNT) {
        return;
    }

    m_loadTimers[slot] = -1.0f;
    m_slotStates[slot] = SLOT_EMPTY;
    if (slot == 0) {
        m_pSettings->m_character = m_character;
        GetCamera()->SetView(charViewCS::VIEW_FAR);
    }

    const int stream = slot == 0 ? 1 : 0;
    if (IsCharacterLoaded(GetPlayerManager(), slot, m_character, m_costume, stream)) {
        return;
    }
    m_pHud->SetPartShown("CMD_SHOW_LOADING", true);
    gdGameData_CalculateVariation(g_pGameData, slot, m_character, stream, m_costume);
    PostGameMessagef(kMessageCharacterRequested, static_cast<uint8_t>(1u << slot) | kMessageTargetsUi, "iii",
                     m_character, m_costume, stream);
}

/** pongCharViewContext::UpdateSlotState @ 0x8230B6E8 | size: 0xF0 */
void pongCharViewContext::UpdateSlotState(int slot) {
    if (m_slotStates[slot] == SLOT_LOADED) {
        ++m_stallFrames;
        if (m_stallFrames >= m_pSettings->m_drawCharacterStall) {
            m_slotStates[slot] = SLOT_READY;
            if (slot == 0 && m_view == VIEW_FAR && m_loadTimers[0] == -1.0f) {
                m_pHud->SetPartShown("CMD_SHOW_FADE", false);
            }
        }
    } else if (m_slotStates[slot] != SLOT_READY && m_character > -1) {
        const int stream = slot == 0 ? 1 : 0;
        if (IsCharacterLoaded(GetPlayerManager(), slot, m_character, m_costume, stream)) {
            OnSlotLoaded(slot);
        }
    }
}

/** pongCharViewContext::UpdateSlotPlayer @ 0x8230B7D8 | size: 0x188. Turns the player and shows or hides it. */
void pongCharViewContext::UpdateSlotPlayer(int slot) {
    PlayerView* const player = GetSlotPlayer(slot);
    if (player == nullptr) {
        return;
    }
    const bool isInView = IsSlotInView(slot);
    if (isInView) {
        const float axis[4] = {0.0f, 1.0f, 0.0f, 0.0f};
        const float rotation = GetCamera()->m_values[CHAR_VIEW_ROTATION];
        pongCreature_SetRotation(reinterpret_cast<pongCreature*>(player->m_pUnk1C4), axis, rotation,
                                 rotation - m_drawnRotations[slot]);
        m_drawnRotations[slot] = rotation;
    }
    SetPlayerShown(player, isInView);
}

/**
 * ref_gdDrillMovementData_B960 @ 0x8230B960 | size: 0x2A0
 *
 * Called when a slot has got its character. The project's name for it is wrong.
 * The coarse model starts the timer of the detailed one and the character's
 * music.
 */
void pongCharViewContext::OnSlotLoaded(int slot) {
    m_slotStates[slot] = SLOT_LOADED;
    m_stallFrames = 0;
    ClearPlayerFlags(GetSlotPlayer(slot));

    static_cast<MatchFlowView*>(g_charViewData_ptr)->m_players[slot].m_unk08 = lbl_825C5EC8[0x40] ? 1.0f : 0.0f;

    if (slot == 1 && m_view == VIEW_FAR) {
        m_pHud->SetPartShown("CMD_SHOW_CONFIRM", true);
        m_pHud->SetPartShown("CMD_SHOW_LOADING", false);
    }
    StartIdleAnimation(slot, true);
    if (slot != 0) {
        return;
    }

    m_loadTimers[1] = 0.0f;
    m_slotStates[1] = SLOT_EMPTY;
    if (m_musicCharacter != m_character) {
        m_musicCharacter = m_character;
        char name[0x20];
        snprintf(name, sizeof(name), "CHARVIEW_%s_LP",
                 GetGameCharacters()->m_ppCharacters[m_character]->m_pMusicInfo->m_pName);
        PlayMusic(name);
    }
}

/**
 * pongCharViewContext::StartIdleAnimation @ 0x8230BE80 | size: 0x224
 *
 * Fills in the request for the player's next animation, which starts at the
 * origin with the current rotation, and sends the two messages that start it.
 */
void pongCharViewContext::StartIdleAnimation(int slot, bool isFirst) {
    const float rotation = GetCamera()->m_values[CHAR_VIEW_ROTATION];
    CreatureAnimationRequest& request = g_creatureAnimationRequests[slot];
    const float axis[4] = {0.0f, 1.0f, 0.0f, 0.0f};
    std::memset(request.m_matrix, 0, sizeof(request.m_matrix));
    Matrix_FromAxisAngle(reinterpret_cast<phMat44*>(request.m_matrix), rotation, axis);

    const CharacterInfo* const info =
        static_cast<const GameCharacter*>(plrPlayerMgr_GetCharData(g_pGameData, slot))->m_pInfo;
    request.m_clip = slot == 0 ? info->m_pFarIdleClip : info->m_pNearIdleClip;
    request.m_unk44 = 0.0f;

    ClearPlayerFlags(GetSlotPlayer(slot));

    const int targets = static_cast<uint8_t>(1u << slot) | kMessageTargetsUi;
    int argument = isFirst ? 1 : 0;
    PostGameMessage(kMessageStartIdle1, targets, 1, &argument);
    argument = 1;
    PostGameMessage(kMessageStartIdle2, targets, 1, &argument);

    m_drawnRotations[slot] = GetCamera()->m_values[CHAR_VIEW_ROTATION];
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCharViewState
// ─────────────────────────────────────────────────────────────────────────────

/** pongCharViewState::~pongCharViewState @ 0x8230C490 | size: 0x68 */
pongCharViewState::~pongCharViewState() {
    DestroyContext(m_pContext);
}

void pongCharViewState::onCreate(int) {
    ActivateContext(m_pContext);
}

void pongCharViewState::onDestroy() {
    DestroyContext(m_pContext);
}

/** pongCharViewState::GetName @ 0x8230A4E8 */
const char* pongCharViewState::GetName() const {
    return "pongCharViewState";
}

/** pongCharViewState::Init @ 0x8230C4F8 | size: 0x100 */
void pongCharViewState::Init() {
    m_pContext = new pongCharViewContext;
    m_pContext->Load();
}

/** pongCharViewState::onEnterState @ 0x8230C5F8 | size: 0xB8 */
void pongCharViewState::onEnterState(int previousState) {
    switch (previousState) {
    case GAME_STATE_FRONTEND:
        GetContextStack()->SetPending(m_pContext);
        m_pContext->Enter();
        ResetSelection(static_cast<MatchFlowView*>(g_charViewData_ptr));
        g_pShell->m_bClearDepth = 1;
        SendContextMessage(kMessageCharViewEntered, kMessageTargetsUi, 0, 0);
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("Entering character viewer state from invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, previousState), previousState);
        break;
    }
}

/** pongCharViewState::onExitState @ 0x8230C6B0 | size: 0xD8 */
void pongCharViewState::onExitState(int nextState) {
    switch (nextState) {
    case GAME_STATE_FRONTEND:
        GetContextStack()->SetPendingLeave();
        StopAllCharacterLoad(GetPlayerManager());
        CameraMachine_SetActive(g_pCameraMgr, 0);
        ResetViewBound(m_pContext, nullptr);
        ResetSelection(static_cast<MatchFlowView*>(g_charViewData_ptr));
        g_pShell->m_bClearDepth = 0;
        SendContextMessage(kMessageCharViewLeft, kMessageTargetsUi, 0, 0);
        break;
    case GAME_STATE_DIALOG:
        break;
    default:
        rage_debugLog("Exiting character viewer state to invalid state %s (%d)",
                      fsmMachine_GetStateName(m_pMachine, nextState), nextState);
        break;
    }
}
