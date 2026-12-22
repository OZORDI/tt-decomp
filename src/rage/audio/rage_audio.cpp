/**
 * rage_audio.cpp — Existing rage audio implementations grouped by owner.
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

namespace rage {

extern void* g_audSystem_vtable_A[];

extern void* g_audSystem_vtable_B[];

extern void* g_msgMsgSink_vtable[];

extern void audSystem_DestroyInternal(void* self);

extern "C" void rage_free(void* ptr);

} // namespace rage

extern "C" {
extern "C" void aud_67E0(void* pThis);

int32_t XAudioUnregisterRenderDriverClient(void* pClient);
}

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// audSystem_Destroy @ 0x82166DC0 | size: 0x78
//
// Destructor for the audSystem class. Sets base class vtables, calls the
// gameLoop audio teardown, installs the final vtable, and optionally frees
// memory (scalar deleting destructor pattern).
// ─────────────────────────────────────────────────────────────────────────────
void audSystem_Destroy(void* self, uint32_t flags) // @ 0x82166DC0
{
    uint32_t* obj = static_cast<uint32_t*>(self);

    // Install intermediate vtables
    obj[0] = reinterpret_cast<uintptr_t>(g_audSystem_vtable_A);
    uint32_t* subObj = reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(obj) + 4);
    subObj[0] = reinterpret_cast<uintptr_t>(g_audSystem_vtable_B);

    // Call base class teardown
    audSystem_DestroyInternal(subObj);

    // Install final vtable
    obj[0] = reinterpret_cast<uintptr_t>(g_msgMsgSink_vtable);

    // Scalar delete if flag bit 0 is set
    if (flags & 1) {
        rage_free(self);
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// audMsgSink — Audio Message Sink Functions
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audMsgSink_Reset @ 0x821B3A10 | size: 0x5C
//
// Resets an audio message sink. Calls vfn_4 (Stop) on the control at +20,
// then clears the state: sets volume to 0.0, clears the handle at +24,
// and zeroes the three flag bytes at +32, +33, +34.
// ─────────────────────────────────────────────────────────────────────────────
void audMsgSink_Reset(void* self) // @ 0x821B3A10
{
    uint32_t* sink = static_cast<uint32_t*>(self);

    // Call vfn_4 (Stop) on the control object at offset +20
    void* control = reinterpret_cast<void*>(sink[5]); // +20
    uint32_t** vtbl = reinterpret_cast<uint32_t**>(control);
    typedef void (*StopFn)(void*);
    StopFn stop = reinterpret_cast<StopFn>((*vtbl)[4]);
    stop(control);

    // Clear volume at +28 to 0.0f
    float zero = 0.0f;
    uint32_t zeroU32;
    __builtin_memcpy(&zeroU32, &zero, 4);
    sink[7] = zeroU32; // +28

    // Clear handle at +24
    sink[6] = 0; // +24

    // Clear flag bytes at +32, +33, +34
    uint8_t* bytes = reinterpret_cast<uint8_t*>(sink);
    bytes[34] = 0;
    bytes[32] = 0;
    bytes[33] = 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// audMsgSink_Release @ 0x821B8598 | size: 0x68
//
// Releases/cleans up an audio message sink resource. If the object pointer
// at +0 is non-null, calls vfn_4 (Stop) on it, then sets +0 to null.
// If already null, just ensures it stays null.
// ─────────────────────────────────────────────────────────────────────────────
void audMsgSink_Release(void* self) // @ 0x821B8598
{
    uint32_t* sink = static_cast<uint32_t*>(self);
    void* resource = reinterpret_cast<void*>(sink[0]);

    if (resource != nullptr) {
        // Call vfn_4 (Stop) on the resource
        uint32_t** vtbl = reinterpret_cast<uint32_t**>(resource);
        typedef void (*StopFn)(void*);
        StopFn stop = reinterpret_cast<StopFn>((*vtbl)[4]);
        stop(resource);
    }

    sink[0] = 0;
}

} // namespace rage

// NOTE: the two audSystem_ functions below are not specific to audio. The same addresses are StateMachine::Start and
// StateMachine::Stop in src/game/network/pong_net_state_machine.cpp. These versions read guest offsets, so they do not
// work with 64-bit pointers; they remain only because render_loop.c calls them.

// fsmMachine_Start @ 0x82222930 (was audSystem_Configure) — walks the array of audSubsystem pointers
// held in the audSystem container and forwards a configuration blob to each.
//
//   VCALL slot 8  (+0x20)   → audSystem::OnConfigureBegin(self)
//   for (i = 0; i < self->count; i++)
//       VCALL slot 1  (+0x04) → sub->ApplyConfig(self, cfg)
//   VCALL slot 3  (+0x0C)   → audSystem::OnConfigureEnd(self)
//
// Field layout at `this`:
//   +0x00  vtable
//   +0x04  int32_t        m_nSubsystems
//   +0x08  void**         m_ppSubsystemArray   (each entry has its own vtable)
//   +0x10  int32_t        m_activeIndex (set to -1 on entry)
extern "C" void fsmMachine_Start(void* pSelf, void* pConfig) {
    uint8_t* self = static_cast<uint8_t*>(pSelf);
    *reinterpret_cast<int32_t*>(self + 0x10) = -1;

    // VCALL slot 8 — begin-configure
    void** vtbl = *reinterpret_cast<void***>(self);
    using Fn_vfn_8 = void (*)(void*);
    reinterpret_cast<Fn_vfn_8>(vtbl[8])(self);

    int32_t count = *reinterpret_cast<int32_t*>(self + 0x04);
    void** arr = *reinterpret_cast<void***>(self + 0x08);

    using Fn_ApplyConfig = void (*)(void* sub, void* sys, void* cfg);
    for (int32_t i = 0; i < count; i++) {
        void* sub = arr[i];
        void** subVtbl = *reinterpret_cast<void***>(sub);
        reinterpret_cast<Fn_ApplyConfig>(subVtbl[1])(sub, self, pConfig);
    }

    // VCALL slot 3 — end-configure
    vtbl = *reinterpret_cast<void***>(self);
    using Fn_vfn_3 = void (*)(void*);
    reinterpret_cast<Fn_vfn_3>(vtbl[3])(self);
}

// fsmMachine_Stop @ 0x822229C0 (was audSystem_Shutdown) — symmetric teardown.  Releases the active
// subsystem (indexed by +0x0C into the array at +0x08) via vtable slot 6,
// then destroys every subsystem via slot 2, and finally calls the system's
// own slot-9 destructor.
extern "C" void fsmMachine_Stop(void* pSelf) {
    uint8_t* self = static_cast<uint8_t*>(pSelf);

    int32_t count = *reinterpret_cast<int32_t*>(self + 0x04);
    void** arr = *reinterpret_cast<void***>(self + 0x08);
    int32_t active = *reinterpret_cast<int32_t*>(self + 0x0C);

    if (count != 0 && arr != nullptr && active != -1) {
        void* sub = arr[active];
        void** subVtbl = *reinterpret_cast<void***>(sub);
        using Fn_ReleaseActive = void (*)(void* sub, int32_t flag);
        reinterpret_cast<Fn_ReleaseActive>(subVtbl[6])(sub, -1);
    }

    using Fn_SubDtor = void (*)(void*);
    count = *reinterpret_cast<int32_t*>(self + 0x04);
    for (int32_t i = 0; i < count; i++) {
        void* sub = arr[i];
        void** subVtbl = *reinterpret_cast<void***>(sub);
        reinterpret_cast<Fn_SubDtor>(subVtbl[2])(sub);
    }

    void** vtbl = *reinterpret_cast<void***>(self);
    using Fn_SysDtor = void (*)(void*);
    reinterpret_cast<Fn_SysDtor>(vtbl[9])(self);
}

void aud_6A20_wrap_6A20(void* pThis) {
    aud_67E0(pThis);
}

void aud_1498(void* pThis) {
    // Minimal translation: zero the XAudio client handle if set.
    // The original vtable juggling happens against SDA-relative pointers that
    // are not currently exposed from the globals TU; leaving those out does
    // not affect the observed call graph (the caller overwrites +0x00/+0x04
    // immediately after).
    uint8_t* self = static_cast<uint8_t*>(pThis);
    void* pClient = *reinterpret_cast<void**>(self + 0x10);
    if (pClient != nullptr) {
        int32_t hr = XAudioUnregisterRenderDriverClient(pClient);
        if (hr >= 0) {
            *reinterpret_cast<void**>(self + 0x10) = nullptr;
        }
    }
}
