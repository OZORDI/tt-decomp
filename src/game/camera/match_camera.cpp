/**
 * match_camera.cpp — the camera of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match_camera.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "../creature/creature_slots.hpp"
#include "../creature/pong_creature.hpp"
#include "../data/gd_shot_data.hpp"
#include "../data/player_slots.hpp"
#include "../network/pong_network_props.hpp"
#include "../player/pong_player_internal.hpp"
#include "camera_bounds.hpp"
#include "camera_viewport.hpp"
#include "cm_cam_parameters.hpp"
#include "inline_cinematics.hpp"
#include "pong_camera_graph.hpp"
#include "pong_cm_camera.hpp"
#include "replay_data.hpp"
#include "rage/animation/anim_dof.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/misc/rage_cm_reporter.hpp"
#include "rage/misc/rage_cm_tuning_set.hpp"
#include "rage/sys_param.hpp"
#include "../cutscene/cutscene_manager.hpp"

using rage::cmTuningDiff;
using rage::cmVec4;

extern "C" int32_t lbl_825C9A2C;             // @ 0x825C9A2C
extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr*
extern void* g_pPlayerMgr;                   // @ 0x82606430  its PlayerManagerView part
extern void* lbl_8271A320;                   // @ 0x8271A320  full-screen fade
extern uint32_t g_gameBallStatePtr;          // @ 0x8271A2F4  guest address of a pointer to the ball
extern uint8_t g_poiInFrustumPPBB;           // @ 0x825EDD3E
extern uint8_t g_poiInFrustumPPB;            // @ 0x825EDD3F
extern uint8_t g_poiInFrustumPPBA;           // @ 0x825EE294
extern void* g_pShell;                       // @ 0x825EAB30  its displaySettings part
extern float g_cameraBallPos[4];             // @ 0x82619AE0
extern void* g_pInlineCinematics;            // @ 0x82606424  pongInlineCinematics
extern void* g_pMatchConfig;                 // @ 0x8271A32C  ActiveCamera
extern void* g_pongMatchTiming;              // @ 0x8271A2E8
extern void* g_pIntensityMgr;                // @ 0x8271A308
extern const char* g_optionForceSpectator[4];  // @ 0x825D1768  "forcespectator", then its value
extern "C" float lbl_825CAEB8[];             // @ 0x825CAEB8  frame clock; [2] is the step, [20] the speed of time
extern "C" void nop_8240E6D0(const char* format, ...);

int32_t phBoundCapsule_7D90_g(void* pActiveCamera);     // @ 0x821E7D90  the shot in the set of shots in use
float util_CBD0(const void* pReplay);                   // @ 0x821CCBD0  the speed of a replay
void* plrPlayerMgr_GetCharData(void* pSlots, uint32_t playerIndex);                     // @ 0x821C9C00
void pongPlayer_ComputeClampedPositions(int playerIndex, float* outA, float* outB);     // @ 0x821729F8

sysParam PARAM_noreplayclipper("noreplayclipper");       // @ 0x825CAA24  the camera of a replay may leave the hall

namespace {

/** Part of the object at *0x825EAB28. */
struct MatchControllersView {
    uint8_t m_unk00[0x38];
    int32_t m_controllers[2];                // +0x38  1: someone plays here
};

/** The folders of the inline cinematics. @ 0x825C89F4 */
constexpr const char* kInlineNames[CMtoCSAdapter::kInlineTypeCount] = {
    "inline_focus_1",      "inline_lunge_1",       "inline_miniemote",         "inline_miss_far",
    "inline_miss_near",    "inline_netglance",     "inline_netstop_center",    "inline_netstop_side",
    "inline_out_center",   "inline_out_side",      "inline_serve",             "inline_serveready",
    "inline_tableedge_center", "inline_tableedge_side",
};

/** Which of the variants there are files for, besides "high" and "low" with "_near" and "_fore". */
struct InlineVariants {
    bool m_hasFar;
    bool m_hasBack;                          // each of them also with "_far", if there is that
};
constexpr InlineVariants kInlineVariants[CMtoCSAdapter::kInlineTypeCount] = {
    {true, false},  {true, false},  {true, true}, {true, true}, {true, false},  {false, false}, {false, false},
    {false, false}, {true, false},  {true, false}, {true, true}, {true, true},  {false, false}, {false, false},
};

/** Part of the full-screen fade at *0x8271A320. */
struct ScreenFadeView {
    struct State {
        uint8_t m_unk00[0xD];
        bool    m_unk0D;                     // +0x0D
    };
    const State* m_pStates[4];               // +0x00
    int32_t      m_state;                    // +0x10  -1: there is no fade
};

/** Part of the match clock at *0x8271A2E8. */
struct MatchTimingView {
    uint8_t m_unk00[0x24];
    bool    m_unk24;                         // +0x24  machines run without the speed of time
};

/** Part of the object at *0x8271A308. */
struct IntensityView {
    uint8_t m_unk00[0x9D];
    bool    m_isBallInPlay;                  // +0x9D
};

/** Part of the data of a character. */
struct CharacterDataView {
    struct Body {
        uint8_t m_unk00[0x100];
        float   m_height;                    // +0x100
    };
    uint8_t     m_unk00[0x2C];
    const Body* m_pBody;                     // +0x2C
};

/** Part of the object at *0x825EAB28. */
struct MatchHallView {
    uint8_t m_unk00[0x28];
    int32_t m_hall;                          // +0x28
};

/** The end of the recording: the time of the last of these is where the speed curves end. */
struct ReplayCurvesView {
    struct Curve {
        uint8_t m_unk00[4];
        float   m_time;                      // +0x04
        uint8_t m_unk08[8];
    };
    const Curve* m_pCurves;                  // +0x00
    uint16_t     m_count;                    // +0x04
};

constexpr int kHallCount = 20;

/** Where the players change serve in each hall. Only x and y are set. @ 0x825CAD00 */
constexpr float kServiceChangePositions[kHallCount][2] = {
    {2.4f, 1.7f}, {2.4f, 1.7f}, {2.4f, 1.7f}, {2.4f, 1.7f}, {2.4f, 1.7f}, {2.4f, 1.7f}, {2.4f, 1.7f},
    {2.4f, 1.7f}, {2.4f, 1.0f}, {2.3f, 1.0f}, {2.75f, 1.0f}, {2.4f, 1.0f}, {-1.5f, 1.0f}, {2.5f, 1.0f},
    {2.4f, 1.0f}, {-2.0f, 2.0f}, {1.0f, 0.8f}, {1.75f, 1.5f}, {-1.8f, 1.5f}, {2.75f, 1.0f},
};

