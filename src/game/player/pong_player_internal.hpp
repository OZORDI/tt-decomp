/**
 * pong_player_internal.hpp — declarations shared by the pong_player*.cpp files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Holds the overlays of the objects that the player code works on besides
 * pongPlayer itself, the helpers for reading guest memory, and the externs
 * that more than one of these files needs. Offsets are PPC32 offsets.
 */

#pragma once

#include "pong_player.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/pong_controls.hpp"

// ── Guest memory helpers ─────────────────────────────────────────────────
// For raw memory that has no typed overlay: pointers there are 32-bit guest
// addresses.
namespace pongGuest {

template <typename T>
inline T* GuestPtr(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

template <typename T>
inline T& FieldAt(void* object, uint32_t byteOffset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + byteOffset);
}

template <typename T>
inline const T& FieldAt(const void* object, uint32_t byteOffset) {
    return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(object) + byteOffset);
}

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

struct pongSyncByte;

// ── Tables reached through globals ───────────────────────────────────────

// Match slots: the object at *0x825EAB28. Per-player arrays have two entries.
struct pongMatchSlots {
    uint8_t  _pad000[12];          // +0x000
    uint8_t  m_unk00C;             // +0x00C
    uint8_t  _pad00D[3];           // +0x00D
    float    m_unk010;             // +0x010  +0x90 is divided by it, see plyrIntensityMgr::GetMatchProgress
    int32_t  m_unk014;             // +0x014
    uint8_t  _pad018[32];          // +0x018
    int32_t  m_controlMode[2];     // +0x038  1 = driven by a player record (see IsMatchSlotValid)
    uint8_t  m_side[2];            // +0x040  court side; non-zero is +Z
    uint8_t  _pad042[2];           // +0x042
    void*    m_pTransform[2];      // +0x044  4x4 matrix, position at +0x30
    uint8_t  _pad04C[52];          // +0x04C
    float    m_unk080;             // +0x080  (see gdGameData_GetPlayerArea)
    float    m_unk084;             // +0x084
    float    m_unk088;             // +0x088
    uint8_t  _pad08C[4];           // +0x08C
    float    m_unk090;             // +0x090
    uint8_t  _pad094[8];           // +0x094
    float    m_unk09C[2];          // +0x09C  set when a swing is final, see pongMatchSlots_GetHitForce
    float    m_unk0A4[2];          // +0x0A4  as above
    uint8_t  m_trackedColumns[72]; // +0x0AC  pongSyncByte[2][3], see TrackedColumns
    float    m_trackedSpeed[2];    // +0x0F4
    float    m_unk0FC[2];          // +0x0FC
    float    m_unk104;             // +0x104  speed of a shot with full force, 1 for none
    float    m_unk108;             // +0x108
    float    m_unk10C;             // +0x10C
    uint8_t  _pad110[4];           // +0x110
    float    m_unk114;             // +0x114
    float    m_unk118;             // +0x118
    float    m_unk11C;             // +0x11C  least time that a shot takes to the end of the table
    uint8_t  m_bColumnNotified[2]; // +0x120  set once message 0x1022 was posted
    uint8_t  _pad122[10];          // +0x122
    int32_t  m_unk12C;             // +0x12C  0 to 3, length of a game (see plyrIntensityMgr)
    int32_t  m_unk130;             // +0x130  0 to 2, length of a match (see plyrIntensityMgr)
    uint8_t  _pad134[4];           // +0x134
    int32_t  m_unk138;             // +0x138  the difference in points is divided by it
    uint8_t  _pad13C[18];          // +0x13C
    uint8_t  m_unk14E;             // +0x14E
    uint8_t  m_unk14F;             // +0x14F  set: no swing with the buttons, see pongPlayer_IsSwingPressed
    uint8_t  _pad150[4];           // +0x150
    int32_t  m_unk154;             // +0x154
    uint8_t  _pad158[1];           // +0x158
    uint8_t  m_unk159;             // +0x159

    pongSyncByte* TrackedColumns(int slot);
};

