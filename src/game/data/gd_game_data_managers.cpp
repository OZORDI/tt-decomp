/**
 * gd_game_data_managers.cpp — makes, loads and deletes the managers of all game data
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_game_data.hpp"

#include "game/camera/pong_camera.hpp"
#include "game/camera/replay_data.hpp"
#include "game/match/match_clock.hpp"
#include "game/match/pong_context.hpp"
#include "game/match/post_point_mgr.hpp"
#include "game/pong_controls.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/table_dims.hpp"
#include "gd_ai_data_mgr.hpp"
#include "gd_asset_data.hpp"
#include "gd_char_data.hpp"
#include "gd_cheats.hpp"
#include "gd_clip_data.hpp"
#include "gd_hit_tuning.hpp"
#include "gd_itz_data.hpp"
#include "gd_level_data.hpp"
#include "gd_net_data.hpp"
#include "gd_options_data.hpp"
#include "gd_save_values.hpp"
#include "gd_shot_data.hpp"
#include "gd_stats_mgr.hpp"
#include "gd_unlock_mgr.hpp"
#include "gd_vibration_data.hpp"
#include "physics/ph_bound_layout.hpp"
#include "physics/ph_field_access.hpp"
#include "rage/at_singleton.hpp"
#include "rage/sys_param.hpp"
#include "ui/portraits.hpp"

sysParam g_levelOption("level");                    // @ 0x825CB140

struct pongBallInstance;
extern ControllerSequenceSet* g_pZoneSequences;     // @ 0x8271A390
extern gdBallFudgeMgr* g_ballTuning;                // @ 0x8271A300
extern gdMotionRangeMgr* g_pMotionRangeMgr;         // @ 0x8271A30C
extern pongTableDims* g_pTableDims;                 // @ 0x8271A304
extern pongBallInstance** g_gameBallStatePtr;       // @ 0x8271A2F4  points to a pointer to the ball
extern ActiveCamera* g_pActiveCamera;               // @ 0x8271A32C
extern gdReplayMgr* g_pReplayMgr;                   // @ 0x8271A2EC
extern gdShotDataMgr* g_pShotDataMgr;               // @ 0x8271A314
extern gdLogicalClipDataMgr* g_pLogicalClipDataMgr; // @ 0x8271A380
extern pongMatchClock* g_pongMatchTiming;           // @ 0x8271A2E8

namespace {

const int32_t kDefaultLevel = 4;

template <typename T>
void Delete(T*& object) {
    delete object;
    object = nullptr;
}

}  // namespace

/** Makes the measures of the table. @ 0x821C9DC8 | size: 0x110 */
void CreateTableDims() {
    g_pTableDims = new pongTableDims;
}

/** @ 0x821C9ED8 | size: 0xE8 */
void CreatePostPointMgr() {
    g_pPostPointMgr = new atSingleton<postPointMgr>;
}

/** @ 0x821C9FC0 | size: 0xD0 */
void CreateShotDataMgr() {
    g_pShotDataMgr = new atSingleton<gdShotDataMgr>;
}

/** @ 0x821CA090 | size: 0xF8 */
void CreateAIDataMgr() {
    g_pAIDataMgr = new atSingleton<gdaiDataMgr>;
}

/** @ 0x821CA188 | size: 0x118 */
void CreateMatchClock() {
    g_pongMatchTiming = new pongMatchClock;
}

/** @ 0x821CA2A0 | size: 0xF0 */
void CreateTrainingSaveData() {
    g_pTrainingSaveData = new atSingleton<gdTrainingSaveData>;
}

