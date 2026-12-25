/**
 * plr_swing_logic.hpp — the focus meter of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions are in pong_player_net.cpp.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "rage/data/dat_base.hpp"

struct ControllerRecord;  // game/pong_controls.hpp

// ── Net-synced values ────────────────────────────────────────────────────
// A value with a callback that runs before the value changes.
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
 * plrSwingLogic  [vtable @ 0x8203A48C, 0x50 bytes, pongPlayer +0x185C]
 *
 * The meter of a player and what its three steps do. The game's own messages
 * call a swing with a full meter "ITZ" (in the zone). The meter is what the
 * player has; its ghost is what will be left, both 0 to 1000.
 */
struct plrSwingLogic : rage::datBase {
    uint8_t       m_isItzActivated; // +0x04  a button for the full meter was down when the swing began
    uint8_t       m_reservedAfterItzActivated;  // +0x05  only cleared, purpose unknown
    uint8_t       m_isSoftShot;    // +0x06  the swing becomes swing type 3
    uint8_t       m_reservedAfterSoftShot;  // +0x07  only cleared, purpose unknown
    pongSyncFloat m_focusMeter;    // +0x08
    pongSyncFloat m_focusMeterGhost;  // +0x14
    float         m_focusMeterTarget;  // +0x20  the commit step raises valueA towards this
    uint8_t       m_bLocked;       // +0x24  non-zero blocks both change functions
    uint8_t       m_paddingAfterBLocked[3];  // +0x25
    uint8_t       m_isMeterRising;  // +0x28
    uint8_t       m_isGhostFalling;  // +0x29
    uint8_t       m_isSettling;    // +0x2A
    pongSyncWord  m_focusLevel;    // +0x2C
    uint8_t       m_isClearingMissingFocus;  // +0x38  the next step of StepSettling clears m_missingFocus; named by its use
    float         m_missingFocus;  // +0x3C  how much more was spent than the meter had
    float         m_ghostOverflow;  // +0x40
    uint8_t       m_keepsAccumulated;  // +0x44  keeps m_accumulated for one more frame
    uint8_t       m_isOnFireWanted;  // +0x45  sets the player on fire at once
    uint32_t      m_reservedAfterOnFireWanted;  // +0x48  only cleared, purpose unknown
    uint8_t       m_wasFullSent;   // +0x4C  message 0x1020 was sent for this full meter
    uint8_t       m_isOnFire;          // +0x4D

    plrSwingLogic();                                // @ 0x821991F8
    void Update(bool isRunning, float targetIntensity, int32_t slot, bool isDraining);  // @ 0x82199390
    plrSwingLogic* CheckItzButtons(const ControllerRecord* record);  // @ 0x821998A0
    int32_t TakeSwingType(int32_t slot) const;      // @ 0x82199A70
    void ResetValues(float unused, uint32_t word);  // @ 0x82199310
    void Reset();                                   // @ 0x821992A0
    void LowerFocusMeter(float delta);              // @ 0x82199C08 (was LowerValueA)
    void RaiseFocusMeterGhost(float delta, uint32_t playerBit);  // @ 0x82199AE0 (was RaiseValueB)
    void StepSettling();                            // @ 0x82199C90 (was StepCommit)
    void SettleGhost(bool restart);                 // @ 0x82199E48 (was RequestCommit)
};

static_assert(sizeof(void*) != 4 || (sizeof(plrSwingLogic) == 0x50 && offsetof(plrSwingLogic, m_focusLevel) == 0x2C
                                     && offsetof(plrSwingLogic, m_isOnFire) == 0x4D),
              "plrSwingLogic layout");
