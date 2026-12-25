/**
 * swing_practice.cpp — gmLogicSwingPractice, the rules of the training mode
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "swing_practice.hpp"

#include <algorithm>
#include <cstring>

#include "game/ball/pong_ball.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/drill/pong_drill.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/pong_controls.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/screen_transition.hpp"
#include "match_score.hpp"
#include "match_timing.hpp"
#include "pong_message_ids.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/time_manager.hpp"
#include "platform/host_address.h"
#include "game/match/event_targets.hpp"

extern pongBallInstance** g_gameBallStatePtr;   // @ 0x8271A2F4  points to a pointer to the ball
extern void* g_pMatchData;                      // @ 0x825EAB2C  MatchScore
extern gmBallNode* g_activeBallNodePtr;         // @ 0x82606570
extern float g_swingPracticeFadeTime;           // @ 0x825C9A28
extern uint8_t g_isPracticeTargetHit;                    // @ 0x8260637A  the target was hit and moves before the next ball

void PostGameMessagef(int messageId, int targets, const char* format, ...);     // @ 0x8225E480
/** Forgets the path of the ball. `caller` is only for the message. */
void gdBallPredictManager_ResetPrediction(void* gameState, int unused, const char* caller);  // @ 0x821D3860 (was game_3860)
extern "C" float WrapValueInRange(float value, float minimum, float maximum);   // @ 0x821129D0

namespace {

constexpr float kPi = 3.14159274f;

void RearmTarget(gmPracticeTarget* pTarget) {
    pTarget->m_wasHit = false;
    pTarget->m_isOnTable = true;
}

template <typename T>
T* FromGuest(uint32_t address) {
    return static_cast<T*>(HostPointer(address));
}
const pongBallInstance* GetBall() {
    return *g_gameBallStatePtr;
}

/** The ball is out of play: what each of the states after the shot looks for. */
bool IsBallLost(uint16_t message) {
    return message == msgBall::kBecomesPhysical || message == msgBall::kCollideUnknown ||
           message == msgBall::kCollidePlayerHard || message == msgBall::kCollidePlayerSoft;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// States
// ─────────────────────────────────────────────────────────────────────────────

class gmLogicSwingPractice::stateBase : public gmLogic::stateBase {
public:
    explicit stateBase(gmLogicSwingPractice* pLogic) : m_pLogic(pLogic) {}

    virtual void OnReservedEvent() {}   // [17] no caller found, purpose unknown

protected:
    gmLogicSwingPractice* m_pLogic;     // +0x08
};

/** Vtable @ 0x8203045C */
class gmLogicSwingPractice::statePreInit final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                                      // [11] @ 0x82103628
    const char* GetName() const override { return "PreInit"; }                          // [13] @ 0x82101F10
    bool CanTransitionTo(int nextState) const override { return nextState == kInit; }   // [15] @ 0x82103688
};

/** Vtable @ 0x820304AC */
class gmLogicSwingPractice::stateInit final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;              // [11] @ 0x821036A0
    const char* GetName() const override { return "Init"; }     // [13] @ 0x823D1958
    bool CanTransitionTo(int nextState) const override {        // [15] @ 0x821071F0
        return nextState == kMainMenu || nextState == kAim;
    }
    void OnMessage(const pongMessage* message) override;        // [16] @ 0x821037A8
};

/** Vtable @ 0x820304FC */
class gmLogicSwingPractice::stateMainMenu final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;                                      // [11] @ 0x821037D8
    void onExitState(int nextState) override;                                           // [12] @ 0x82103800
    const char* GetName() const override { return "MainMenu"; }                         // [13] @ 0x82101F20
    bool CanTransitionTo(int nextState) const override { return nextState == kAim; }    // [15] @ 0x82103808
    void OnMessage(const pongMessage* message) override;                                // [16] @ 0x82103820
};

/** Vtable @ 0x8203054C */
class gmLogicSwingPractice::stateAim final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                   // [10] @ 0x821039D8
    void onEnterState(int previousState) override;              // [11] @ 0x82103878
    const char* GetName() const override { return "Aim"; }      // [13] @ 0x82101F30
    bool CanTransitionTo(int nextState) const override {        // [15] @ 0x82103CA0
        return nextState == kShoot || nextState == kPostPoint;
    }

