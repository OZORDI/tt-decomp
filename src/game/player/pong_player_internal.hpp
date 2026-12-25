/**
 * pong_player_internal.hpp — declarations shared by the pong_player*.cpp files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Holds the overlays of the objects that the player code works on besides
 * pongPlayer itself, the helpers for reading guest memory, and the externs
 * that more than one of these files needs. Offsets are PPC32 offsets.
 */

#pragma once

#include "game/pong_shell.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/match/match_timing.hpp"
#include "game/table_dims.hpp"
#include "physics/ph_field_access.hpp"
#include "platform/host_address.h"
#include "pong_blender.hpp"
#include "pong_player.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/creature/locomotion_controller.hpp"
#include "rage/math/refined_estimate.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/pong_controls.hpp"

// ── Guest memory helpers ─────────────────────────────────────────────────
// For raw memory that has no typed overlay: pointers there are 32-bit guest
// addresses.
namespace pongGuest {

template <typename T>
inline T* GuestPtr(uint32_t address) {
    return static_cast<T*>(HostPointer(address));
}

using ::FieldAt;

template <typename T>
inline T* ReadGuestPtr(const void* object, uint32_t byteOffset) {
    return GuestPtr<T>(FieldAt<uint32_t>(object, byteOffset));
}

// Calls virtual function `slot` (vtable byte offset / 4) of a guest object.
template <typename Result = void, typename... Args>
inline Result CallVirtual(void* object, uint32_t slot, Args... args) {
    using Method = Result (*)(void*, Args...);
    void* function = ReadGuestPtr<void>(ReadGuestPtr<void>(object, 0), slot * 4);
    return reinterpret_cast<Method>(function)(object, args...);
}

// One-bit mask as PPC `slw` builds it: shifts of 32..63 give 0.
inline uint8_t SlotMask(uint32_t slot) {
    return static_cast<uint8_t>((slot & 0x20) ? 0u : (1u << (slot & 0x1F)));
}

// Two fsel steps: raise to the lower bound, then cap at the upper bound.
// A NaN value becomes the lower bound.
inline float ClampToRange(float value, float lower, float upper) {
    const float raised = (value - lower >= 0.0f) ? value : lower;
    return (raised - upper >= 0.0f) ? upper : raised;
}

}  // namespace pongGuest

struct netDataBlock;

// ── Tables reached through globals ───────────────────────────────────────

// ── Swing target grid and tracker ────────────────────────────────────────

// Line segment of the grid: two end points and a "computed" flag.
struct pongGridEdge {
    vec3    m_start;               // +0x00
    vec3    m_end;                 // +0x10
    uint8_t m_bValid;              // +0x20
    uint8_t m_paddingAfterBValid[15];  // +0x21
};

// One cell of the 3x3 grid. Cells start at +0x3D0 (margin added) and +0x730.
/** Place on one half of the table, as fractions of its width and length. */
struct pongGridPoint {
    float x;
    float z;
};

struct pongGridCell {
    uint8_t m_mode;                // +0x00
    uint8_t m_zone;                // +0x01
    pongGridPoint m_center;        // +0x04
    uint8_t m_paddingAfterCenter[4];  // +0x0C
    vec3    m_target;              // +0x10  written by UpdateTarget
    vec3    m_corner[4];           // +0x20

    void  Reset();                                                // @ 0x8219E748
    vec3* UpdateTarget();                                         // @ 0x8219E7B0
};

