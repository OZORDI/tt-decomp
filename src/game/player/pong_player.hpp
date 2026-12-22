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
 *   A NaN timer therefore counts as running.  See pongTimingState::IsRunning.
 */

#pragma once

#include <stdint.h>

// Forward declarations
struct pcrCreature;
struct pongTimingState;
struct vec3 {
    float x, y, z;
    float _pad;  // 16-byte aligned on PPC AltiVec
};
// pongTimingSubState: swing timing sub-state (large struct, ~342+ bytes)
struct pongTimingSubState {
    void*       vtable;           // +0x00
    uint8_t     _pad04[28];       // +0x04..+0x1F
    uint8_t     m_locoState[16];  // +0x20 (32)  start of the embedded locomotion state (passed by address)
    void*       m_pVelRecord;     // +0x30 (48)  clip record (float at +12 = speed)
    uint8_t     _pad34[108];      // +0x34..+0x9F
    float       m_swingProgress;  // +0xA0 (160) — cumulative swing progress
    uint8_t     _padA4[176];      // +0xA4..+0x153
    int16_t     m_swingSubFrame;  // +0x154 (340) — frame count for the timing fraction
    uint8_t     _pad156[2];       // +0x156..+0x157
    uint8_t     m_locoFlags;      // +0x158 (344) — loco flags (bit 3=0x8, bit 2=0x4)
    uint8_t     _pad159[39];      // +0x159..+0x17F
    vec3        m_targetPosition; // +0x180 (384) written by game_D468
};
struct pongRecoveryState;
struct pongAnimState;
struct pongCreatureState;
struct pongPlayerState;

struct pongSwingData {
    uint32_t vtable_ptr;       // +0x000 guest vtable address
    uint8_t  _pad004[337];     // +0x004..+0x154
    uint8_t  m_bAlternateInput; // +0x155
    uint8_t  m_bTriggered;     // +0x156
    uint8_t  _pad157;          // +0x157
    float    m_swingStrength;  // +0x158
    uint8_t  _pad15C[4];       // +0x15C..+0x15F
    float    m_swingVec[4];    // +0x160 16-byte vector
};

static_assert(sizeof(pongSwingData) == 0x170,
              "pongSwingData PPC32 overlay size mismatch");


// ── Sub-struct: pongTimingState ──────────────────────────────────────────
struct pongTimingState {
    uint8_t     _pad0[12];       // +0x00..+0x0B
    float       m_targetX;       // +0x0C  zero-filled by CancelSwing
    float       m_targetY;       // +0x10
    float       m_targetZ;       // +0x14
    float       m_unk18;         // +0x18  set to 1.0 by CancelSwing
    float       m_currentTime;   // +0x1C (28) elapsed swing time
    float       m_currentTime2;  // +0x20 (32)
    float       m_peakTime;      // +0x24 (36) compared with m_currentTime by IsBeforeSwingPeak
    float       m_unk28;         // +0x28 (40)
    float       m_unk2C;         // +0x2C (44)
    float       m_targetTime;    // +0x30 (48) full swing duration
    uint8_t     _pad2[12];       // +0x34..+0x3F
    float       m_vel0;          // +0x40 (64)
    float       m_vel1;          // +0x44 (68)
    float       m_vel2;          // +0x48 (72)
    uint8_t     _pad3[4];        // +0x4C..+0x4F
    vec3        m_swingTargetVec;// +0x50 (80) 16-byte aligned swing target vector
    uint8_t     _pad4[40];       // +0x60..+0x87
    uint32_t    m_playerIndex;   // +0x88 (136) creature lookup key / index into the per-player side bytes
    uint8_t     _pad5[1];        // +0x8C
    uint8_t     m_bComplete;     // +0x8D (141) cleared by CancelSwing

    // Not yet at the target time; NaN counts as running.
    bool IsRunning() const { return !(m_currentTime >= m_targetTime); }
};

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
struct pongAnimState {
    void*       vtable;          // +0x00
    void*       m_pFrameArray;   // +0x04  frame-data array pointer
    uint8_t     _pad08[8];       // +0x08..+0x0F
    void*       m_pAnimSubState; // +0x10 (16)  anim blender sub-state (crAnimBlenderState)
    uint8_t     _pad14[70];      // +0x14..+0x59
    uint16_t    m_phaseFlags;    // +0x5A (90)  bit 0 = IsSwingPhaseBlocked secondary
    uint8_t     _pad5C[4];       // +0x5C..+0x5F
    float       m_animProgress;  // +0x60 (96)  current frame index (cast to int for array lookup)
    uint8_t     _pad64[36];      // +0x64..+0x87
    uint8_t     _pad88[268];     // +0x88..+0x193
    int32_t     m_frameIndex;    // +0x194 (404) frame index for apex fraction computation
    uint8_t     _pad198[4];      // +0x198..+0x19B
    float       m_swingPhase;    // +0x19C (412) — confirmed from D908, 73E8
    uint32_t    m_flags;         // +0x1A0 (416)
    float       m_animPhase;     // +0x1A4 (420)
};

