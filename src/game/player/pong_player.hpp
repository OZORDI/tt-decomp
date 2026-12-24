/**
 * pong_player.hpp — pongPlayer class declaration (reconstructed)
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Reconstructed from:
 *   - Offset-frequency clustering (279 methods, 52k symbols)
 *   - Debug string field hints (Activate/Draw/Render/Process/Teleport/StartSwing/Deactivate)
 *   - Lifted method bodies (D550 through 7C78, Destroy/Reset/Update)
 *   - Caller names: pongPlayer_Update1, pongPlayer_StartSwing, pongPlayer_StartServe,
 *                   pongPlayerShaderParams_UpdateParams, ServeStartedMessage_5728
 *   - RAGE engine naming conventions (m_ prefix, PascalCase methods)
 *
 * ── Class hierarchy ───────────────────────────────────────────────────
 *
 *   atSingleton              (RAGE singleton base — ID, pool, ownership)
 *       └── pongPlayer       (table-tennis player: physics, input, swing AI)
 *
 * ── Architecture notes ────────────────────────────────────────────────
 *
 *  pongPlayer is a moderately large object (>500 bytes confirmed).  It acts
 *  as the outer shell for everything about a single player:
 *
 *     m_creature      +0x1C4  the body: instance, mover, skeleton and the
 *                             blenders (pongCreature::m_blender)
 *     m_inputSlotIdx  +0x1D0  slot of the player in the match, 0 or 1
 *     m_pActionState  +0x1F0  aiPlayer
 *
 * Field offsets are given beside each member below. They were read from the
 * original code; the few still unknown are named m_unkXX.
 *
 * The player state, the pongBlender of the creature, is typed as pongPlayer here
 * because the state queries were first written that way. It is a different object: its +0x04 and
 * the index of the player, and +0x20 to +0x50 are four frames of animation.
 *
 * ── Notes ─────────────────────────────────────────────────────────────
 *
 *   A swing is running while `!(phase >= end of the blend)`.  The PPC
 *   sequence is `fcmpu; blt L; li 1; bns done; L: li 0`, which yields
 *   `x >= y` with NaN giving 0; the cntlzw/rlwinm pair that follows negates it.
 *   A NaN therefore counts as running.  See pcrSwingBlender::IsRunning.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "rage/data/dat_base.hpp"

// Forward declarations
class fxHairGroup;
class fxTrail;
class gdGameData;
class pongRemotePlayer;  // game/network/pong_remote_player.hpp
struct aiPlayer;         // ai_player.hpp
struct pongSwingTracker;  // pong_player_internal.hpp
struct pongCreature;
struct pcrCreature;
struct pcrSwingBlender;
struct pcrJunkSwingBlender;  // anim/pcr_anim_blenders.hpp
struct pcrEmoteBlender;
struct pcrPostPointBlender;
struct vec3 {
    float x, y, z;
    float _pad;  // 16-byte aligned on PPC AltiVec
};
class fxBoobs;          // graphics/fx_body_springs.hpp
class fxReticle;        // graphics/fx_reticle.hpp
class fxStringGroup;    // graphics/fx_strings.hpp
struct pcrSwingSolver;  // anim/pcr_swing.hpp
struct pcrServeBlenderLayout;
struct pongBlender;

struct pongLocomotionController;

// ── Sub-struct: pcrServeBlenderLayout ────────────────────────────────────────
struct pcrServeBlenderLayout {
    uint32_t    m_unk00;         // +0x00
    int32_t     m_playerIndex;   // +0x04  bit number in the 0x1002 message mask
    void*       m_pCreature;     // +0x08  slot index at +0xCC
    void*       m_pServes;       // +0x0C  array of pcrServeData pointers
    uint16_t    m_serveCount;    // +0x10
    uint8_t     _pad12[2];       // +0x12
    void*       m_pAlternateServes;  // +0x14  array of pcrServeData pointers
    uint16_t    m_alternateServeCount; // +0x18
    uint8_t     _pad1A[10];      // +0x1A..+0x23
    void*       m_pServe; // +0x24  serve in progress, null when none
    int32_t     m_blend; // +0x28  index in the serve's list of blends, -1 when reset
    uint8_t     m_isWaiting;     // +0x2C  the serve may not start yet
    uint8_t     _pad2D[3];       // +0x2D..+0x2F
    float       m_startTime;     // +0x30  clock value when the clip started, -1 when reset
    uint8_t     _pad34[12];      // +0x34..+0x3F
    vec3        m_startPosition; // +0x40
    vec3        m_onRelease;     // +0x50  a netCallback: the ball leaves the hand
    vec3        m_isLockedCallback;  // +0x60  a netCallback: asks whether the serve is locked,
                                 //   see 0x820DD388 (kind at +0x6C)
    vec3        m_motion;        // +0x70  how far the clip moved the creature
    uint8_t     _pad80[40];      // +0x80..+0xA7
    float       m_previousPhase;  // +0xA8  before the last update
    float       m_phase; // +0xAC  0 to 1, 1 when the serve is over
    uint8_t     _padB0[24];      // +0xB0..+0xC7
    int32_t     m_fixedClip;     // +0xC8  -1 when reset
    uint32_t    m_unkCC;         // +0xCC
    uint32_t    m_fixedFrame;    // +0xD0
};

/** What pongPlayer_UpdateFootSounds knows of the two feet, left one first (pongPlayer +0x1918). */
struct pongFootSounds {
    int32_t m_isPlanted[2];             // +0x00  the foot is on the ground and nearly still
    float   m_previousPosition[2][4];   // +0x08
    float   m_previousDistance[2];      // +0x28  covered in the last step
    uint8_t m_wasSettled;               // +0x30  the locomotion alone moved the body in the last step
    float   m_lastSoundTime;            // +0x34

