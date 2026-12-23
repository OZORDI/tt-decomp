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
 *   [outer shell: pongPlayer]
 *     ├── m_pPhysicsBody    +0x0A4  physics transform/pose
 *     ├── m_pPhysicsBound   +0x0A8  phBoundCapsule for collision
 *     ├── m_pPlayerState    +0x0BC  heap-alloc'd inner state (swing, anim, recovery)
 *     ├── m_swingInputResult +0x0C8  state code; 2 and 3 count as complete, 7 stops the position clamp
 *     ├── m_swingInputSlot  +0x0CC  index into the global per-player input score table
 *     ├── m_bSwingActive    +0x0C5  bool: is the player currently in a swing?
 *     ├── m_inputSlotIdx    +0x1D0  player's button/input slot index (0-based)
 *     ├── m_pOpponent       +0x1C4  pongPlayer* opponent reference (read-only after init)
 *     └── m_pActionState    +0x1F0  some action state object
 *
 *  The "inner state" at m_pPlayerState (+0x0BC) stores all mutable per-frame
 *  swing data: timing, recovery, anim phase, creature state references.
 *  Most of the 0x820Cxxxx functions operate on m_pPlayerState, not pongPlayer directly.
 *
 * Field offsets are given beside each member below. They were read from the
 * original code; the few still unknown are named m_unkXX.
 *
 * The player state (+0xBC) is typed as pongPlayer here because the state
 * queries were first written that way. It is a different object: its +0x04 and
 * +0x08 are player indices, and +0x20/+0x50 are embedded animation lists.
 *
 * ── Notes ─────────────────────────────────────────────────────────────
 *
 *   The swing timer is running while `!(currentTime >= targetTime)`.  The PPC
 *   sequence is `fcmpu; blt L; li 1; bns done; L: li 0`, which yields
 *   `x >= y` with NaN giving 0; the cntlzw/rlwinm pair that follows negates it.
 *   A NaN timer therefore counts as running.  See pcrSwingBlender::IsRunning.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

// Forward declarations
class fxHairGroup;
class fxTrail;
class gdGameData;
struct pcrCreature;
struct pcrSwingBlender;
struct vec3 {
    float x, y, z;
    float _pad;  // 16-byte aligned on PPC AltiVec
};
struct fxBoobs;         // graphics/fx_body_springs.hpp
class fxReticle;        // graphics/fx_reticle.hpp
struct fxStringGroup;   // graphics/fx_strings.hpp
struct pcrSwingSolver;  // anim/pcr_swing.hpp
struct pongRecoveryState;
struct pongAnimState;
struct pongCreatureState;
struct pongPlayerState;

struct pongSwingData {
    uint32_t vtable_ptr;       // +0x000 guest vtable address
    uint8_t  _pad004[24];      // +0x004
    int32_t  m_unk01C;         // +0x01C
    int32_t  m_unk020;         // +0x020
    int32_t  m_unk024;         // +0x024
    uint8_t  _pad028[300];     // +0x028
    uint8_t  m_isActive;       // +0x154  0 while a clip covers the movement
    uint8_t  m_bAlternateInput; // +0x155
    uint8_t  m_bTriggered;     // +0x156
    uint8_t  _pad157;          // +0x157
    float    m_swingStrength;  // +0x158
    uint8_t  _pad15C[4];       // +0x15C..+0x15F
    float    m_swingVec[4];    // +0x160 16-byte vector
};

static_assert(sizeof(pongSwingData) == 0x170,
              "pongSwingData PPC32 overlay size mismatch");