private:
    float m_time = 0.0f;                // +0x0C
    bool  m_isAimed = false;            // +0x10  the robot has been given the shot
};

/** Vtable @ 0x8203059C */
class gmLogicSwingPractice::stateShoot final : public stateBase {
public:
    using stateBase::stateBase;
    void onEnterState(int previousState) override;              // [11] @ 0x82103CC0
    const char* GetName() const override { return "Shoot"; }    // [13] @ 0x82101F40
    bool CanTransitionTo(int nextState) const override {        // [15] @ 0x82103D40
        return nextState == kAwaitReturnHit || nextState == kPostPoint;
    }
    void OnMessage(const pongMessage* message) override;        // [16] @ 0x82103D60

private:
    bool m_hasBounced = false;          // +0x0C  on the robot's side
};

/** Vtable @ 0x820305EC */
class gmLogicSwingPractice::stateAwaitReturnHit final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "AwaitReturnHit"; }   // [13] @ 0x82101F50
    bool CanTransitionTo(int nextState) const override {        // [15] @ 0x82103EA0
        return nextState == kReturnHit || nextState == kPostPoint;
    }
    void OnMessage(const pongMessage* message) override;        // [16] @ 0x82103EC0
};

/** Vtable @ 0x8203063C */
class gmLogicSwingPractice::stateReturnHit final : public stateBase {
public:
    using stateBase::stateBase;
    const char* GetName() const override { return "ReturnHit"; }    // [13] @ 0x82101F60
    bool CanTransitionTo(int nextState) const override { return nextState == kPostPoint; }  // [15] @ 0x82103FC0
    void OnMessage(const pongMessage* message) override;        // [16] @ 0x82103FD8
};

/** Vtable @ 0x8203068C */
class gmLogicSwingPractice::statePostPoint final : public stateBase {
public:
    using stateBase::stateBase;
    void onUpdate() override;                                   // [10] @ 0x821042B0
    void onEnterState(int previousState) override;              // [11] @ 0x821041E8
    const char* GetName() const override { return "PostPoint"; }    // [13] @ 0x82101F70
    bool CanTransitionTo(int nextState) const override {        // [15] @ 0x821044F0
        return nextState == kInit || nextState == kAim;
    }

private:
    float m_time = 0.0f;                // +0x0C
};

/** gmLogicSwingPractice::statePreInit::onEnterState @ 0x82103628 | size: 0x5C */
void gmLogicSwingPractice::statePreInit::onEnterState(int /*previousState*/) {
    m_pLogic->SetNextState(kInit);
    RearmTarget(m_pLogic->m_pTarget);
    m_pLogic->m_pTarget->SetRandomPosition(1);
}

/** gmLogicSwingPractice::stateInit::onEnterState @ 0x821036A0 | size: 0x104 */
void gmLogicSwingPractice::stateInit::onEnterState(int /*previousState*/) {
    PostGameMessage(msgGame::kEnterSwPInit, kEventSendNow, 0, nullptr);
    m_pLogic->SelectCameras(0);
    m_pLogic->m_showsTarget = false;
    m_pLogic->m_pRobot->Reset();
    RearmTarget(m_pLogic->m_pTarget);
    // Row 3 is the position.
    std::memcpy(m_pLogic->m_playerPosition,
                reinterpret_cast<const float(*)[4]>(g_pGameData->m_pPlayerMatrices[0])[3],
                sizeof(m_pLogic->m_playerPosition));
    PostGameMessage(msgPlyr::kDeactivateReticle, kEventSendNow | 1, 0, nullptr);

    if (m_pLogic->m_keepsDrill) {
        m_pLogic->m_keepsDrill = false;
        m_pLogic->BeginDrill();
        m_pLogic->SetNextState(kAim);
    } else {
        PostGameMessagef(msgGame::kGoToTrainingUIState, kEventSendNow, "f", g_swingPracticeFadeTime);
    }
}

