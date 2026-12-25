/**
 * pong_player.hpp — pongPlayer class declaration (reconstructed)
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Reconstructed from:
 *   - Offset-frequency clustering (279 methods, 52k symbols)
 *   - Debug string field hints (Activate/Draw/Render/Process/Teleport/StartSwing/Deactivate)
 *   - Lifted method bodies (D550 through 7C78, Destroy/Reset/Update)
 *   - Caller names: pongPlayer_Update1, pongPlayer::StartSwing, pongPlayer::StartServe,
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
 * original code; members of unknown purpose are named m_reserved and by their neighbour.
 *
 * The animations are those of the creature, see pongBlender in pong_blender.hpp.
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

#include "game/data/gd_game_data.hpp"
#include "game/player/plr_swing_logic.hpp"
#include "game/player/pong_hit_timing.hpp"
#include "game/match/pong_context.hpp"
#include "game/pong_draw_bucket.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/data/dat_base.hpp"

// Forward declarations
class fxHairGroup;
class fxTrail;
class pongRemotePlayer;  // game/network/pong_remote_player.hpp
struct aiPlayer;         // ai_player.hpp
struct shotTarget;  // pong_player_internal.hpp
struct pongCreature;
struct pcrCreature;
struct pcrSwingBlender;
struct pcrJunkSwingBlender;  // anim/pcr_anim_blenders.hpp
struct pcrEmoteBlender;
struct pcrPostPointBlender;
struct vec3 {
    float x, y, z;
    float w;  // fills the vector register, not part of the position
};
class fxBoneSpringAnim;  // graphics/fx_body_springs.hpp
class fxBoobs;
class pongPaddle;       // game/ball/pong_paddle.hpp
class fxReticle;        // graphics/fx_reticle.hpp
class fxStringGroup;    // graphics/fx_strings.hpp
struct pcrSwingSolver;  // anim/pcr_swing.hpp
struct pongBlender;

struct pongLocomotionController;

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
    float   m_cycleTime;  // +0x00  named by its value: m_riseTime and m_fallTime together; nothing reads it
    float   m_riseTimeLeft;     // +0x04
    float   m_riseTime;         // +0x08
    float   m_fallTimeLeft;     // +0x0C
    float   m_fallTime;         // +0x10
    float   m_stoppedValue;     // +0x14  0 to 100, 0 while it runs
    uint8_t m_paddingAfterStoppedValue[4];  // +0x18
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
        m_cycleTime = 0.0f;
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
        m_cycleTime = 0.9f;  // @ 0x825C4930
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
    const void* m_pPositiveSource;  // +0x08  its value at +0x28 raises m_difference; named by its use
    const void* m_pNegativeSource;  // +0x0C  its value at +0x28 lowers m_difference; named by its use
    uint8_t     m_isEnabled;    // +0x10
    uint8_t     m_paddingAfterIsEnabled[0x0F];  // +0x11
    int32_t     m_scaledSweatVar;  // +0x20  a grmShaderGroupVar that gets m_sweat times m_sweatScale; 0 = none
    int32_t     m_sweatVar;     // +0x24  one that gets m_sweat
    float       m_sweatScale;   // +0x28
    float       m_negativeValue;  // +0x2C  from m_pNegativeSource
    float       m_positiveValue;  // +0x30  from m_pPositiveSource
    float       m_sweat;        // +0x34
    uint8_t     m_paddingAfterSweat[4];  // +0x38
    float       m_difference;  // +0x3C  25 times m_positiveValue - m_negativeValue, -1 to 1

    void UpdateParams();
    /** Gives the values to the shaders of the player. */
    void Apply() const;
};