// ── Sub-struct: pongRecoveryState ────────────────────────────────────────
struct pongRecoveryState {
    uint32_t    m_unk00;         // +0x00
    int32_t     m_playerIndex;   // +0x04  bit number in the 0x1002 message mask
    void*       m_pCreature;     // +0x08  slot index at +0xCC
    void*       m_pClips;        // +0x0C  array of clip pointers
    uint16_t    m_clipCount;     // +0x10
    uint8_t     _pad12[2];       // +0x12
    void*       m_pAlternateClips;   // +0x14  array of clip pointers
    uint16_t    m_alternateClipCount; // +0x18
    uint8_t     _pad1A[10];      // +0x1A..+0x23
    void*       m_pFollowAction; // +0x24 (36)  clip in progress, null when none
    int32_t     m_transformIndex; // +0x28  index into the clip's transform list, -1 when reset
    uint8_t     m_bForceBlock;   // +0x2C (44)  force-block flag
    uint8_t     _pad2D[3];       // +0x2D..+0x2F
    float       m_startTime;     // +0x30  clock value when the clip started, -1 when reset
    uint8_t     _pad34[12];      // +0x34..+0x3F
    vec3        m_startPosition; // +0x40
    vec3        m_vec0;          // +0x50 (80)  recovery target vector slot A
    vec3        m_vec1;          // +0x60 (96)  recovery target vector slot B;
                                 //   also read as an event callback by 0x820DD388 (kind at +0x6C)
    vec3        m_recoveryVec;   // +0x70 (112) stored recovery position vector
    uint8_t     _pad80[40];      // +0x80..+0xA7
    float       m_unkA8;         // +0xA8  reset and started together with m_recoveryTimer
    float       m_recoveryTimer; // +0xAC (172) — compared vs g_recoveryTimerThreshold
    uint8_t     _padB0[24];      // +0xB0..+0xC7
    int32_t     m_unkC8;         // +0xC8  -1 when reset
    uint32_t    m_unkCC;         // +0xCC
    uint32_t    m_unkD0;         // +0xD0
};

// ── Sub-struct: pongAnimState ────────────────────────────────────────────
// The swings that a player makes while he waits. A debug text calls it "Junk Swing Blender".
struct pongAnimState {
    void*       m_pCreature;     // +0x00
    void*       m_pFrameArray;   // +0x04  frame-data array pointer
    int32_t     m_clipCount;     // +0x08  entries in m_pFrameArray
    uint8_t     _pad0C[4];       // +0x0C
    void*       m_pAnimSubState; // +0x10 (16)  start of an AnimPlayer, which ends at +0x180
    uint8_t     _pad14[70];      // +0x14..+0x59
    uint16_t    m_phaseFlags;    // +0x5A (90)  bit 0 = IsSwingPhaseBlocked secondary
    uint8_t     _pad5C[4];       // +0x5C..+0x5F
    float       m_animProgress;  // +0x60 (96)  phase of the clip
    float       m_previousProgress;  // +0x64  phase before the last update
    uint8_t     _pad68[32];      // +0x68..+0x87
    uint8_t     _pad88[268];     // +0x88..+0x193
    int32_t     m_frameIndex;    // +0x194 (404) frame index for apex fraction computation
    uint8_t     _pad198[4];      // +0x198..+0x19B
    float       m_swingPhase;    // +0x19C (412) — confirmed from D908, 73E8
    uint32_t    m_flags;         // +0x1A0 (416)
    float       m_animPhase;     // +0x1A4 (420)

    // The clip starts when m_swingPhase, a delay in seconds, has run out.
    float GetPhase() const { return m_swingPhase <= 0.0f ? m_animProgress : 0.0f; }
    float GetPreviousPhase() const { return m_swingPhase <= 0.0f ? m_previousProgress : 0.0f; }
};

// ── Sub-struct: pongCreatureState ────────────────────────────────────────
struct pongCreatureState {
    void**      vtable;              // +0x00
    uint8_t     _pad04[420];         // +0x04..+0x1A7
    uint8_t     m_postPointFlag;     // +0x1A8 (424)  post-point face animation trigger
    bool IsActive() const { return ((bool(*)(const pongCreatureState*))vtable[6])(this); }
    bool IsReady()  const { return ((bool(*)(const pongCreatureState*))vtable[7])(this); }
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
    uint8_t m_unk20;            // +0x20  set by every update
    uint8_t m_unk21;            // +0x21
    uint8_t m_unk22;            // +0x22
    int32_t m_turnCount;        // +0x24  changes of direction
    float   m_difficulty;       // +0x28  0 to 1; makes the meter faster
    uint8_t m_stopsWhenFull;    // +0x2C  stops by itself at the end of the next fall
    float   m_fillTime;         // +0x30  the first five rises
    uint8_t m_isPrepared;       // +0x34  m_difficulty has been set
    float   m_speed;            // +0x38

    // Written out at every place in the original.
    /** Back to the state before a serve. m_unk22 is left alone. */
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
        m_unk20 = 0;
        m_unk21 = 0;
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
        m_unk21 = 1;
    }

    float   GetSpeed(int32_t turnCount) const;  // @ 0x821A7BF8
    void    Stop();                             // @ 0x821A7E08
    float   GetValue() const;                   // @ 0x821A7F98
    /** @param isFull the serve has all the power it can get */
    void    Update(bool isFull);                // @ 0x821A7C60
};

