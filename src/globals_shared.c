/**
 * globals_shared.c - Globals that several areas share
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Initial values are those of the executable's image. Where the sources know
 * one object by several names, TT_SAME_OBJECT gives every name the same
 * storage, so a write through one name is seen through the others.
 */

#include <stddef.h>
#include <stdint.h>

#include "tt_symbol_alias.h"

#define TT_ALIGN16 __attribute__((aligned(16)))

// ============================================================================
// Player, ball and swing queue.
// ============================================================================

TT_ALIGN16 uint8_t g_recoveryPlayback[2 * 0x50] = {0};  // @ 0x82619990  one record per player
TT_SAME_OBJECT(lbl_82619990, g_recoveryPlayback);
int32_t g_unk825C9A2C = -1;  // @ 0x825C9A2C
TT_SAME_OBJECT(lbl_825C9A2C, g_unk825C9A2C);
const float g_columnSpeeds[3] = {5.0f, 1e+01f, 15.0f};  // @ 0x825C76DC
void* g_pongMatchTiming = NULL;  // @ 0x8271A2E8
uint32_t g_gameBallStatePtr = 0u;  // @ 0x8271A2F4  guest address
void* g_pGlobalClock = NULL;  // @ 0x8271A304
void* g_pCamShotMgr = NULL;  // @ 0x8271A318  the camera shot manager
void* g_pMatchConfig = NULL;  // @ 0x8271A32C  the active camera record
int32_t g_currentInputSlot = 0;  // @ 0x82606578
TT_ALIGN16 float g_gridCellOffset[4] = {0};  // @ 0x82606720
float g_blendCurveOffset = 0.01f;  // @ 0x825C8078
TT_SAME_OBJECT(lbl_825C8078, g_blendCurveOffset);
float g_swingSlotGridDefault = 0.001f;  // @ 0x825CAF7C
TT_ALIGN16 float g_unk825CBCE0[4] = {0.0f, -9.8f, 0.0f, 0.0f};  // @ 0x825CBCE0  gravity, set by a static initialiser
uint32_t g_replayStateData[5] = {0x8203CD10u, 0u, 0u, 0u, 0u};  // @ 0x825CB3C0  first word is a guest vtable
float g_inputScoreByPlayer[2] = {0};  // @ 0x825EAB40
TT_ALIGN16 uint8_t lbl_8261A3D0[2 * 0x1A0] = {0};  // @ 0x8261A3D0  hit record per player
TT_SAME_OBJECT(g_playerShots, lbl_8261A3D0);
TT_SAME_OBJECT(g_ballSplashArray, lbl_8261A3D0);
TT_SAME_OBJECT(g_playerDataArray2, lbl_8261A3D0);
void* g_phSimulatorPtr = NULL;  // @ 0x825F5BD0
uint32_t g_pairBroadphaseScratch[0x42B8 / 4] = {
    [0x1088] = 0x3F800000u, [0x108D] = 0x3F800000u, [0x1092] = 0x3F800000u, [0x1098] = 0x3F800000u, [0x109D] = 0x3F800000u, [0x10A2] = 0x3F800000u,
};  // @ 0x825CBCF0  pongImpactList; two identity matrices
TT_ALIGN16 float g_unk82619D00[4] = {0};  // @ 0x82619D00
uint8_t g_unk8260648C = 0;  // @ 0x8260648C
uint8_t g_pongBallHitDataIsServe = 0;  // @ 0x8260648D
uint32_t g_activeBallNodePtr = 0u;  // @ 0x82606570  guest address
TT_ALIGN16 float g_kCourtBoxInnerMax[4] = {0};        // @ 0x82607230
TT_ALIGN16 float g_kCourtBoxInnerMin[4] = {0};        // @ 0x82607240
TT_ALIGN16 float g_kCourtBoxOuterMax[4] = {0};        // @ 0x82607220
TT_ALIGN16 float g_kCourtBoxOuterMin[4] = {0};        // @ 0x82607210
float g_ballHitTime = 0.0f;  // @ 0x8260657C
float lbl_82606574 = 0.0f;  // @ 0x82606574  time from which ball samples are kept, see 0x82282A50

// ============================================================================
// Match, network and front end.
// ============================================================================