static_assert(sizeof(void*) != 4 || (offsetof(pongPlayerShaderParams, m_player) == 0x04
                                     && offsetof(pongPlayerShaderParams, m_difference) == 0x3C),
              "pongPlayerShaderParams layout");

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
struct pongPlayer : public rage::datBase, public msgMsgSink, public pongRenderable {
    /** For a player in a resource file. */
    explicit pongPlayer(const rage::ResourceMap& map);    //     @ 0x82198BA0
    virtual ~pongPlayer();                                // [0] @ 0x8218B3C0 (deleting), 0x8218B410
    virtual bool HasController() const;                   // [1] @ 0x8218EDB0
    virtual void ProcessInput();                          // [2] @ 0x8218F958
    virtual void Update();                                // [3] @ 0x8218CF08
    virtual void Update1();                               // [4] @ 0x8218CF30
    virtual void Update2();                               // [5] @ 0x8218D200
    virtual void PostUpdate(bool isReplay, bool updateHair);  // [6] @ 0x8218CE00
    virtual void ProcessReplayInput();                    // [7] @ 0x8218EE10
    virtual void UpdateReplay();                          // [8] @ 0x8218E178
    virtual void PrepareAIShot();                         // [9] @ 0x821935B8
    // msgMsgSink. Its destructor is the thunk at 0x82199100.
    void Process(const pongMessage* message) override;    // @ 0x82196348
    // pongRenderable
    void Render(int bucket) override;                     // @ 0x8218E6E8
    void SaveDrawData() override;                         // @ 0x8218E860