/** Values for the shaders of a player. The two sources are not identified. */
struct pongPlayerShaderParams {
    uint8_t     _pad00[4];      // +0x00
    pongPlayer* m_player;       // +0x04
    const void* m_unk08;        // +0x08
    const void* m_unk0C;        // +0x0C
    uint8_t     m_isEnabled;    // +0x10
    uint8_t     _pad11[0x0F];   // +0x11
    int32_t     m_unk20;        // +0x20  a grmShaderGroupVar that gets m_unk34 times m_unk28; 0 = none
    int32_t     m_unk24;        // +0x24  one that gets m_unk34
    float       m_unk28;        // +0x28
    float       m_unk2C;        // +0x2C  from m_unk0C
    float       m_unk30;        // +0x30  from m_unk08
    float       m_unk34;        // +0x34
    uint8_t     _pad38[4];      // +0x38
    float       m_unk3C;        // +0x3C  25 times the difference, -1 to 1

    void UpdateParams();
    /** Gives the values to the shaders of the player. */
    void Apply() const;
};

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

// ── Outer class: pongPlayer ───────────────────────────────────────────────
// The vtable (0x8203A43C) is modelled as a plain pointer, so no method here is
// declared virtual; the slot of each virtual function is given in its comment.
struct pongPlayer {
    void**              vtable;              // +0x000
    uint32_t            m_flags;             // +0x004
    pcrCreature*        m_pCreature;         // +0x008
    uint32_t            m_unk00C;            // +0x00C
    uint32_t*           m_pBody;             // +0x010  body/transform (float at +12 = speed)
    uint8_t             m_bActive;           // +0x014
    uint8_t             _pad015[7];          // +0x015
    void*               m_pParent;           // +0x01C  (player state) owner passed to the animation nodes
    uint32_t            m_unk020;            // +0x020  (player state) start of an embedded animation list
    uint8_t             m_unk024;            // +0x024
    uint8_t             m_unk025;            // +0x025
    uint8_t             m_unk026;            // +0x026  cleared by every swing
    uint8_t             _pad027[5];          // +0x027
    uint8_t             m_bActivated;        // +0x02C  0: Update logs "player is not active"
    uint8_t             _pad02D[3];          // +0x02D
    void*               m_pLocoState2;       // +0x030  matrix at +0x20
    uint8_t             _pad034[28];         // +0x034
    uint32_t            m_unk050;            // +0x050  (player state) start of a second animation list
    uint8_t             _pad054[16];         // +0x054
    pcrSwingSolver*     m_pSwingSlots[5];    // +0x064  (player state) swings that 0x820CBF18 selects from
    pcrSwingSolver*     m_pSwingSubState;    // +0x078  selected swing
    pcrSwingBlender*    m_pSwingBlender;     // +0x07C
    pongRecoveryState*  m_pRecoveryState;    // +0x080
    uint32_t            m_unk084;            // +0x084
    pongAnimState*      m_pAnimState;        // +0x088
    pongCreatureState*  m_pCreatureState;    // +0x08C  (IsCreatureStateReady, D660)
    pongCreatureState*  m_pCreatureState2;   // +0x090  (IsCreatureState2Active, D6B8)
    pongSwingData*      m_pSwingData;        // +0x094  byte@+341, float@+344, vec3@+352
    uint32_t            m_bodyPartFilter;    // +0x098  (player state) AnimBoneSlotWeightFilter
    uint32_t            m_extraFrame;        // +0x09C  (player state) frame that is laid over everything, or null
    float               m_fadeInEnd;         // +0x0A0  (player state) phase at which a clip hides the movement
    void*               m_pPhysicsBody;      // +0x0A4  vtable slot3 = physics pose update
    void*               m_pPhysicsBound;     // +0x0A8  phBoundCapsule; floats +56,+60,+64,+72
    int32_t             m_swingSelectResult; // +0x0AC  (player state) last result of 0x820CBF18
    float               m_animTimer;         // +0x0B0  compared vs g_recoveryTimerThreshold in D228
    uint8_t             _pad0B4[8];          // +0x0B4
    pongPlayerState*    m_pPlayerState;      // +0x0BC
    uint8_t             _pad0C0[4];          // +0x0C0
    uint8_t             m_unk0C4;            // +0x0C4  cleared by ProcessSwingDecision when no swing starts
    uint8_t             m_bSwingActive;      // +0x0C5  a swing is queued ("Player %d is queueing a swing")
    uint8_t             _pad0C6[2];          // +0x0C6
    int32_t             m_swingInputResult;  // +0x0C8  state code
    int32_t             m_swingInputSlot;    // +0x0CC  index into g_inputScoreByPlayer[]
    float               m_serveSpeed;        // +0x0D0  written on the opponent object by UpdateServeSpeed
    uint8_t             _pad0D4[18];         // +0x0D4
    uint8_t             m_bSwingCommit1;     // +0x0E6 (+230) — checked in 5890_g
    uint8_t             m_bSwingCommit2;     // +0x0E7 (+231)
    uint8_t             _pad0E8[16];         // +0x0E8
    void*               m_pDebugDrawObject;  // +0x0F8  registered for debug drawing when non-null
    uint8_t             _pad0FC[192];        // +0x0FC..+0x1BB
    void*               m_pDrawData;         // +0x1BC (+444) draw/render data object
    uint32_t            m_unk1C0;            // +0x1C0  guest address of the ball object
    pongPlayer*         m_pOpponent;         // +0x1C4 (+452) R:66 W:0 — set once at init
    uint32_t            m_unk1C8;            // +0x1C8
    int32_t             m_playMode;          // +0x1CC  written by pongPlayer_SetPlayMode; 2, 3 and 4 allow a swing
    int32_t             m_inputSlotIdx;      // +0x1D0 (+464) — player's button/input slot index
    int32_t             m_unk1D4;            // +0x1D4  -1 after a full reset; cleared by Deactivate
    int32_t             m_unk1D8;            // +0x1D8  -1 after a full reset
    uint8_t             _pad1DC[1];          // +0x1DC
    uint8_t             m_unk1DD;            // +0x1DD  the stick counts as a swing button
    uint8_t             m_unk1DE;            // +0x1DE
    uint8_t             m_unk1DF;            // +0x1DF
    uint8_t             m_unk1E0;            // +0x1E0
    uint8_t             m_isPoseNew[2];      // +0x1E1  for each frame: the last pose does not count for the motion blur
    uint8_t             _pad1E3[1];          // +0x1E3
    float               m_unk1E4;            // +0x1E4  compared with the target of a shot, like m_unk1E8
    float               m_unk1E8;            // +0x1E8
    void*               m_pSwingTracker;     // +0x1EC  pongSwingTracker
    void*               m_pActionState;      // +0x1F0  aiPlayer
    void*               m_pMessageHandler;   // +0x1F4  serve flag at +0x16B
    uint8_t             _pad1F8[5616];       // +0x1F8  pongHitTiming
    float               m_unk17E8;           // +0x17E8
    uint32_t            m_unk17EC;           // +0x17EC
    pongServeMeter*     m_pServeMeter;       // +0x17F0
    pongPlayerShaderParams* m_pShaderParams;  // +0x17F4
    uint8_t             m_unk17F8;           // +0x17F8  set while the spin stick is in its dead zone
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
    float               m_unk1844;           // +0x1844
    float               m_unk1848;           // +0x1848
    float               m_unk184C;           // +0x184C
    float               m_unk1850;           // +0x1850
    uint8_t             m_unk1854;           // +0x1854
    uint8_t             m_unk1855;           // +0x1855  set by every hit
    uint8_t             _pad1856[2];         // +0x1856
    uint32_t            m_unk1858;           // +0x1858  cleared by every hit
    uint8_t             _pad185C[4];         // +0x185C  plrSwingLogic starts here
    uint8_t             m_unk1860;           // +0x1860
    uint8_t             _pad1861[1];         // +0x1861
    uint8_t             m_unk1862;           // +0x1862
    uint8_t             _pad1863[1];         // +0x1863
    float               m_focusMeter;        // +0x1864  0 to 1000; the computer uses it by gdaiMeterLogic
    uint8_t             _pad1868[8];         // +0x1868
    float               m_unk1870;           // +0x1870  the statistics take it from m_focusMeter
    uint8_t             _pad1874[20];        // +0x1874
    int32_t             m_unk1888;           // +0x1888
    uint8_t             _pad188C[12];        // +0x188C
    float               m_unk1898;           // +0x1898  how much more was spent than the meter had
    uint8_t             _pad189C[16];        // +0x189C
    uint32_t            m_unk18AC;           // +0x18AC  cleared by UpdateCreatureSlotAnims
    float               m_swingStrengthX;    // +0x18B0  passed to 0x8219EF38
    float               m_swingStrengthY;    // +0x18B4  passed to 0x8219EF38
    uint8_t             m_unk18B8;           // +0x18B8
    uint8_t             m_unk18B9;           // +0x18B9
    uint8_t             m_unk18BA;           // +0x18BA
    uint8_t             _pad18BB[1];         // +0x18BB
    float               m_hitLogTime;        // +0x18BC  match time of the last hit, only for the log
    float               m_anticipationTime;  // +0x18C0  match time at which the last swing was final
    float               m_buttonPressTime;   // +0x18C4  match time, by the log text of FinalizeSwing
    uint8_t             m_unk18C8;           // +0x18C8
    uint8_t             m_unk18C9;           // +0x18C9
    uint8_t             m_unk18CA;           // +0x18CA
    uint8_t             m_unk18CB;           // +0x18CB
    uint8_t             _pad18CC[4];         // +0x18CC
    float               m_unk18D0;           // +0x18D0
    float               m_unk18D4;           // +0x18D4
    float               m_unk18D8;           // +0x18D8
    float               m_unk18DC;           // +0x18DC
    float               m_unk18E0;           // +0x18E0
    uint8_t             m_unk18E4;           // +0x18E4
    uint8_t             _pad18E5[3];         // +0x18E5
    float               m_unk18E8;           // +0x18E8
    uint8_t             m_unk18EC;           // +0x18EC  cleared by FinalizeServeSetup
    uint8_t             _pad18ED[3];         // +0x18ED
    float               m_unk18F0;           // +0x18F0
    float               m_unk18F4;           // +0x18F4
    float               m_unk18F8;           // +0x18F8
    uint8_t             m_unk18FC;           // +0x18FC
    uint8_t             _pad18FD[3];         // +0x18FD
    float               m_unk1900;           // +0x1900
    uint8_t             _pad1904[4];         // +0x1904
    float               m_unk1908;           // +0x1908
    float               m_unk190C;           // +0x190C
    float               m_unk1910;           // +0x1910
    float               m_unk1914;           // +0x1914
    pongFootSounds      m_footSounds;          // +0x1918
    uint8_t             m_unk1950;           // +0x1950
    uint8_t             _pad1951[3];         // +0x1951
    float               m_unk1954;           // +0x1954
    float               m_unk1958;           // +0x1958
    uint8_t             m_unk195C;           // +0x195C
    uint8_t             m_unk195D;           // +0x195D
    uint8_t             _pad195E[2];         // +0x195E
    float               m_unk1960;           // +0x1960
    float               m_unk1964;           // +0x1964
    float               m_unk1968;           // +0x1968  0 to 1; follows the byte +0xC4 of the player in the match data
    uint8_t             m_unk196C;           // +0x196C
    uint8_t             m_unk196D;           // +0x196D
    uint8_t             _pad196E[2];         // +0x196E
    float               m_unk1970;           // +0x1970
    float               m_unk1974;           // +0x1974
    pongDeferredCall    m_deferredCall;      // +0x1978
    float               m_unk1984;           // +0x1984
    uint8_t             m_unk1988;           // +0x1988
    uint8_t             m_unk1989;           // +0x1989  set while a reset is pending (pongPlayer_62C0_g)
    uint8_t             _pad198A[2];         // +0x198A
    int32_t             m_unk198C;           // +0x198C
    uint8_t             _pad1990[20];        // +0x1990
    float               m_unk19A4;           // +0x19A4
    float               m_unk19A8;           // +0x19A8
    float               m_unk19AC;           // +0x19AC
    float               m_unk19B0;           // +0x19B0  push of the ball's spin to the side, see pongPlayer_AimAgainstSpin
    float               m_unk19B4;           // +0x19B4  the same up and down
    uint8_t             _pad19B8[8];         // +0x19B8
    uint8_t             m_unk19C0;           // +0x19C0
    uint8_t             m_unk19C1;           // +0x19C1
    uint8_t             m_unk19C2;           // +0x19C2
    uint8_t             m_unk19C3;           // +0x19C3
    uint8_t             m_unk19C4;           // +0x19C4
    uint8_t             m_unk19C5;           // +0x19C5
    uint8_t             _pad19C6[2];         // +0x19C6
    float               m_unk19C8;           // +0x19C8
    float               m_unk19CC;           // +0x19CC
    float               m_unk19D0;           // +0x19D0
    uint8_t             m_unk19D4;           // +0x19D4
    uint8_t             m_unk19D5;           // +0x19D5
    uint8_t             m_unk19D6;           // +0x19D6
    uint8_t             m_unk19D7;           // +0x19D7
    uint8_t             m_unk19D8;           // +0x19D8
    uint8_t             _pad19D9[3];         // +0x19D9
    uint32_t            m_swingFlags;        // +0x19DC  input of ProcessSwingDecision
    uint8_t             m_unk19E0;           // +0x19E0
    uint8_t             m_unk19E1;           // +0x19E1
    uint8_t             m_unk19E2;           // +0x19E2  non-zero limits the spin value to [-4, 31]
    uint8_t             _pad19E3[1];         // +0x19E3
    float               m_unk19E4;           // +0x19E4
    float               m_unk19E8;           // +0x19E8
    uint8_t             m_unk19EC;           // +0x19EC
    uint8_t             m_unk19ED;           // +0x19ED
    uint8_t             _pad19EE[4];         // +0x19EE
    uint8_t             m_unk19F2;           // +0x19F2  report walking and standing, see pongPlayer_SendMovement
    uint8_t             m_bNetDirtyEnabled;  // +0x19F3  network dirty tracking enabled
    uint32_t            m_netDirtyFlags;     // +0x19F4  network dirty bitfield
    int32_t             m_unk19F8;           // +0x19F8
    float               m_unk19FC;           // +0x19FC