struct pongSwingGrid {
    pongGridEdge m_rowEdges[4];       // +0x000
    pongGridEdge m_columnEdges[4];    // +0x0C0
    pongGridEdge m_rowEdgesFlat[4];   // +0x180  without the offset at +0x360
    pongGridEdge m_columnEdgesFlat[4]; // +0x240
    vec3    m_reservedPositions[4];  // +0x300  only cleared, purpose unknown
    vec3    m_targetPosition;      // +0x340
    float   m_reservedAfterTargetPosition;  // +0x350  only cleared, purpose unknown
    float   m_reservedBeforeOffset;  // +0x354  only cleared, purpose unknown
    uint8_t m_paddingBeforeOffset[8];  // +0x358
    vec3    m_offset;              // +0x360
    vec3    m_targetOffset;        // +0x370
    vec3    m_movementLimit;       // +0x380  X and Z limits used by ClampMovementToCourtBounds
    vec3    m_stickOffset;         // +0x390
    vec3    m_lastStickOffset;     // +0x3A0
    uint8_t m_zone;                // +0x3B0  selects m_zoneA or m_zoneB of pongTableDims
    uint8_t m_mode;                // +0x3B1
    int32_t m_column;              // +0x3B4
    int32_t m_row;                 // +0x3B8
    uint8_t m_isServe;             // +0x3BC
    float   m_stickStep;           // +0x3C0
    uint8_t m_isMovingLeft;        // +0x3C4
    uint8_t m_isMovingRight;       // +0x3C5
    uint8_t m_isMovingUp;          // +0x3C6
    uint8_t m_isMovingDown;        // +0x3C7
    uint8_t m_isNearEdge;          // +0x3C8
    int32_t m_kickPitchOffset;     // +0x3CC  -15 to 0, becomes m_kickPitchOffset of the shot when it is below 0
    pongGridCell m_cells[9];       // +0x3D0
    pongGridCell m_cellsFlat[9];   // +0x730

    void Initialize(uint8_t mode, uint8_t zone);                  // @ 0x8219DF38
    void Clear();                                                 // @ 0x8219E640
    const vec3* UpdateTargetPosition();                           // @ 0x8219E6D8
    void InitializeCells(int columns, int rows, uint8_t mode);    // @ 0x8219E008
    void InitializeEdges(int columns, int rows, uint8_t mode,
                         uint8_t includeFlat);                    // @ 0x8219E2C8
    void ClampMovementToCourtBounds(float* delta) const;          // @ 0x8219D558
    void MoveTargetOffset(float left, float right, float up, float down, uint8_t isComputer,
                          uint8_t isServing);                     // @ 0x8219D0F0
    void LimitTargetOffset();                                     // @ 0x8219D2A8
    pongSwingGrid* Construct();                                   // @ 0x8219CF90
    /** The unnamed parameters are not looked at. */
    void MoveByStick(const vec3* kick, int32_t direction, const vec3* ball, float* movement, float strength,
                     float resistance, uint8_t isOutside, uint8_t, uint8_t isServing);  // @ 0x8219D8E8
    bool IsDirectionOutward(int32_t direction);                   // @ 0x8219D630
    void UpdatePitchOffset(const vec3* kick, const vec3* offset, uint8_t isFarSide);    // @ 0x8219DE18
};

// Object at pongPlayer +0x1EC.

/** Where the shot of a player goes: the aim and its two grids.  [vtable @ 0x8203A824] */
struct shotTarget : rage::datBase {
    float       m_aimMoveX;        // +0x0004  moves to -1, 0 or 1 by the X of the aim, see UpdateAim
    float       m_aimMoveY;        // +0x0008  the same for the Y
    float       m_edgeAimX;        // +0x000C  X that a player at the edge of its area adds to the aim
    uint8_t     m_paddingAfterEdgeAimX[4];  // +0x0010
    float       m_limitX;          // +0x0014  of the aim
    float       m_limitZ;          // +0x0018
    uint8_t     m_paddingAfterLimitZ[8];  // +0x001C
    float       m_scaleX;          // +0x0024  applied to the X and Y input
    float       m_scaleZ;          // +0x0028  applied to the Z input
    pongPlayer* m_pOwner;          // +0x002C
    vec3        m_position;        // +0x0030
    float       m_softShotMoveY;   // +0x0040
    float       m_angleDegrees;    // +0x0044
    float       m_offsetX;         // +0x0048
    float       m_offsetY;         // +0x004C
    float       m_marginX;         // +0x0050  clamped to [0, 0.5]
    uint8_t     m_hasAimStart;     // +0x0054
    uint8_t     m_reservedAfterAimStart;  // +0x0055  only cleared, purpose unknown
    uint8_t     m_reservedBeforeGrids;  // +0x0056  only cleared, purpose unknown
    uint8_t     m_paddingBeforeGrids[9];  // +0x0057
    pongSwingGrid m_gridA;         // +0x0060
    pongSwingGrid m_gridB;         // +0x0AF0
    uint8_t     m_bUseFixedTarget;  // +0x1580  copied to pongBallHitData +0xD8
    int32_t     m_stompEffect;     // +0x1584  "FootStompVibe" of g_pVibMgr, a guest address
    uint8_t     m_reservedAfterStompEffect;  // +0x1588  only cleared, purpose unknown
    uint8_t     m_isTargetOutside;  // +0x1589