// ── Sub-struct: pongCreatureState ────────────────────────────────────────
struct pongCreatureState {
    void**      vtable;              // +0x00
    uint8_t     _pad04[420];         // +0x04..+0x1A7
    uint8_t     m_postPointFlag;     // +0x1A8 (424)  post-point face animation trigger
    bool IsActive() const { return ((bool(*)(const pongCreatureState*))vtable[6])(this); }
    bool IsReady()  const { return ((bool(*)(const pongCreatureState*))vtable[7])(this); }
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
    uint8_t             m_unk024;            // +0x024  0: SaveDrawData logs "player is not active"
    uint8_t             _pad025[7];          // +0x025
    uint8_t             m_bActivated;        // +0x02C  0: Update logs "player is not active"
    uint8_t             _pad02D[3];          // +0x02D
    void*               m_pLocoState2;       // +0x030  matrix at +0x20
    uint8_t             _pad034[28];         // +0x034
    uint32_t            m_unk050;            // +0x050  (player state) start of a second animation list
    uint8_t             _pad054[16];         // +0x054
    pongTimingSubState* m_pSwingSlots[5];    // +0x064  (player state) swings that 0x820CBF18 selects from
    pongTimingSubState* m_pSwingSubState;    // +0x078  selected swing
    pongTimingState*    m_pTimingState;      // +0x07C
    pongRecoveryState*  m_pRecoveryState;    // +0x080
    uint32_t            m_unk084;            // +0x084
    pongAnimState*      m_pAnimState;        // +0x088
    pongCreatureState*  m_pCreatureState;    // +0x08C  (IsCreatureStateReady, D660)
    pongCreatureState*  m_pCreatureState2;   // +0x090  (IsCreatureState2Active, D6B8)
    pongSwingData*      m_pSwingData;        // +0x094  byte@+341, float@+344, vec3@+352
    uint8_t             _pad098[12];         // +0x098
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
    uint32_t            m_unk1C0;            // +0x1C0  passed to 0x8219EF38
    pongPlayer*         m_pOpponent;         // +0x1C4 (+452) R:66 W:0 — set once at init
    uint32_t            m_unk1C8;            // +0x1C8
    int32_t             m_playMode;          // +0x1CC  written by pongPlayer_5C00_g; 2, 3 and 4 allow a swing
    int32_t             m_inputSlotIdx;      // +0x1D0 (+464) — player's button/input slot index
    uint8_t             _pad1D4[20];         // +0x1D4
    void*               m_unk1E8;            // +0x1E8
    void*               m_pSwingTracker;     // +0x1EC  passed to 0x8219EF38 and 0x8219F2A0
    void*               m_pActionState;      // +0x1F0 (+496) — passed to pongPlayer_InitActionState
    void*               m_pMessageHandler;   // +0x1F4  serve flag at +0x16B
    uint8_t             _pad1F8[5644];       // +0x1F8..+0x1803
    void*               m_pCreatureSlots[4]; // +0x1804
    uint8_t             _pad1814[44];        // +0x1814
    void*               m_unk1840;           // +0x1840  +4 of this object is registered for debug drawing
    uint8_t             _pad1844[104];       // +0x1844
    uint32_t            m_unk18AC;           // +0x18AC  cleared by UpdateCreatureSlotAnims
    float               m_swingStrengthX;    // +0x18B0  passed to 0x8219EF38
    float               m_swingStrengthY;    // +0x18B4  passed to 0x8219EF38
    uint8_t             m_unk18B8;           // +0x18B8
    uint8_t             _pad18B9[51];        // +0x18B9
    uint8_t             m_unk18EC;           // +0x18EC  cleared by FinalizeServeSetup
    uint8_t             _pad18ED[131];       // +0x18ED
    float               m_unk1970;           // +0x1970
    float               m_unk1974;           // +0x1974
    uint8_t             _pad1978[17];        // +0x1978
    uint8_t             m_unk1989;           // +0x1989  set while a reset is pending (pongPlayer_62C0_g)
    uint8_t             _pad198A[34];        // +0x198A
    float               m_unk19AC;           // +0x19AC
    uint8_t             _pad19B0[50];        // +0x19B0
    uint8_t             m_unk19E2;           // +0x19E2  non-zero limits the spin value to [-4, 31]
    uint8_t             _pad19E3[10];        // +0x19E3
    uint8_t             m_unk19ED;           // +0x19ED
    uint8_t             _pad19EE[5];         // +0x19EE
    uint8_t             m_bNetDirtyEnabled;  // +0x19F3  network dirty tracking enabled
    uint32_t            m_netDirtyFlags;     // +0x19F4  network dirty bitfield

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
    void GetSwingTargetVector(vec3* out,
                              pongPlayer* state) const;   // @ 0x820CD7B0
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
    void SaveDrawData();                                  // @ 0x8218E860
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
extern void*       g_geomSingleton;         // @ 0x825EAB28  same object as g_input_obj_ptr
extern uint8_t     g_swingInFlightFlag;      // @ 0x8260633C
extern uint32_t    g_swingCountFlag;         // @ 0x82606340

// ── Swing input and court bounds (pong_player_swing.cpp) ───────────────
pongSwingData* pongPlayer_GetBoundSwingData(const void* physicsBound);
bool pongPlayer_IsLocoStateReady(void* locoState);                    // @ 0x820D6AA0
void pongPlayer_ComputeSwingStrength(void* swingData, float limit,
                                     float* outStrength, vec3* outTarget); // @ 0x820D42E0
void pongPlayer_GetRacketPosition(vec3* out, void* physicsBound);     // @ 0x820CAB48
bool pongPlayer_ProcessSwingInput(pongPlayer* player, float startTime); // @ 0x820C73E8
extern "C" void pongPlayer_9CD0_g(void* courtData, int playerIndex,
                                  void* outLower, void* outUpper);    // @ 0x821C9CD0
