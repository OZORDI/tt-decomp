/**
 * globals.c — Global Variables Implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Global variables that no source file defines itself. See globals_shared.c for
 * those that several areas share.
 */

#include <stddef.h>
#include <stdint.h>
#include "globals.h"

// ============================================================================
// Graphics System
// ============================================================================

void* g_pGrcTextureFactory = NULL;

// ============================================================================
// Render Loop Globals
// ============================================================================

void* g_pMatchData = NULL;

// ============================================================================
// Display System
// ============================================================================

void* g_display_obj_ptr = NULL;

// ============================================================================
// UI System
// ============================================================================

void* g_pHudOverlay = NULL;

// ============================================================================
// Game State
// ============================================================================

uint8_t g_bInitComplete = 0;

// ============================================================================
// Camera System
// ============================================================================

void* g_pScreenCaptureMgr = NULL;       /* @ 0x8271A344, set at runtime */

// ============================================================================
// Player System Globals
// ============================================================================

void* g_pPlayerDataTable = NULL;

// ============================================================================
// Physics System Globals
// ============================================================================

uint32_t g_phFrameCounter = 1;      /* @ 0x825C4898 — per-tick ring cursor */
uint32_t g_phFrameIndex = 0;        /* @ 0x826065DC — rollback frame cursor */

// ============================================================================
// Matrix Comparison System
// ============================================================================

// Reference identity matrix @ 0x825CB800
const float g_identityMatrix[16] = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};

// ============================================================================
// CRT/Exit System Globals
// ============================================================================

uint8_t g_allocatorInitFlag = 0;

void** g_atexit_table_cur = NULL;
void** g_atexit_table_end = NULL;
void** g_exit_end = NULL;
void** g_exit_start = NULL;
void** g_on_exit_end = NULL;
void** g_on_exit_start = NULL;

uint8_t g_doexit_called = 0;
uint32_t g_doexit_flag = 0;
uint32_t g_doexit_type = 0;

// ============================================================================
// Credits/Dialog System Globals
// ============================================================================

uint8_t g_creditsRollVisible = 0;

// ============================================================================
// Threading Globals
// ============================================================================

void* g_threadpool_head = NULL;

// ============================================================================
// Misc Game Globals
// ============================================================================

uint8_t g_faceAnimDirty = 0;
float g_hitVectorFlip[4] = {0};  // @ 0x82606750 (vec4, zero in the image)

// ============================================================================
// Swing/Shot System Globals
// ============================================================================

uint32_t g_swingCountFlag = 0;
uint8_t g_swingInFlightFlag = 0;
float g_swingPhaseThreshold = 0.0f;
float g_recoveryTimerThreshold = 1.0f;  // @ 0x8202D108

// ============================================================================
// Physics Constants
// ============================================================================

float g_kOneMinusAlpha = 0.1f;  // @ 0x8202CFE8
float g_kSwingScaleFactor = 1.0f / 30.0f;  // @ 0x82079BB8
float g_kTicksPerSec = 2.0050125385751016e-05f;  // @ 0x8202D9A4 (1 / 49875)
float g_kZero = 0.0f;  // @ 0x8202D110

// ============================================================================
// Allocator Globals
// ============================================================================

void* g_sda_base = NULL;

// ============================================================================
// Globals merged from globals_linker.cpp
// ============================================================================

// Camera system
uint8_t  g_cameraResetFlag       = 0;         // @ 0x8260641A
int32_t  g_cameraState           = -1;        // @ 0x825C5EB8
float    g_cameraCounterLimit    = 99999.0f;  // @ 0x825C5EBC
float    g_cameraTimeLimit       = 99999.0f;  // @ 0x825C5EC0
float    g_cameraTransitionTime  = 0.0f;      // @ 0x826064BC
int32_t  g_cameraOnceTimerState  = 0;         // @ 0x826064C0
int32_t  g_cameraHitCount        = 0;         // @ 0x826064C4
float    g_cameraBallSpeedScale  = 0.0f;      // @ 0x826064C8
uint8_t  g_swapNearFar           = 0;         // @ 0x826064CC
uint8_t  g_cameraSideFlag0       = 0;         // @ 0x826064CD
uint8_t  g_cameraSideFlag1       = 0;         // @ 0x826064CE
uint32_t g_cameraShotMasks       = 0;         // @ 0x826064D0
float    g_cameraBallPosPrev[4]  = {0.0f};    // @ 0x82619AD0
float    g_cameraBallPos[4]      = {0.0f};    // @ 0x82619AE0
uint8_t  g_poiInFrustumPPBB      = 0;         // @ 0x825EDD3E
uint8_t  g_poiInFrustumPPB       = 0;         // @ 0x825EDD3F
uint8_t  g_poiInFrustumPPBA      = 0;         // @ 0x825EE294

// Network debug flag
uint8_t g_bNetworkDebugFlag = 0;           // @ 0x826065EB

// Creature manager
void* g_creatureManager = NULL;            // @ 0x826063B8

// Float constants (network / physics)
const float g_floatConstant4 = -11.85f;       // @ 0x825C7600

// Game data manager
void* g_pCharDataMgr       = NULL;         // @ 0x8271A2E4

// .rdata constants used by pong_player.cpp, named by address
const float  g_kFloatOne    = 1.0f;                    // @ 0x8202D108
const float  g_kFloatZero    = 0.0f;                   // @ 0x8202D110
const float  g_kFloatOneThirtieth   = 1.0f / 30.0f;    // @ 0x82079BB8
const float  g_kFloatMinusOne  = -1.0f;                // @ 0x825C5938

// Message sink
uint32_t      g_msgSinkBitfield      = 3;        // @ 0x825B0C30

// Network globals
uint32_t  g_netMessageHolderCount = 0;     // @ 0x826066A4
void*     g_pFragTuning           = NULL;  // @ 0x8271A36C  rage::fragTuning

// Network pointer globals
void*     g_pNetworkBase              = NULL;   // @ 0x8271A7B0
void*     g_pLiveManager             = NULL;    // @ 0x8271A7B0

// Pause flag
uint8_t g_pauseFlag = 0;                  // @ 0x82606670

// Physics system
void*  g_physicsSystem     = NULL;         // @ 0x82606568

// Render system
void* g_renderContext        = NULL;       // @ 0x826063D4

// Scene render objects
void* g_pPlayerMgr  = NULL;                // @ 0x82606430

// Scene graph type IDs
uint32_t g_sgNode_typeId       = 0x825C93D0; // @ 0x825C93D0
uint32_t g_sgRMDrawable_typeId = 0x825C2D78; // @ 0x825C2D78

// Vibration system
void*    g_pVibMgr        = NULL;          // @ 0x8271A3A8

// XEX exec info
void* g_xex_exec_info = NULL;             // @ 0x825E6E64