/** gmLogicSwingPractice::stateInit::OnMessage @ 0x821037A8 | size: 0x30 */
void gmLogicSwingPractice::stateInit::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kEnterTrainingUIState) {
        m_pLogic->SetNextState(kMainMenu);
    }
}

/** gmLogicSwingPractice::stateMainMenu::onEnterState @ 0x821037D8 | size: 0x28 */
void gmLogicSwingPractice::stateMainMenu::onEnterState(int /*previousState*/) {
    if (m_pLogic->m_pRobot != nullptr) {
        m_pLogic->m_pRobot->m_motorSound.Stop();
    }
}

/** gmLogicSwingPractice::stateMainMenu::onExitState @ 0x82103800 | size: 0x8 */
void gmLogicSwingPractice::stateMainMenu::onExitState(int /*nextState*/) {
    m_pLogic->BeginDrill();
}

/** gmLogicSwingPractice::stateMainMenu::OnMessage @ 0x82103820 | size: 0x58 */
void gmLogicSwingPractice::stateMainMenu::OnMessage(const pongMessage* message) {
    if (message->m_id == msgGame::kExitTrainingUIState) {
        m_pLogic->SetNextState(kAim);
        g_swingPracticeFadeTime = 0.5f;
    }
}

/** gmLogicSwingPractice::stateAim::onEnterState @ 0x82103878 | size: 0x15C */
void gmLogicSwingPractice::stateAim::onEnterState(int /*previousState*/) {
    m_time = 0.0f;
    m_isAimed = false;

    gdBallPredictManager_ResetPrediction(g_pBallPredictManager, 1, "gmLogicSwingPractice::stateAim::onEnterState");
    PostGameMessage(msgGame::kEnterSwPAim, kEventSendNow, 0, nullptr);
    if (g_isPracticeTargetHit) {
        RearmTarget(m_pLogic->m_pTarget);
        m_pLogic->m_pTarget->SetRandomPosition(1);
        g_isPracticeTargetHit = 0;
    }
    if (m_pLogic->m_isPlayerMoved) {
        const float* const pPosition = m_pLogic->m_playerPosition;
        PostGameMessagef(msgPlyr::kTeleport, 1, "fff", pPosition[0], pPosition[1], pPosition[2]);
    }
    PostGameMessagef(msgBall::kFade, kEventToEveryone, "ff", 1.0f, 0.0f);

    if (pongTrainingDrill* const pDrill = m_pLogic->GetDrill()) {
        pDrill->IncreaseNumTries(1);
    }
}

/** gmLogicSwingPractice::stateAim::onUpdate @ 0x821039D8 | size: 0x2C8 */
void gmLogicSwingPractice::stateAim::onUpdate() {
    gmBallRobot* const pRobot = m_pLogic->m_pRobot;
    pongTrainingDrill* const pDrill = m_pLogic->GetDrill();

    if (pDrill != nullptr && !pDrill->HasRobotShots()) {
        // A drill without balls
        if (pDrill->IsTryOver()) {
            m_pMachine->SetNextState(kPostPoint);
        }
        return;
    }

    uint8_t isPassed;
    if (m_pLogic->m_drill == DRILL_CHARGING && m_pLogic->IsDrillFinished(&isPassed)) {
        m_pMachine->SetNextState(kPostPoint);
        return;
    }

    m_time += g_timeManager.m_frameTime;
    if (!(m_time > m_pLogic->GetAimDelay())) {
        return;
    }
    if (!m_isAimed) {
        if (pDrill != nullptr) {
            pDrill->SetUpBallHitData(&m_pLogic->m_pRobot->m_shot);
            m_pLogic->m_pRobot->AimAtTarget();
            m_pLogic->m_pRobot->ApplyShot();
        }
        m_isAimed = true;
    }
    if (pRobot->HasTurned()) {
        pRobot->Launch();
        if (pDrill != nullptr) {
            pDrill->StartShortTimer();
        }
        m_pMachine->SetNextState(kShoot);
    }
}