    uint8_t             m_reservedHiddenFlag;  // +0x018  set when EnterSTInit hides the player; purpose unknown, nothing reads it
    uint8_t             m_paddingAfterHiddenFlag[0x0C];  // +0x019
    uint8_t             m_logsHitZone;       // +0x025
    uint8_t             m_hasHitBall;        // +0x026  cleared by every swing
    uint8_t             m_paddingAfterHasHitBall[5];  // +0x027
    uint8_t             m_bActivated;        // +0x02C  0: Update logs "player is not active"
    pongPaddle*         m_pPaddle;           // +0x030
    uint8_t             m_paddingAfterPaddle[12];  // +0x034
    phMat44             m_attachmentMatrices[6];  // +0x040  head, neck, ankles and toes, see gdCrData::ATTACHMENT_HEAD
    uint32_t            m_pBall;             // +0x1C0  guest address of the ball object
    pongCreature*       m_creature;          // +0x1C4  the body of this player
    float               m_serveTargetZ;      // +0x1C8  set by pongPlayer_Serve; no reader is known
    int32_t             m_playMode;          // +0x1CC  written by pongPlayer_SetPlayMode; 2, 3 and 4 allow a swing
    int32_t             m_inputSlotIdx;      // +0x1D0 (+464) — player's button/input slot index
    int32_t             m_isRemote;          // +0x1D4  -1 after a full reset; cleared by Deactivate
    int32_t             m_networkIndex;      // +0x1D8  -1 after a full reset
    uint8_t             m_paddingAfterNetworkIndex[1];  // +0x1DC
    uint8_t             m_isStickSwingEnabled;  // +0x1DD  the stick counts as a swing button
    uint8_t             m_isInSwPInit;       // +0x1DE
    uint8_t             m_isSoftShotPressed;  // +0x1DF
    uint8_t             m_isSoftShotReleased;  // +0x1E0
    uint8_t             m_isPoseNew[2];      // +0x1E1  for each frame: the last pose does not count for the motion blur
    float               m_firstTargetX;      // +0x1E4  compared with the target of a shot, like m_firstTargetY
    float               m_firstTargetY;      // +0x1E8
    shotTarget*   m_pShotTarget;     // +0x1EC
    aiPlayer*           m_pActionState;      // +0x1F0
    pongRemotePlayer*   m_pMessageHandler;   // +0x1F4
    pongHitTiming       m_hitTiming;         // +0x1F8
    uint8_t             m_paddingAfterHitTiming[4];  // +0x17E4
    float               m_serveLockTime;     // +0x17E8
    uint32_t            m_serveLockReason;   // +0x17EC
    pongServeMeter*     m_pServeMeter;       // +0x17F0
    pongPlayerShaderParams* m_pShaderParams;  // +0x17F4
    uint8_t             m_isSpinStickCentered;  // +0x17F8  set while the spin stick is in its dead zone
    fxStringGroup*      m_pStrings;          // +0x17FC
    fxHairGroup*        m_pHair;             // +0x1800
    fxTrail*            m_pTrails[4];        // +0x1804  behind the arm; only the first one is used
    fxBoneSpringAnim**  m_pAccessories;      // +0x1814
    uint16_t            m_accessoryCount;    // +0x1818
    uint16_t            m_accessoryCapacity;  // +0x181A
    fxBoobs*            m_pBoobs;            // +0x181C
    int32_t             m_limbBones[8];      // +0x1820  bone indices of elbow_r, wrist_r, elbow_l, wrist_l, knee_r, ankle_r, knee_l, ankle_l
    fxReticle*          m_pReticle;          // +0x1840
    float               m_strength;          // +0x1844
    float               m_accuracy;          // +0x1848
    float               m_spinDefense;       // +0x184C
    float               m_speedDefense;      // +0x1850
    uint8_t             m_isSpinDefenseEnabled;  // +0x1854
    uint8_t             m_reservedHitFlag;  // +0x1855  set by every hit; purpose unknown, nothing reads it
    uint32_t            m_reservedHitWord;  // +0x1858  cleared by every hit; purpose unknown, nothing reads it
    plrSwingLogic       m_swingLogic;        // +0x185C
    int32_t             m_trailSwingType;    // +0x18AC  cleared by EndTrails
    float               m_swingStrengthX;    // +0x18B0  passed to 0x8219EF38
    float               m_swingStrengthY;    // +0x18B4  passed to 0x8219EF38
    uint8_t             m_hasQueuedSwing;    // +0x18B8
    uint8_t             m_isSwingPending;    // +0x18B9
    uint8_t             m_isServeReminderDone;  // +0x18BA
    float               m_hitLogTime;        // +0x18BC  match time of the last hit, only for the log
    float               m_anticipationTime;  // +0x18C0  match time at which the last swing was final
    float               m_buttonPressTime;   // +0x18C4  match time, by the log text of FinalizeSwing
    uint8_t             m_reservedServeFlag;  // +0x18C8  set by a serve; purpose unknown, nothing reads it
    uint8_t             m_reservedAfterServeFlag;  // +0x18C9  only cleared, purpose unknown
    uint8_t             m_isServeTossed;     // +0x18CA
    uint8_t             m_isButtonSwingEnabled;  // +0x18CB
    uint8_t             m_paddingAfterIsButtonSwingEnabled[4];  // +0x18CC
    float               m_serveSpinLeft;     // +0x18D0
    float               m_serveSpinRight;    // +0x18D4
    float               m_serveSpinUp;       // +0x18D8
    float               m_serveSpinDown;     // +0x18DC
    float               m_swingTypeStartTime;  // +0x18E0
    uint8_t             m_isSpinStickUsed;   // +0x18E4
    float               m_maxSpinStick;      // +0x18E8
    uint8_t             m_hasReachedBall;    // +0x18EC  cleared by FinalizeServeSetup
    float               m_serveHitDelay;     // +0x18F0
    float               m_serveTossTime;     // +0x18F4
    float               m_preServeStartTime;  // +0x18F8
    uint8_t             m_isServeMeterSideKnown;  // +0x18FC
    float               m_spinCost;          // +0x1900
    uint8_t             m_paddingAfterSpinCost[4];  // +0x1904
    float               m_spinChargeLeft;    // +0x1908
    float               m_spinChargeRight;   // +0x190C
    float               m_spinChargeUp;      // +0x1910
    float               m_spinChargeDown;    // +0x1914
    pongFootSounds      m_footSounds;          // +0x1918
    uint8_t             m_ignoresItzButtons;  // +0x1950
    float               m_intensity;         // +0x1954
    float               m_intensityGhost;    // +0x1958
    uint8_t             m_isIntensityRising;  // +0x195C
    uint8_t             m_isIntensityFalling;  // +0x195D
    float               m_targetIntensity;   // +0x1960
    float               m_settledIntensity;  // +0x1964
    float               m_onFireAmount;      // +0x1968  0 to 1; follows the byte +0xC4 of the player in the match data
    uint8_t             m_isPointOver;       // +0x196C
    uint8_t             m_isServeReady;      // +0x196D
    float               m_rememberedStickX;  // +0x1970
    float               m_rememberedStickY;  // +0x1974
    gdGameData::NotifiedFlag m_isServeStarted;  // +0x1978  synced
    float               m_serveSpinTime;     // +0x1984
    uint8_t             m_isAutoServing;     // +0x1988
    uint8_t             m_isStickRemembered;  // +0x1989  set while a reset is pending (pongPlayer_ForgetStick)
    int32_t             m_remembersStick;    // +0x198C
    uint8_t             m_paddingAfterRemembersStick[20];  // +0x1990
    float               m_standingStartTime;  // +0x19A4
    float               m_serveSpinFactor;   // +0x19A8
    float               m_stickHoldTime;     // +0x19AC
    float               m_spinPushX;         // +0x19B0  push of the ball's spin to the side, see pongPlayer_AimAgainstSpin
    float               m_spinPushY;         // +0x19B4  the same up and down
    uint8_t             m_paddingAfterSpinPushY[8];  // +0x19B8
    uint8_t             m_isSpinUpPressed;   // +0x19C0
    uint8_t             m_isSpinDownPressed;  // +0x19C1
    uint8_t             m_isSpinLeftPressed;  // +0x19C2
    uint8_t             m_isSpinRightPressed;  // +0x19C3
    uint8_t             m_isServeCharging;   // +0x19C4
    uint8_t             m_isServeSpinReleased;  // +0x19C5
    float               m_serveSpin;         // +0x19C8
    float               m_serveDelay;        // +0x19CC
    float               m_spinWheelSpeed;    // +0x19D0
    uint8_t             m_isServeMeterWanted;  // +0x19D4
    uint8_t             m_isServeButtonUsed;  // +0x19D5
    uint8_t             m_isSpinBlocked;     // +0x19D6
    uint8_t             m_isChoosingSwingType;  // +0x19D7
    uint8_t             m_isSwingInputLocked;  // +0x19D8
    uint32_t            m_swingFlags;        // +0x19DC  input of ProcessSwingDecision
    uint8_t             m_hasHitInSwing;     // +0x19E0
    uint8_t             m_isAimingSwing;     // +0x19E1
    uint8_t             m_isOTTZone;         // +0x19E2  non-zero limits the spin value to [-4, 31]
    float               m_rememberedRallySpeed;  // +0x19E4
    float               m_rememberedServeSpeed;  // +0x19E8
    uint8_t             m_reservedAfterServeSpeed;  // +0x19EC  only cleared, purpose unknown
    uint8_t             m_isStickReleasable;  // +0x19ED
    uint8_t             m_paddingAfterIsStickReleasable[4];  // +0x19EE
    uint8_t             m_isRemotePosUpdateEnabled;  // +0x19F2  report walking and standing, see pongPlayer_SendMovement
    uint8_t             m_bNetDirtyEnabled;  // +0x19F3  network dirty tracking enabled
    uint32_t            m_netDirtyFlags;     // +0x19F4  network dirty bitfield
    int32_t             m_standingFrames;    // +0x19F8
    float               m_movedMessageAmount;  // +0x19FC