    void Reset() {
        for (int i = 0; i < 4; ++i)
            m_previousPosition[0][i] = m_previousPosition[1][i] = 0.0f;
        m_previousDistance[0] = 0.0f;
        m_isPlanted[0] = 1;
        m_previousDistance[1] = 0.0f;
        m_isPlanted[1] = 1;
        m_lastSoundTime = 0.0f;
        m_wasSettled = 0;
    }
};

struct pongPlayer;

/** The meter that a serve is loaded with. */
struct pongServeMeter {
    float   m_unk00;            // +0x00
    float   m_riseTimeLeft;     // +0x04
    float   m_riseTime;         // +0x08
    float   m_fallTimeLeft;     // +0x0C
    float   m_fallTime;         // +0x10
    float   m_stoppedValue;     // +0x14  0 to 100, 0 while it runs
    uint8_t _pad18[4];          // +0x18
    uint8_t m_isRising;         // +0x1C
    uint8_t m_isIdle;           // +0x1D
    uint8_t m_isStopRequested;  // +0x1E
    uint8_t m_isStopped;        // +0x1F
    uint8_t m_isUpdated;        // +0x20  set by every update
    uint8_t m_isStarted;        // +0x21
    uint8_t m_isWaitingForRelease;  // +0x22
    int32_t m_turnCount;        // +0x24  changes of direction
    float   m_difficulty;       // +0x28  0 to 1; makes the meter faster
    uint8_t m_stopsWhenFull;    // +0x2C  stops by itself at the end of the next fall
    float   m_fillTime;         // +0x30  the first five rises
    uint8_t m_isPrepared;       // +0x34  m_difficulty has been set
    float   m_speed;            // +0x38