// Table dimensions: the object at *0x8271A304.
struct pongTableDims {
    uint8_t _pad00[16];            // +0x00
    float   m_extentX;             // +0x10  scaled by the factors below to give corner X
    float   m_surfaceY;            // +0x14  corner Y
    float   m_extentZ;             // +0x18  Z ranges are fractions of half of this
    uint8_t _pad1C[4];             // +0x1C
    float   m_defaultZone[3];      // +0x20  {x scale, z scale, z scale}
    float   m_zoneA[3];            // +0x2C
    float   m_zoneB[3];            // +0x38

    void GetZoneCorners(uint8_t side, vec3* outCornerA, vec3* outCornerB,
                        uint8_t zone, uint8_t useZone) const;     // @ 0x821EFD20
};

constexpr int32_t kShotEntrySize = 0x30 + sizeof(pongBallHitData);

// Objects that follow a player and fade in and out together (pongPlayer +0x1814);
// see 0x82384438 and 0x82384510.
struct TransitionBlend {
    uint8_t  _pad00[4];      // +0x00
    uint32_t m_pObjects;     // +0x04  guest array of guest pointers
    uint16_t m_objectCount;  // +0x08
    uint8_t  _pad0A[38];     // +0x0A
    float    m_value;        // +0x30  0 to 1
    uint8_t  m_section;      // +0x34  non-zero moves the value to 1, zero to 0
    uint8_t  _pad35[3];      // +0x35
    float    m_duration;     // +0x38  seconds
    uint8_t  m_reached;      // +0x3C  section whose goal has been reached
    uint8_t  m_disabled;     // +0x3D
    uint8_t  m_unk3E;        // +0x3E
};

// Parts of a player such as hair (pongPlayer +0x17FC and +0x1800).
struct pongPartList {
    uint8_t  _pad00[0x24];   // +0x00
    uint32_t m_pParts;       // +0x24  guest array of guest pointers
    uint16_t m_partCount;    // +0x28
};

// ── Net-synced values ────────────────────────────────────────────────────
// A value with a callback that runs before the value changes.
struct pongSyncByte {
    uint8_t m_value;               // +0x00
    uint8_t _pad01[3];             // +0x01
    void*   m_pCallbackArg;        // +0x04
    void*   m_pOnChange;           // +0x08
};
inline pongSyncByte* pongMatchSlots::TrackedColumns(int slot) {
    return reinterpret_cast<pongSyncByte*>(m_trackedColumns) + slot * 3;
}
struct pongSyncFloat {
    float   m_value;               // +0x00
    void*   m_pCallbackArg;        // +0x04
    void*   m_pOnChange;           // +0x08
};
struct pongSyncWord {
    uint32_t m_value;              // +0x00
    void*    m_pCallbackArg;       // +0x04
    void*    m_pOnChange;          // +0x08
};

/**
 * plrSwingLogic  [vtable @ 0x8203A48C, 0x50 bytes, player +0x185C]
 *
 * The meter of a player and what its three steps do. The game's own messages
 * call a swing with a full meter "ITZ" (in the zone). Value A is what the
 * player has; value B is what will be left, both 0 to 1000.
 */
struct plrSwingLogic {
    uint32_t      m_vtable;        // +0x00  guest address
    uint8_t       m_isItzActivated; // +0x04  a button for the full meter was down when the swing began
    uint8_t       m_unk05;         // +0x05
    uint8_t       m_isSoftShot;    // +0x06  the swing becomes swing type 3
    uint8_t       m_unk07;         // +0x07
    pongSyncFloat m_valueA;        // +0x08
    pongSyncFloat m_valueB;        // +0x14
    float         m_limitA;        // +0x20  the commit step raises valueA towards this
    uint8_t       m_bLocked;       // +0x24  non-zero blocks both change functions
    uint8_t       _pad25[3];       // +0x25
    uint8_t       m_bCommitA;      // +0x28
    uint8_t       m_bCommitB;      // +0x29
    uint8_t       m_bCommitting;   // +0x2A
    uint8_t       _pad2B;          // +0x2B
    pongSyncWord  m_word;          // +0x2C
    uint8_t       m_unk38;         // +0x38
    uint8_t       _pad39[3];       // +0x39
    float         m_unk3C;         // +0x3C
    float         m_accumulated;   // +0x40
    uint8_t       m_unk44;         // +0x44  keeps m_accumulated for one more frame
    uint8_t       m_unk45;         // +0x45  marks the tracked column at once
    uint8_t       _pad46[2];       // +0x46
    uint32_t      m_unk48;         // +0x48
    uint8_t       m_wasFullSent;   // +0x4C  message 0x1020 was sent for this full meter
    uint8_t       m_hasTrackedColumn;  // +0x4D