uint32_t g_prngState[2] = {1u, 0x00010001u};  // @ 0x825CA2C8  multiply-with-carry state: value, carry
TT_SAME_OBJECT(g_randomState, g_prngState);
void* g_pReplayMgr = NULL;  // @ 0x8271A2EC  game data; some users read a guest address
void* g_pSceneGraph = NULL;  // @ 0x8271A820  the sgSceneGraph
void* g_pCharEmotionManager = NULL;  // @ 0x8271A2F0
void* g_pBallPredictManager = NULL;  // @ 0x8271A2F8
void* g_pPostPointMgr = NULL;  // @ 0x8271A2FC
void* g_pIntensityMgr = NULL;  // @ 0x8271A308
void* g_pMotionRangeMgr = NULL;  // @ 0x8271A30C
void* g_pITZDataMgr = NULL;  // @ 0x8271A39C  gdITZDataMgr
void* g_pLevelDataManager = NULL;  // @ 0x8271A310  levels
void* g_pShotDataMgr = NULL;  // @ 0x8271A314  gdShotDataMgr: cameras, views, shots and shot sets
void* g_pLogicalClipDataMgr = NULL;  // @ 0x8271A380  gdLogicalClipDataMgr: graphs of cameras
void* g_pInputDataMgr = NULL;  // @ 0x8271A31C  controller records
void* g_pScreenTransitions = NULL;  // @ 0x8271A320  pongScrnTransitionMgr
void* g_pStatsMgr = NULL;   // @ 0x8271A324
void* g_pPongNet = NULL;    // @ 0x8271A328
void* g_pAIDataMgr = NULL;        // @ 0x8271A330
void* g_pTournamentData = NULL;  // @ 0x8271A334
void* g_pDialogManager = NULL;  // @ 0x8271A33C
void* g_pCutScenePlayer = NULL;  // @ 0x8271A340
void* g_pCutSceneManager = NULL;  // @ 0x8271A824
void* g_pUnlockMgr = NULL;  // @ 0x8271A34C  unlock manager
void* g_pSaveFile = NULL;  // @ 0x8271A350  a pongSaveFile
int32_t g_pausingPlayer = -1;  // @ 0x825C478C  who opened the pause menu
uint8_t g_unk825C5F20 = 0;  // @ 0x825C5F20
void* g_pCtxManager = NULL;  // @ 0x8271A358
void* g_pTrainingSaveData = NULL;  // @ 0x8271A35C  a gdTrainingSaveData
void* g_pAssetRootMgr = NULL;  // @ 0x8271A7CC  a gdAssetRootMgr
void* g_pPropDataMgr = NULL;  // @ 0x8271A7D0  a gdPropDataMgr
void* g_pNetDataMgr = NULL;  // @ 0x8271A7D4  a gdNetDataMgr
void* g_pTourneySaveData = NULL;  // @ 0x8271A348  a gdTourneySaveData
void* g_pInlineCinematics = NULL;  // @ 0x82606424  pongInlineCinematics
void* g_pOptionsData = NULL;  // @ 0x8271A364  options; +0x34 is the language
void* g_pongSinglesMatchCtx = NULL;  // @ 0x8271A3D0
float   g_postPointDelay = 1.0f;       // @ 0x825C9A18  seconds that the state after a point takes
float   g_pointEndTimeLeft = -1.0f;    // @ 0x825C9A1C  of the match, when the point ended; -1 without a limit
float   g_replayRequestTime = -1.0f;   // @ 0x825C9A20  match time of the last replay request
uint8_t g_isLet = 0;                   // @ 0x826063A2  the serve is repeated, nobody gets a point
void* lbl_8260639C = NULL;  // @ 0x8260639C  gmLogic of the running match, may be null
void* g_pGameData = NULL;      // @ 0x825EAB28  match settings
void* g_pShell = NULL;        // @ 0x825EAB30
void* g_pLevelMgr = NULL;   // @ 0x82606564
void* lbl_826065E4 = NULL;  // @ 0x826065E4  physics level; some users read a guest address
TT_SAME_OBJECT(g_playerManagerPtr, lbl_826065E4);
TT_SAME_OBJECT(g_player_manager_ptr, lbl_826065E4);
void* g_pCameraMgr = NULL;  // @ 0x8260641C  camera manager
uint8_t lbl_8260637A = 0;  // @ 0x8260637A
void* g_pBallRobot = NULL;  // @ 0x826063A4
uint8_t lbl_82606419 = 0;  // @ 0x82606419
const char* lbl_82606420 = NULL;  // @ 0x82606420  the condition of a camera graph that was just used
void* g_pDrawBucketManager = NULL;  // @ 0x826064F4
void* lbl_82606600 = NULL;  // @ 0x82606600
TT_SAME_OBJECT(g_globalStreamer, lbl_82606600);
uint8_t lbl_8260660D = 0;  // @ 0x8260660D
TT_SAME_OBJECT(g_flashLoadUnk1C, lbl_8260660D);
void* g_pLightShaftMgr = NULL;  // @ 0x82606684
void* g_pLightGlowMgr = NULL;  // @ 0x82606688
void* g_pAmbientMgr = NULL;  // @ 0x8260668C  bystander manager
uint8_t lbl_825C40FF = 1;  // @ 0x825C40FF
int32_t lbl_825EB97C = 0;  // @ 0x825EB97C  number of open 2D passes
float g_swingPracticeFadeTime = 0.5f;  // @ 0x825C9A28
int32_t g_grmMemExportFrameCount = 3;  // @ 0x825C9A6C  copies of the vertices that shaders write to memory
TT_SAME_OBJECT(g_renderClearRingDivisor, g_grmMemExportFrameCount);
TT_SAME_OBJECT(g_dynamicBufferCount, g_grmMemExportFrameCount);
const int32_t g_defaultSlotCharacters[2] = {4, 3};  // @ 0x825C76EC
uint32_t g_exitPostGameMsgClassId = 0xFFFFFFFFu;  // @ 0x825D1218
int32_t g_charViewScreenVersion = 0;  // @ 0x82606534
int32_t g_bootScreenVersion = 0;  // @ 0x82606528
int32_t g_legalScreenVersion = 0;  // @ 0x8260652C
int32_t g_creditsScreenVersion = 0;  // @ 0x82606520
int32_t g_loadingScreenVersion = 0;  // @ 0x8260651C
int32_t g_pauseMenuVersion = 0;  // @ 0x82606510
int32_t g_matchHudVersion = 0;   // @ 0x82606518  "HUD" in versions.xml
int32_t g_dialogMenuVersion = 0;  // @ 0x82606514
int32_t g_frontEndVersion = 0;  // @ 0x8260650C
int32_t g_levelVersion = 0;  // @ 0x826064F8
int32_t g_leaderboardVersion = 0;  // @ 0x82606524
int32_t g_listHudVersion = 0;  // @ 0x82606544
int32_t g_trainingPopUpVersion = 0;  // @ 0x82606538
int32_t g_trainingHudVersion = 0;  // @ 0x8260653C
int32_t g_shellHudVersion = 0;  // @ 0x8260654C
int32_t g_controllerHudVersion = 0;  // @ 0x82606550
int32_t g_unlocksHudVersion = 0;  // @ 0x82606554
void* g_flashCommandHandler = NULL;  // @ 0x826066D4
void* g_pHudDialog = NULL;  // @ 0x82606628
void* g_pStatsContext = NULL;  // @ 0x8260662C
uint8_t g_bServeMeterLeft = 0;  // @ 0x8261A4D7
void* g_pAudioManager = NULL;    // @ 0x82606410  sound manager
uint32_t g_assetManager[0x608 / 4] = {0};  // @ 0x825D0080  fiAssetManager: 4 roots and 8 folders of 0x80 bytes, folder depth, number of roots
TT_ALIGN16 uint32_t lbl_8261A0C0[4] = {0};  // @ 0x8261A0C0
TT_SAME_OBJECT(g_msgSinkTemplate, lbl_8261A0C0);
TT_SAME_OBJECT(g_sceneResetMatrix, lbl_8261A0C0);
TT_SAME_OBJECT(g_defaultViewportRect, lbl_8261A0C0);