    // Written out at every place in the original.
    /** Back to the state before a serve. m_isWaitingForRelease is left alone. */
    void Clear() {
        m_unk00 = 0.0f;
        m_riseTimeLeft = 0.0f;
        m_riseTime = 0.0f;
        m_fallTimeLeft = 0.0f;
        m_fallTime = 0.0f;
        m_stoppedValue = 0.0f;
        m_isRising = 0;
        m_isIdle = 1;
        m_isStopRequested = 0;
        m_isStopped = 0;
        m_isUpdated = 0;
        m_isStarted = 0;
        m_turnCount = 0;
        m_difficulty = 0.0f;
        m_stopsWhenFull = 0;
        m_fillTime = 0.0f;
        m_isPrepared = 0;
        m_speed = 0.0f;
    }
    /** Lets the meter run, 0.45 seconds up and as long down. */
    void Start() {
        Clear();
        m_unk00 = 0.9f;             // @ 0x825C4930
        m_riseTimeLeft = 0.45f;
        m_riseTime = 0.45f;
        m_fallTimeLeft = 0.45f;
        m_fallTime = 0.45f;
        m_isIdle = 0;
        m_isRising = 1;
        m_isStarted = 1;
    }

    float   GetSpeed(int32_t turnCount) const;  // @ 0x821A7BF8
    void    Stop();                             // @ 0x821A7E08
    float   GetValue() const;                   // @ 0x821A7F98
    /** @param isFull the serve has all the power it can get */
    void    Update(bool isFull);                // @ 0x821A7C60
};

/** Values for the shaders of a player. The two sources are not identified. */
struct pongPlayerShaderParams : rage::datBase {  // vtable @ 0x8203A8F8
    pongPlayer* m_player;       // +0x04
    const void* m_unk08;        // +0x08
    const void* m_unk0C;        // +0x0C
    uint8_t     m_isEnabled;    // +0x10
    uint8_t     _pad11[0x0F];   // +0x11
    int32_t     m_scaledSweatVar;  // +0x20  a grmShaderGroupVar that gets m_sweat times m_sweatScale; 0 = none
    int32_t     m_sweatVar;     // +0x24  one that gets m_sweat
    float       m_sweatScale;   // +0x28
    float       m_unk2C;        // +0x2C  from m_unk0C
    float       m_unk30;        // +0x30  from m_unk08
    float       m_sweat;        // +0x34
    uint8_t     _pad38[4];      // +0x38
    float       m_unk3C;        // +0x3C  25 times the difference, -1 to 1

    void UpdateParams();
    /** Gives the values to the shaders of the player. */
    void Apply() const;
};

static_assert(sizeof(void*) != 4 || (offsetof(pongPlayerShaderParams, m_player) == 0x04
                                     && offsetof(pongPlayerShaderParams, m_unk3C) == 0x3C),
              "pongPlayerShaderParams layout");

/** A call that waits until something else has happened. */
struct pongDeferredCall {
    uint8_t m_isPending;             // +0x00
    void*   m_argument;              // +0x04
    void  (*m_function)(void*);      // +0x08

    void Flush() {
        if (!m_isPending)
            return;
        if (m_function)
            m_function(m_argument);
        m_isPending = 0;
    }
};

/** What a creature is doing, see pongCreature_SetPlayMode. Nothing sets 6, but every test treats it as a rally. */
enum PlayMode {
    PLAY_MODE_NONE      = 0,   // the point is over
    PLAY_MODE_RALLY     = 1,
    PLAY_MODE_SERVE     = 2,
    PLAY_MODE_RESTING   = 3,
    PLAY_MODE_WAITING   = 4,
    PLAY_MODE_AFTER_HIT = 5,   // until the other player has hit the ball
    PLAY_MODE_EMOTE     = 7,
};