    plrSwingLogic* Construct();                     // @ 0x821991F8
    void Update(bool isRunning, float unk1960, int32_t slot, bool isDraining);  // @ 0x82199390
    plrSwingLogic* CheckItzButtons(const ControllerRecord* record);  // @ 0x821998A0
    int32_t TakeSwingType(int32_t slot) const;      // @ 0x82199A70
    void ResetValues(float unused, uint32_t word);  // @ 0x82199310
    void Reset();                                   // @ 0x821992A0
    void LowerValueA(float delta);                  // @ 0x82199C08
    void RaiseValueB(float delta, uint32_t playerBit);  // @ 0x82199AE0
    void StepCommit();                              // @ 0x82199C90
    void RequestCommit(bool restart);               // @ 0x82199E48
};

// ── Swing target grid and tracker ────────────────────────────────────────

// Line segment of the grid: two end points and a "computed" flag.
struct pongGridEdge {
    vec3    m_start;               // +0x00
    vec3    m_end;                 // +0x10
    uint8_t m_bValid;              // +0x20
    uint8_t _pad21[15];            // +0x21
};

// One cell of the 3x3 grid. Cells start at +0x3D0 (margin added) and +0x730.
struct pongGridCell {
    uint8_t m_mode;                // +0x00
    uint8_t m_zone;                // +0x01
    uint8_t _pad02[2];             // +0x02
    float   m_centre[2];           // +0x04  X and Z as fractions of the court area
    uint8_t _pad0C[4];             // +0x0C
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
    vec3    m_unk300[4];           // +0x300
    vec3    m_targetPosition;      // +0x340
    float   m_unk350;              // +0x350
    float   m_unk354;              // +0x354
    uint8_t _pad358[8];            // +0x358
    vec3    m_offset;              // +0x360
    vec3    m_targetOffset;        // +0x370
    vec3    m_unk380;              // +0x380  X and Z limits used by ClampMovementToCourtBounds
    vec3    m_unk390;              // +0x390
    vec3    m_unk3A0;              // +0x3A0
    uint8_t m_zone;                // +0x3B0  selects m_zoneA or m_zoneB of pongTableDims
    uint8_t m_mode;                // +0x3B1
    uint8_t _pad3B2[2];            // +0x3B2
    int32_t m_column;              // +0x3B4
    int32_t m_row;                 // +0x3B8
    uint8_t m_unk3BC;              // +0x3BC
    uint8_t _pad3BD[3];            // +0x3BD
    float   m_unk3C0;              // +0x3C0
    uint8_t m_unk3C4;              // +0x3C4
    uint8_t m_unk3C5;              // +0x3C5
    uint8_t m_unk3C6;              // +0x3C6
    uint8_t m_unk3C7;              // +0x3C7
    uint8_t m_unk3C8;              // +0x3C8
    uint8_t _pad3C9[3];            // +0x3C9
    int32_t m_unk3CC;              // +0x3CC  -15 to 0, becomes m_kickPitchOffset of the shot when it is below 0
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
struct pongHitTiming;  // pong_hit_timing.hpp

struct pongSwingTracker {
    uint8_t     _pad0000[4];       // +0x0000
    float       m_unk0004;         // +0x0004  moves to -1, 0 or 1 by the X of the aim, see UpdateAim
    float       m_unk0008;         // +0x0008  the same for the Y
    float       m_unk000C;         // +0x000C  X that a player at the edge of its area adds to the aim
    uint8_t     _pad0010[4];       // +0x0010
    float       m_limitX;          // +0x0014  of the aim
    float       m_limitZ;          // +0x0018
    uint8_t     _pad001C[8];       // +0x001C
    float       m_scaleX;          // +0x0024  applied to the X and Y input
    float       m_scaleZ;          // +0x0028  applied to the Z input
    pongPlayer* m_pOwner;          // +0x002C
    vec3        m_position;        // +0x0030
    float       m_unk0040;         // +0x0040
    float       m_angleDegrees;    // +0x0044
    float       m_offsetX;         // +0x0048
    float       m_unk004C;         // +0x004C
    float       m_marginX;         // +0x0050  clamped to [0, 0.5]
    uint8_t     m_unk0054;         // +0x0054
    uint8_t     m_unk0055;         // +0x0055
    uint8_t     m_unk0056;         // +0x0056
    uint8_t     _pad0057[9];       // +0x0057
    pongSwingGrid m_gridA;         // +0x0060
    pongSwingGrid m_gridB;         // +0x0AF0
    uint8_t     m_unk1580;         // +0x1580  copied to pongBallHitData +0xD8
    uint8_t     _pad1581[7];       // +0x1581
    uint8_t     m_unk1588;         // +0x1588
    uint8_t     m_unk1589;         // +0x1589