// ============================================================================
// Drills.
// ============================================================================

void* g_pTrainingHud = NULL;  // @ 0x82606614
void* g_pTableTargets = NULL;  // @ 0x826063A8
TT_ALIGN16 uint32_t g_tableTargetAreas[9 * 0x20 / 4] = {0};  // @ 0x82617C90
int32_t g_tableTargetActive[9] = {0};  // @ 0x825EB280
float g_tableTargetMargin = 0.0f;  // @ 0x8271A360
int32_t g_tableTargetSetCount = 0;  // @ 0x826063AC

// ============================================================================
// Animation and characters.
// ============================================================================

uint8_t g_useDebugRestMatrix = 0;  // @ 0x82606327
TT_ALIGN16 float g_debugRestMatrix[16] = {0};  // @ 0x82606910
TT_ALIGN16 uint8_t lbl_825C5EC8[0x60] = {
    0, 0, 0, 0, 0, 0, 0, 8, 0, 1, 0, 0,
    0, 0, 0, 0x0D, 0, 1, 0, 0, 0, 0, 0, 9,
    0, 1, 0, 0, 0, 0, 0, 0x0A, 0, 1, 0, 0,
    0, 0, 0, 0x0B, 0, 1, 0, 0, 0, 0, 0, 0x0E,
    0, 0, 0, 0, 0, 0, 0, 0x0C, 0, 1, 0, 0,
    0, 0, 0, 0x0F, 0, 1, 0, 0, 0, 0, 0, 0x10,
    0, 1, 0, 0, 0, 0, 0, 0x11, 0, 1, 0, 0,
    0, 0, 0, 0x12, 0, 0, 0, 0, 0, 0, 0, 0x13,
};  // @ 0x825C5EC8
TT_ALIGN16 uint32_t g_ioPads[4 * 0x24 / 4] = {0};  // @ 0x82619AF0  rage::ioPad per controller
TT_SAME_OBJECT(lbl_82619AF0, g_ioPads);
void* g_animState = NULL;  // @ 0x826063C4

void* g_parManager = NULL;  // @ 0x8271A374  rage::parManager

// ============================================================================
// Physics.
// ============================================================================

