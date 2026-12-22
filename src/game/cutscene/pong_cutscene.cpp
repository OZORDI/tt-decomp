/**
 * pong_cutscene.cpp — the actions of a cut scene while it plays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_cutscene.hpp"

#include <cstdio>
#include <cstring>

#include "../camera/pong_camera.hpp"
#include "../char_view/char_view_internal.hpp"
#include "../char_view/char_view_types.hpp"
#include "../creature/pong_creature.hpp"
#include "../match/pong_context.hpp"
#include "cutscene_internal.hpp"
#include "cutscene_manager.hpp"
#include "rage/animation/anim_math.hpp"

class pongPlayer;

extern void* g_pGameData;                   // @ 0x825EAB28  CutSceneMatchView
extern void* g_pPlayerMgr;                  // @ 0x82606430  the player manager
extern void* g_pAudioManager;               // @ 0x82606410  the sound manager
extern void* g_pCameraMgr;                  // @ 0x8260641C  pongCameraMgr
extern void* g_pCamShotMgr;                 // @ 0x8271A318  camShotMgr
extern void* g_pAmbientMgr;                 // @ 0x8260668C  AmbientManagerView
extern uint32_t g_grcDevicePtr;             // @ 0x8260637C  guest address
extern uint32_t g_phFrameIndex;             // @ 0x826065DC  the frame that is being filled
extern int32_t g_selectedCharacterIndex;    // @ 0x825C76B8  here the player who won the point, despite the name

extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00 (was pg_9C00_g)  character of a player
extern bool pongPlayer_IsServing(const pongPlayer* player);                      // @ 0x8218C690  whether the player serves
extern "C" int SinglesNetworkClient_GetPlayerID_E408(void* message, uint32_t reportError);      // @ 0x8225E408
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);        // @ 0x8225E6E0 (was pg_E6E0_msg)
extern void Vector_RotateY(float* vector, float angle);         // @ 0x8223AB70
extern void PlayMatchIntroductionCues(void* cuePlayer);         // @ 0x821B2DA8
extern void pg_8230_g(void* musicPlayer, uint32_t cue, int unk);                            // @ 0x821B8230
extern bool fxAmbientMgr_E810_2hr(void* ambientManager, const char* animName);              // @ 0x8237E810
extern "C" void util_E8E8(void* ambientManager, const char* ambientName, const char* animName,
                          int32_t isImmediate);                                             // @ 0x8237E8E8
extern void fxAmbientMgr_E958_p39(void* ambientManager, bool isShown, bool unk);            // @ 0x8237E958

int32_t g_cutSceneFocusPlayer = -1;         // @ 0x825C76B4
uint8_t g_canSkipCutScenes = 1;             // @ 0x825C2CDB  nothing that changes it has been found

namespace {

constexpr float kPi = 3.14159274f;
constexpr float kDegreesToRadians = 0.01745329238474369f;
constexpr float kLowestPosition = -1000.0f;     // an animation without a position has -1001

constexpr uint16_t kMessageCharAnimStarted = 0x2805;    // "PlyrStartAnim"
constexpr uint16_t kMessageCharVisible = 0x2806;        // "PlyrSetVisible"
constexpr uint16_t kMessageAnimationEnded = 0x1010;     // both end the animation of a character here;
constexpr uint16_t kMessageUnk580F = 0x580F;            // the second one has not been worked out

/** The part of the match settings that cut scenes read. */
struct CutSceneMatchView {
    uint8_t m_unk00[8];
    int32_t m_gameType;                 // +0x08
    uint8_t m_unk0C[0x1C];
    int32_t m_level;                    // +0x28
    uint8_t m_unk2C[0x0C];
    int32_t m_unk38[2];                 // +0x38  for each player; a scene that names who may skip it only
                                        //        insists on that when both are 1
    bool    m_isOnPosZSide[2];          // +0x40  for each player
};

struct PlayerTableView {
    uint8_t     m_unk00[0x74];
    pongPlayer* m_pPlayers[2];          // +0x74
    uint8_t     m_unk7C[8];
    int32_t     m_slots[2];             // +0x84  index into m_pPlayers for each player
};

struct SoundManagerView {
    uint8_t m_unk00[0x8C];
    void*   m_pMusicPlayer;             // +0x8C
    void*   m_pCuePlayer;               // +0x90
};

/** A bystander that belongs to a character. Those of the level are laid out differently. */
struct CharacterAmbient {
    struct VTable {
        void* m_unk00[4];
        void (*m_pPlayAnim)(CharacterAmbient* ambient, const char* animName, bool isImmediate);     // [4]
    };
    const VTable*     m_pVTable;        // +0x00
    uint8_t           m_unk04[0x10];
    const char*       m_pName;          // +0x14
    uint8_t           m_unk18[0xC0];
    CharacterAmbient* m_pNext;          // +0xD8
};