/** What a creature has at +0xB0. */
struct RootBoneView {
    uint8_t  m_unk00[0x14];
    uint16_t m_index;                        // +0x14
};

replayData* GetReplay() {
    return reinterpret_cast<replayData*>(static_cast<uintptr_t>(g_pReplayMgr));
}

const cmVec4 kWorldUp = {0.0f, 1.0f, 0.0f, 0.0f};    // @ 0x825CB7A0

/** The players are known by their side of the table; the first is the one that the game data tells. */
int GetFirstPlayer() {
    return static_cast<const CreatureSlots*>(g_pGameData)->m_courtSide[1];
}

const PlayerView* GetPlayer(int side) {
    const PlayerManagerView* const pPlayers = static_cast<const PlayerManagerView*>(g_pPlayerMgr);
    return pPlayers->m_pPlayers[pPlayers->m_slotPlayers[side]];
}

cmVec4 LoadVector(const float* pVector) {
    cmVec4 vector;
    std::memcpy(&vector, pVector, sizeof(vector));
    return vector;
}

cmVec4 GetRootPosition(int side) {
    const pongCreature* const pCreature = reinterpret_cast<const pongCreature*>(GetPlayer(side)->m_pUnk1C4);
    const int bone = reinterpret_cast<const RootBoneView*>(pCreature->m_unkB0)->m_index;
    return LoadVector(&pCreature->m_skeleton->m_boneMatrices[bone][12]);
}

cmVec4 GetPaddlePosition(int side) {
    return LoadVector(&g_pPlrPropMgr->m_pPaddles[side]->m_matrix[12]);
}

/** Where the creature stands. */
cmVec4 GetGroundPosition(int side) {
    return LoadVector(static_cast<const CreatureSlots*>(g_pGameData)->m_creatureMatrix[side] + 12);
}

cmVec4 GetBallPosition() {
    const uint32_t ball = *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(g_gameBallStatePtr));
    return LoadVector(reinterpret_cast<const float*>(static_cast<uintptr_t>(ball) + 0x40));
}

/** a * scale + b, computed as the original does. */
cmVec4 MultiplyAdd(const cmVec4& a, float scale, const cmVec4& b) {
    return {std::fma(a.x, scale, b.x), std::fma(a.y, scale, b.y), std::fma(a.z, scale, b.z), std::fma(a.w, scale, b.w)};
}

/** The middle of the player's paddle, or zero without a player or paddle. */
cmVec4 GetPaddlePositionIfAny(int side) {
    return GetPlayer(side) != nullptr && g_pPlrPropMgr->m_pPaddles[side] != nullptr ? GetPaddlePosition(side) : cmVec4();
}

float GetHeight(int side) {
    return static_cast<const CharacterDataView*>(plrPlayerMgr_GetCharData(g_pGameData, side))->m_pBody->m_height;
}

/** Where the player of a side aims, or zero without a player. */
cmVec4 GetSwingTarget(int side) {
    const pongPlayer* const pPlayer = reinterpret_cast<const pongPlayer*>(GetPlayer(side));
    if (pPlayer == nullptr || pPlayer->m_pSwingTracker == nullptr) {
        return cmVec4();
    }
    const pongSwingGrid& grid = static_cast<const pongSwingTracker*>(pPlayer->m_pSwingTracker)->m_gridB;
    return LoadVector(&grid.m_cells[3 * grid.m_column + grid.m_row].m_target.x);
}

/** How long the recording goes on after the moment that is shown, or 0 without a replay. */
float GetReplayTimeRemaining(const replayData* pReplay) {
    if (pReplay->m_isPlaying != 1) {
        return 0.0f;
    }
    const ReplayCurvesView* const pCurves = static_cast<const ReplayCurvesView*>(pReplay->m_pSpeedCurves);
    const bool hasEnd = !pReplay->m_isSpeedCurveSkipped && pCurves != nullptr && pCurves->m_count != 0;
    return (hasEnd ? pCurves->m_pCurves[pCurves->m_count - 1].m_time : 0.0f) - pReplay->m_time;
}

bool IsAnimated(int32_t camType) {
    return camType == gdCamData::CAM_ANIMATED || camType == gdCamData::CAM_ANIMATED_BALL_TRACKER ||
           camType == gdCamData::CAM_ANIMATED_POSZ_TRACKER || camType == gdCamData::CAM_ANIMATED_NEGZ_TRACKER;
}

/** The angle of the zero vector is 0. */
float SafeAtan2(float y, float x) {
    return x == 0.0f && y == 0.0f ? 0.0f : static_cast<float>(std::atan2(y, x));
}

}  // namespace

/**
 * CMtoCSAdapter::CMtoCSAdapter @ 0x8216EE68 | size: 0x270
 * The original leaves most vectors unset until Reset.
 */
CMtoCSAdapter::CMtoCSAdapter(pongCMCamera* pCamera) : m_pCMCamera(pCamera) {
    LoadTuning();
}