    void UpdateTimingAdjustment();                                // @ 0x8219FAB8
    void UpdateGridAim(uint8_t isSoftShot);                      // @ 0x8219E830
    void ProcessInputVector(uint8_t flags, float x, float y, float z, float unused1,
                            float unused2);                       // @ 0x821A0050
    float GetPressure(float ballSpeed, float unused);             // @ 0x8219FDD0
    void ResetTrackingState();                                    // @ 0x8219FA40
    void FinalizeServeSetup();                                    // @ 0x8219F9C0
    void StopVibration();                                         // @ 0x8219FCD8

    // pong_player_remote.cpp
    void CorrectServeTarget(const rage::phCollider* collider);    // @ 0x8219FBD8

    // pong_swing_aim.cpp
    /** `ball` is the instance of the ball, whose collider keeps the target of a serve off the edge. */
    void UpdateAim(float strengthX, float strengthY, const void* ball, float speed, uint8_t inPlayMode4,
                   uint8_t side, uint8_t isSoftShot);            // @ 0x8219EF38
    void ApplyAim(const float* playerPosition);                   // @ 0x8219F2A0
    void AddAimError();                                           // @ 0x8219F7B0
    void MoveBySpin(int unused, float left, float right, float up, float down);  // @ 0x8219EE88
};

static_assert(sizeof(void*) != 4 || (offsetof(shotTarget, m_position) == 0x30
                                     && offsetof(shotTarget, m_gridA) == 0x60
                                     && offsetof(shotTarget, m_stompEffect) == 0x1584),
              "shotTarget layout");

// ── Globals ──────────────────────────────────────────────────────────────
class gdReplayMgr;
extern pongShell* g_pShell;               // @ 0x825EAB30
extern float    g_inputScoreByPlayer[];   // @ 0x825EAB40
extern gdReplayMgr* g_pReplayMgr;         // @ 0x8271A2EC
extern pongBallInstance** g_gameBallStatePtr; // @ 0x8271A2F4  points to a pointer to the ball
extern void*    g_pTableDims;             // @ 0x8271A304  pongTableDims*
extern void*    g_pCamShotMgr;            // @ 0x8271A318
extern ControllerRecords* g_pInputDataMgr;    // @ 0x8271A31C
extern void*    g_pActiveCamera;          // @ 0x8271A32C
extern int32_t  g_currentInputSlot;       // @ 0x82606578
extern vec3     g_gridCellOffset;         // @ 0x82606720  added by pongGridCell::UpdateTarget
extern const uint8_t g_zeroVector[16];           // @ 0x8261A0C0  used here as the zero vector
extern "C" float    g_cm_frameTime;           // @ 0x825CAEC0  1/60 in the image, rewritten at run time
extern const float g_kFloatOne;           // @ 0x8202D108  1.0
extern const float g_kFloatZero;          // @ 0x8202D110  0.0