/** gmLogicSwingPractice::stateShoot::onEnterState @ 0x82103CC0 | size: 0x7C */
void gmLogicSwingPractice::stateShoot::onEnterState(int /*previousState*/) {
    m_hasBounced = false;
    PostGameMessage(msgGame::kEnterSwPShoot, kEventSendNow, 0, nullptr);

    ControllerRecord& controller = g_pInputDataMgr->m_records[g_pInputDataMgr->m_activeIndex];
    if (controller.m_pReservedRecord != nullptr) {
        const float time = GetMatchTiming()->m_time;
        controller.m_pReservedRecord->m_time = time < 0.0f ? 0.0f : time;
    }
}

/** gmLogicSwingPractice::stateShoot::OnMessage @ 0x82103D60 | size: 0x13C */
void gmLogicSwingPractice::stateShoot::OnMessage(const pongMessage* message) {
    constexpr uint16_t kIsServe = 0x1000;       // the ball bounces on the robot's side first

    switch (message->m_id) {
    case msgBall::kBounceTableA:
        m_pMachine->SetNextState(kAwaitReturnHit);
        break;
    case msgBall::kBounceTableB:
        if ((m_pLogic->m_pRobot->m_shot.m_flags & kIsServe) == 0 || m_hasBounced) {
            m_pMachine->SetNextState(kPostPoint);
        } else {
            m_hasBounced = true;
        }
        break;
    default:
        if (IsBallLost(message->m_id) || message->m_id == msgBall::kPastPlayer) {
            m_pMachine->SetNextState(kPostPoint);
        }
        break;
    }
}

/** gmLogicSwingPractice::stateAwaitReturnHit::OnMessage @ 0x82103EC0 | size: 0x100 */
void gmLogicSwingPractice::stateAwaitReturnHit::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    if (IsBallLost(id) || id == msgBall::kBounceTableA || id == msgBall::kBounceTableB ||
        id == msgBall::kPastPlayer) {
        m_pMachine->SetNextState(kPostPoint);
    } else if (id == msgBall::kBouncePaddleA) {
        m_pMachine->SetNextState(kReturnHit);
    }
}

/** gmLogicSwingPractice::stateReturnHit::OnMessage @ 0x82103FD8 | size: 0x210 */
void gmLogicSwingPractice::stateReturnHit::OnMessage(const pongMessage* message) {
    const uint16_t id = message->m_id;
    if (!IsBallLost(id) && id != msgBall::kBounceTableA && id != msgBall::kBounceTableB &&
        id != msgBall::kBelowTable && id != msgBall::kBeyondTableEnd) {
        return;
    }

    if (m_pLogic->m_showsTarget) {
        pongTrainingDrill* const pDrill = m_pLogic->GetDrill();
        gmPracticeTarget* const pTarget = m_pLogic->m_pTarget;
        if ((pDrill == nullptr || pDrill->IsTryCounting()) &&
            pTarget->Contains(pTarget->m_radius, &GetBall()->Position().x)) {
            auto* const pScore = static_cast<MatchScore*>(g_pMatchData);
            pScore->SetFirstPlayerPoints(pScore->m_points[0] + 1);
            g_isPracticeTargetHit = 1;
            PostGameMessage(msgBall::kHitTarget, kEventSendNow, 0, nullptr);
        }
    }
    // After a good return the ball may hit the target with a later bounce.
    if (id != msgBall::kBounceTableB) {
        m_pMachine->SetNextState(kPostPoint);
    }
}

/** gmLogicSwingPractice::statePostPoint::onEnterState @ 0x821041E8 | size: 0xC4 */
void gmLogicSwingPractice::statePostPoint::onEnterState(int /*previousState*/) {
    PostGameMessage(msgGame::kEnterSwPPostPoint, kEventSendNow, 0, nullptr);
    m_time = 0.0f;
    PostGameMessagef(msgBall::kFade, kEventSendNow, "ff", 0.0f, m_pLogic->GetPostPointDelay());
}