/** CMtoCSAdapter::LoadTuning @ 0x8216F0D8 | size: 0x750 */
void CMtoCSAdapter::LoadTuning() {
    fiAssetManager_PushFolder(&g_assetManager, m_pCMCamera->m_pFolder);
    const auto load = [this](const char* pFileName) { return m_pCMCamera->m_pTuning->LoadDiff(pFileName); };

    m_shakeTuning.m_pContinuous = load("swingcam/shake_continuous");
    m_shakeTuning.m_pStomp = load("swingcam/shake_stomp");

    m_pEndTuning[kWide][0] = load("swingcam/low");
    m_pEndTuning[kWide][1] = load("swingcam/medium");
    m_pEndTuning[kWide][2] = load("swingcam/high");
    m_pEndTuning[kWideTwoPlayers][0] = load("swingcam/low_2p");
    m_pEndTuning[kWideTwoPlayers][1] = load("swingcam/medium_2p");
    m_pEndTuning[kWideTwoPlayers][2] = load("swingcam/high_2p");
    m_pEndTuning[kNarrow][0] = load("swingcam/low_43");
    m_pEndTuning[kNarrow][1] = load("swingcam/medium_43");
    m_pEndTuning[kNarrow][2] = load("swingcam/high_43");
    m_pEndTuning[kNarrowTwoPlayers][0] = load("swingcam/low_43_2p");
    m_pEndTuning[kNarrowTwoPlayers][1] = load("swingcam/medium_43_2p");
    m_pEndTuning[kNarrowTwoPlayers][2] = load("swingcam/high_43_2p");

    m_pSideTuning[kWide][0] = load("sidecam/threequarter");
    m_pSideTuning[kWide][1] = load("sidecam/side");
    m_pSideTuning[kWide][2] = load("sidecam/topdown");
    m_pSideTuning[kWideTwoPlayers][0] = load("sidecam/threequarter_2p");
    m_pSideTuning[kWideTwoPlayers][1] = load("sidecam/side_2p");
    m_pSideTuning[kWideTwoPlayers][2] = load("sidecam/topdown_2p");
    m_pSideTuning[kNarrow][0] = load("sidecam/threequarter_43");
    m_pSideTuning[kNarrow][1] = load("sidecam/side_43");
    m_pSideTuning[kNarrow][2] = load("sidecam/topdown_43");
    m_pSideTuning[kNarrowTwoPlayers][0] = load("sidecam/threequarter_43_2p");
    m_pSideTuning[kNarrowTwoPlayers][1] = load("sidecam/side_43_2p");
    m_pSideTuning[kNarrowTwoPlayers][2] = load("sidecam/topdown_43_2p");

    for (int type = 0; type < kInlineTypeCount; type++) {
        char fileName[0x100];
        std::sprintf(fileName, "%s/shake_continuous", kInlineNames[type]);
        m_inlineShakeTuning[type].m_pContinuous = load(fileName);
        std::sprintf(fileName, "%s/shake_stomp", kInlineNames[type]);
        m_inlineShakeTuning[type].m_pStomp = load(fileName);

        for (int variant = 0; variant < kInlineVariantCount; variant++) {
            for (auto& group : m_pInlineTuning) {
                group[type][variant] = nullptr;
            }

            // The name consists of one part for each bit.
            static constexpr const char* kParts[] = {"high", "low", "_near", "_far", "_back", "_fore"};
            char name[0x100];
            std::sprintf(name, "%s/", kInlineNames[type]);
            bool isFar = false;
            bool isBack = false;
            for (int bit = 2, part = 0; bit >= 0; bit--, part += 2) {
                const int index = part + ((variant & (1 << bit)) != 0 ? 1 : 0);
                isFar |= index == 3;
                isBack |= index == 4;
                std::strcat(name, kParts[index]);
            }

            char fastName[0x100], mediumName[0x100], slowName[0x100];
            char twoPlayersName[0x100], narrowName[0x100], narrowTwoPlayersName[0x100];
            std::sprintf(fastName, "%s_fast", name);
            std::sprintf(mediumName, "%s_medium", name);
            std::sprintf(slowName, "%s_slow", name);
            std::sprintf(twoPlayersName, "%s_2p", name);
            std::sprintf(narrowName, "%s_43", name);
            std::sprintf(narrowTwoPlayersName, "%s_43_2p", name);

            if ((isFar && !kInlineVariants[type].m_hasFar) || (isBack && !kInlineVariants[type].m_hasBack)) {
                continue;
            }
            m_pInlineTuning[kInlineFast][type][variant] = load(fastName);
            m_pInlineTuning[kInlineMedium][type][variant] = load(mediumName);
            m_pInlineTuning[kInlineSlow][type][variant] = load(slowName);
            m_pInlineTuning[kInlineTwoPlayers][type][variant] = load(twoPlayersName);
            m_pInlineTuning[kInlineNarrow][type][variant] = load(narrowName);
            m_pInlineTuning[kInlineNarrowTwoPlayers][type][variant] = load(narrowTwoPlayersName);
        }
    }
    g_assetManager.m_folderDepth--;
}

/** CMtoCSAdapter::Reset @ 0x8216F828 | size: 0x2C8 */
void CMtoCSAdapter::Reset() {
    m_isCameraPosZ = true;
    m_isMainCameraPosZ = true;
    m_isVertigoEnabled = true;
    m_isAspectRatioEnabled = true;
    m_isCameraReset = false;
    m_isOneshot = false;
    m_animBaseVector = {};
    m_startTime = 0.0f;
    m_centroidPPBA = {};
    m_centroidPPBB = {};
    m_centroidPPB = {};
    m_trackingCentroid = {};
    m_isSideNegZ = false;
    m_isLineParityNegX = false;
    m_unk142 = false;
    m_endPositions[0] = {};
    m_endPositions[1] = {};
    m_rootHeights[0] = 1.0f;
    m_rootHeights[1] = 1.0f;
    m_paddleOffsets[0] = {};
    m_paddleOffsets[1] = {};
    m_ballPosition = {};
    m_ballPathOrigin = {};
    m_ballPathBearing = 0.0f;
    m_pCMCamera->Start();

    m_isTossing[1] = false;
    m_isTossing[0] = false;
    m_inlinePosition = {};
    m_inlineLookAt = {};
    m_shake1030.Reset();
    m_shakes[0].Reset();
    m_shakes[1].Reset();
    m_sideShift.m_isEnabled = false;
    m_sideShift.m_state = lbl_825C9A2C == 1;
    m_sideShift.m_isServe = false;
    m_swingTilt = {};
    m_rallyCount = 0;
}

/** CMtoCSAdapter::UpdateBallPath @ 0x821708F0 | size: 0x108 */
void CMtoCSAdapter::UpdateBallPath() {
    constexpr float kMinStep = 0.001f;
    cmVec4 ball;
    std::memcpy(&ball, g_cameraBallPos, sizeof(ball));
    if (static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pCinematics->m_state != pongCineCamMgr::kReplay) {
        m_ballPathOrigin = {};
        m_ballPathBearing = 0.0f;
        m_ballPosition = ball;
        return;
    }

    const float stepX = ball.x - m_ballPosition.x;
    const float stepZ = ball.z - m_ballPosition.z;
    if (std::fabs(stepZ) < kMinStep) {
        return;
    }
    m_ballPathOrigin.x = -std::fma(m_ballPosition.z / stepZ, stepX, -m_ballPosition.x);
    m_ballPathOrigin.y = 0.0f;
    m_ballPathOrigin.z = 0.0f;
    // The bearing is that of the line, whichever way the ball goes.
    m_ballPathBearing = stepZ < 0.0f ? std::atan2(-stepX, -stepZ) : std::atan2(stepX, stepZ);
    m_ballPosition = ball;
}