    // ── Named by their own debug texts, "pongPlayer::X()" ───────────────
    void Activate();                                      // @ 0x8218BCD8
    void Deactivate();                                    // @ 0x8218BDC0
    void Draw(bool isFrontEnd);                           // @ 0x8218E1E0
    void StartSwing();                                    // @ 0x82190ED8
    void FinalizeServe();                                 // @ 0x82191240
    void FinalizeSwing();                                 // @ 0x82191608
    void EnterServeMode();                                // @ 0x82192668
    void SetupServe();                                    // @ 0x82192F00
    void StartServe();                                    // @ 0x82193190
    void HitBall();                                       // @ 0x821981D0
    // Named by the texts in front of their calls in plrPlayerMgr and Deactivate.
    void AddCreatureToLevel();                            // @ 0x8218E890
    void RemoveCreatureFromLevel();                       // @ 0x8218E920
    void InitCloth();                                     // @ 0x8218BAD0
    // The same, but expanded inline in Deactivate (pong_player_setup.cpp).
    void SetLocalRemoteStatus(bool isRemote) { m_isRemote = isRemote ? 1 : 0; }
    void UnRegisterMessages();

    // ── State queries (pong_player_state.cpp) ──────────────────────────
    bool CanHitBall() const;                              // @ 0x82192578
    bool CanWalk() const;                                 // @ 0x82195890