// ── Outer class: pongPlayer ───────────────────────────────────────────────
// The vtable (0x8203A43C) is modelled as a plain pointer, so no method here is
// declared virtual; the slot of each virtual function is given in its comment.
struct pongPlayer {
    void**              vtable;              // +0x000
    uint32_t            m_flags;             // +0x004
    pcrCreature*        m_unk008;            // +0x008
    uint32_t            m_unk00C;            // +0x00C
    uint32_t*           m_pBody;             // +0x010  body/transform (float at +12 = speed)
    uint8_t             m_isEmoteStarted;    // +0x014
    uint8_t             _pad015[3];          // +0x015
    uint8_t             m_unk018;            // +0x018  set when the player is hidden by message 0x837
    uint8_t             _pad019[3];          // +0x019
    void*               m_pSkeleton;         // +0x01C  (blender) AnimSkeleton
    uint32_t            m_animFrame;         // +0x020  (blender) an AnimFrame, the pose
    uint8_t             m_unk024;            // +0x024
    uint8_t             m_logsHitZone;       // +0x025
    uint8_t             m_hasHitBall;        // +0x026  cleared by every swing
    uint8_t             _pad027[5];          // +0x027
    uint8_t             m_bActivated;        // +0x02C  0: Update logs "player is not active"
    uint8_t             _pad02D[3];          // +0x02D
    void*               m_pPaddle;           // +0x030  pongPaddle, matrix at +0x20
    uint8_t             _pad034[28];         // +0x034
    uint32_t            m_blendFrame;        // +0x050  (blender) an AnimFrame, see pongBlender_BlendFrame
    uint8_t             _pad054[16];         // +0x054
    pcrSwingSolver*     m_pSwingSolvers[5];  // +0x064  (blender) pongBlender_SelectSwing takes one of them
    pcrSwingSolver*     m_pSelectedSolver;   // +0x078  (blender) the one that pongBlender_SelectSwing took
    pcrSwingBlender*    m_pSwingBlender;     // +0x07C
    pcrServeBlenderLayout*  m_pServeBlender;  // +0x080
    uint32_t            m_faceBlender;       // +0x084
    pcrJunkSwingBlender* m_pJunkSwingBlender;  // +0x088  the swings that a player makes while he waits
    pcrEmoteBlender*    m_pEmoteBlender;     // +0x08C
    pcrPostPointBlender* m_pPostPointBlender;  // +0x090  a pcrPostPointBlender
    pongLocomotionController* m_pLocomotion;  // +0x094  moves the creature when no clip does
    uint32_t            m_bodyPartFilter;    // +0x098  (blender) AnimBoneSlotWeightFilter
    uint32_t            m_extraFrame;        // +0x09C  (blender) frame that is laid over everything, or null
    float               m_fadeInEnd;         // +0x0A0  (blender) phase at which a clip hides the movement
    uint8_t             _pad0A4[4];          // +0x0A4
    float               m_movementWeight;    // +0x0A8  (player state) of the movement against the clip, 0 to 1
    int32_t             m_swingSelectResult; // +0x0AC  (blender) last result of pongBlender_SelectSwing
    float               m_blendWeight;       // +0x0B0  (blender) of m_blendFrame, -1 when it is over
    uint8_t             _pad0B4[0x108];      // +0x0B4
    void*               m_pDrawData;         // +0x1BC (+444) draw/render data object
    uint32_t            m_pBall;             // +0x1C0  guest address of the ball object
    pongCreature*       m_creature;          // +0x1C4  the body of this player
    float               m_serveTargetZ;      // +0x1C8  set by pongPlayer_Serve; no reader is known
    int32_t             m_playMode;          // +0x1CC  written by pongPlayer_SetPlayMode; 2, 3 and 4 allow a swing
    int32_t             m_inputSlotIdx;      // +0x1D0 (+464) — player's button/input slot index
    int32_t             m_isRemote;          // +0x1D4  -1 after a full reset; cleared by Deactivate
    int32_t             m_networkIndex;      // +0x1D8  -1 after a full reset
    uint8_t             _pad1DC[1];          // +0x1DC
    uint8_t             m_isStickSwingEnabled;  // +0x1DD  the stick counts as a swing button
    uint8_t             m_isInSwPInit;       // +0x1DE
    uint8_t             m_isSoftShotPressed;  // +0x1DF
    uint8_t             m_isSoftShotReleased;  // +0x1E0
    uint8_t             m_isPoseNew[2];      // +0x1E1  for each frame: the last pose does not count for the motion blur
    uint8_t             _pad1E3[1];          // +0x1E3
    float               m_firstTargetX;      // +0x1E4  compared with the target of a shot, like m_firstTargetY
    float               m_firstTargetY;      // +0x1E8
    pongSwingTracker*   m_pSwingTracker;     // +0x1EC
    aiPlayer*           m_pActionState;      // +0x1F0
    pongRemotePlayer*   m_pMessageHandler;   // +0x1F4
    uint8_t             _pad1F8[5616];       // +0x1F8  pongHitTiming
    float               m_serveLockTime;     // +0x17E8
    uint32_t            m_serveLockReason;   // +0x17EC
    pongServeMeter*     m_pServeMeter;       // +0x17F0
    pongPlayerShaderParams* m_pShaderParams;  // +0x17F4
    uint8_t             m_isSpinStickCentered;  // +0x17F8  set while the spin stick is in its dead zone
    uint8_t             _pad17F9[3];         // +0x17F9
    fxStringGroup*      m_pStrings;          // +0x17FC
    fxHairGroup*        m_pHair;             // +0x1800
    fxTrail*            m_pTrails[4];        // +0x1804  behind the arm; only the first one is used
    uint32_t*           m_pAccessories;      // +0x1814  array of fxBoneSpringAnim pointers
    uint16_t            m_accessoryCount;    // +0x1818
    uint8_t             _pad181A[2];         // +0x181A
    fxBoobs*            m_pBoobs;            // +0x181C
    int32_t             m_limbBones[8];      // +0x1820  bone indices of elbow_r, wrist_r, elbow_l, wrist_l, knee_r, ankle_r, knee_l, ankle_l
    fxReticle*          m_pReticle;          // +0x1840
    float               m_strength;          // +0x1844
    float               m_accuracy;          // +0x1848
    float               m_spinDefense;       // +0x184C
    float               m_speedDefense;      // +0x1850
    uint8_t             m_isSpinDefenseEnabled;  // +0x1854
    uint8_t             m_unk1855;           // +0x1855  set by every hit
    uint8_t             _pad1856[2];         // +0x1856
    uint32_t            m_unk1858;           // +0x1858  cleared by every hit
    uint8_t             _pad185C[4];         // +0x185C  plrSwingLogic starts here
    uint8_t             m_isItzActivated;    // +0x1860
    uint8_t             _pad1861[1];         // +0x1861
    uint8_t             m_isSoftShot;        // +0x1862
    uint8_t             _pad1863[1];         // +0x1863
    float               m_focusMeter;        // +0x1864  0 to 1000; the computer uses it by gdaiMeterLogic
    uint8_t             _pad1868[8];         // +0x1868
    float               m_focusMeterGhost;   // +0x1870  the statistics take it from m_focusMeter
    uint8_t             _pad1874[20];        // +0x1874
    int32_t             m_focusLevel;        // +0x1888
    uint8_t             _pad188C[12];        // +0x188C
    float               m_missingFocus;      // +0x1898  how much more was spent than the meter had
    uint8_t             _pad189C[16];        // +0x189C
    uint32_t            m_trailSwingType;    // +0x18AC  cleared by EndTrails
    float               m_swingStrengthX;    // +0x18B0  passed to 0x8219EF38
    float               m_swingStrengthY;    // +0x18B4  passed to 0x8219EF38
    uint8_t             m_hasQueuedSwing;    // +0x18B8
    uint8_t             m_isSwingPending;    // +0x18B9
    uint8_t             m_isServeReminderDone;  // +0x18BA
    uint8_t             _pad18BB[1];         // +0x18BB
    float               m_hitLogTime;        // +0x18BC  match time of the last hit, only for the log
    float               m_anticipationTime;  // +0x18C0  match time at which the last swing was final
    float               m_buttonPressTime;   // +0x18C4  match time, by the log text of FinalizeSwing
    uint8_t             m_unk18C8;           // +0x18C8
    uint8_t             m_unk18C9;           // +0x18C9
    uint8_t             m_isServeTossed;     // +0x18CA
    uint8_t             m_isButtonSwingEnabled;  // +0x18CB
    uint8_t             _pad18CC[4];         // +0x18CC
    float               m_serveSpinLeft;     // +0x18D0
    float               m_serveSpinRight;    // +0x18D4
    float               m_serveSpinUp;       // +0x18D8
    float               m_serveSpinDown;     // +0x18DC
    float               m_swingTypeStartTime;  // +0x18E0
    uint8_t             m_isSpinStickUsed;   // +0x18E4
    uint8_t             _pad18E5[3];         // +0x18E5
    float               m_maxSpinStick;      // +0x18E8
    uint8_t             m_hasReachedBall;    // +0x18EC  cleared by FinalizeServeSetup
    uint8_t             _pad18ED[3];         // +0x18ED
    float               m_serveHitDelay;     // +0x18F0
    float               m_serveTossTime;     // +0x18F4
    float               m_preServeStartTime;  // +0x18F8
    uint8_t             m_isServeMeterSideKnown;  // +0x18FC
    uint8_t             _pad18FD[3];         // +0x18FD
    float               m_spinCost;          // +0x1900
    uint8_t             _pad1904[4];         // +0x1904
    float               m_spinChargeLeft;    // +0x1908
    float               m_spinChargeRight;   // +0x190C
    float               m_spinChargeUp;      // +0x1910
    float               m_spinChargeDown;    // +0x1914
    pongFootSounds      m_footSounds;          // +0x1918
    uint8_t             m_ignoresItzButtons;  // +0x1950
    uint8_t             _pad1951[3];         // +0x1951
    float               m_intensity;         // +0x1954
    float               m_intensityGhost;    // +0x1958
    uint8_t             m_isIntensityRising;  // +0x195C
    uint8_t             m_isIntensityFalling;  // +0x195D
    uint8_t             _pad195E[2];         // +0x195E
    float               m_targetIntensity;   // +0x1960
    float               m_settledIntensity;  // +0x1964
    float               m_onFireAmount;      // +0x1968  0 to 1; follows the byte +0xC4 of the player in the match data
    uint8_t             m_isPointOver;       // +0x196C
    uint8_t             m_isServeReady;      // +0x196D
    uint8_t             _pad196E[2];         // +0x196E
    float               m_rememberedStickX;  // +0x1970
    float               m_rememberedStickY;  // +0x1974
    pongDeferredCall    m_isServeStarted;    // +0x1978  synced: a gdGameData::NotifiedFlag
    float               m_serveSpinTime;     // +0x1984
    uint8_t             m_isAutoServing;     // +0x1988
    uint8_t             m_isStickRemembered;  // +0x1989  set while a reset is pending (pongPlayer_ForgetStick)
    uint8_t             _pad198A[2];         // +0x198A
    int32_t             m_remembersStick;    // +0x198C
    uint8_t             _pad1990[20];        // +0x1990
    float               m_standingStartTime;  // +0x19A4
    float               m_serveSpinFactor;   // +0x19A8
    float               m_stickHoldTime;     // +0x19AC
    float               m_spinPushX;         // +0x19B0  push of the ball's spin to the side, see pongPlayer_AimAgainstSpin
    float               m_spinPushY;         // +0x19B4  the same up and down
    uint8_t             _pad19B8[8];         // +0x19B8
    uint8_t             m_isSpinUpPressed;   // +0x19C0
    uint8_t             m_isSpinDownPressed;  // +0x19C1
    uint8_t             m_isSpinLeftPressed;  // +0x19C2
    uint8_t             m_isSpinRightPressed;  // +0x19C3
    uint8_t             m_isServeCharging;   // +0x19C4
    uint8_t             m_isServeSpinReleased;  // +0x19C5
    uint8_t             _pad19C6[2];         // +0x19C6
    float               m_serveSpin;         // +0x19C8
    float               m_serveDelay;        // +0x19CC
    float               m_spinWheelSpeed;    // +0x19D0
    uint8_t             m_isServeMeterWanted;  // +0x19D4
    uint8_t             m_isServeButtonUsed;  // +0x19D5
    uint8_t             m_isSpinBlocked;     // +0x19D6
    uint8_t             m_isChoosingSwingType;  // +0x19D7
    uint8_t             m_isSwingInputLocked;  // +0x19D8
    uint8_t             _pad19D9[3];         // +0x19D9
    uint32_t            m_swingFlags;        // +0x19DC  input of ProcessSwingDecision
    uint8_t             m_hasHitInSwing;     // +0x19E0
    uint8_t             m_isAimingSwing;     // +0x19E1
    uint8_t             m_isOTTZone;         // +0x19E2  non-zero limits the spin value to [-4, 31]
    uint8_t             _pad19E3[1];         // +0x19E3
    float               m_rememberedRallySpeed;  // +0x19E4
    float               m_rememberedServeSpeed;  // +0x19E8
    uint8_t             m_unk19EC;           // +0x19EC
    uint8_t             m_isStickReleasable;  // +0x19ED
    uint8_t             _pad19EE[4];         // +0x19EE
    uint8_t             m_isRemotePosUpdateEnabled;  // +0x19F2  report walking and standing, see pongPlayer_SendMovement
    uint8_t             m_bNetDirtyEnabled;  // +0x19F3  network dirty tracking enabled
    uint32_t            m_netDirtyFlags;     // +0x19F4  network dirty bitfield
    int32_t             m_standingFrames;    // +0x19F8
    float               m_movedMessageAmount;  // +0x19FC