    void UpdateTimingAdjustment();                                // @ 0x8219FAB8
    void UpdateGridAim(uint8_t isShotType3);                      // @ 0x8219E830
    void ProcessInputVector(uint8_t flags, float x, float y, float z, float unused1,
                            float unused2);                       // @ 0x821A0050
    float GetPressure(float ballSpeed, float unused);             // @ 0x8219FDD0
    void ResetTrackingState();                                    // @ 0x8219FA40
    void FinalizeServeSetup();                                    // @ 0x8219F9C0
    void StopVibration();                                         // @ 0x8219FCD8

    // pong_swing_aim.cpp
    /** `ball` is the instance of the ball, whose collider keeps the target of a serve off the edge. */
    void UpdateAim(float strengthX, float strengthY, const void* ball, float speed, uint8_t inPlayMode4,
                   uint8_t side, uint8_t isShotType3);            // @ 0x8219EF38
    void ApplyAim(const float* playerPosition);                   // @ 0x8219F2A0
    void AddAimError();                                           // @ 0x8219F7B0
    void MoveBySpin(int unused, float left, float right, float up, float down);  // @ 0x8219EE88
};

// ── Globals ──────────────────────────────────────────────────────────────
extern void*    g_pGameData;              // @ 0x825EAB28  pongMatchSlots*
extern void*    g_pShell;                 // @ 0x825EAB30  state number at +0x0C
extern float    g_inputScoreByPlayer[];   // @ 0x825EAB40
extern void*    g_pongMatchTiming;        // @ 0x8271A2E8  match clock at +0x30
extern uint32_t g_pReplayMgr;             // @ 0x8271A2EC  guest address
extern uint32_t g_gameBallStatePtr;       // @ 0x8271A2F4  guest address of a pointer to the ball object
extern void*    g_pBallPredictManager;    // @ 0x8271A2F8
extern void*    g_pGlobalClock;           // @ 0x8271A304  pongTableDims*
extern void*    g_pCamShotMgr;            // @ 0x8271A318
extern void*    g_pPlayerDataTable;       // @ 0x8271A31C  record indices at +4, 808-byte records from +0
extern void*    g_pMatchConfig;           // @ 0x8271A32C
extern int32_t  g_currentInputSlot;       // @ 0x82606578
extern vec3     g_gridCellOffset;         // @ 0x82606720  added by pongGridCell::UpdateTarget
extern const uint8_t g_defaultViewportRect[16];  // @ 0x8261A0C0  used here as the zero vector
extern uint8_t  g_ballSplashArray[];      // @ 0x8261A3D0  pongBallHitData table from +0x30
extern "C" float    g_cm_frameTime;           // @ 0x825CAEC0  1/60 in the image, rewritten at run time
extern const float g_kFloatOne;           // @ 0x8202D108  1.0
extern const float g_kFloatZero;          // @ 0x8202D110  0.0

// Zero for a vector without length. The original refines the reciprocal root
// estimate once, so the last bits can differ.
inline vec3 NormalizeOrZero(const vec3& v) {
    const float lengthSquared = v.x * v.x + v.y * v.y + v.z * v.z;
    if (lengthSquared == 0.0f)
        return {};
    const float scale = 1.0f / __builtin_sqrtf(lengthSquared);
    return { v.x * scale, v.y * scale, v.z * scale, 0.0f };
}

bool pongPlayer_5B60_gen(const pongPlayer* player);                        // @ 0x82195B60

inline pongMatchSlots* MatchSlots() {
    return static_cast<pongMatchSlots*>(g_pGameData);
}
inline pongTableDims* TableDims() {
    return static_cast<pongTableDims*>(g_pGlobalClock);
}
inline pongBallHitData* ShotEntry(int32_t slot) {
    return reinterpret_cast<pongBallHitData*>(
        g_ballSplashArray + 0x30 + slot * kShotEntrySize);
}
/** Each entry of the shot table follows 0x30 bytes of its own. */
struct ShotEntryHeader {
    int32_t m_playerIndex;    // +0x00
    uint8_t m_isServeReady;   // +0x04  the contact point has been found
    uint8_t m_isServeWanted;  // +0x05  look for it in the next update
    uint8_t _pad06[0x1F];     // +0x06
    uint8_t m_unk25;          // +0x25
};

inline ShotEntryHeader* ShotHeader(int32_t slot) {
    return reinterpret_cast<ShotEntryHeader*>(g_ballSplashArray + slot * kShotEntrySize);
}
inline pongHitTiming* HitTiming(pongPlayer* player) {
    return reinterpret_cast<pongHitTiming*>(player->_pad1F8);
}
// Record index assigned to a player slot, -1 when there is none.
inline int32_t PlayerRecordIndex(int32_t slot) {
    return pongGuest::FieldAt<int32_t>(g_pPlayerDataTable, 4 + slot * 4);
}
// Controller records are 808 bytes apart and start at +0x0C.
inline ControllerRecord* PlayerRecord(int32_t recordIndex) {
    return reinterpret_cast<ControllerRecord*>(
        static_cast<uint8_t*>(g_pPlayerDataTable) + 12 + recordIndex * 808);
}

/** Whether the computer plays for the player: always, or for the moment. */
inline bool IsComputerControlled(const pongPlayer* player) {
    return MatchSlots()->m_controlMode[player->m_inputSlotIdx] == 0 || pongPlayer_5B60_gen(player);
}
/** The play modes that belong to a serve. */
inline bool IsInServeMode(const pongPlayer* player) {
    return player->m_playMode == 4 || player->m_playMode == 2 || player->m_playMode == 3;
}
/** Whether any of the three marks of a slot is set. */
inline bool HasTrackedColumn(int32_t slot) {
    const pongSyncByte* columns = MatchSlots()->TrackedColumns(slot);
    for (int i = 0; i < 3; ++i) {
        if (columns[i].m_value)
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
inline plrSwingLogic* SwingLogic(pongPlayer* player) {
    return reinterpret_cast<plrSwingLogic*>(reinterpret_cast<uint8_t*>(player) + 0x185C);
}

// Swing data of the player state that owns a physics bound: bound +0x70 ->
// +0xBC (player state) -> +0x94. Null when no swing is set.
inline pongSwingData* pongPlayer_GetBoundSwingData(const void* physicsBound) {
    const void* owner = pongGuest::ReadGuestPtr<void>(physicsBound, 0x70);
    const void* playerState = pongGuest::ReadGuestPtr<void>(owner, 0xBC);
    return pongGuest::ReadGuestPtr<pongSwingData>(playerState, 0x94);
}

// ── Functions of other modules ───────────────────────────────────────────
extern "C" void nop_8240E6D0(const char* format, ...);                        // @ 0x8240E6D0  logging, empty in release
extern void rage_debugLog(const char* format, ...);                       // @ 0x8240E6D0
extern void PostGameMessage(int messageId, int flags, int count, void* data); // @ 0x8225E6E0 (was pg_E6E0_msg)
extern "C" int  io_Input_poll_9D68(void* inputObj);                           // @ 0x821C9D68
extern void* plrPlayerMgr_GetCharData(void* slots, uint32_t playerIndex);  // @ 0x821C9C00 (was pg_9C00_g)
extern int32_t pongPlayer_7CC0_g(void* matchConfig);                      // @ 0x821E7CC0
extern "C" void gdGameData_GetPlayerArea(void* slots, int playerIndex, void* lower, void* upper);  // @ 0x821C9CD0
extern float pongPlayer_GetTopSpeed(pongPlayer* player);                   // @ 0x8218C7A8
extern void pongPlayer_MoveTo(pongPlayer* player, float x, float z, float unk18, float topSpeed);  // @ 0x82195DF0

// ── Functions defined in the pong_player*.cpp files ──────────────────────

// pong_player_process.cpp
void pongPlayer_ProcessInput(pongPlayer* player);                         // @ 0x8218F958 (was pongPlayer_vfn_2)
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
float pongShot_GetSpinPower(const vec3* spin, const vec3* velocity);      // @ 0x82282508

// pong_player.cpp
int32_t pongPlayer_BF18_g(pongPlayer* state, const uint32_t* swingFlags,
                          float strength, bool reselect);                 // @ 0x820CBF18
void pongPlayer_SetPlayMode(pongPlayer* player, int32_t playMode);        // @ 0x82195C00 (was pongPlayer_5C00_g)
void pongPlayer_AE10_g(void* slotsBase, int32_t slotId, int32_t column);  // @ 0x8218AE10

// pong_player_helpers.cpp
extern "C" void pongPlayer_4510_wrh(void* accessory);                      // @ 0x82384510

// pong_player_setup.cpp
void pongPlayer_SetSlot(pongPlayer* player, uint32_t slot);               // @ 0x8218B6F0
void pongPlayer_StartCloth(pongPlayer* player);                           // @ 0x8218BAD0
void pongPlayer_ShowAccessories(pongPlayer* player, uint8_t section);     // @ 0x8218BBE0
void pongPlayer_Activate(pongPlayer* player);                             // @ 0x8218BCD8
void pongPlayer_Deactivate(pongPlayer* player);                           // @ 0x8218BDC0
void pongPlayer_Reset(pongPlayer* player, bool isFullReset);              // @ 0x8218BEE0
void pongPlayer_AddToLevel(pongPlayer* player);                           // @ 0x8218E890
void pongPlayer_RemoveFromLevel(pongPlayer* player);                      // @ 0x8218E920

void pongPlayer_PostUpdate(pongPlayer* player, bool isReplay, bool updateHair);  // @ 0x8218CE00

// pong_player_update.cpp
void pongPlayer_Update1(pongPlayer* player);                              // @ 0x8218CF30
void pongPlayer_Update2(pongPlayer* player);                              // @ 0x8218D200
void pongPlayer_UpdateServeAndHit(pongPlayer* player);                    // @ 0x8218D450
void pongPlayer_UpdateAttachments(pongPlayer* player);                    // @ 0x8218D818
void pongPlayer_UpdateFootSounds(pongPlayer* player);                     // @ 0x8218DBD8
void pongPlayer_E038(pongPlayer* player);                                 // @ 0x8218E038
bool pongPlayer_IsOnFarSide(const pongPlayer* player);                    // @ 0x8218E5C8
void pongPlayer_UpdateUnk1954(pongPlayer* player, bool isActive);         // @ 0x82192818
bool pongPlayer_CheckServeTimeout(pongPlayer* player);                    // @ 0x82193008

// pong_serve_meter.cpp
void pongPlayer_UpdateServeMeter(pongPlayer* player);                     // @ 0x8218F6D0
void pongPlayer_UpdateServe(pongPlayer* player);                          // @ 0x8218F260

// pong_player_state.cpp
bool pongPlayer_IsInReturnPosition(void* playerState);                    // @ 0x820CDE98 (was pongPlayer_DE98_g)
void game_D468(void* playerState, vec3* targetPosition);                  // @ 0x820CD468
void pongPlayer_UpdateLocomotionState(pongPlayer* playerState);           // @ 0x820CC678

// pong_player_recovery.cpp
void  game_CD20(void* recoveryState);                                     // @ 0x820DCD20
void  game_D060(void* recoveryState, const vec3* position,
                bool startClip, bool useAlternate);                       // @ 0x820DD060
bool  game_D388(const void* recoveryState);                               // @ 0x820DD388
void  game_D3E8(const void* recoveryState);                               // @ 0x820DD3E8
/** One step of the clip of a serve. The arguments are for game_D060, when a serve is waiting. @ 0x820DCDB8 */
void  pongRecoveryState_Update(pongRecoveryState* recovery, bool startClip, bool useAlternate);
float pongPlayer_D238_g(void* recoveryState);                             // @ 0x820DD238
bool  pongPlayer_IsWithinTimingWindow(void* recoveryState);               // @ 0x820DD298

// pong_player_swing_start.cpp
void pongPlayer_StartSwing(pongPlayer* player);                           // @ 0x82190ED8
void pongPlayer_FinalizeServe(pongPlayer* player);                        // @ 0x82191240
void pongPlayer_FinalizeSwing(pongPlayer* player);                        // @ 0x82191608
void pongPlayer_ReadSpinButtons(pongPlayer* player, bool isServe);        // @ 0x82191B10
void pongPlayer_UpdateTiredness(pongPlayer* player, bool hasSwung);       // @ 0x82192AE0
void pongPlayer_SpendMeterForSwing(pongPlayer* player, int32_t hitZone);  // @ 0x821937E0
void pongPlayer_RememberStick(pongPlayer* player);                        // @ 0x82196180
float pongMatchSlots_GetHitForce(pongMatchSlots* slots, int32_t slot, float unused1, float unused2,
                                 int32_t level);                          // @ 0x821C9A10
void pongShot_LimitSpeed(void* header, float* speed, float* force);       // @ 0x82283458

// pong_swing_aim.cpp
int32_t pongPlayer_GetAimDirection(pongPlayer* player);                   // @ 0x82191F28
float pongPlayer_GetAimStrength(pongPlayer* player);                      // @ 0x821920F8

// pong_player_input.cpp
int  pongPlayer_GetSpinStickDirection(pongPlayer* player);                // @ 0x821921D0
float ControllerRecord_GetStickValue(const ControllerRecord* record, int button);  // @ 0x821E0508 (was pongPlayer_0508_g)
bool  pongPlayer_5B60_gen(const pongPlayer* player);                      // @ 0x82195B60
void  VibrateController(void* controllers, int32_t slot, int unused, float strength);  // @ 0x8220F3A0
void  pongPlayer_9C60_g(void* slots, int slot, uint32_t value);           // @ 0x821C9C60
void  pongPlayer_3628_g(pongPlayer* player, uint8_t flip);                // @ 0x82193628
void  pongPlayer_06A0_g(float* outVec, pongPlayer* player);               // @ 0x821906A0

// pong_player_physics.cpp
bool pongPlayer_99B0_g(float* value, float target, float rate,
                       float timeStep);                                   // @ 0x820C99B0
void pongPlayer_B208_g(void* physicsBound, const vec3* movement,
                       bool clampToCourt);                                // @ 0x820CB208

// pong_player_net.cpp
void pongSync_SetByte(pongSyncByte* target, const uint8_t* value);        // @ 0x82199108
void pongSync_SetFloat(pongSyncFloat* target, const float* value);        // @ 0x8219CF10
void pongSync_SetWord(pongSyncWord* target, const uint32_t* value);       // @ 0x82199EA8
void pongMatchSlots_SetTrackedColumn(pongMatchSlots* slots, int slot,
                                     int column);                         // @ 0x821C9870
void pongMatchSlots_ResetTrackedColumns(pongMatchSlots* slots, int slot); // @ 0x821C9918

// pong_player_grid.cpp
void InterpolateGridPosition(const float* fractions, uint8_t side, vec3* outPosition,
                             const vec3* cornerA, const vec3* cornerB,
                             const vec3* offset);                         // @ 0x8219E590