    // ── Per-frame update and swing decision (pong_player.cpp) ───────────
    void EndTrails(uint8_t resetFlag);                    // @ 0x821987B0
    void RegisterMessageSinks();                          // @ 0x8218BB38
    void UpdatePaddleMatrix();                            // @ 0x82194C08

    // ── Shots and serves (pong_player_shot.cpp) ────────────────────────
    void UpdateShotTarget();                            // @ 0x82192CD0
    void WalkToRestPosition();                            // @ 0x82195D50
    void UpdateAlpha();                                   // @ 0x8218CD48
    void ResetServePosition();                            // @ 0x821936D8
    void SetMoveInput(float swingDir, float swingPower); // @ 0x82193738
    void HandlePlayerStop(vec3* targetVec,
                          uint8_t hasDirectMovement);       // @ 0x82195598

    // ── Network dirty flags (pong_player_net.cpp) ──────────────────────
    // The Vt variants are the thunks at 0x82199188..0x821991E8.
    void MarkFocusMeterChanged();                         // @ 0x82198AC0
    void MarkFocusMeterGhostChanged();                    // @ 0x82198AE0
    void MarkFocusLevelChanged();                         // @ 0x82198B00
    void MarkOnFire0Changed();                            // @ 0x82198B20
    void MarkOnFire1Changed();                            // @ 0x82198B40
    void MarkOnFire2Changed();                            // @ 0x82198B60
    void MarkServeStartedChanged();                       // @ 0x82198B80
};

static_assert(sizeof(void*) != 4 || (offsetof(pongPlayer, m_attachmentMatrices) == 0x40
                                     && offsetof(pongPlayer, m_inputSlotIdx) == 0x1D0
                                     && offsetof(pongPlayer, m_serveLockTime) == 0x17E8
                                     && offsetof(pongPlayer, m_swingLogic) == 0x185C
                                     && offsetof(pongPlayer, m_footSounds) == 0x1918
                                     && offsetof(pongPlayer, m_movedMessageAmount) == 0x19FC),
              "pongPlayer layout");

// ── Global constants and singletons ──────────────────────────────────────
extern const float g_recoveryTimerThreshold; // @ 0x8202D108
constexpr float kClipFrameTime = 1.0f / 30.0f;  // @ 0x82079BB8

// ── Swing input and court bounds (pong_player_swing.cpp) ───────────────
bool SwingPlan_CanHitBall(void* locoState);                           // @ 0x820D6AA0
void pongMover_GetStopPosition(vec3* out, void* physicsBound);        // @ 0x820CAB48

/** Whether it is the turn of the player to serve; in training only slot 0 in the two serve drills. */
bool pongPlayer_IsServing(const pongPlayer* player);                  // @ 0x8218C690
/** Back to how a player is before a point. */
void pongPlayer_Reset(pongPlayer* player, bool isFullReset);          // @ 0x8218BEE0
/** Lunges, scoops, hits at the side of the table and hits just in time. */
bool IsStretchedHit(int32_t hitZone);                                 // @ 0x821D6050
/** Sets the time of the clock as text, and returns it. */
const char* pongNet_GetTimeText(void* self);                          // @ 0x82391510
bool pongBall_GetSample(void* unused, void* outSnapshot);             // @ 0x820D9420
void pongPlayer_TransformAndApplyVector(void* physicsBound, const vec3* movement);  // @ 0x820CB130
extern "C" void SwingPlan_GetContactMatrix(vec3* dst, const void* srcMatrix);       // @ 0x820DC070
extern "C" bool IsInsideCourtBox(const vec3* pos);                    // @ 0x820E8E28