/** gmLogicSwingPractice::statePostPoint::onUpdate @ 0x821042B0 | size: 0x23C */
void gmLogicSwingPractice::statePostPoint::onUpdate() {
    m_time += g_timeManager.m_frameTime;
    if (!(m_time > m_pLogic->GetPostPointDelay())) {
        return;
    }

    bool isFading = false;
    uint8_t isPassed = false;
    if (m_pLogic->IsDrillFinished(&isPassed)) {
        isFading = true;
        m_pMachine->SetNextState(kInit);
        if (pongTrainingDrill* const pDrill = m_pLogic->GetDrill()) {
            pDrill->End(&m_pLogic->m_pRobot->m_shot);
            m_pLogic->m_pRobot->m_motorSound.Stop();
        }
    } else {
        isFading = m_pLogic->m_drill == DRILL_SERVE_METER || m_pLogic->m_drill == DRILL_SERVE_AIM;
        m_pMachine->SetNextState(kAim);
    }

    if (isFading && !g_pGameData->m_bShowTrainingMenu && !g_pScreenTransitions->IsRunning()) {
        g_pScreenTransitions->Start(pongScrnTransitionMgr::TRANSITION_FREEZE_AND_CROSS_FADE, true);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// gmLogicSwingPractice
// ─────────────────────────────────────────────────────────────────────────────

/** gmLogicSwingPractice::~gmLogicSwingPractice @ 0x82101FD0 | size: 0x104 */
gmLogicSwingPractice::~gmLogicSwingPractice() {
    for (pongTrainingDrill* const pDrill : m_pDrills) {
        delete pDrill;
    }
    delete m_pRobot;
    delete m_pTarget;
}

/** gmLogicSwingPractice::CreateStates @ 0x821020D8 | size: 0x980 */
void gmLogicSwingPractice::CreateStates(void* /*argument*/) {
    m_stateCount = kStateCount;
    m_pStates = new fsmState*[kStateCount];
    m_pStates[kPreInit] = new statePreInit(this);
    m_pStates[kInit] = new stateInit(this);
    m_pStates[kMainMenu] = new stateMainMenu(this);
    m_pStates[kAim] = new stateAim(this);
    m_pStates[kShoot] = new stateShoot(this);
    m_pStates[kAwaitReturnHit] = new stateAwaitReturnHit(this);
    m_pStates[kReturnHit] = new stateReturnHit(this);
    m_pStates[kPostPoint] = new statePostPoint(this);

    m_pDrills[DRILL_MOVEMENT] = new pongDrillMovement;
    m_pDrills[DRILL_SERVE_METER] = new pongDrillServeMeter;
    m_pDrills[DRILL_SERVE_AIM] = new pongDrillServing;
    m_pDrills[DRILL_RETURN] = new pongDrillReturn;
    m_pDrills[DRILL_PLACEMENT] = new pongDrillPlacement;
    m_pDrills[DRILL_SOFT_SHOT] = new pongDrillSoftShot;
    m_pDrills[DRILL_CHARGING] = new pongDrillCharging;
    m_pDrills[DRILL_SPIN] = new pongDrillSpin;
    m_pDrills[DRILL_FOCUS_SHOT] = new pongDrillFocusShot;
    m_pDrills[DRILL_COUNTER_SPIN] = new pongDrillCounterSpin;
    m_pDrills[DRILL_SMASH] = new pongDrillSmash;

    m_pRobot = new gmBallRobot;
    m_pTarget = new gmPracticeTarget;
    m_pTarget->Load();
    g_pBallRobot = m_pRobot;
    g_pTableTargets = m_pTarget;

    LoadDrills();
    for (pongTrainingDrill* const pDrill : m_pDrills) {
        if (pDrill != nullptr) {
            pDrill->CallInit();
        }
    }

    m_aimDelay = 1.0f;
    m_postPointDelay = 1.0f;
    m_reservedBeforeFlags = 0.2f;
    m_reservedAfterPosition = 0.1f;
    m_drill = -1;
    m_keepsDrill = false;
    m_showsTarget = false;
    m_isPlayerMoved = false;
    m_reservedFlagSet = true;
    m_reservedFlagClear = false;
    m_reservedBeforeRobot = 0.0f;
    m_reservedAfterFlags = 0.0f;

    float lower[4];
    float upper[4];
    g_pGameData->GetPlayerArea(0, lower, upper);
    m_playerPosition[1] = 0.0f;
    m_playerPosition[0] = (upper[0] + lower[0]) * 0.5f;
    m_playerPosition[2] = (upper[2] + lower[2]) * 0.5f;
}

/** gmLogicSwingPractice::LoadDrills @ 0x82102F58 | size: 0x6CC */
void gmLogicSwingPractice::LoadDrills() {
    rage_DebugLog("Loading training mode tuning...");
    fiAssetManager_PushFolder(&g_assetManager, "$/tune/training");

    m_tuning.AddNodeType<gdTrainingDrills>("gdTrainingDrills");                 // created at 0x821DE258
    m_tuning.AddNodeType<gdDrillMovementData>("gdDrillMovementData");           // 0x821DE900
    m_tuning.AddNodeType<gdDrillServeMeterData>("gdDrillServeMeterData");       // 0x821DEC68
    m_tuning.AddNodeType<gdDrillServingData>("gdDrillServingData");             // 0x821DEDA0
    m_tuning.AddNodeType<gdDrillReturnData>("gdDrillReturnData");               // 0x821DEED8
    m_tuning.AddNodeType<gdDrillPlacementData>("gdDrillPlacementData");         // 0x821DEFB0
    m_tuning.AddNodeType<gdDrillSoftShotData>("gdDrillSoftShotData");           // 0x821DF088
    m_tuning.AddNodeType<gdDrillChargingData>("gdDrillChargingData");           // 0x821DF398
    m_tuning.AddNodeType<gdDrillSpinData>("gdDrillSpinData");                   // 0x821DF678
    m_tuning.AddNodeType<gdDrillFocusShotData>("gdDrillFocusShotData");         // 0x821DF810
    m_tuning.AddNodeType<gdDrillCounterSpinData>("gdDrillCounterSpinData");     // 0x821DFA20
    m_tuning.AddNodeType<gdDrillSmashData>("gdDrillSmashData");                 // 0x821DFD20

    if (!m_tuning.Load("training_drills", 0, 1)) {
        --g_assetManager.m_folderDepth;
        return;
    }

    static constexpr uint32_t kTypes[kDrillCount] = {
        TYPE_DRILL_MOVEMENT_DATA,  TYPE_DRILL_SERVE_METER_DATA, TYPE_DRILL_SERVING_DATA,
        TYPE_DRILL_RETURN_DATA,    TYPE_DRILL_PLACEMENT_DATA,   TYPE_DRILL_SOFT_SHOT_DATA,
        TYPE_DRILL_CHARGING_DATA,  TYPE_DRILL_SPIN_DATA,        TYPE_DRILL_FOCUS_SHOT_DATA,
        TYPE_DRILL_COUNTER_SPIN_DATA, TYPE_DRILL_SMASH_DATA,
    };
    for (xmlNode* pNode = m_tuning.m_pRoot->m_pFirstChild; pNode != nullptr; pNode = pNode->m_pNextSibling) {
        const uint32_t* const pType =
            std::find_if(kTypes, kTypes + kDrillCount, [pNode](uint32_t type) { return pNode->IsType(type); });
        if (pType != kTypes + kDrillCount) {
            m_pDrills[pType - kTypes]->SetConfig(static_cast<gdTrainingDrillData*>(pNode));
        } else {
            rage_DebugLog("unknown node type: %s", pNode->GetName());
        }
    }
    --g_assetManager.m_folderDepth;
    rage_DebugLog("Training mode tuning load done.");
}

/** gmLogicSwingPractice::onReset @ 0x82102A58 | size: 0x34 */
void gmLogicSwingPractice::onReset() {
    RearmTarget(m_pTarget);
    m_pTarget->m_showsAreas = false;
    if (!m_keepsDrill) {
        m_drill = -1;
    }
}

/** gmLogicSwingPractice::OnBeforeUpdate @ 0x82102A90 | size: 0xCC */
void gmLogicSwingPractice::OnBeforeUpdate() {
    const float frameTime = g_timeManager.m_frameTime;

    if (m_showsTarget && m_pTarget != nullptr && !m_pTarget->m_wasHit) {
        m_pTarget->m_angle = WrapValueInRange(m_pTarget->m_angle + frameTime * (2.0f * kPi), -kPi, kPi);
    }
    if (m_pRobot != nullptr) {
        m_pRobot->Update();
    }
    if (pongTrainingDrill* const pDrill = GetDrill()) {
        pDrill->Update(frameTime);
    }
}

/** gmLogicSwingPractice::onIsStateChangeOK @ 0x82102B60 | size: 0x5C */
bool gmLogicSwingPractice::onIsStateChangeOK(int state) {
    if (state >= m_stateCount) {
        return false;
    }
    const gmLogic::stateBase* const pState = GetState();
    return pState != nullptr ? pState->CanTransitionTo(state) : state == kInit;
}

/** gmLogicSwingPractice::Draw @ 0x82102BC0 | size: 0x30 */
void gmLogicSwingPractice::Draw() {
    if (m_showsTarget && m_pTarget != nullptr) {
        m_pTarget->Show();
    }
}

/** gmLogicSwingPractice::OnMessage @ 0x82102BF0 | size: 0x168 */
void gmLogicSwingPractice::OnMessage(const pongMessage* message) {

    gmLogic::stateBase* const pState = GetState();
    pongTrainingDrill* const pDrill = GetDrill();
    if (message->m_id == msgTraining::kRestartDrill) {
        if (pDrill != nullptr) {
            m_keepsDrill = true;
            Reset();
        }
    } else if (message->m_id == msgTraining::kClearRestartDrill) {
        m_keepsDrill = false;
    } else {
        if (pState != nullptr && m_requestedState == kNoState) {
            pState->OnMessage(message);
        }
        if (pongTrainingDrill* const pCurrent = GetDrill()) {
            pCurrent->Process(&message->m_id);
        }
    }
}

/** gmLogicSwingPractice::GetDrillResult @ 0x82102D58 | size: 0x94 */
gmLogicSwingPractice::DrillResult gmLogicSwingPractice::GetDrillResult() const {
    if (m_drill != -1) {
        uint8_t hasPassed = false;
        if (m_pDrills[m_drill]->IsFinished(&hasPassed)) {
            return hasPassed ? RESULT_PASSED : RESULT_FAILED;
        }
    }
    return RESULT_NONE;
}

/** gmLogicSwingPractice::BeginDrill @ 0x82102DF0 | size: 0x168 */
void gmLogicSwingPractice::BeginDrill() {
    GetMatchTiming()->Reset();
    g_activeBallNodePtr->Reset();
    pongTrainingDrill* const pDrill = GetDrill();
    if (pDrill == nullptr) {
        return;
    }

    m_pRobot->Reset();
    const bool needsRobot =
        m_drill != DRILL_MOVEMENT && m_drill != DRILL_SERVE_METER && m_drill != DRILL_SERVE_AIM;
    if (needsRobot && !m_pRobot->m_motorSound.IsActive()) {
        m_pRobot->m_motorSound.Play();
    }
    m_showsTarget = pDrill->HasTableTargets();
    pDrill->Begin();
    m_aimDelay = pDrill->GetAimDelay();
    m_postPointDelay = pDrill->GetPostPointDelay();
}

float gmLogicSwingPractice::GetAimDelay() const {
    pongTrainingDrill* const pDrill = GetDrill();
    return pDrill != nullptr ? pDrill->GetAimDelay() : m_aimDelay;
}

float gmLogicSwingPractice::GetPostPointDelay() const {
    pongTrainingDrill* const pDrill = GetDrill();
    return pDrill != nullptr ? pDrill->GetPostPointDelay() : m_postPointDelay;
}

bool gmLogicSwingPractice::IsDrillFinished(uint8_t* pPassed) const {
    if (pongTrainingDrill* const pDrill = GetDrill()) {
        return pDrill->IsFinished(pPassed);
    }
    *pPassed = true;
    return true;
}