/** gdGameData::CreateManagers @ 0x821C7948 | size: 0xC88 (was atSingleton_vfn_1) */
void gdGameData::CreateManagers() {
    g_pAssetRootMgr = new atSingleton<gdAssetRootMgr>;
    g_pZoneSequences = new ControllerSequenceSet[ControllerSequenceSet::kSetCount];
    g_pInputDataMgr = new atSingleton<ControllerRecords>;
    g_pVibMgr = new atSingleton<gdVibMgr>;
    g_ballTuning = new atSingleton<gdBallFudgeMgr>;
    Reset();
    g_pMotionRangeMgr = new atSingleton<gdMotionRangeMgr>;
    CreateTableDims();
    g_gameBallStatePtr = new pongBallInstance*(nullptr);
    g_pBallPredictManager = new atSingleton<gdBallPredictManager>;
    g_pCharDataMgr = new atSingleton<gdCharDataMgr>;
    g_pLevelDataManager = new atSingleton<gdLevelDataManager>;
    g_pPropDataMgr = new atSingleton<gdPropDataMgr>;
    g_pNetDataMgr = new atSingleton<gdNetDataMgr>;
    g_pActiveCamera = new ActiveCamera;
    CreatePostPointMgr();
    g_pReplayMgr = new atSingleton<gdReplayMgr>;
    CreateShotDataMgr();
    g_pLogicalClipDataMgr = new atSingleton<gdLogicalClipDataMgr>;
    g_pOptionsData = new atSingleton<gdOptionsData>;
    g_pITZDataMgr = new atSingleton<gdITZDataMgr>;
    CreateAIDataMgr();
    g_pStatsMgr = new atSingleton<gdStatsMgr>;
    g_pUnlockMgr = new atSingleton<gdUnlockMgr>;
    g_pCheatMgr = new gdCheatMgr;
    CreateMatchClock();
    g_pPortraits = new PortraitManager;
    g_pTourneySaveData = new atSingleton<gdTourneySaveData>;
    CreateTrainingSaveData();

    g_pAssetRootMgr->Init();
    for (int i = 0; i < 4; ++i) {
        g_pInputDataMgr->m_records[i].m_pUnk010 = nullptr;
        g_pInputDataMgr->m_records[i].m_mapper.m_padIndex = i;
    }
    g_pVibMgr->AddNodeTypes();
    g_ballTuning->m_tree.AddNodeType<gdBallFudgeData>("gdBallFudgeData");  // creator @ 0x821D9C20
    g_pMotionRangeMgr->m_pFirst = nullptr;
    g_pMotionRangeMgr->m_tree.AddNodeType<gdMotionRange>("gdMotionRange");      // creator @ 0x821DA078
    g_pCharDataMgr->AddNodeTypes();
    g_pLevelDataManager->AddNodeTypes();
    g_pPropDataMgr->Init();
    g_pAssetRootMgr->AddLoader(g_pPropDataMgr);
    g_pNetDataMgr->Init();
    g_pAssetRootMgr->AddLoader(g_pNetDataMgr);
    g_pITZDataMgr->m_tree.AddNodeType<gdITZData>("gdITZData");                  // creator @ 0x82213260
    g_pShotDataMgr->AddNodeTypes();
    g_pLogicalClipDataMgr->AddNodeTypes();
    g_pAIDataMgr->RegisterNodeTypes();
    RegisterMessageSink(g_pStatsMgr, 0x17);
    g_pUnlockMgr->m_data.AddRuleNodeTypes();
    g_pUnlockMgr->m_data.AddGroupNodeTypes();
    g_pPortraits->CreateBuffers();
    g_pongMatchTiming->Reset();
    RegisterMessageSink(g_pTrainingSaveData);
    g_pReplayMgr->CreateThread();
}

/** gdGameData::LoadLevels @ 0x821C85D0 | size: 0x10 */
void gdGameData::LoadLevels() {
    g_pLevelDataManager->Load();
}

/** gdGameData::Load @ 0x821C85E0 | size: 0x334 (was atSingleton_vfn_3_85E0_1) */
void gdGameData::Load() {
    g_pVibMgr->Load();
    g_ballTuning->Load();
    g_pMotionRangeMgr->Load();
    g_pCharDataMgr->Load();
    g_pAssetRootMgr->LoadRoots();
    for (int i = 0; i < g_pCharDataMgr->m_count; ++i) {
        g_pCharDataMgr->m_ppCharacters[i]->FindLevels();
    }
    g_pShotDataMgr->Load();
    g_pLogicalClipDataMgr->Load();
    g_pITZDataMgr->Load();
    g_pAIDataMgr->Load();
    g_pStatsMgr->Load();
    g_pUnlockMgr->Load();

    m_bLevelForced = false;
    if (g_levelOption.IsSet()) {
        m_level = g_pLevelDataManager->FindLevel(g_levelOption.GetValue());
        m_bLevelForced = true;
    } else {
        m_level = kDefaultLevel;
    }
}

/** gdGameData::DeleteManagers @ 0x821C8918 | size: 0x56C (was pg_8918_gen) */
void gdGameData::DeleteManagers() {
    g_pReplayMgr->StopThread();
    g_pPortraits->Free();
    for (ControllerRecord& record : g_pInputDataMgr->m_records) {
        delete record.m_pUnk010;        // its destructor @ 0x821E0C38
    }

    Delete(g_pTrainingSaveData);
    Delete(g_pTourneySaveData);
    Delete(g_pPortraits);
    Delete(g_pongMatchTiming);
    Delete(g_pUnlockMgr);
    Delete(g_pCheatMgr);
    Delete(g_pStatsMgr);
    Delete(g_pAIDataMgr);
    Delete(g_pITZDataMgr);
    Delete(g_pOptionsData);
    Delete(g_pLogicalClipDataMgr);
    Delete(g_pShotDataMgr);
    Delete(g_pReplayMgr);
    Delete(g_pActiveCamera);
    Delete(g_pNetDataMgr);
    Delete(g_pPropDataMgr);
    Delete(g_pLevelDataManager);
    Delete(g_pCharDataMgr);
    Delete(g_pBallPredictManager);
    Delete(g_gameBallStatePtr);
    Delete(g_pTableDims);
    Delete(g_pMotionRangeMgr);
    Delete(g_ballTuning);
    Delete(g_pVibMgr);
    Delete(g_pInputDataMgr);
    Delete(g_pZoneSequences);           // an array, but it was made without a count
    Delete(g_pAssetRootMgr);
}