/** The vector unit adds the three products exactly and rounds once. */
inline float DotRoundedOnce(const vec3& a, const vec3& b) {
    return static_cast<float>(static_cast<double>(a.x) * b.x + static_cast<double>(a.y) * b.y +
                              static_cast<double>(a.z) * b.z);
}

// Zero for a vector without length.
inline vec3 NormalizeOrZero(const vec3& v) {
    const float scale = rage::RefinedInverseRoot(DotRoundedOnce(v, v));
    return { v.x * scale, v.y * scale, v.z * scale, 0.0f };
}

bool pongPlayer_IsInAIBattle(const pongPlayer* player);                    // @ 0x82195B60 (was pongPlayer_5B60_gen)

inline gdGameData* MatchSlots() {
    return g_pGameData;
}
inline const pongShell* GameShell() {
    return g_pShell;
}
inline pongTableDims* TableDims() {
    return static_cast<pongTableDims*>(g_pTableDims);
}
inline pongBallHitData* ShotEntry(int32_t slot) {
    return &g_playerShots[slot].m_hit;
}
inline pongShot* ShotHeader(int32_t slot) {
    return &g_playerShots[slot];
}
// The controller of a player, -1 when there is none.
inline int32_t PlayerRecordIndex(int32_t slot) {
    return g_pInputDataMgr->m_playerControllers[slot];
}
inline ControllerRecord* PlayerRecord(int32_t recordIndex) {
    return &g_pInputDataMgr->m_records[recordIndex];
}

/** Whether the computer plays for the player: always, or for the moment. */
inline bool IsComputerControlled(const pongPlayer* player) {
    return MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_CPU
        || pongPlayer_IsInAIBattle(player);
}
/** The play modes that belong to a serve. */
inline bool IsInServeMode(const pongPlayer* player) {
    return player->m_playMode == PLAY_MODE_WAITING || player->m_playMode == PLAY_MODE_SERVE
        || player->m_playMode == PLAY_MODE_RESTING;
}
/** Whether the player of a slot is on fire at any of the three levels. */
inline bool IsOnFire(int32_t slot) {
    const gdGameData::NotifiedFlag* columns = MatchSlots()->m_onFire[slot];
    for (int i = 0; i < 3; ++i) {
        if (columns[i].m_isSet)
            return true;
    }
    return false;
}
/** Hit zones that are treated alike; what they have in common is not established. */
inline bool IsZoneOfGroup(int32_t zone) {
    return zone == 8 || zone == 16 || zone == 2 || zone == 10 || zone == 3 || zone == 11;
}
/** Receivers of a message about one player. */
inline int PlayerMessageFlags(int32_t slot) {
    return (slot ? 2 : 1) | 0x40;
}
/** The same for the messages that go to this machine only. */
inline int LocalPlayerMessageFlags(int32_t slot) {
    return slot ? 2 : 1;
}

/** Controller of the creature that a mover belongs to, or null. */
inline pongLocomotionController* pongMover_GetLocomotion(const void* mover) {
    const pongCreature* const creature = static_cast<const pongMover*>(mover)->m_creature;
    return creature->m_blender->m_locomotion;
}

// ── Functions of other modules ───────────────────────────────────────────
extern "C" void rage_DebugLog(const char* format, ...);                        // @ 0x8240E6D0  logging, empty in release
extern void PostGameMessage(int messageId, int flags, int count, void* data); // @ 0x8225E6E0 (was pg_E6E0_msg)
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00 (was pg_9C00_g)
extern int32_t ActiveCamera_IsFirstShotSet(void* matchConfig);            // @ 0x821E7CC0 (was pongPlayer_7CC0_g)
extern float pongPlayer_GetTopSpeed(pongPlayer* player);                   // @ 0x8218C7A8
extern void pongPlayer_MoveTo(pongPlayer* player, float x, float z, float timeLeft, float topSpeed);  // @ 0x82195DF0