    void ScalarDtor(int flags);              // slot 0 — @ 0x8218B3C0
    bool IsMatchSlotValid() const;           // slot 1 — @ 0x8218EDB0
    void Update();                           // slot 3 — @ 0x8218CF08
    void CheckButtonInput();                 // slot 7 — @ 0x8218EE10
    void UpdateReplay();                     // slot 8 — @ 0x8218E178
    void OnButtonReleased();                 // slot 9 — @ 0x821935B8

    // ── State queries (pong_player_state.cpp) ──────────────────────────
    bool IsSwingTimerActive()     const;  // @ 0x820CD550
    bool IsRecovering()           const;  // @ 0x820CD598
    bool IsSwingPhaseBlocked()    const;  // @ 0x820CD5F0
    bool IsCreatureStateReady()   const;  // @ 0x820CD660
    bool IsCreatureState2Active() const;  // @ 0x820CD6B8
    bool CanAcceptSwingInput()    const;  // @ 0x820CC3C8
    bool IsBeforeSwingPeak()      const;  // @ 0x820CDCD8
    bool IsSwingApexReached()     const;  // @ 0x820CDA58
    bool IsSwingSystemIdle()      const;  // @ 0x820CDDC0
    bool IsInReturnPosition()     const;  // @ 0x820CDE98
    vec3 GetSwingTargetVector()   const;  // @ 0x820CD7B0
    void CancelSwing();                                   // @ 0x820CD908
    void UpdateAnimationState();                          // @ 0x820CD228
    bool IsLocomotionReady() const;                       // @ 0x82192578
    bool CheckOpponentSwingApex() const;                  // @ 0x82195890

