/**
 * aud_control_manager.cpp — Existing rage audio implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "rage_audio.hpp"
#include "game/pong_strings.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

// Dependencies used by this implementation group.

extern "C" {
extern uint8_t g_audCtrlMgrInitFlag;

extern uint8_t g_audCtrlMgrEnableNeeded;

extern void* g_audCtrlMgrControlListHead;

extern void* g_audCtrlMgrControlPrimary;

extern void* g_audCtrlMgrStopList;

void audControlMgr_InitInternal(void* self) __asm__("game_1610");

void audBank_LoadDefault(int32_t bankId) __asm__("audBank_AD18_g");

void audBank_FinalizeStartup(void) __asm__("audBank_ADE8_gen");

void audControlMgr_SetEnabled(void* control, uint32_t enable) __asm__("audControlMgr_2B48");
}

namespace rage {

// TODO: slots 2/3/7 (SetPosition / SetOrientation / Update) still unlifted —
// their inner loop walks the control linked list and triggers the global
// init helper audControl3d_InitAll @ 0x8257C678 (already lifted above) plus
// the list-surgery helpers at 0x8257_0D08 and 0x8257_13C8 which still need
// to be lifted before the update path can be reconstructed cleanly.
// Slot 0 (dtor) is now lifted below.  Slot 1 (ScalarDtor) for audControl3d
// mirrors the base audControl::ScalarDtor state machine and is still TODO.

// ═════════════════════════════════════════════════════════════════════════════
// audControlMgr — Lifecycle and Mass-Control Helpers
// ═════════════════════════════════════════════════════════════════════════════

// @ 0x82160518 | size: 0x60
// audControlMgr::Initialize (vfn_2) — resets the manager's init flag, runs the
// internal init helper that wires up the control linked-list sentinels, and —
// only when the manager's own "ready" byte at +0x04 is set AND the global
// "banks need loading" byte at lbl_825EBCA3 is non-zero — fires the default
// bank load followed by the startup finalizer.
void audControlMgr::Initialize() {
    audControlMgr_InitInternal(this);

    const uint8_t* self = reinterpret_cast<const uint8_t*>(this);
    g_audCtrlMgrInitFlag = 0;

    if (self[0x04] == 0) {
        return;
    }
    if (g_audCtrlMgrEnableNeeded == 0) {
        return;
    }

    audBank_LoadDefault(0);
    audBank_FinalizeStartup();
}

// @ 0x82160578 | size: 0x4C
// audControlMgr::EnableAll (vfn_3) — walks every audControl node threaded off
// g_audCtrlMgrControlListHead (next-ptr at +0x3C) and calls the per-control
// "set enabled" helper with enable=1 on each.
void audControlMgr::EnableAll() {
    uint8_t* node = reinterpret_cast<uint8_t*>(g_audCtrlMgrControlListHead);
    while (node != nullptr) {
        audControlMgr_SetEnabled(node, 1u);
        node = *reinterpret_cast<uint8_t**>(node + 0x3C);
    }
}

// @ 0x821605C8 | size: 0x4C
// audControlMgr::DisableAll (vfn_4) — mirror of EnableAll with enable=0.
void audControlMgr::DisableAll() {
    uint8_t* node = reinterpret_cast<uint8_t*>(g_audCtrlMgrControlListHead);
    while (node != nullptr) {
        audControlMgr_SetEnabled(node, 0u);
        node = *reinterpret_cast<uint8_t**>(node + 0x3C);
    }
}

// @ 0x82160618 | size: 0x80
// audControlMgr::StopExcept (vfn_5) — iterates the secondary control list
// rooted at g_audCtrlMgrStopList (next-ptr at +0x44) and fires vfn_4 (Stop) on
// every node whose id at +0x0C differs from the caller-supplied excludeId.
// Gated on the primary context's "audio live" byte at +0x04.
void audControlMgr::StopExcept(void* excludeId) {
    const uint8_t* primary = reinterpret_cast<const uint8_t*>(g_audCtrlMgrControlPrimary);
    if (primary == nullptr || primary[0x04] == 0) {
        return;
    }

    uint8_t* node = reinterpret_cast<uint8_t*>(g_audCtrlMgrStopList);
    while (node != nullptr) {
        uint8_t* nextNode = *reinterpret_cast<uint8_t**>(node + 0x44);
        void* nodeId = *reinterpret_cast<void**>(node + 0x0C);

        if (nodeId != excludeId) {
            void** nodeVtbl = *reinterpret_cast<void***>(node);
            using StopFn = void (*)(void*);
            reinterpret_cast<StopFn>(nodeVtbl[4])(node);
        }
        node = nextNode;
    }
}

} // namespace rage