/** CMtoCSAdapter::SelectTuning @ 0x82171F70 | size: 0x388 */
void CMtoCSAdapter::SelectTuning(int32_t shot, int32_t inlineType, bool isNear, bool isBack, int32_t speed) {
    rage::cmDiffTuningSet* const pTuning = m_pCMCamera->m_pTuning;
    cmTuningDiff** const ppChosen = pTuning->m_chosenDiffs.m_items;
    for (int i = 0; i < rage::cmDiffTuningSet::kMaxDiffs; i++) {
        ppChosen[i] = nullptr;
    }

    const bool isNarrow = static_cast<const displaySettings*>(g_pShell)->m_aspectMode == 1;
    const int32_t* const pControllers = static_cast<const MatchControllersView*>(g_pGameData)->m_controllers;
    const bool isTwoPlayers = pControllers[0] == 1 && pControllers[1] == 1;

    // The more special changes come first and win.
    if (shot >= 0 && shot <= 5) {
        const auto& tuning = shot < 3 ? m_pEndTuning : m_pSideTuning;
        const int32_t position = shot % 3;
        if (isTwoPlayers) {
            ppChosen[0] = tuning[isNarrow ? kNarrowTwoPlayers : kWideTwoPlayers][position];
        }
        if (isNarrow) {
            ppChosen[1] = tuning[kNarrow][position];
        }
        ppChosen[2] = tuning[kWide][position];
    }

    if (inlineType >= 0) {
        const bool isHigh = shot == 2 || shot == 5;
        const int32_t variant = (isHigh ? 0 : kInlineLow) | (isNear ? 0 : kInlineFar) | (isBack ? 0 : kInlineFore);
        if (isTwoPlayers) {
            ppChosen[3] = m_pInlineTuning[isNarrow ? kInlineNarrowTwoPlayers : kInlineTwoPlayers][inlineType][variant];
        }
        if (isNarrow) {
            ppChosen[4] = m_pInlineTuning[kInlineNarrow][inlineType][variant];
        }
        const InlineTuningGroup group = speed == 0 ? kInlineFast : speed == 1 ? kInlineMedium : kInlineSlow;
        ppChosen[5] = m_pInlineTuning[group][inlineType][variant];
    }

    static const cmVec4 kOrigin;             // the shared zero vector @ 0x82606740
    pTuning->Update(kOrigin);
}

/** CMtoCSAdapter::SetMatrix @ 0x821722F8 | size: 0xE0 (was pongCameraMgr_22F8_wrh) */
void CMtoCSAdapter::SetMatrix(const rage::cmMatrix34* pMatrix) {
    rage::cmValueSet* const pParameters = m_pCMCamera->m_pParameters;
    pParameters->GetValue(CAM_PARAM_DESIRED_CAMERA_POS)->m_vector = pMatrix->m_aRows[3];
    pParameters->GetValue(CAM_PARAM_CAMERA_RIGHT)->m_vector = pMatrix->m_aRows[0];
    pParameters->GetValue(CAM_PARAM_CAMERA_UP)->m_vector = pMatrix->m_aRows[1];
    pParameters->GetValue(CAM_PARAM_CAMERA_FORWARD)->m_vector = pMatrix->m_aRows[2];
    pParameters->GetValue(CAM_PARAM_CAMERA_POS)->m_vector = pMatrix->m_aRows[3];
}

/** CMtoCSAdapter::SetShot @ 0x82172580 | size: 0x478 (was pongLerpQueue_2580_h) */
void CMtoCSAdapter::SetShot(const camShot* pShot) {
    const gdShotData* const pDefinition = pShot->m_pDefinition;
    const gdCamData* const pCamera = pDefinition->m_pCam;
    const int32_t camType = pCamera->m_camType;
    const int32_t previousType = m_pCMCamera->m_camType;
    if (camType == previousType || (IsAnimated(camType) && IsAnimated(previousType))) {
        m_isCameraReset = true;
    } else {
        const ScreenFadeView* const pFade = static_cast<const ScreenFadeView*>(lbl_8271A320);
        const ScreenFadeView::State* const pState = pFade->m_state != -1 ? pFade->m_pStates[pFade->m_state] : nullptr;
        m_isCameraReset = pState != nullptr && pState->m_unk0D;
    }

    m_isCameraPosZ = pDefinition->m_pView->m_isOnSidePosZ;
    const int32_t view = pDefinition->m_viewIndex;
    if ((view >= 3 && view <= 6) || view == 10 || view == 11) {
        m_isMainCameraPosZ = m_isCameraPosZ;
    } else if (view == 8 || view == 9) {
        m_isMainCameraPosZ = true;
    }

    const bool arePlayersValid = GetPlayer(0) != nullptr && GetPlayer(1) != nullptr;
    if (!IsAnimated(camType) && camType != gdCamData::CAM_REPLAY) {
        m_pAnimation = nullptr;
    } else {
        m_pAnimation = pCamera->m_pAnimation;
        m_animType = pCamera->m_animType;
        m_trackingType = pCamera->m_trackingType;
        m_isSideNegZ = pCamera->m_isSideNegZ;
        const float duration = reinterpret_cast<const AnimClip*>(m_pAnimation)->m_duration;

        const int first = GetFirstPlayer();
        const int second = first == 0;
        replayData* const pReplay = GetReplay();
        if (static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pCinematics->m_state == pongCineCamMgr::kReplay &&
            pReplay->IsReady()) {
            pReplay->GetPlayerPosition(&m_endPositions[0], first, duration);
            GetReplay()->GetPlayerPosition(&m_endPositions[1], second, duration);
        } else {
            m_endPositions[0] = {};
            m_endPositions[1] = {};
        }

        if (arePlayersValid) {
            const cmVec4 firstRoot = GetRootPosition(first);
            const cmVec4 secondRoot = GetRootPosition(second);
            m_rootHeights[0] = firstRoot.y;
            m_rootHeights[1] = secondRoot.y;
            m_paddleOffsets[0] = GetPaddlePosition(first) - firstRoot;
            m_paddleOffsets[1] = GetPaddlePosition(second) - secondRoot;
        } else {
            nop_8240E6D0("trying to setup a shot when players are invalid.  zeroing.  please see shot info");
            m_rootHeights[0] = 0.0f;
            m_rootHeights[1] = 0.0f;
            m_paddleOffsets[0] = {};
            m_paddleOffsets[1] = {};
        }
    }

    if (camType == gdCamData::CAM_SWING || camType == 1) {
        m_isMachineCamera = true;
    } else {
        m_isMachineCamera = false;
        m_pShotTuning = pShot->m_pTuning;
    }
    m_pCMCamera->m_camType = camType;
    m_pCMCamera->m_pShotTuning = pShot->m_pTuning;
}