    void ScalarDtor(int flags);              // slot 0 — @ 0x8218B3C0
    bool IsMatchSlotValid() const;           // slot 1 — @ 0x8218EDB0
    void Update();                           // slot 3 — @ 0x8218CF08
    void CheckButtonInput();                 // slot 7 — @ 0x8218EE10
    void UpdateReplay();                     // slot 8 — @ 0x8218E178
    void OnButtonReleased();                 // slot 9 — @ 0x821935B8

    // ── State queries (pong_player_state.cpp) ──────────────────────────
    bool IsSwinging()     const;          // @ 0x820CD550 (was IsSwingTimerActive)
    bool IsServing()           const;     // @ 0x820CD598 (was IsRecovering)
    bool IsJunkSwinging()    const;       // @ 0x820CD5F0 (was IsSwingPhaseBlocked)
    bool IsEmoting()   const;             // @ 0x820CD660 (was IsCreatureStateReady)
    bool IsReactingToPoint() const;       // @ 0x820CD6B8 (was IsCreatureState2Active)
    bool CanStartJunkSwing()    const;    // @ 0x820CC3C8 (was CanAcceptSwingInput)
    bool IsAnticipating()      const;     // @ 0x820CDCD8 (was IsBeforeSwingPeak)
    bool IsPastBlendOut()     const;      // @ 0x820CDA58 (was IsSwingApexReached)
    bool IsSwingSystemIdle()      const;  // @ 0x820CDDC0
    bool IsInReturnPosition()     const;  // @ 0x820CDE98
    vec3 GetSwingTargetVector()   const;  // @ 0x820CD7B0
    void CancelSwing();                                   // @ 0x820CD908
    void UpdateAnimationState();                          // @ 0x820CD228
    bool CanHitBall() const;                              // @ 0x82192578 (was IsLocomotionReady)
    bool CanWalk() const;                                 // @ 0x82195890 (was CheckOpponentSwingApex)