    // ── Recovery (pong_player_recovery.cpp) ────────────────────────────
    bool IsActionComplete()       const;                  // @ 0x820C7890
    void SetupRecoverySlots(const vec3* pSlotA,
                            const vec3* pSlotB);          // @ 0x820C7248

    // ── Per-frame update and swing decision (pong_player.cpp) ───────────
    void UpdatePhysicsAndSwingInput();                    // @ 0x820C5FB8
    void ProcessSwingDecision(const uint32_t* swingFlags, bool reselect,
                              bool cancelFirst,
                              const vec3* pTargetVec);    // @ 0x820C7038
    void SetSwingActiveState(bool active);                // @ 0x820C7C78
    void UpdateCreatureSlotAnims(uint8_t resetFlag);      // @ 0x821987B0
    void RegisterDebugDrawEntries();                      // @ 0x8218BB38
    void UpdateOpponentBoundTransform();                  // @ 0x82194C08

    // ── Shots and serves (pong_player_shot.cpp) ────────────────────────
    void UpdateSwingTrajectory();                         // @ 0x82192CD0
    void InitMovementAndContact();                        // @ 0x82195D50
    void UpdateServeSpeed();                              // @ 0x8218CD48
    void ResetServePosition();                            // @ 0x821936D8
    void UpdateOpponentSwingTiming(float swingDir, float swingPower); // @ 0x82193738
    void SendServeOrMovementMessage(vec3* targetVec,
                                    uint8_t hasDirectMovement);       // @ 0x82195598