struct AmbientManagerView {
    uint8_t           m_unk00[0x20];
    CharacterAmbient* m_pCharacterAmbients[2];  // +0x20  lists, by player index
};

/**
 * CMtoCSAdapter — vtable @ 0x82036844, the camera that shows matches. Only
 * what cut scenes write; the meaning of the first two fields is not known.
 */
class CMtoCSAdapter : public camBaseCS {
public:
    uint8_t m_unkB0[0x15];
    bool    m_unkC5;                    // +0xC5  set for each new shot
    float   m_unkD0[4];                 // +0xD0  cleared for each new shot, except within a sequence
    float   m_startTime;                // +0xE0  how far into its movement the shot starts
};

const CutSceneMatchView* GetMatch() {
    return static_cast<const CutSceneMatchView*>(g_pGameData);
}

const char* GetCharacterName(int playerId) {
    return static_cast<const GameCharacter*>(plrPlayerMgr_GetCharData(g_pGameData, playerId))->m_pInfo->m_costumeNames[0];
}

// ── Animation files ──

constexpr int kAnimNameSize = 0x40;

void LoadAnimationOnce(const char* name) {
    if (FindCutSceneAnimation(name) == nullptr) {
        LoadCutSceneAnimation(name);
    }
}

// ── Camera ──

pongCameraMgr* GetCameraManager() {
    return static_cast<pongCameraMgr*>(g_pCameraMgr);
}

CMtoCSAdapter* GetMatchCamera() {
    return static_cast<CMtoCSAdapter*>(GetCameraManager()->m_pMatchCamera);
}

/** Lets camShotMgr use a gdShotSet, which it only knows by two of its methods. */
class ShotSetAdapter final : public cameraShotSet {
public:
    explicit ShotSetAdapter(gdShotSet& set) : m_set(set) {}
    int GetShotIndex() override { return m_set.GetCurrentShotIndex(); }
    const char* GetName() override { return m_set.GetCurrentShotName(); }

private:
    gdShotSet& m_set;
};

/** Cuts to a shot, given by its position in the shot set. Expanded inline in the original. */
void StartShot(int32_t position) {
    gdShotSet* const set = GetCutSceneShotSet();
    set->SetCurrent(position);

    // One flag per frame in flight, in the block at 0x8260637C.
    reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(g_grcDevicePtr))[g_phFrameIndex + 0x93] = 1;

    camShotMgr* const shots = static_cast<camShotMgr*>(g_pCamShotMgr);
    shots->m_unk1C = g_cutSceneShotSetIndex;
    ShotSetAdapter adapter(*set);
    shots->SetShot(&adapter);
}

/** Cuts to the only shot of an animation, or to the first of a sequence. */
void StartFirstShot(int32_t position, float startTime) {
    StartShot(position);
    CMtoCSAdapter* const camera = GetMatchCamera();
    camera->m_unkC5 = true;
    std::memset(camera->m_unkD0, 0, sizeof(camera->m_unkD0));
    camera->m_startTime = startTime;
}

/** Cuts to a later shot of a sequence. */
void StartNextShot(int32_t position, float startTime) {
    StartShot(position);
    CMtoCSAdapter* const camera = GetMatchCamera();
    camera->m_unkC5 = true;
    camera->m_startTime = startTime;
}

/** pongCSActionCamAnim_E6C0 @ 0x8216E6C0 | size: 0x50 — whether the camera's movement has an end. */
bool CanCameraFinish(const pongCMCamera* camera) {
    const cmCamTunable* const value = cmCamTunables_Find(camera->m_pMachine->m_pTunables, "CameraHasFinish");
    return value != nullptr && value->m_isSet;
}

/** pongCSActionCamAnim_E710 @ 0x8216E710 | size: 0x50 — whether it has reached it. */
bool IsCameraFinished(const pongCMCamera* camera) {
    const cmCamTunable* const value = cmCamTunables_Find(camera->m_pMachine->m_pTunables, "CameraIsFinished");
    return value != nullptr && value->m_isSet;
}

/** A camera without an end counts as finished at once. Expanded inline in the original. */
bool IsShotOver() {
    const pongCMCamera* const camera = GetCameraManager()->m_pCMCamera;
    return camera == nullptr || !CanCameraFinish(camera) || IsCameraFinished(camera);
}

// ── Creation of actions ──

template <typename Action>
pongCSAction* CreateAction() {
    return new Action;
}

struct ActionType {
    uint32_t m_dataTypeId;
    pongCSAction* (*m_pCreate)();
};