// ── Functions defined in the pong_player*.cpp files ──────────────────────

// pong_player_process.cpp
bool pongPlayer_IsSwingPressed(pongPlayer* player);                       // @ 0x8218EBA8
bool pongPlayer_IsSwingButtonPressed(pongPlayer* player);                 // @ 0x8218ECA0
void pongPlayer_AimSwing(pongPlayer* player);                             // @ 0x8218EFD0
void pongPlayer_InitSwing(pongPlayer* player);                            // @ 0x82190780
void pongPlayer_ChooseSwingType(pongPlayer* player);                      // @ 0x82190988
void pongPlayer_SetupSwing(pongPlayer* player);                           // @ 0x82190D38
float pongPlayer_GetSpinStickStrength(const pongPlayer* player);          // @ 0x82192490
void pongPlayer_ReleaseStick(pongPlayer* player);                         // @ 0x82195ED8
void pongPlayer_InitServe(pongPlayer* player);                            // @ 0x82192D88
void pongPlayer_SetupServe(pongPlayer* player);                           // @ 0x82192F00
void pongPlayer_UpdateCameraShot(pongPlayer* player);                     // @ 0x82198840
bool pongPlayer_IsCameraChangePressed(const pongPlayer* player);          // @ 0x82195918
bool pongPlayer_CanChangeCamera(const pongPlayer* player);                // @ 0x82195A70

// pong_player_shot.cpp
void pongPlayer_StartServe(pongPlayer* player);                           // @ 0x82193190
void pongPlayer_HitBall(pongPlayer* player);                              // @ 0x821981D0
void pongPlayer_SendApex(pongPlayer* player, float hitTimeError);         // @ 0x821984B8

// pong_player_net.cpp
void pongPlayer_SendMovement(pongPlayer* player);                         // @ 0x82194DC0
void pongPlayer_WriteSyncedValues(const pongPlayer* player, netDataBlock* block);  // @ 0x82195010

// pong_serve_meter.cpp
void pongTrainingHud_SetServeMeter(void* trainingHud, float value);       // @ 0x822FAB80

// pong_swing_power.cpp
void pongPlayer_ChargeSwing(pongPlayer* player, float left, float right, float up, float down);  // @ 0x82193A68
bool pongPlayer_IsSpinTooEarly(const pongPlayer* player);                 // @ 0x82194648
void pongPlayer_AimAgainstSpin(pongPlayer* player);                       // @ 0x82194720

// ball/pong_shot_speed.cpp
void pongShot_UpdateSpeed(void* header, float meter, int32_t level);      // @ 0x822836C8
void pongShot_UpdateElasticity(void* header, float meter, int32_t level); // @ 0x82283F10
int32_t pongShot_GetSpinOctant(const vec3* spin, const vec3* velocity);   // @ 0x821D61A8

// pong_player.cpp
void pongPlayer_SetPlayMode(pongPlayer* player, int32_t playMode);        // @ 0x82195C00 (was pongPlayer_5C00_g)

// pong_player_helpers.cpp

// pong_player_setup.cpp
void pongPlayer_SetSlot(pongPlayer* player, uint32_t slot);               // @ 0x8218B6F0
void pongPlayer_StartCloth(pongPlayer* player);                           // @ 0x8218BAD0
void pongPlayer_ShowAccessories(pongPlayer* player, uint8_t section);     // @ 0x8218BBE0
void pongPlayer_Activate(pongPlayer* player);                             // @ 0x8218BCD8
void pongPlayer_Deactivate(pongPlayer* player);                           // @ 0x8218BDC0
void pongPlayer_Reset(pongPlayer* player, bool isFullReset);              // @ 0x8218BEE0
void pongPlayer_AddToLevel(pongPlayer* player);                           // @ 0x8218E890
void pongPlayer_RemoveFromLevel(pongPlayer* player);                      // @ 0x8218E920