uint16_t g_phDefaultPropertyFlags = 0;  // @ 0x826065E8
uint8_t g_phBoundRefCounting = 0;  // @ 0x826064E1
uint8_t g_physicsDisabled = 0;  // @ 0x826064E0
void* g_phArchetypeMgr = NULL;  // @ 0x826065EC
float g_phDefaultDensity = 0.3f;  // @ 0x825C4890
float g_phRangeFactor = 1.2f;  // @ 0x825C5834
uint32_t g_phCollisionFlags = 0xFFFFFFFFu;  // @ 0x825C48E8
TT_ALIGN16 const float g_identityQuatPose[8] = {0.0f, 0.0f, 0.0f, 1.0f};  // @ 0x825CB850  no rotation, no offset
TT_ALIGN16 const float g_phVectorOne[4] = {1.0f, 1.0f, 1.0f, 0.0f};  // @ 0x825CB7C0
TT_ALIGN16 uint32_t g_audioLock[4] = {0};  // @ 0x825E7870  phAudioLock
uint8_t g_audioAllocator[4] = {0};  // @ 0x825E7888
TT_ALIGN16 uint32_t g_audioCriticalSection[8] = {0x82003DC4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};  // @ 0x825B2320  guest vtable, then the critical section
const uint32_t g_audioSampleSizes[3] = {4u, 2u, 1u};  // @ 0x82005C78
TT_ALIGN16 const uint32_t g_phStateTransitionTable[120] = {
    0x82473090u, 0x82473488u, 0x82473790u, 0x82473B08u, 0x82473F98u, 0x82474588u,
    0x82474A20u, 0x82474D60u, 0x82475150u, 0x824756C0u, 0x82475DD8u, 0x82476260u,
    0x824765B0u, 0x824769F0u, 0x82476FD8u, 0u, 0u, 0u,
    0u, 0u, 0x82477798u, 0x82477928u, 0x82477A38u, 0x82477B58u,
    0x82477C90u, 0x82477DE0u, 0x82477FF8u, 0x82478128u, 0x82478280u, 0x82478420u,
    0x82478610u, 0x82478808u, 0x82478938u, 0x82478A90u, 0x82478C30u, 0u,
    0u, 0u, 0u, 0u, 0x82478E20u, 0x82479110u,
    0x82479258u, 0x824793C8u, 0x82479580u, 0x82479790u, 0x82479CE8u, 0x82479EC0u,
    0x8247A130u, 0x8247A4D0u, 0x8247A9B8u, 0x8247AF10u, 0x8247B0E8u, 0x8247B360u,
    0x8247B710u, 0u, 0u, 0u, 0u, 0u,
    0x82473090u, 0x8247BC20u, 0x8247BD00u, 0x8247BDE0u, 0x8247BEC0u, 0x82474588u,
    0x8247BFA0u, 0x8247C080u, 0x8247C160u, 0x8247C240u, 0x82475DD8u, 0x8247C320u,
    0x8247C400u, 0x8247C4E0u, 0x8247C5C0u, 0u, 0u, 0u,
    0u, 0u, 0x82477798u, 0x8247C6A0u, 0x8247C880u, 0x82477B58u,
    0x8247CAB0u, 0x82477DE0u, 0x8247CDF8u, 0x8247D030u, 0x82478280u, 0x8247D280u,
    0x82478610u, 0x8247D600u, 0x82478938u, 0x82478A90u, 0x82478C30u, 0u,
    0u, 0u, 0u, 0u, 0x82478E20u, 0x8247D8F0u,
    0x82479258u, 0x824793C8u, 0x82479580u, 0x82479790u, 0x8247DB78u, 0x82479EC0u,
    0x8247A130u, 0x8247A4D0u, 0x8247A9B8u, 0x8247DE40u, 0x8247B0E8u, 0x8247B360u,
    0x8247B710u, 0u, 0u, 0u, 0u, 0u,
};  // @ 0x82006AF8  guest function addresses
int32_t g_loadedTristripCount = 0;  // @ 0x825EB18C
int32_t g_loadedVertexCount = 0;  // @ 0x825EAB84
void* g_phShadowState = NULL;  // @ 0x826063C8
void* g_pShadowMap = NULL;  // @ 0x825EB2FC  pongShadowMap

// ============================================================================
// Graphics.
// ============================================================================