    // ── Per-frame update and swing decision (pong_player.cpp) ───────────
    void EndTrails(uint8_t resetFlag);                    // @ 0x821987B0 (was UpdateCreatureSlotAnims)
    void RegisterMessageSinks();                          // @ 0x8218BB38 (was RegisterDebugDrawEntries)
    void UpdatePaddleMatrix();                            // @ 0x82194C08 (was UpdateOpponentBoundTransform)

    // ── Shots and serves (pong_player_shot.cpp) ────────────────────────
    void UpdateSwingTracker();                            // @ 0x82192CD0 (was UpdateSwingTrajectory)
    void WalkToRestPosition();                            // @ 0x82195D50 (was InitMovementAndContact)
    void UpdateAlpha();                                   // @ 0x8218CD48
    void ResetServePosition();                            // @ 0x821936D8
    void SetMoveInput(float swingDir, float swingPower); // @ 0x82193738 (was UpdateOpponentSwingTiming)
    void HandlePlayerStop(vec3* targetVec,
                          uint8_t hasDirectMovement);       // @ 0x82195598

    // ── Network dirty flags (pong_player_net.cpp) ──────────────────────
    // The Vt variants are the thunks at 0x82199188..0x821991E8.
    void MarkFocusMeterChanged();                         // @ 0x82198AC0 (was MarkNetDirtyPosition)
    void MarkFocusMeterGhostChanged();                    // @ 0x82198AE0 (was MarkNetDirtyRotation)
    void MarkFocusLevelChanged();                         // @ 0x82198B00 (was MarkNetDirtyVelocity)
    void MarkOnFire0Changed();                            // @ 0x82198B20 (was MarkNetDirtyAnimation)
    void MarkOnFire1Changed();                            // @ 0x82198B40 (was MarkNetDirtyShotState)
    void MarkOnFire2Changed();                            // @ 0x82198B60 (was MarkNetDirtyStamina)
    void MarkServeStartedChanged();                       // @ 0x82198B80 (was MarkNetDirtyScore)
    void VtMarkFocusMeterChanged();                       // @ 0x82199188 (was VtMarkNetDirtyPosition)
    void VtMarkFocusMeterGhostChanged();                  // @ 0x82199198 (was VtMarkNetDirtyRotation)
    void VtMarkFocusLevelChanged();                       // @ 0x821991A8 (was VtMarkNetDirtyVelocity)
    void VtMarkOnFire0Changed();                          // @ 0x821991B8 (was VtMarkNetDirtyAnimation)
    void VtMarkOnFire1Changed();                          // @ 0x821991C8 (was VtMarkNetDirtyShotState)
    void VtMarkOnFire2Changed();                          // @ 0x821991D8 (was VtMarkNetDirtyStamina)
    void VtMarkServeStartedChanged();                     // @ 0x821991E8 (was VtMarkNetDirtyScore)
};

