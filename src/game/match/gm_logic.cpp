/**
 * gm_logic.cpp — Base of the rules of a kind of match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gm_logic.hpp"

#include <cstring>

#include "game/camera/pong_camera.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_shot_data.hpp"
#include "game/pong_motion_blur.hpp"

extern void* g_pShotDataMgr;                    // @ 0x8271A314  gdShotDataMgr
extern void* g_pCamShotMgr;                     // @ 0x8271A318  camShotMgr
extern "C" uint32_t g_phFrameIndex;             // @ 0x826065DC

/** gmLogic::Abort @ 0x82101EE8 | size: 0x20 */
void gmLogic::Abort() {
    static_cast<gmLogicState*>(m_pStates[m_currentState])->Abort();
}

/** gmLogic::SelectCameras @ 0x82101C18 | size: 0x1E8 */
void gmLogic::SelectCameras(int server) {
    // Within the set of sets. PZ and NZ are the two sides of the table.
    static const char* const kSetNames[] = {"OnePlayerPZ", "OnePlayerNZ", "TwoPlayerPZ", "TwoPlayerNZ"};

    const int humanCount = (g_pGameData->m_controlModes[0] == gdGameData::CONTROL_HUMAN) +
                           (g_pGameData->m_controlModes[1] == gdGameData::CONTROL_HUMAN);

    const auto* const pShots = static_cast<const gdShotDataMgr*>(g_pShotDataMgr);
    const int32_t index = pShots->FindShotSet(humanCount == 2 ? "TwoPlayer" : "OnePlayer");
    gdShotSet* const pSet = pShots->m_shotSets[index];
    // The original goes on with a null pointer if it is something else.
    auto* const pSets = static_cast<gdShotMultiSet*>(pSet->IsType(gdShotMultiSet::kTypeId) ? pSet : nullptr);

    int nameIndex;
    if (humanCount == 2) {
        nameIndex = (server == 0) == g_pGameData->m_unk40[0] ? 2 : 3;
    } else {
        nameIndex = g_pGameData->m_unk40[0] ? 0 : 1;
    }

    int32_t found = -1;
    for (int32_t i = 0; i < pSets->m_sets.m_count && found == -1; ++i) {
        if (std::strcmp(kSetNames[nameIndex], pSets->m_sets[i]->m_pName) == 0) {
            found = i;
        }
    }
    pSets->m_currentSet = found;

    g_pMotionBlur->m_isCutNext[g_phFrameIndex] = true;
    auto* const pCameras = static_cast<camShotMgr*>(g_pCamShotMgr);
    pCameras->m_shotSetIndex = index;
    pCameras->SetShot(pShots->m_shotSets[index]);
}