void* g_binkVideoPlayer = NULL;  // @ 0x825EB988  the graphics device
TT_SAME_OBJECT(g_renderStateDevice, g_binkVideoPlayer);
TT_SAME_OBJECT(g_pGrcDeviceObj, g_binkVideoPlayer);
TT_SAME_OBJECT(g_pD3DDevice, g_binkVideoPlayer);
void* g_grcRenderObjects[2] = {0};  // @ 0x82617E60
void* g_pGrcTextureCache = NULL;  // @ 0x825EBC40
void* g_pGrcDeviceAlt = NULL;  // @ 0x825EBA9C
void* g_grcTextureDevice = NULL;  // @ 0x825EBA18
uint32_t g_grcFormatId = 0u;  // @ 0x825E9070
void* g_pStringTexture = NULL;  // @ 0x82606400  the only texture of the factory without a device
void* g_locomotionAnimInstance = NULL;  // @ 0x8271A378  in fact the current texture dictionary
TT_SAME_OBJECT(g_pTextureDictionary, g_locomotionAnimInstance);
int32_t g_screenWidth = 1;   // @ 0x825C9014
TT_SAME_OBJECT(lbl_825C9014, g_screenWidth);
int32_t g_screenHeight = 1;  // @ 0x825C9018
const float g_grcRenderTargetDefaultLOD = 0.0f;  // @ 0x8202D110
TT_SAME_OBJECT(kFloatZero, g_grcRenderTargetDefaultLOD);
const uint32_t g_renderStateOffsets[31] = {
    0x00000028u, 0x00000034u, 0x00000030u, 0x00000060u, 0x00000048u, 0x0000004Cu,
    0x00000038u, 0x0000002Cu, 0x00000064u, 0x00000068u, 0x0000003Cu, 0x0000006Cu,
    0x00000074u, 0x00000078u, 0x0000007Cu, 0x00000080u, 0x00000084u, 0x00000088u,
    0x0000008Cu, 0x000000D4u, 0x00000050u, 0u, 4u, 8u,
    0x0000000Cu, 0x00000010u, 0x00000014u, 0x00000018u, 0x0000001Cu, 0x00000020u,
    0x00000024u,
};  // @ 0x825C8ED8
uint32_t g_renderStateCache[87 * 2] = {
    0x00000028u, 1u, 0x00000034u, 0u, 0x00000030u, 1u,
    0x00000060u, 0u, 0x00000048u, 1u, 0x0000004Cu, 0u,
    0x00000038u, 6u, 0x0000002Cu, 3u, 0x00000064u, 0u,
    0x00000068u, 7u, 0x0000003Cu, 0u, 0x0000006Cu, 0u,
    0x00000074u, 0u, 0x00000078u, 0u, 0x0000007Cu, 0u,
    0x00000080u, 7u, 0x00000084u, 0u, 0x00000088u, 0xFFFFFFFFu,
    0x0000008Cu, 0xFFFFFFFFu, 0x000000F4u, 0u, 0x000000F8u, 0u,
    0x000000FCu, 0u, 0x00000100u, 0u, 0x00000104u, 0u,
    0x00000108u, 0u, 0x0000010Cu, 0u, 0x00000110u, 0u,
    0x000000ACu, 0u, 0x000000B0u, 0x3F800000u, 0x000000B4u, 0x3F800000u,
    0x000000B8u, 0u, 0x000000C0u, 1u, 0x000000C4u, 0xFFFFFFFFu,
    0x000000BCu, 0x42800000u, 0x000000D4u, 0x0000000Fu, 0x00000050u, 0u,
    0x000000C8u, 0u, 0x000000CCu, 0u, 0x000000ECu, 0x3F800000u,
    0x000000F0u, 0x3F800000u, 0x00000070u, 0u, 0x00000090u, 0u,
    0x00000094u, 0u, 0x00000098u, 0u, 0x0000009Cu, 7u,
    0x000000A0u, 0u, 0x000000A4u, 0xFFFFFFFFu, 0x000000A8u, 0xFFFFFFFFu,
    0x000000D8u, 0x0000000Fu, 0x000000DCu, 0x0000000Fu, 0x000000E0u, 0x0000000Fu,
    0x00000044u, 0xFFFFFFFFu, 0x000000E4u, 0u, 0x000000D0u, 0u,
    0x00000114u, 0u, 0x00000118u, 0u, 0x0000011Cu, 0u,
    0x00000120u, 0u, 0x00000124u, 0u, 0x00000128u, 0u,
    0x0000012Cu, 0u, 0x00000130u, 0u, 0x00000040u, 0u,
    0x00000054u, 1u, 0x00000058u, 0u, 0x0000005Cu, 0u,
    0x00000134u, 1u, 0x00000138u, 0u, 0x0000013Cu, 0u,
    0x00000140u, 0u, 0x00000144u, 0u, 0x00000148u, 0u,
    0x000000E8u, 1u, 0x0000014Cu, 0u, 0x00000150u, 0x0000FFFFu,
    0x00000154u, 0u, 0x00000158u, 0x00000087u, 0x0000015Cu, 0x40000000u,
    0x00000160u, 0x40000000u, 0x00000164u, 0x3F800000u, 0x00000168u, 0x3F800000u,
    0x0000016Cu, 0u, 0x00000170u, 0u, 0x00000174u, 0u,
    0x00000178u, 0u, 0x0000017Cu, 0u, 0x00000180u, 0u,
};  // @ 0x825B1F90  device offset, value
// Sampler, state and value.
struct { uint16_t sampler, state; uint32_t value; } g_samplerStateCache[20] = {
    {0, 0x00, 0u},
    {0, 0x04, 0u},
    {0, 0x08, 0u},
    {0, 0x0C, 0u},
    {0, 0x10, 0u},
    {0, 0x14, 0u},
    {0, 0x18, 2u},
    {0, 0x1C, 0u},
    {0, 0x20, 0u},
    {0, 0x24, 1u},
    {0, 0x28, 0u},
    {0, 0x2C, 0u},
    {0, 0x30, 0u},
    {0, 0x34, 13u},
    {0, 0x38, 0u},
    {0, 0x3C, 0u},
    {0, 0x40, 0u},
    {0, 0x44, 0u},
    {0, 0x48, 0u},
    {0, 0x4C, 1u},
};  // @ 0x825B2248
uint32_t g_grmShaderFx_flushRequired = 0u;  // @ 0x825EBB1C
uint32_t g_grmShaderFx_forceResetFlag = 0u;  // @ 0x825EBAB4
int32_t g_grcFrameCounter = 1;  // @ 0x825C9010