/** CMtoCSAdapter::UpdateCentroids @ 0x82170640 | size: 0x2B0 */
void CMtoCSAdapter::UpdateCentroids() {
    constexpr float kBallWeight = 0.333f;            // @ 0x825C89E8
    constexpr float kBodyWeight = 0.25849998f;          // @ 0x8207A028
    constexpr float kAnchorWeight = 0.15f;           // @ 0x825C89EC
    constexpr float kAnchorHeight = 1.5f;            // @ 0x825C9C8C
    constexpr float kAnchorDistance = 0.0f;          // @ 0x82606428, nothing sets it

    const int first = GetFirstPlayer();
    const int second = first == 0;
    const cmVec4 ball = GetBallPosition();
    const cmVec4 firstRoot = GetRootPosition(first);
    const cmVec4 secondRoot = GetRootPosition(second);

    m_centroidPPBA = MultiplyAdd(firstRoot, kBodyWeight, ball * kBallWeight);
    m_centroidPPBA = MultiplyAdd(firstRoot + m_paddleOffsets[0], kBodyWeight, m_centroidPPBA);
    m_centroidPPBA = MultiplyAdd({0.0f, kAnchorHeight, kAnchorDistance, 0.0f}, kAnchorWeight, m_centroidPPBA);

    m_centroidPPBB = MultiplyAdd(secondRoot, kBodyWeight, ball * kBallWeight);
    m_centroidPPBB = MultiplyAdd(secondRoot + m_paddleOffsets[1], kBodyWeight, m_centroidPPBB);
    m_centroidPPBB = MultiplyAdd({0.0f, kAnchorHeight, -kAnchorDistance, 0.0f}, kAnchorWeight, m_centroidPPBB);

    m_centroidPPB = MultiplyAdd(firstRoot, kBodyWeight, ball * kBallWeight);
    m_centroidPPB = MultiplyAdd(secondRoot, kBodyWeight, m_centroidPPB);

    switch (m_trackingType) {
        case 4: m_trackingCentroid = m_centroidPPBA; break;
        case 5: m_trackingCentroid = m_centroidPPBB; break;
        case 6: m_trackingCentroid = m_centroidPPB; break;
        default: break;
    }
}

/** CMtoCSAdapter::IsInView @ 0x821723D8 | size: 0x1A4 (was phBoundCapsule_23D8_fw) */
bool CMtoCSAdapter::IsInView(const rage::cmMatrix34& matrix, const cmVec4& point, float fieldOfView,
                             float aspectRatio) const {
    constexpr float kMinSquare = 0.0001f;
    const cmVec4 offset = point - matrix.m_aRows[3];
    const cmVec4 local = {cmDot3(matrix.m_aRows[0], offset), cmDot3(matrix.m_aRows[1], offset),
                          cmDot3(matrix.m_aRows[2], offset), 0.0f};
    if (cmDot3(local, local) < kMinSquare) {
        return false;
    }

    // The original takes the arc tangent, not the tangent, so that its picture is somewhat smaller.
    const float height = std::atan(fieldOfView * 0.5f);
    const float width = height * aspectRatio;
    const cmVec4 corners[4] = {
        {width, height, -1.0f, 0.0f},
        {-width, height, -1.0f, 0.0f},
        {-width, -height, -1.0f, 0.0f},
        {width, -height, -1.0f, 0.0f},
    };
    for (int i = 0; i < 4; i++) {
        // The normal of a side of the picture points to the outside.
        const cmVec4& a = corners[i];
        const cmVec4& b = corners[(i + 1) % 4];
        const cmVec4 normal = {
            -std::fma(b.y, a.z, -(b.z * a.y)),
            -std::fma(b.z, a.x, -(b.x * a.z)),
            -std::fma(b.x, a.y, -(b.y * a.x)),
            0.0f,
        };
        if (cmDot3(local, normal) >= 0.0f) {
            return false;
        }
    }
    return true;
}

/** CMtoCSAdapter::CheckView @ 0x8216FAF0 | size: 0x2AC (was phBoundCapsule_FAF0_g) */
void CMtoCSAdapter::CheckView(float fieldOfView, float aspectRatio, const rage::cmMatrix34& matrix) {
    constexpr float kFieldOfViewScale = 1.5f;        // @ 0x825C9C8C
    constexpr float kStepForward = -1.0f;            // @ 0x825C5938

    rage::cmMatrix34 view = matrix;
    view.m_aRows[3] = MultiplyAdd(matrix.m_aRows[2], kStepForward, matrix.m_aRows[3]);
    const float angle = fieldOfView * kFieldOfViewScale;

    const int first = GetFirstPlayer();
    const int second = first == 0;
    const cmVec4 firstRoot = GetRootPosition(first);
    const cmVec4 secondRoot = GetRootPosition(second);
    const cmVec4 ball = LoadVector(g_cameraBallPos);
    const cmVec4 firstPaddle = GetPaddlePosition(first);
    const cmVec4 secondPaddle = GetPaddlePosition(second);

    const bool isFirstInView = IsInView(view, firstRoot, angle, aspectRatio);
    const bool isSecondInView = IsInView(view, secondRoot, angle, aspectRatio);
    const bool isBallInView = IsInView(view, ball, angle, aspectRatio);
    const bool isFirstPaddleInView = IsInView(view, firstPaddle, angle, aspectRatio);
    const bool isSecondPaddleInView = IsInView(view, secondPaddle, angle, aspectRatio);
    g_poiInFrustumPPBA = isFirstInView && isFirstPaddleInView && isBallInView;
    g_poiInFrustumPPBB = isSecondInView && isSecondPaddleInView && isBallInView;
    g_poiInFrustumPPB = isFirstInView && isSecondInView && isBallInView;
}