    // ── Network dirty flags (pong_player_net.cpp) ──────────────────────
    // The Vt variants are the thunks at 0x82199188..0x821991E8.
    void MarkNetDirtyPosition();                          // @ 0x82198AC0
    void MarkNetDirtyRotation();                          // @ 0x82198AE0
    void MarkNetDirtyVelocity();                          // @ 0x82198B00
    void MarkNetDirtyAnimation();                         // @ 0x82198B20
    void MarkNetDirtyShotState();                         // @ 0x82198B40
    void MarkNetDirtyStamina();                           // @ 0x82198B60
    void MarkNetDirtyScore();                             // @ 0x82198B80
    void VtMarkNetDirtyPosition();                        // @ 0x82199188
    void VtMarkNetDirtyRotation();                        // @ 0x82199198
    void VtMarkNetDirtyVelocity();                        // @ 0x821991A8
    void VtMarkNetDirtyAnimation();                       // @ 0x821991B8
    void VtMarkNetDirtyShotState();                       // @ 0x821991C8
    void VtMarkNetDirtyStamina();                         // @ 0x821991D8
    void VtMarkNetDirtyScore();                           // @ 0x821991E8
};

static_assert(sizeof(void*) != 4 || (offsetof(pongPlayer, m_inputSlotIdx) == 0x1D0
                                     && offsetof(pongPlayer, m_unk17E8) == 0x17E8
                                     && offsetof(pongPlayer, m_footSounds) == 0x1918
                                     && offsetof(pongPlayer, m_unk19FC) == 0x19FC),
              "pongPlayer layout");