const ActionType kActionTypes[] = {
    {gdCutSceneData::kTypeId, CreateAction<pongCutScene>},
    {gdCSActionDoTogetherData::kTypeId, CreateAction<pongCSActionDoTogether>},
    {gdCSActionDoInOrderData::kTypeId, CreateAction<pongCSActionDoInOrder>},
    {gdCSActionLoopData::kTypeId, CreateAction<pongCSActionLoop>},
    {gdCSActionIfData::kTypeId, CreateAction<pongCSActionIf>},
    {gdCSActionElseData::kTypeId, CreateAction<pongCSActionElse>},
    {gdCSActionWaitData::kTypeId, CreateAction<pongCSActionWait>},
    {gdCSActionCamAnimData::kTypeId, CreateAction<pongCSActionCamAnim>},
    {gdCSActionCharAnimData::kTypeId, CreateAction<pongCSActionCharAnim>},
    {gdCSActionCharVisibleData::kTypeId, CreateAction<pongCSActionCharVisible>},
    {gdCSActionPlayAudioData::kTypeId, CreateAction<pongCSActionPlayAudio>},
    {gdCSActionLvlAnimData::kTypeId, CreateAction<pongCSActionLvlAnim>},
    {gdCSActionLvlAmbAnimData::kTypeId, CreateAction<pongCSActionLvlAmbAnim>},
    {gdCSActionCharAmbAnimData::kTypeId, CreateAction<pongCSActionCharAmbAnim>},
    {gdCSActionShowAllAmbientsData::kTypeId, CreateAction<pongCSActionShowAllAmbients>},
};

/** The action for an element of a script. An Else is only accepted in an If. */
pongCSAction* CreateActionFor(const xmlDataNode& data, pongCSAction::Type parentType) {
    for (const ActionType& type : kActionTypes) {
        if (data.IsType(type.m_dataTypeId)) {
            if (type.m_dataTypeId == gdCSActionElseData::kTypeId && parentType != pongCSAction::kIf) {
                return nullptr;
            }
            return type.m_pCreate();
        }
    }
    return nullptr;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCSAction
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSAction::~pongCSAction @ 0x8234ACA0 | size: 0x70 */
pongCSAction::~pongCSAction() {
    pongCSAction::DeleteChildren();
}

/** pongCSAction::Init @ 0x82348930 | size: 0x4C */
void pongCSAction::Init() {
    DeleteChildren();
    ClearData();
}

/** @ 0x8239CA28 | size: 0x8, shared with an unrelated class */
void pongCSAction::SetData(gdCSActionData* data) {
    m_pActionData = data;
}

/**
 * pongCSAction::Load @ 0x82348980 | size: 0x880
 *
 * Creates an action for each child of the script element and loads it. For an
 * Else outside of an If the original leaves an entry of the array unset, which
 * it then uses; here such an Else is ignored.
 */
void pongCSAction::Load() {
    uint32_t count = 0;
    for (const xmlDataNode* child = m_pActionData->m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdCSActionData::kTypeId)) {
            ++count;
        } else {
            rage_debugLog("unknown node type found: %s", child->GetName());
        }
    }
    if (m_childCapacity == 0) {
        m_ppChildren = count != 0 ? new pongCSAction*[count]() : nullptr;
        m_childCapacity = static_cast<uint16_t>(count);
    }

    m_childCount = 0;
    for (xmlDataNode* child = m_pActionData->m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        pongCSAction* const action = CreateActionFor(*child, GetType());
        if (action != nullptr) {
            m_ppChildren[m_childCount++] = action;
            action->Init();
            action->SetData(static_cast<gdCSActionData*>(child));
            action->Load();
        }
    }
}

/** pongCSAction::SelectAnimations @ 0x82349200 | size: 0x58 */
void pongCSAction::SelectAnimations() {
    for (int i = 0; i < m_childCount; ++i) {
        m_ppChildren[i]->SelectAnimations();
    }
}

/** pongCSAction::Reset @ 0x82349258 | size: 0x58 */
void pongCSAction::Reset() {
    for (int i = 0; i < m_childCount; ++i) {
        m_ppChildren[i]->Reset();
    }
}

/** pongCSAction::Play @ 0x82349318 | size: 0x58 */
void pongCSAction::Play() {
    for (int i = 0; i < m_childCount; ++i) {
        m_ppChildren[i]->Play();
    }
}

/** pongCSAction::Update @ 0x823492B0 | size: 0x68 */
void pongCSAction::Update(float elapsed) {
    for (int i = 0; i < m_childCount; ++i) {
        m_ppChildren[i]->Update(elapsed);
    }
}

/** pongCSAction::IsFinished @ 0x82349370 | size: 0x84. An action that is not "EndDependent" always says yes. */
bool pongCSAction::IsFinished() {
    if (m_pActionData->m_isEndDependent) {
        for (int i = 0; i < m_childCount; ++i) {
            if (!m_ppChildren[i]->IsFinished()) {
                return false;
            }
        }
    }
    return true;
}

/** pongCSAction::OnMessage @ 0x823493F8 | size: 0x60 */
void pongCSAction::OnMessage(const pongMessage* message) {
    for (int i = 0; i < m_childCount; ++i) {
        m_ppChildren[i]->OnMessage(message);
    }
}