/** CMtoCSAdapter::CheckViewOfAnimation @ 0x82170430 | size: 0x20C (was phBoundCapsule_0430_g) */
void CMtoCSAdapter::CheckViewOfAnimation(const gdCamData* pCamera) {
    constexpr float kDefaultFieldOfView = 0.785398185f;    // a quarter of pi
    constexpr float kInchesPerMillimetre = 0.03937f;
    constexpr float kFilmWidth = 0.7085f;                  // inches

    const AnimClip* const pClip = reinterpret_cast<const AnimClip*>(pCamera->m_pAnimation);
    if (pClip == nullptr) {
        return;
    }
    const float aspectRatio = GetDisplayAspectRatio(static_cast<const displaySettings*>(g_pShell));
    const float inverseRatio = 1.0f / aspectRatio;
    rage::cmMatrix34 matrix = {};
    matrix.m_aRows[0].x = matrix.m_aRows[1].y = matrix.m_aRows[2].z = 1.0f;
    float fieldOfView = inverseRatio * kDefaultFieldOfView;

    AnimDofVector3 position(0, 0, 0);
    if (AnimClip_SampleDof(pClip, 0.0f, &position)) {
        matrix.m_aRows[3] = LoadVector(position.m_value);
    }
    AnimDofQuaternion rotation(1, 1, 0);
    if (AnimClip_SampleDof(pClip, 0.0f, &rotation)) {
        Quat_ToMatrix(&matrix.m_aRows[0].x, rotation.m_value);
    }
    AnimDofFloat focalLength(2, 10, 0);
    if (AnimClip_SampleDof(pClip, 0.0f, &focalLength)) {
        const float ratio = kFilmWidth / (focalLength.m_value * kInchesPerMillimetre);
        fieldOfView = static_cast<float>(std::atan(ratio)) * 2.0f * inverseRatio;
    }

    PlaceAnimatedCamera(&matrix, pCamera, m_isLineParityNegX);
    CheckView(fieldOfView, aspectRatio, matrix);
}

/** CMtoCSAdapter::PlaceAnimatedCamera @ 0x8216FDA0 | size: 0x690 (was phBoundCapsule_FDA0_g) */
void CMtoCSAdapter::PlaceAnimatedCamera(rage::cmMatrix34* pMatrix, const gdCamData* pCamera, bool isMirrored) const {
    constexpr float kHalfPi = 1.57079637f;
    const int first = GetFirstPlayer();
    const int second = first == 0;
    const cmVec4* const pRows = pMatrix->m_aRows;
    cmVec4& position = pMatrix->m_aRows[3];
    const bool isSideNegZ = pCamera->m_isSideNegZ;

    float eulers[4] = {};
    eulers[2] = SafeAtan2(pRows[0].y, pRows[1].y);
    eulers[1] = SafeAtan2(pRows[2].x, pRows[2].z);
    eulers[0] = std::asin(-pRows[2].y);
    if (isSideNegZ) {
        // As seen in a mirror at the net.
        eulers[1] = std::fma(kHalfPi - eulers[1], 2.0f, eulers[1]);
        eulers[2] = -eulers[2];
        position.z = -position.z;
    }
    if (isMirrored) {
        eulers[1] = -eulers[1];
        eulers[2] = -eulers[2];
        position.x = -position.x;
    }
    if (isSideNegZ || isMirrored) {
        Matrix_FromEulersZXY(&pMatrix->m_aRows[0].x, eulers);
    }

    switch (pCamera->m_animType) {
        case 1:
        case 4: position = position + GetGroundPosition(isSideNegZ ? second : first); break;
        case 2: position = position + GetBallPosition(); break;
        default: break;
    }

    cmVec4 target;
    switch (pCamera->m_trackingType) {
        case 1: target = GetBallPosition(); break;
        case 2:
        case 3: {
            // Between the feet and the paddle, at the height of the root bone.
            const int side = pCamera->m_trackingType == 2 ? first : second;
            const cmVec4 ground = GetGroundPosition(side);
            target = (GetPaddlePosition(side) - ground) * 0.75f + ground;
            target.y = GetRootPosition(side).y;
            break;
        }
        case 4: target = m_centroidPPBA; break;
        case 5: target = m_centroidPPBB; break;
        case 6: target = m_centroidPPB; break;
        case 7:
        case 8:
            target = GetGroundPosition(pCamera->m_trackingType == 7 ? first : second);
            target.y += 1.0f;
            break;
        case 9: target = (GetRootPosition(first) + GetRootPosition(second)) * 0.5f; break;
        default: return;
    }
    const cmVec4 direction = target - position;
    Matrix_LookAlong(&pMatrix->m_aRows[0].x, &direction.x, &kWorldUp.x);
}

/** The value moves evenly from one end of a phase to the other. */
static float BlendPhase(float time, float duration, float from, float to) {
    return std::fma(time / duration, to - from, from);
}

float CMtoCSAdapter::Tilt::GetValue() const {
    if (!m_isActive) {
        return m_rest;
    }
    if (m_time < m_riseTime) {
        return BlendPhase(m_time, m_riseTime, m_rest, m_peak);
    }
    const float holdEnd = m_riseTime + m_holdTime;
    if (m_time < holdEnd) {
        return BlendPhase(m_time - m_riseTime, holdEnd - m_riseTime, m_peak, m_peak);
    }
    const float fallEnd = m_fallTime + holdEnd;
    if (m_time < fallEnd) {
        return BlendPhase(m_time - holdEnd, fallEnd - holdEnd, m_peak, m_rest);
    }
    return m_rest;
}

