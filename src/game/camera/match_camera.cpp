/**
 * match_camera.cpp — the camera of a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "match_camera.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "camera_viewport.hpp"
#include "cm_cam_parameters.hpp"
#include "pong_camera_graph.hpp"
#include "pong_cm_camera.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/misc/rage_cm_tuning_set.hpp"

using rage::cmTuningDiff;
using rage::cmVec4;

extern "C" int32_t lbl_825C9A2C;             // @ 0x825C9A2C
extern void* g_pCameraMgr;                   // @ 0x8260641C  pongCameraMgr*
extern void* g_pGameData;                    // @ 0x825EAB28
extern void* g_pShell;                       // @ 0x825EAB30  its displaySettings part
extern float g_cameraBallPos[4];             // @ 0x82619AE0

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
    m_unkC0 = true;
    m_unkC1 = true;
    m_unkC2 = true;
    m_unkC3 = true;
    m_unkC4 = false;
    m_isOneshot = false;
    m_unkD0 = {};
    m_startTime = 0.0f;
    m_unkF0 = {};
    m_unk100 = {};
    m_unk110 = {};
    m_unk120 = {};
    m_unk140 = false;
    m_unk141 = false;
    m_unk142 = false;
    m_unk150[0] = {};
    m_unk150[1] = {};
    m_unk170[0] = 1.0f;
    m_unk170[1] = 1.0f;
    m_unk180[0] = {};
    m_unk180[1] = {};
    m_ballPosition = {};
    m_ballPathOrigin = {};
    m_ballPathBearing = 0.0f;
    m_pCMCamera->Start();

    m_unk201 = false;
    m_unk200 = false;
    m_unk1D0 = {};
    m_unk1E0 = {};
    m_shake1030.Reset();
    m_shakes[0].Reset();
    m_shakes[1].Reset();
    m_unk1F0 = false;
    m_unk1F1 = lbl_825C9A2C == 1;
    m_unk1F2 = false;
    m_ramp = {};
    m_unk1F4 = 0;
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