// ============================================================================
// C++ type descriptors (guest vtable, zero, mangled name). Only their addresses are used.
// ============================================================================

const uint8_t lbl_825D2C78[0x1C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x42, 0x6F, 0x75, 0x6E, 0x64, 0x40, 0x72, 0x61, 0x67, 0x65,
    0x40, 0x40, 0, 0,
};  // @ 0x825D2C78  .?AVphBound@rage@@
const uint8_t lbl_825D2C94[0x24] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x42, 0x6F, 0x75, 0x6E, 0x64, 0x43, 0x6F, 0x6D, 0x70, 0x6F,
    0x73, 0x69, 0x74, 0x65, 0x40, 0x72, 0x61, 0x67, 0x65, 0x40, 0x40, 0,
};  // @ 0x825D2C94  .?AVphBoundComposite@rage@@
const uint8_t lbl_825D43D0[0x20] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x67, 0x41, 0x73, 0x73, 0x65, 0x74, 0x42, 0x61, 0x73, 0x65, 0x40,
    0x72, 0x61, 0x67, 0x65, 0x40, 0x40, 0, 0,
};  // @ 0x825D43D0  .?AVpgAssetBase@rage@@
const uint8_t lbl_825D43F0[0x20] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x66, 0x72, 0x61, 0x67, 0x54, 0x79, 0x70, 0x65, 0x53, 0x74, 0x75, 0x62,
    0x40, 0x72, 0x61, 0x67, 0x65, 0x40, 0x40, 0,
};  // @ 0x825D43F0  .?AVfragTypeStub@rage@@
const uint8_t lbl_825D4520[0x24] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x49, 0x6E, 0x73, 0x74, 0x42, 0x65, 0x68, 0x61, 0x76, 0x69,
    0x6F, 0x72, 0x40, 0x72, 0x61, 0x67, 0x65, 0x40, 0x40, 0, 0, 0,
};  // @ 0x825D4520  .?AVphInstBehavior@rage@@
const uint8_t lbl_825D4544[0x1C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x52, 0x6F, 0x70, 0x65, 0x40, 0x72, 0x61, 0x67, 0x65, 0x40,
    0x40, 0, 0, 0,
};  // @ 0x825D4544  .?AVphRope@rage@@
const uint8_t lbl_825D4740[0x20] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x43, 0x6F, 0x6C, 0x6C, 0x69, 0x64, 0x65, 0x72, 0x40, 0x72,
    0x61, 0x67, 0x65, 0x40, 0x40, 0, 0, 0,
};  // @ 0x825D4740  .?AVphCollider@rage@@
const uint8_t lbl_825D4760[0x2C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x41, 0x72, 0x74, 0x69, 0x63, 0x75, 0x6C, 0x61, 0x74, 0x65,
    0x64, 0x43, 0x6F, 0x6C, 0x6C, 0x69, 0x64, 0x65, 0x72, 0x40, 0x72, 0x61,
    0x67, 0x65, 0x40, 0x40, 0, 0, 0, 0,
};  // @ 0x825D4760  .?AVphArticulatedCollider@rage@@
TT_SAME_OBJECT(g_type_phBound, lbl_825D2C78);
const uint8_t lbl_825D2CB8[0x1C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x49, 0x6E, 0x73, 0x74, 0x40, 0x72, 0x61, 0x67, 0x65, 0x40,
    0x40, 0, 0, 0,
};  // @ 0x825D2CB8  .?AVphInst@rage@@
const uint8_t lbl_825D2CD4[0x20] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x6F, 0x6E, 0x67, 0x42, 0x61, 0x6C, 0x6C, 0x49, 0x6E, 0x73, 0x74,
    0x61, 0x6E, 0x63, 0x65, 0x40, 0x40, 0, 0,
};  // @ 0x825D2CD4  .?AVpongBallInstance@@
const uint8_t g_type_phBoundSphere[0x24] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x42, 0x6F, 0x75, 0x6E, 0x64, 0x53, 0x70, 0x68, 0x65, 0x72,
    0x65, 0x40, 0x72, 0x61, 0x67, 0x65, 0x40, 0x40, 0, 0, 0, 0,
};  // @ 0x825DE100  .?AVphBoundSphere@rage@@
const uint8_t g_type_phBoundGeometry[0x24] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x70, 0x68, 0x42, 0x6F, 0x75, 0x6E, 0x64, 0x47, 0x65, 0x6F, 0x6D, 0x65,
    0x74, 0x72, 0x79, 0x40, 0x72, 0x61, 0x67, 0x65, 0x40, 0x40, 0, 0,
};  // @ 0x825DE1A4  .?AVphBoundGeometry@rage@@
const uint8_t lbl_825E0A04[0x24] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x53, 0x69, 0x6E, 0x67, 0x6C, 0x65, 0x73, 0x4E, 0x65, 0x74, 0x77, 0x6F, 0x72,
    0x6B, 0x43, 0x6C, 0x69, 0x65, 0x6E, 0x74, 0x40, 0x40, 0, 0,
};  // @ 0x825E0A04  .?AVSinglesNetworkClient@@
const uint8_t lbl_825E0AFC[0x2C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x50, 0x6F, 0x6E, 0x67, 0x4E, 0x65, 0x74, 0x47, 0x61, 0x6D, 0x65, 0x4D,
    0x6F, 0x64, 0x65, 0x43, 0x6F, 0x6F, 0x72, 0x64, 0x69, 0x6E, 0x61, 0x74,
    0x6F, 0x72, 0x40, 0x40, 0, 0, 0, 0,
};  // @ 0x825E0AFC  .?AVPongNetGameModeCoordinator@@
const uint8_t lbl_825E0B54[0x2C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x50, 0x6F, 0x6E, 0x67, 0x4E, 0x65, 0x74, 0x52, 0x6F, 0x75, 0x6E, 0x64,
    0x52, 0x6F, 0x62, 0x69, 0x6E, 0x43, 0x6F, 0x6F, 0x72, 0x64, 0x69, 0x6E,
    0x61, 0x74, 0x6F, 0x72, 0x40, 0x40, 0, 0,
};  // @ 0x825E0B54  .?AVPongNetRoundRobinCoordinator@@
const uint8_t lbl_825DEEB0[0x1C] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x73, 0x6E, 0x47, 0x61, 0x6D, 0x65, 0x72, 0x40, 0x72, 0x61, 0x67, 0x65,
    0x40, 0x40, 0, 0,
};  // @ 0x825DEEB0  .?AVsnGamer@rage@@
const uint8_t lbl_825DEECC[0x14] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x47, 0x61, 0x6D, 0x65, 0x72, 0x40, 0x40, 0,
};  // @ 0x825DEECC  .?AVGamer@@
const uint8_t lbl_825DEE1C[0x24] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x4C, 0x6F, 0x67, 0x69, 0x63, 0x4E, 0x65, 0x74, 0x77, 0x6F, 0x72, 0x6B,
    0x43, 0x6C, 0x69, 0x65, 0x6E, 0x74, 0x40, 0x40, 0, 0, 0, 0,
};  // @ 0x825DEE1C  .?AVLogicNetworkClient@@
const uint8_t lbl_825DEE40[0x28] = {
    0x82, 0, 0x14, 0xC8, 0, 0, 0, 0, 0x2E, 0x3F, 0x41, 0x56,
    0x53, 0x70, 0x65, 0x63, 0x74, 0x61, 0x74, 0x6F, 0x72, 0x4E, 0x65, 0x74,
    0x77, 0x6F, 0x72, 0x6B, 0x43, 0x6C, 0x69, 0x65, 0x6E, 0x74, 0x40, 0x40,
    0, 0, 0, 0,
};  // @ 0x825DEE40  .?AVSpectatorNetworkClient@@