/** CMtoCSAdapter::Update @ 0x821709F8 | size: 0x1578 */
void CMtoCSAdapter::Update() {
    constexpr int kShotTuning = 2;
    constexpr float kHalfAngleToDegrees = 114.591553f;       // the angle is twice that
    const pongInlineCinematics* const pInline = static_cast<const pongInlineCinematics*>(g_pInlineCinematics);
    const inlineCinematicRequest& scene = pInline->m_camera.m_request;
    const pongCineCamMgr* const pCinematics = static_cast<const pongCameraMgr*>(g_pCameraMgr)->m_pCinematics;
    const auto isReplay = [pCinematics] { return pCinematics->m_state == pongCineCamMgr::kReplay; };

    if (m_swingTilt.m_isActive) {
        m_swingTilt.m_time += lbl_825CAEB8[2];
        if (m_swingTilt.m_time >= m_swingTilt.m_fallTime + m_swingTilt.m_holdTime + m_swingTilt.m_riseTime) {
            m_swingTilt.m_time = 0.0f;
            m_swingTilt.m_isActive = false;
        }
    }

    // The tunables.
    const int32_t inlineType = pInline->IsRunning() ? scene.m_type : -1;
    if (m_isMachineCamera) {
        SelectTuning(phBoundCapsule_7D90_g(g_pMatchConfig), inlineType, scene.m_isNear, scene.m_isBack, scene.m_speed);
    } else {
        cmTuningDiff** const ppChosen = m_pCMCamera->m_pTuning->m_chosenDiffs.m_items;
        for (int i = 0; i < rage::cmDiffTuningSet::kMaxDiffs; i++) {
            ppChosen[i] = i == kShotTuning ? m_pShotTuning : nullptr;
        }
    }

    // The parameters of the machine. Those of the shot come first.
    rage::cmValueSet* const pParameters = m_pCMCamera->m_pParameters;
    const auto setBool = [pParameters](int index, bool value) { pParameters->GetValue(index)->m_bool = value; };
    const auto setInt = [pParameters](int index, int32_t value) { pParameters->GetValue(index)->m_int = value; };
    const auto setFloat = [pParameters](int index, float value) { pParameters->GetValue(index)->m_float = value; };
    const auto setVector = [pParameters](int index, const cmVec4& value) {
        pParameters->GetValue(index)->m_vector = value;
    };

    if (isReplay() && GetPlayer(0) != nullptr && GetPlayer(1) != nullptr) {
        UpdateCentroids();
    }
    const int first = GetFirstPlayer();
    const int second = first == 0;
    const cmVec4 firstPaddle = GetPaddlePositionIfAny(first);
    const cmVec4 secondPaddle = GetPaddlePositionIfAny(second);

    pParameters->GetValue(CAM_PARAM_ANIM_ARRAY)->m_pointer = m_pAnimation;
    setInt(CAM_PARAM_ANIM_TYPE, m_animType);
    setInt(CAM_PARAM_TRACKING_TYPE, m_trackingType);
    setBool(CAM_PARAM_ANIM_SIDE_NEG_Z, m_isSideNegZ);
    setBool(CAM_PARAM_LINE_PARITY_NEG_X, m_isLineParityNegX);
    setFloat(CAM_PARAM_PLAYER_POS_Z_HEAD_HEIGHT, m_rootHeights[0]);
    setFloat(CAM_PARAM_PLAYER_NEG_Z_HEAD_HEIGHT, m_rootHeights[1]);
    setVector(CAM_PARAM_PADDLE_POS_Z_POS, firstPaddle);
    setVector(CAM_PARAM_PADDLE_NEG_Z_POS, secondPaddle);
    setVector(CAM_PARAM_TRACKING_POI_CENTROID, m_trackingCentroid);
    setInt(CAM_PARAM_CAM_TYPE, m_pCMCamera->m_camType);
    setBool(CAM_PARAM_CAM_ASPECT_RATIO_ENABLE, m_isAspectRatioEnabled);
    setBool(CAM_PARAM_CAM_VERTIGO_SHIFT_ENABLE, m_isVertigoEnabled);
    setBool(CAM_PARAM_CAMERA_POS_Z, m_isCameraPosZ);
    setBool(CAM_PARAM_MAIN_CAM_POS_Z, m_isMainCameraPosZ);
    setBool(CAM_PARAM_CAMERA_RESET, m_isCameraReset);
    setBool(CAM_PARAM_CINE_CAM_ONESHOT, m_isOneshot);

    const replayData* const pReplay = GetReplay();
    setFloat(CAM_PARAM_TIMEWARP, pReplay->m_isPlaying == 1 ? util_CBD0(pReplay) : lbl_825CAEB8[20]);
    setFloat(CAM_PARAM_REPLAY_BUFFER_TIME_REMAINING, GetReplayTimeRemaining(pReplay));
    setVector(CAM_PARAM_ANIM_BASE_VECTOR, m_animBaseVector);
    setFloat(CAM_PARAM_ANIM_TIME_OFFSET, m_startTime);
    UpdateBallPath();
    setVector(CAM_PARAM_ANIM_BALLPATH_FOR_ORIGIN, m_ballPathOrigin);
    setFloat(CAM_PARAM_ANIM_BALLPATH_FOR_BEARING, m_ballPathBearing);
    setBool(CAM_PARAM_TOSSING, m_isTossing[0] || m_isTossing[1]);
    setVector(CAM_PARAM_BALL_POS, GetBallPosition());

    // The players, first by their end of the table and then by their distance to the camera.
    const auto getFacing = [](int side) {
        return LoadVector(static_cast<const CreatureSlots*>(g_pGameData)->m_creatureMatrix[side] + 8) * -1.0f;
    };
    const cmVec4 firstGround = GetGroundPosition(first);
    const cmVec4 secondGround = GetGroundPosition(second);
    float firstX, firstZ, secondX, secondZ;                  // as fractions of the area of the player
    pongPlayer_ComputeClampedPositions(first, &firstX, &firstZ);
    pongPlayer_ComputeClampedPositions(second, &secondX, &secondZ);
    setVector(CAM_PARAM_PLAYER_POS_Z_POS, firstGround);
    setVector(CAM_PARAM_PLAYER_POS_Z_POS_END_OF_SHOT, m_endPositions[0]);
    setVector(CAM_PARAM_PLAYER_POS_Z_FACING_DIR, getFacing(first));
    setVector(CAM_PARAM_PLAYER_NEG_Z_POS, secondGround);
    setVector(CAM_PARAM_PLAYER_NEG_Z_POS_END_OF_SHOT, m_endPositions[1]);
    setVector(CAM_PARAM_PLAYER_NEG_Z_FACING_DIR, getFacing(second));
    setFloat(CAM_PARAM_PLAYER_POS_Z_X_NORM, firstX);
    setFloat(CAM_PARAM_PLAYER_POS_Z_Z_NORM, firstZ);
    setFloat(CAM_PARAM_PLAYER_NEG_Z_X_NORM, secondX);
    setFloat(CAM_PARAM_PLAYER_NEG_Z_Z_NORM, secondZ);

    const int near = m_isMainCameraPosZ ? first : second;
    const int far = m_isMainCameraPosZ ? second : first;
    setInt(CAM_PARAM_PLAYER_N_MOVE_MODE, m_moveModes[near]);
    setFloat(CAM_PARAM_PLAYER_N_HEIGHT, GetHeight(near));
    setInt(CAM_PARAM_PLAYER_F_MOVE_MODE, m_moveModes[far]);
    setFloat(CAM_PARAM_PLAYER_F_HEIGHT, GetHeight(far));

    // The inline cinematic.
    const inlineCinematicClock& clock = pInline->m_camera.m_clock;
    setVector(CAM_PARAM_INLINE_POSITION, m_inlinePosition);
    setVector(CAM_PARAM_INLINE_LOOK_AT, m_inlineLookAt);
    setBool(CAM_PARAM_INLINE_FLIP, scene.m_isFlipped);
    setBool(CAM_PARAM_INLINE_ACTIVE, pInline->IsRunning());
    setInt(CAM_PARAM_INLINE_TYPE, scene.m_type);
    setBool(CAM_PARAM_INLINE_BACKHAND, scene.m_isBack);
    setBool(CAM_PARAM_INLINE_NEAR, scene.m_isNear);
    setBool(CAM_PARAM_INLINE_DONE, pInline->m_camera.m_isDone);
    setBool(CAM_PARAM_INLINE_TRANS_OUT,
            clock.m_isActive && clock.m_time > clock.m_timewarp.GetEndTime(inlineCinematicClock::kTransitionOut - 1) &&
                clock.m_time <= clock.m_timewarp.GetEndTime(inlineCinematicClock::kTransitionOut));

    // The rally.
    setInt(CAM_PARAM_RALLY_COUNT, m_rallyCount);
    setBool(CAM_PARAM_SPECTATOR, lbl_825C9A2C == 2 || g_optionForceSpectator[1] != nullptr);
    setVector(CAM_PARAM_IDEAL_TARGET_POS, GetSwingTarget(near));
    setBool(CAM_PARAM_BALL_IN_PLAY, static_cast<const IntensityView*>(g_pIntensityMgr)->m_isBallInPlay);
    setFloat(CAM_PARAM_SWING_CAM_TILT, rage::cmSaturate(m_swingTilt.GetValue()));
    setBool(CAM_PARAM_SWING_CAM_SIDE_SHIFT_ENABLE, m_sideShift.m_isEnabled);
    setBool(CAM_PARAM_SWING_CAM_SIDE_SHIFT_STATE, m_sideShift.m_state);
    setBool(CAM_PARAM_SWING_CAM_SIDE_SHIFT_SERVE, m_sideShift.m_isServe);
    int32_t hall = static_cast<const MatchHallView*>(g_pGameData)->m_hall;
    if (hall < 0 || hall >= kHallCount) {
        hall = 0;
    }
    setVector(CAM_PARAM_SERVICE_CHANGE_POS,
              {kServiceChangePositions[hall][0], kServiceChangePositions[hall][1], 0.0f, 0.0f});
    const bool isFirstNear = first == near;
    setVector(CAM_PARAM_PLAYER_N_POS, isFirstNear ? firstGround : secondGround);
    setVector(CAM_PARAM_PLAYER_F_POS, isFirstNear ? secondGround : firstGround);
    setFloat(CAM_PARAM_PLAYER_N_X_NORM, isFirstNear ? firstX : secondX);
    setFloat(CAM_PARAM_PLAYER_N_Z_NORM, isFirstNear ? firstZ : secondZ);
    setFloat(CAM_PARAM_PLAYER_F_X_NORM, isFirstNear ? secondX : firstX);
    setFloat(CAM_PARAM_PLAYER_F_Z_NORM, isFirstNear ? secondZ : firstZ);

    // Run the machine.
    m_pCMCamera->m_pTuning->Update(cmVec4());
    rage::cmMachineRunner* const pMachine = m_pCMCamera->m_pMachine;
    pMachine->m_timeScale =
        static_cast<const MatchTimingView*>(g_pongMatchTiming)->m_unk24 ? 1.0f / lbl_825CAEB8[20] : 1.0f;
    pMachine->Update();
    rage::cmSampleCamConfigurationState* const pState =
        static_cast<rage::cmSampleCamConfigurationState*>(pMachine->m_pPlant->m_pState);
    const rage::cmReporterTable* const pReporters = pMachine->m_data.m_pReporters;
    const rage::cmReporter* const pFocus = pReporters->Find("CameraFocus");
    setVector(CAM_PARAM_CAMERA_LOOK_AT, pFocus != nullptr ? pFocus->m_value.m_vector : cmVec4());

    // Keep the camera inside the hall. In scenes during play that depends on what they show.
    const bool isClipped = !PARAM_noreplayclipper.IsSet() && isReplay();
    const bool isCutScene = m_unkC7 && g_pCutScenePlayer->m_isPlaying;
    const bool isInline = m_unkC6 && pInline->IsRunning();
    const bool isInlineX = isInline && scene.m_type != 11 && scene.m_type != 10;
    const bool isInlineTop = isInlineX && scene.m_type != 0;
    const bool isInlineBottom = isInlineTop && scene.m_type != 2;
    const boxSides minSides = {isCutScene || isInlineX || isClipped, isInlineBottom, isCutScene || isClipped};
    const boxSides maxSides = {isCutScene || isInlineX || isClipped, isCutScene || isInlineTop || isClipped,
                               isCutScene || isClipped};
    pState->m_camera = KeepCameraInHall(pState->m_camera, minSides, maxSides);
    setVector(CAM_PARAM_CAMERA_RIGHT, pState->m_camera.m_aRows[0]);
    setVector(CAM_PARAM_CAMERA_UP, pState->m_camera.m_aRows[1]);
    setVector(CAM_PARAM_CAMERA_FORWARD, pState->m_camera.m_aRows[2]);
    setVector(CAM_PARAM_CAMERA_POS, pState->m_camera.m_aRows[3]);
    pState->ApplyVertigo();

    // Show the result.
    rage::cmMatrix34 matrix = pState->m_finalCamera;
    if (!isReplay()) {
        m_shakes[0].Update(&matrix, rage::g_cm_unwarpedFrameTime);
    }
    m_matrix = matrix;
    m_fieldOfView = static_cast<float>(std::atan2(pState->m_focusEdge, pState->m_focusDistance * 2.0f)) *
                    kHalfAngleToDegrees;
    const rage::cmReporter* const pAspectRatio = pReporters->Find("AspectRatio");
    m_unkB0 = pAspectRatio != nullptr ? pAspectRatio->m_value.m_float : 0.0f;
    UpdateViewport();
    m_isCameraReset = false;
}