// ── Inner heap state: pongPlayerState ────────────────────────────────────
// Same layout as pongPlayer; used for the heap-allocated state sub-object.
// NOTE: get_class_context reports pongPlayer has 3 vtables (multiple
//       inheritance or virtual-base) and rtti_classes.txt has no distinct
//       `pongPlayerState` RTTI entry — consistent with pongPlayerState being
//       a re-use of pongPlayer's layout at +0xBC, treated as inheritance
//       here for compile-time typing. The 0x820CDxxx state queries are
//       declared once, on pongPlayer.
struct pongPlayerState : pongPlayer {
    // On this object +0x08 holds the player index, not a pointer.
    int32_t PlayerIndex() const {
        return static_cast<int32_t>(reinterpret_cast<uintptr_t>(m_pCreature));
    }
};


// ── Global constants and singletons ──────────────────────────────────────
extern const float g_recoveryTimerThreshold; // @ 0x8202D108
extern const float g_swingPhaseThreshold;    // @ 0x8202D110
extern const float g_kZero;                  // @ 0x8202D110
extern const float g_kSwingScaleFactor;      // @ 0x82079BB8 = 1/30
extern const vec3  g_hitVectorFlip;         // @ 0x82606750  zero in the image
extern uint8_t     g_swingInFlightFlag;      // @ 0x8260633C
extern uint32_t    g_swingCountFlag;         // @ 0x82606340

// ── Swing input and court bounds (pong_player_swing.cpp) ───────────────
bool pongPlayer_IsLocoStateReady(void* locoState);                    // @ 0x820D6AA0
void pongPlayer_ComputeSwingStrength(void* swingData, float limit,
                                     float* outStrength, vec3* outTarget); // @ 0x820D42E0
void pongPlayer_GetRacketPosition(vec3* out, void* physicsBound);     // @ 0x820CAB48
bool pongPlayer_ProcessSwingInput(pongPlayer* player, float startTime); // @ 0x820C73E8
bool pongAnimState_StartClip(void* animState, float startTime);       // @ 0x820DC7A0
void pongAnimState_Update(pongAnimState* state);                      // @ 0x820DC540
/** Where the movement comes back, as a fraction of the clip. @ 0x820DC8E0 */
float pongAnimState_GetEndPhase(const pongAnimState* state);
extern "C" void gdGameData_GetPlayerArea(const gdGameData* gameData, int playerIndex,
                                         void* outLower, void* outUpper);    // @ 0x821C9CD0