// ============================================================================
// The clock of the game, a rage::sysTimeManager (rage/time_manager.hpp). The parts also have names of their own.
// ============================================================================
TT_ALIGN16 float lbl_825CAEB8[24] = {
    -9.664726e-38f, 0.0f, 0.016666668f, 6e+01f,
    0.0f, 0.0f, 6e+01f, 0.016666668f,
    0.1f, 0.0001f, 0.0f, 1e-45f,
    2.3509887e-38f, 0.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.016666668f,
    1.0f, 0.016666668f, 0.016666668f, 0.0f,
};  // @ 0x825CAEB8
TT_SAME_OBJECT(g_timeManager, lbl_825CAEB8);
TT_PART_OF_OBJECT(g_cm_frameTime, lbl_825CAEB8, 0x08);  // @ 0x825CAEC0
TT_PART_OF_OBJECT(g_cm_frameRate, lbl_825CAEB8, 0x0C);  // @ 0x825CAEC4
TT_PART_OF_OBJECT(g_unk825CAEE0, lbl_825CAEB8, 0x28);   // @ 0x825CAEE0
TT_PART_OF_OBJECT(g_gameTime, lbl_825CAEB8, 0x14);  // @ 0x825CAECC
TT_PART_OF_OBJECT(g_cm_unwarpedFrameTime, lbl_825CAEB8, 0x54);  // @ 0x825CAF0C
TT_PART_OF_OBJECT(g_audRealFrameTime, lbl_825CAEB8, 0x54);  // @ 0x825CAF0C

// ============================================================================
// Queue of messages to the user interface @ 0x825F3864.
// ============================================================================

uint32_t g_messageSinkCount = 0;        // @ 0x825F3864
void*    g_messageSinks[256] = {0};     // @ 0x825F3868
uint32_t g_messageSinkGroups[256] = {0};  // @ 0x825F3968
uint8_t  g_messageSinkTargets[64] = {0};  // @ 0x825F3A68

// ============================================================================
// Match, serve meter and graphics.
// ============================================================================