static_assert(sizeof(void*) != 4 || (offsetof(pongPlayer, m_inputSlotIdx) == 0x1D0
                                     && offsetof(pongPlayer, m_serveLockTime) == 0x17E8
                                     && offsetof(pongPlayer, m_footSounds) == 0x1918
                                     && offsetof(pongPlayer, m_movedMessageAmount) == 0x19FC),
              "pongPlayer layout");

// ── The blender of a creature: pongBlender ───────────────────────────────
// RTTI has a class pongBlender (vtables 0x82028254 and 0x82028260), which is no
// pongPlayer. Its members are still part of the struct above, marked with
// "(blender)", and the state queries 0x820CDxxx are declared there too.
struct pongBlender : pongPlayer {
    // On this object +0x08 holds the player index.
    int32_t PlayerIndex() const {
        return static_cast<int32_t>(reinterpret_cast<uintptr_t>(m_unk008));
    }
};


// ── Global constants and singletons ──────────────────────────────────────
extern const float g_recoveryTimerThreshold; // @ 0x8202D108
extern const float g_kZero;                  // @ 0x8202D110
extern const float g_clipFrameTime;          // @ 0x82079BB8 = 1/30
extern const vec3  g_hitVectorFlip;         // @ 0x82606750  zero in the image
extern uint8_t     g_swingInFlightFlag;      // @ 0x8260633C
extern uint32_t    g_swingCountFlag;         // @ 0x82606340

// ── Swing input and court bounds (pong_player_swing.cpp) ───────────────
bool SwingPlan_CanHitBall(void* locoState);                           // @ 0x820D6AA0 (was pongPlayer_IsLocoStateReady)
void pongMover_GetStopPosition(vec3* out, void* physicsBound);        // @ 0x820CAB48 (was pongPlayer_GetRacketPosition)