// pong_player_update.cpp
void pongPlayer_UpdateServeAndHit(pongPlayer* player);                    // @ 0x8218D450
void pongPlayer_UpdateAttachments(pongPlayer* player);                    // @ 0x8218D818
void pongPlayer_UpdateFootSounds(pongPlayer* player);                     // @ 0x8218DBD8
void pongPlayer_UpdateOnFire(pongPlayer* player);                                 // @ 0x8218E038
bool pongPlayer_IsOnFarSide(const pongPlayer* player);                    // @ 0x8218E5C8
void pongPlayer_UpdateIntensity(pongPlayer* player, bool isActive);       // @ 0x82192818 (was pongPlayer_UpdateUnk1954)
bool pongPlayer_CheckServeTimeout(pongPlayer* player);                    // @ 0x82193008

// pong_serve_meter.cpp
void pongPlayer_UpdateServeMeter(pongPlayer* player);                     // @ 0x8218F6D0
void pongPlayer_UpdateServe(pongPlayer* player);                          // @ 0x8218F260


// pong_player_swing_start.cpp
void pongPlayer_StartSwing(pongPlayer* player);                           // @ 0x82190ED8
void pongPlayer_FinalizeServe(pongPlayer* player);                        // @ 0x82191240
void pongPlayer_FinalizeSwing(pongPlayer* player);                        // @ 0x82191608
void pongPlayer_ReadSpinButtons(pongPlayer* player, bool isServe);        // @ 0x82191B10
void pongPlayer_UpdateTargetIntensity(pongPlayer* player, bool hasSwung);  // @ 0x82192AE0 (was pongPlayer_UpdateTiredness)
void pongPlayer_SpendMeterForSwing(pongPlayer* player, int32_t hitZone);  // @ 0x821937E0
void pongPlayer_RememberStick(pongPlayer* player);                        // @ 0x82196180
float gdGameData_GetHitForce(gdGameData* slots, int32_t slot, float unused1, float unused2,
                                 int32_t level);                          // @ 0x821C9A10
void pongShot_LimitSpeed(void* header, float* speed, float* force);       // @ 0x82283458

// pong_swing_aim.cpp
int32_t pongPlayer_GetAimDirection(pongPlayer* player);                   // @ 0x82191F28
float pongPlayer_GetAimStrength(pongPlayer* player);                      // @ 0x821920F8

// pong_player_input.cpp
int  pongPlayer_GetSpinStickDirection(pongPlayer* player);                // @ 0x821921D0
float ControllerRecord_GetStickValue(const ControllerRecord* record, int button);  // @ 0x821E0508 (was pongPlayer_0508_g)
bool  pongPlayer_IsInAIBattle(const pongPlayer* player);                  // @ 0x82195B60
void  pongPlayer_SetSide(pongPlayer* player, uint8_t flip);               // @ 0x82193628 (was pongPlayer_3628_g)
void  pongPlayer_GetStickVector(float* outVec, pongPlayer* player);       // @ 0x821906A0 (was pongPlayer_06A0_g)

// pong_player_physics.cpp
bool Float_Approach(float* value, float target, float rate,
                    float timeStep);                                   // @ 0x820C99B0
void pongMover_Move(void* physicsBound, const vec3* movement,
                       bool clampToCourt);                                // @ 0x820CB208

// pong_player_net.cpp
void pongSync_SetFlag(gdGameData::NotifiedFlag* target, const bool* value);        // @ 0x82199108
void pongSync_SetFloat(pongSyncFloat* target, const float* value);        // @ 0x8219CF10
void pongSync_SetWord(pongSyncWord* target, const uint32_t* value);       // @ 0x82199EA8

// pong_player_grid.cpp
void InterpolateGridPosition(const pongGridPoint& point, uint8_t side, vec3* outPosition,
                             const vec3* cornerA, const vec3* cornerB,
                             const vec3* offset);                         // @ 0x8219E590