/** pongCSAction::DeleteChildren @ 0x82349458 | size: 0xB4 */
void pongCSAction::DeleteChildren() {
    for (int i = 0; i < m_childCount; ++i) {
        delete m_ppChildren[i];
    }
    delete[] m_ppChildren;
    m_ppChildren = nullptr;
    m_childCount = 0;
    m_childCapacity = 0;
}

/** pongCSAction::ClearData @ 0x82349510 | size: 0xC */
void pongCSAction::ClearData() {
    m_pActionData = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCutScene
// ─────────────────────────────────────────────────────────────────────────────

/** pongCutScene::Reset @ 0x82349A78 | size: 0x34 */
void pongCutScene::Reset() {
    pongCSAction::Reset();
    m_isSkipped = false;
}

/** pongCutScene::IsFinished @ 0x82349530 | size: 0x28 */
bool pongCutScene::IsFinished() {
    return m_isSkipped || pongCSAction::IsFinished();
}

/** pongCutScene::OnMessage @ 0x82349558 | size: 0x110. Looks for the message that skips the scene. */
void pongCutScene::OnMessage(const pongMessage* message) {
    if (!IsScreenFading() && g_canSkipCutScenes != 0 && message->m_id == m_pData->m_skipMessageId) {
        const CutSceneMatchView* const match = GetMatch();
        const bool isPlayerChecked = match->m_unk38[0] == 1 && match->m_unk38[1] == 1 && m_pData->m_skippableBy != -1;
        if (isPlayerChecked) {
            int32_t playerId = 0;
            Message_ReadArguments(message, "i", &playerId);
            if (playerId == m_pData->m_skippableBy) {
                m_isSkipped = true;
            }
        } else {
            m_isSkipped = true;
        }
    }
    if (!m_isSkipped) {
        pongCSAction::OnMessage(message);
    }
}

/** pongCutScene::ClearData @ 0x82349668 | size: 0x14. The pointer at +0x10 stays, here and in the other actions. */
void pongCutScene::ClearData() {
    m_pActionData = nullptr;
    m_pNameData = nullptr;
    m_isSkipped = false;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCSActionDoInOrder
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionDoInOrder::Reset @ 0x82349680 | size: 0x34 */
void pongCSActionDoInOrder::Reset() {
    pongCSAction::Reset();
    m_currentChild = 0;
}

/** pongCSActionDoInOrder::Play @ 0x823496B8 | size: 0x30 */
void pongCSActionDoInOrder::Play() {
    if (m_currentChild < m_childCount) {
        m_ppChildren[m_currentChild]->Play();
    }
}

/** pongCSActionDoInOrder::Update @ 0x823496E8 | size: 0xAC */
void pongCSActionDoInOrder::Update(float elapsed) {
    if (m_currentChild < m_childCount) {
        m_ppChildren[m_currentChild]->Update(elapsed);
        if (m_ppChildren[m_currentChild]->IsFinished()) {
            ++m_currentChild;
            if (m_currentChild < m_childCount) {
                Play();
            }
        }
    }
}

/** pongCSActionDoInOrder::IsFinished @ 0x82349798 | size: 0x30 */
bool pongCSActionDoInOrder::IsFinished() {
    return !m_pActionData->m_isEndDependent || m_currentChild >= m_childCount;
}

/** pongCSActionDoInOrder::OnMessage @ 0x823497C8 | size: 0x30 */
void pongCSActionDoInOrder::OnMessage(const pongMessage* message) {
    if (m_currentChild < m_childCount) {
        m_ppChildren[m_currentChild]->OnMessage(message);
    }
}

/** pongCSActionDoInOrder::ClearData @ 0x823497F8 | size: 0x10 */
void pongCSActionDoInOrder::ClearData() {
    m_pActionData = nullptr;
    m_currentChild = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCSActionLoop
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionLoop::Reset @ 0x82349808 | size: 0x34 */
void pongCSActionLoop::Reset() {
    pongCSAction::Reset();
    m_timesPlayed = 0;
}

/** pongCSActionLoop::Play @ 0x82349840 | size: 0x28 */
void pongCSActionLoop::Play() {
    if (IsPlaying()) {
        pongCSAction::Play();
    }
}

/** pongCSActionLoop::Update @ 0x82349868 | size: 0x12C. A round is over when every child is finished. */
void pongCSActionLoop::Update(float elapsed) {
    if (!IsPlaying()) {
        return;
    }
    pongCSAction::Update(elapsed);
    for (int i = 0; i < m_childCount; ++i) {
        if (!m_ppChildren[i]->IsFinished()) {
            return;
        }
    }

    if (m_pData->m_numTimes > 0) {
        ++m_timesPlayed;
    }
    if (IsPlaying()) {
        for (int i = 0; i < m_childCount; ++i) {
            m_ppChildren[i]->Reset();
        }
        Play();
    }
}

/** pongCSActionLoop::IsFinished @ 0x82349998 | size: 0x44 */
bool pongCSActionLoop::IsFinished() {
    return !m_pActionData->m_isEndDependent || !IsPlaying();
}

/** pongCSActionLoop::ClearData @ 0x823499E0 | size: 0x10 */
void pongCSActionLoop::ClearData() {
    m_pActionData = nullptr;
    m_timesPlayed = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCSActionIf
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionIf::Load @ 0x823499F0 | size: 0x88 */
void pongCSActionIf::Load() {
    pongCSAction::Load();
    for (int i = 0; i < m_childCount; ++i) {
        const gdCSActionData* const data = m_ppChildren[i]->m_pActionData;
        if (data != nullptr && data->IsType(gdCSActionElseData::kTypeId)) {
            m_pElse = m_ppChildren[i];
        }
    }
}

/** @ 0x82349A78, the same function as pongCutScene::Reset */
void pongCSActionIf::Reset() {
    pongCSAction::Reset();
    m_isElseChosen = false;
}

/**
 * pongCSActionIf::Play @ 0x82349AB0 | size: 0x244
 *
 * Evaluates the condition and plays one of the branches. For another game type
 * than the two known ones, and while there is no level, it plays neither.
 */
void pongCSActionIf::Play() {
    switch (m_pData->m_condition) {
        case gdCSActionIfData::kUnknownCondition:
            PlayBranch(true);
            break;

        case gdCSActionIfData::kFocusPlayer:
            PlayBranch(g_cutSceneFocusPlayer == m_pData->m_playerId);
            break;

        case gdCSActionIfData::kIsServer: {
            const PlayerTableView* const players = static_cast<const PlayerTableView*>(g_pPlayerMgr);
            PlayBranch(pongPlayer_IsServing(players->m_pPlayers[players->m_slots[m_pData->m_playerId]]));
            break;
        }

        case gdCSActionIfData::kWinPoint:
            PlayBranch(g_selectedCharacterIndex == m_pData->m_playerId);
            break;

        case gdCSActionIfData::kLosePoint:
            PlayBranch(g_selectedCharacterIndex != m_pData->m_playerId);
            break;

        case gdCSActionIfData::kRandom:
            PlayBranch(NextRandom() % 100 + 1 <= m_pData->m_percent);
            break;

        case gdCSActionIfData::kGameType: {
            // The names of these values are not known.
            const int32_t gameType = GetMatch()->m_gameType;
            if (m_pData->m_gameType == gdCSActionIfData::kTournament) {
                PlayBranch(gameType == 3 || gameType == 5);
            } else if (m_pData->m_gameType == gdCSActionIfData::kExhibition) {
                PlayBranch(gameType == 1 || gameType == 2 || gameType == 4);
            }
            break;
        }

        case gdCSActionIfData::kArenaType: {
            const CutSceneLevel* const level = GetActiveLevel();
            if (level != nullptr) {
                PlayBranch((m_pData->m_arenaType == gdCSActionIfData::kNonArena && level->m_isNonArena) ||
                           (m_pData->m_arenaType == gdCSActionIfData::kArena && !level->m_isNonArena));
            }
            break;
        }

        default:
            break;
    }
}

/** pongCSAction_9F18_p46 @ 0x82349F18 | size: 0xA4 */
void pongCSActionIf::PlayBranch(bool condition) {
    m_isElseChosen = !condition;
    if (m_isElseChosen) {
        if (m_pElse != nullptr) {
            m_pElse->Play();
        }
        return;
    }
    for (int i = 0; i < m_childCount; ++i) {
        if (m_ppChildren[i] != m_pElse) {
            m_ppChildren[i]->Play();
        }
    }
}

/** pongCSActionIf::Update @ 0x82349CF8 | size: 0xB0 */
void pongCSActionIf::Update(float elapsed) {
    if (m_isElseChosen) {
        if (m_pElse != nullptr) {
            m_pElse->Update(elapsed);
        }
        return;
    }
    for (int i = 0; i < m_childCount; ++i) {
        if (m_ppChildren[i] != m_pElse) {
            m_ppChildren[i]->Update(elapsed);
        }
    }
}

/** pongCSActionIf::IsFinished @ 0x82349DA8 | size: 0xC8 */
bool pongCSActionIf::IsFinished() {
    if (!m_pActionData->m_isEndDependent) {
        return true;
    }
    if (m_isElseChosen) {
        return m_pElse == nullptr || m_pElse->IsFinished();
    }
    for (int i = 0; i < m_childCount; ++i) {
        if (m_ppChildren[i] != m_pElse && !m_ppChildren[i]->IsFinished()) {
            return false;
        }
    }
    return true;
}

/** pongCSActionIf::OnMessage @ 0x82349E70 | size: 0xA4 */
void pongCSActionIf::OnMessage(const pongMessage* message) {
    if (m_isElseChosen) {
        if (m_pElse != nullptr) {
            m_pElse->OnMessage(message);
        }
        return;
    }
    for (int i = 0; i < m_childCount; ++i) {
        if (m_ppChildren[i] != m_pElse) {
            m_ppChildren[i]->OnMessage(message);
        }
    }
}

/** @ 0x82349668, the same function as pongCutScene::ClearData */
void pongCSActionIf::ClearData() {
    m_pActionData = nullptr;
    m_pElse = nullptr;
    m_isElseChosen = false;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCSActionWait
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionWait::Reset @ 0x82349FC0 | size: 0x10 */
void pongCSActionWait::Reset() {
    m_elapsed = 0.0f;
}

/** @ 0x82349FC0, the same function as Reset */
void pongCSActionWait::Play() {
    m_elapsed = 0.0f;
}

/** pongCSActionWait::Update @ 0x82349FD0 | size: 0x10 */
void pongCSActionWait::Update(float elapsed) {
    m_elapsed += elapsed;
}

/** pongCSActionWait::IsFinished @ 0x82349FE0 | size: 0x40 */
bool pongCSActionWait::IsFinished() {
    return !m_pActionData->m_isEndDependent || m_elapsed >= m_pData->m_time;
}

/** pongCSActionWait::ClearData @ 0x8234A020 | size: 0x18 */
void pongCSActionWait::ClearData() {
    m_elapsed = 0.0f;
    m_pActionData = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCSActionCamAnim
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionCamAnim::Load @ 0x8234A038 | size: 0xD0. Loads the version for each level and the default one. */
void pongCSActionCamAnim::Load() {
    char name[kAnimNameSize];
    for (int i = 0; i < GetLevels()->m_levelCount; ++i) {
        const CutSceneLevel* const level = GetLevel(i);
        if (level != nullptr) {
            snprintf(name, sizeof(name), "lvl_%s_%s", level->m_pName, m_pData->m_fileName);
            LoadAnimationOnce(name);
        }
    }
    snprintf(name, sizeof(name), "%s_%s", "lvl_default", m_pData->m_fileName);
    LoadAnimationOnce(name);
}

/** pongCSActionCamAnim::SelectAnimations @ 0x8234A108 | size: 0xB4 */
void pongCSActionCamAnim::SelectAnimations() {
    char name[kAnimNameSize];
    snprintf(name, sizeof(name), "lvl_%s_%s", GetLevel(GetMatch()->m_level)->m_pName, m_pData->m_fileName);
    const XmlTree* animation = FindCutSceneAnimation(name);
    if (animation == nullptr) {
        snprintf(name, sizeof(name), "%s_%s", "lvl_default", m_pData->m_fileName);
        animation = FindCutSceneAnimation(name);
    }
    if (animation != nullptr) {
        m_pShots = static_cast<gdCSCamAnimNames*>(animation->m_pRoot);
    }
}

/** pongCSActionCamAnim::Reset @ 0x8234A1C0 | size: 0x10 */
void pongCSActionCamAnim::Reset() {
    m_pSequence = nullptr;
    m_sequenceShot = 0;
}

/** pongCSActionCamAnim::Play @ 0x8234A1D0 | size: 0x128. Crashes if no shot qualifies, as in the original. */
void pongCSActionCamAnim::Play() {
    gdCSCamAnimShotName* shot = m_pShots->FindRandShot(m_pData->m_isNoRepeat);
    if (shot->IsType(gdCSCamAnimShotNameSeq::kTypeId)) {
        m_pSequence = static_cast<gdCSCamAnimShotNameSeq*>(shot);
        if (m_pSequence->m_shots.m_count == 0) {
            rage_debugLog("pongCSActionCamAnim::Play() - empty camera shot sequence");
            return;
        }
        shot = m_pSequence->m_shots[0];
    }
    StartFirstShot(shot->m_shot, shot->m_timeOffset);
}

/** pongCSActionCamAnim::Update @ 0x8234A2F8 | size: 0x128 */
void pongCSActionCamAnim::Update(float) {
    if (m_pSequence == nullptr || !IsShotOver()) {
        return;
    }
    ++m_sequenceShot;
    if (m_sequenceShot < m_pSequence->m_shots.m_count) {
        const gdCSCamAnimShotName* const shot = m_pSequence->m_shots[m_sequenceShot];
        StartNextShot(shot->m_shot, shot->m_timeOffset);
    }
}

/** pongCSActionCamAnim::IsFinished @ 0x8234A420 | size: 0x98 */
bool pongCSActionCamAnim::IsFinished() {
    if (!m_pActionData->m_isEndDependent) {
        return true;
    }
    const pongCMCamera* const camera = GetCameraManager()->m_pCMCamera;
    if (camera == nullptr || !CanCameraFinish(camera)) {
        return true;    // even in the middle of a sequence
    }
    return IsCameraFinished(camera) &&
           (m_pSequence == nullptr || m_sequenceShot >= m_pSequence->m_shots.m_count);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCSActionCharAnim
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionCharAnim::Load @ 0x8234A4B8 | size: 0xD4. Loads the version for each character and the default one. */
void pongCSActionCharAnim::Load() {
    char name[kAnimNameSize];
    const GameCharacters* const characters = GetGameCharacters();
    for (int i = 0; i < characters->m_characterCount; ++i) {
        const GameCharacter* const character = characters->m_ppCharacters[i];
        if (character != nullptr) {
            snprintf(name, sizeof(name), "%s_%s", character->m_pInfo->m_costumeNames[0], m_pData->m_fileName);
            LoadAnimationOnce(name);
        }
    }
    snprintf(name, sizeof(name), "%s_%s", "char_default", m_pData->m_fileName);
    LoadAnimationOnce(name);
}

/** pongCSActionCharAnim::SelectAnimations @ 0x8234A590 | size: 0xB8 */
void pongCSActionCharAnim::SelectAnimations() {
    char name[kAnimNameSize];
    snprintf(name, sizeof(name), "%s_%s", GetCharacterName(m_pData->m_playerId), m_pData->m_fileName);
    const XmlTree* animation = FindCutSceneAnimation(name);
    if (animation == nullptr) {
        snprintf(name, sizeof(name), "%s_%s", "char_default", m_pData->m_fileName);
        animation = FindCutSceneAnimation(name);
    }
    if (animation != nullptr) {
        m_pAnims = static_cast<gdCSCharAnimNames*>(animation->m_pRoot);
    }
}

/** pongCSActionCharAnim::Reset @ 0x8234A648 | size: 0x14 */
void pongCSActionCharAnim::Reset() {
    m_isAnimationDone = false;
    m_pSequence = nullptr;
    m_sequenceShot = 0;
}

/**
 * pongCSActionCharAnim::Play @ 0x8234A660 | size: 0x340
 *
 * Picks an animation and a shot for it, and asks the creature for the
 * animation. Positions and shots are given for one side of the table; for a
 * player on the other side the position is turned around the centre.
 */
void pongCSActionCharAnim::Play() {
    m_sequenceShot = 0;
    m_pSequence = nullptr;
    gdCSCharAnimData* const anim = m_pAnims->FindRandAnimData(m_pData->m_playerId, m_pData->m_isNoRepeatAnim);
    if (anim == nullptr) {
        m_isAnimationDone = true;
        return;
    }

    const int32_t playerId = m_pData->m_playerId;
    const bool isOnPosZSide = GetMatch()->m_isOnPosZSide[playerId];
    if (m_pData->m_isCameraUsed) {
        gdCSCharCamShotName* shot = anim->FindRandShot(m_pData->m_isNoRepeatCam);
        if (shot->IsType(gdCSCharCamShotNameSeq::kTypeId)) {
            m_pSequence = static_cast<gdCSCharCamShotNameSeq*>(shot);
            if (m_pSequence->m_shots.m_count == 0) {
                m_isAnimationDone = true;
                return;
            }
            shot = m_pSequence->m_shots[0];
        }
        StartFirstShot(isOnPosZSide ? shot->m_shotPosZ : shot->m_shotNegZ, anim->m_timeOffset);
        g_pCutScenePlayer->m_animatedPlayer = playerId;
    }

    CreatureAnimationRequest& request = g_creatureAnimationRequests[playerId];
    std::memset(request.m_matrix, 0, sizeof(request.m_matrix));
    request.m_matrix[0][0] = request.m_matrix[1][1] = request.m_matrix[2][2] = 1.0f;

    float position[4];
    std::memcpy(position, anim->m_position, sizeof(position));
    if (position[0] > kLowestPosition || position[1] > kLowestPosition || position[2] > kLowestPosition) {
        float angles[4];
        for (int i = 0; i < 4; ++i) {
            angles[i] = anim->m_orientation[i] * kDegreesToRadians;
        }
        if (!isOnPosZSide) {
            Vector_RotateY(position, kPi);
            angles[1] += kPi;
        }
        Matrix_FromEulersXYZ(request.m_matrix, angles);
        std::memcpy(request.m_matrix[3], position, sizeof(position));
    }
    request.m_unk44 = anim->m_timeOffset;
    request.m_clip = anim->m_fileName;

    int32_t argument = 1;
    PostGameMessage(kMessageCharAnimStarted, (1 << playerId) | kMessageTargetsUi, 1, &argument);
}

/** pongCSActionCharAnim::Update @ 0x8234A9A0 | size: 0x154 */
void pongCSActionCharAnim::Update(float) {
    if (m_pSequence == nullptr || !IsShotOver()) {
        return;
    }
    ++m_sequenceShot;
    if (m_sequenceShot < m_pSequence->m_shots.m_count) {
        const gdCSCharCamShotName* const shot = m_pSequence->m_shots[m_sequenceShot];
        const bool isOnPosZSide = GetMatch()->m_isOnPosZSide[m_pData->m_playerId];
        StartNextShot(isOnPosZSide ? shot->m_shotPosZ : shot->m_shotNegZ, 0.0f);
    }
}

/** pongCSActionCharAnim::IsFinished @ 0x8234AAF8 | size: 0x2C */
bool pongCSActionCharAnim::IsFinished() {
    return !m_pActionData->m_isEndDependent || m_isAnimationDone;
}

/** pongCSActionCharAnim::OnMessage @ 0x8234AB28 | size: 0x88 */
void pongCSActionCharAnim::OnMessage(const pongMessage* message) {
    if (message->m_id == kMessageAnimationEnded || message->m_id == kMessageUnk580F) {
        if (SinglesNetworkClient_GetPlayerID_E408(const_cast<pongMessage*>(message), 1) == m_pData->m_playerId) {
            m_isAnimationDone = true;
        }
    }
}

/** pongCSActionCharAnim::ClearData @ 0x8234ABB0 | size: 0x14 */
void pongCSActionCharAnim::ClearData() {
    m_pActionData = nullptr;
    m_isAnimationDone = false;
    m_pAnims = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Actions that are over at once
// ─────────────────────────────────────────────────────────────────────────────

/** pongCSActionCharVisible::Play @ 0x8234ABC8 | size: 0x60 */
void pongCSActionCharVisible::Play() {
    int32_t isVisible = m_pData->m_isVisible ? 1 : 0;
    PostGameMessage(kMessageCharVisible, (1 << m_pData->m_playerId) | kMessageTargetsUi, 1, &isVisible);
}

/** pongCSActionPlayAudio::Play @ 0x8234AC28 | size: 0x60 */
void pongCSActionPlayAudio::Play() {
    const SoundManagerView* const sounds = static_cast<const SoundManagerView*>(g_pAudioManager);
    switch (m_pData->m_audioEventType) {
        case gdCSActionPlayAudioData::kMusic:
            if (sounds->m_pMusicPlayer != nullptr) {
                pg_8230_g(sounds->m_pMusicPlayer, m_pData->m_musicCue, -1);
            }
            break;
        case gdCSActionPlayAudioData::kIntroAnnouncement:
            if (sounds->m_pCuePlayer != nullptr) {
                PlayMatchIntroductionCues(sounds->m_pCuePlayer);
            }
            break;
        default:
            rage_debugLog("[pongCSActionPlayAudio::Play] Invalid audio event type (%s)!",
                          m_pData->m_audioEventTypeName);
            break;
    }
}

/** pongCSActionLvlAnim::Play @ 0x8234AC88 | size: 0x14 */
void pongCSActionLvlAnim::Play() {
    fxAmbientMgr_E810_2hr(g_pAmbientMgr, m_pData->m_animName);
}

/** pongCSActionLvlAmbAnim::Play @ 0x8234AD10 | size: 0x84. The bystander is called "<AmbName>_<level>". */
void pongCSActionLvlAmbAnim::Play() {
    const CutSceneLevel* const level = GetLevel(GetMatch()->m_level);
    if (level != nullptr) {
        char name[0x40];
        snprintf(name, sizeof(name), "%s_%s", m_pData->m_ambName, level->m_pName);
        util_E8E8(g_pAmbientMgr, name, m_pData->m_animName, m_pData->m_isImmediate);
    }
}

/**
 * pongCSActionCharAmbAnim::Play @ 0x8234AD98 | size: 0xEC
 *
 * The bystander is called "<AmbName>_<character>"; the character's name
 * without its first five letters, which are "char_".
 */
void pongCSActionCharAmbAnim::Play() {
    char name[0x40];
    snprintf(name, sizeof(name), "%s_%s", m_pData->m_ambName, GetCharacterName(m_pData->m_playerId) + 5);
    CharacterAmbient* ambient =
        static_cast<const AmbientManagerView*>(g_pAmbientMgr)->m_pCharacterAmbients[m_pData->m_playerId];
    for (; ambient != nullptr; ambient = ambient->m_pNext) {
        if (std::strcmp(name, ambient->m_pName) == 0) {
            ambient->m_pVTable->m_pPlayAnim(ambient, m_pData->m_animName, m_pData->m_isImmediate);
            return;
        }
    }
}

/** pongCSActionShowAllAmbients::Play @ 0x8234AE88 | size: 0x18 */
void pongCSActionShowAllAmbients::Play() {
    fxAmbientMgr_E958_p39(g_pAmbientMgr, m_pData->m_isShown, false);
}