uint32_t g_ballTuning = 0u;       // @ 0x8271A300  guest address
void* g_pMatchHud = NULL;         // @ 0x82606610
void* lbl_8271A398 = NULL;        // @ 0x8271A398  settings of the effects
float g_spinTilt = 0.0f;          // @ 0x82606498
float g_unk825C8104 = -3.40282347e+38f;  // @ 0x825C8104
uint8_t g_unk8260642F = 0;        // @ 0x8260642F
int32_t g_unk82606580 = 0;        // @ 0x82606580
int32_t g_unk8271A834 = 0;        // @ 0x8271A834
uint32_t g_grmMemExportFrame = 0u;  // @ 0x8260634C
TT_SAME_OBJECT(g_renderClearRingSaved, g_grmMemExportFrame);
uint32_t g_grmWriteFrame = 0u;  // @ 0x82606348  the frame whose vertices the CPU writes; the next g_grmMemExportFrame
TT_SAME_OBJECT(g_renderClearRingIdx, g_grmWriteFrame);
uint32_t g_unk_825B1F70 = 1u;     // @ 0x825B1F70

// ============================================================================
// Command line options: name, value and two more words.
// ============================================================================

const char* g_optionNoFace[4] = {"noface"};                    // @ 0x825C9EB0
const char* g_optionNoFaceBlink[4] = {"nofaceblink"};          // @ 0x825C9EC4
const char* g_optionNoFaceDelay[4] = {"nofacedelay"};          // @ 0x825C9ED8
const char* g_optionDebugFace[4] = {"debugface"};              // @ 0x825C9F00
const char* g_optionNoFaceAnim[4] = {"nofaceanim"};            // @ 0x825C9F14
const char* g_optionNoDeferredSwings[4] = {"nodeferredswings"};  // @ 0x825C9FA8
const char* g_optionNoPlayerDraw[4] = {"noplayerdraw"};        // @ 0x825C9F28
const char* g_optionNoHeadIk[4] = {"noheadik"};                // @ 0x825C9F3C
const char* g_optionDebugHeadIk[4] = {"debugheadik"};          // @ 0x825C9FBC
const char* g_optionDebugHeadXy[4] = {"debugheadxy"};          // @ 0x825C9FD0
const char* g_optionNoPonytail[4] = {"noponytail"};            // @ 0x825CAF68
const char* g_optionNoMultithreadFe[4] = {"nomultithreadfe"};  // @ 0x825D07F4
const char* g_optionAlwaysWriteStats[4] = {"alwayswritestats"};  // @ 0x825D0FC8
const char* g_optionNoDof[4] = {"nodof"};                      // @ 0x825CA360

// ============================================================================
// Heaps of a thread, while code replaces them for a short time.
// ============================================================================

uint32_t g_savedHeaps[8] = {0};  // @ 0x825EBCC0
int32_t  g_savedHeapCount = 0;   // @ 0x825EBCE0

const char* g_optionCamPrintDebug[4] = {"camprintdebug"};      // @ 0x825CA98C
const char* g_optionForceSpectator[4] = {"forcespectator"};    // @ 0x825D1768
const char* g_optionNoReplayTimeWarp[4] = {"noreplaytimewarp"};  // @ 0x825CA9B4

// ============================================================================
// Position of the mouse, which the console does not have.
// ============================================================================

int32_t g_mouseX = 0;                                       // @ 0x825F312C
int32_t g_mouseY = 0;                                       // @ 0x825F3138
// phContactGroups* of the simulator that is current; null without one.
void* g_phContactGroupsPtr = NULL;  // @ 0x825F5BD4

const char* g_optionRealTime[4] = {"realTime"};                // @ 0x825CBA20
uint8_t g_unk8260656C = 0;                                     // @ 0x8260656C  set by phDemoWorld::InitPhysics

// Slot in thread-local storage of the resource being loaded; 0 = not allocated yet.
uint32_t g_currentResourceMapSlot = 0;  // @ 0x825F5AA8

uint32_t g_emotePathBytes = 0;  // @ 0x82606344  total size of the paths of all emotes
// Object that loads and owns the curves of the ribbon bounds. Nothing in this game sets it.
uint32_t g_pCurveManager = 0;  // @ 0x8260666C

// ============================================================================
// Models.
// ============================================================================

void* g_pGrmOverrideShader = NULL;  // @ 0x82606350  grmShader* that draws everything instead of a model's own
TT_SAME_OBJECT(g_phShadowAtlasSlot, g_pGrmOverrideShader);

// ============================================================================
// Events.
// ============================================================================

// Parameters that the event players of a rage::fragTypeChild copy: an array of rage::atAny (items, count, capacity),
// a word that is not known and an array of names. Filled when the game starts.
uint32_t g_collisionEventParameters[5] = {0};  // @ 0x82617DC4
uint32_t g_breakEventParameters[5] = {0};      // @ 0x82617DB0
uint32_t g_pEventTypes = 0;                    // @ 0x8271A370  array of the types of events: evtType**, count, capacity

// Events of breakable objects that go on all the time (src/physics/frag_cache_setup.cpp)
uint32_t g_continuousEventParameters[5] = {0};  // @ 0x82619B80  filled at the start
int32_t  g_matrixEventParameter = 0;            // @ 0x825F33C8
