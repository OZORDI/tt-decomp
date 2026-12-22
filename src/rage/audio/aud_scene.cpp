/**
 * aud_scene.cpp — Existing rage audio implementations grouped by owner.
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

extern void* g_pAudSceneSingleton;

extern void audScene_Shutdown(void* self);

extern void atList_InsertItem(void* list, void* obj, uint32_t flags);

extern uint8_t g_audSceneList[];

// ═════════════════════════════════════════════════════════════════════════════
// Audio Scene Helper
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audScene_CleanupAndRegister @ 0x8246AE30 | size: 0x50
//
// Wraps audio scene cleanup. Calls audScene_Shutdown (which performs the main scene
// teardown), then if the input pointer is non-null, calls atList_InsertItem
// to register it in the audio scene's object list. Returns 0 (null).
// ─────────────────────────────────────────────────────────────────────────────
void* audScene_CleanupAndRegister(void* obj) // @ 0x8246AE30
{
    audScene_Shutdown(obj);

    if (obj != nullptr) {
        static constexpr uint32_t kAudioSceneRegFlags = 0x81020007;
        atList_InsertItem(g_audSceneList, obj, kAudioSceneRegFlags);
    }

    return nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// audScene_DispatchStop @ 0x82447B70 | size: 0x18
//
// Global thunk that loads the audio scene singleton pointer, reads its
// vtable, and tail-calls vfn_4 (vtable slot 4, byte offset 16).
// Effectively: return g_pAudioScene->vfn_4();
// ─────────────────────────────────────────────────────────────────────────────
void audScene_DispatchStop() // @ 0x82447B70
{
    void* scene = g_pAudSceneSingleton;
    uint32_t** vtbl = reinterpret_cast<uint32_t**>(scene);
    typedef void (*VFn)(void*);
    VFn fn = reinterpret_cast<VFn>((*vtbl)[4]);
    fn(scene);
}

// ─────────────────────────────────────────────────────────────────────────────
// audScene_DispatchUpdate @ 0x82447A80 | size: 0x30
//
// Global thunk that loads the audio scene singleton, prepends it as the
// first argument, and tail-calls vfn_5 (vtable slot 5, byte offset 20).
// Effectively: g_pAudioScene->vfn_5(arg1, arg2, arg3, arg4);
// ─────────────────────────────────────────────────────────────────────────────
void audScene_DispatchUpdate(void* a1, void* a2, void* a3, void* a4) // @ 0x82447A80
{
    void* scene = g_pAudSceneSingleton;
    uint32_t** vtbl = reinterpret_cast<uint32_t**>(scene);
    typedef void (*VFn)(void*, void*, void*, void*, void*);
    VFn fn = reinterpret_cast<VFn>((*vtbl)[5]);
    fn(scene, a1, a2, a3, a4);
}

// ─────────────────────────────────────────────────────────────────────────────
// audScene_DispatchRender @ 0x82447AB0 | size: 0x30
//
// Global thunk that loads the audio scene singleton, prepends it as the
// first argument, and tail-calls vfn_6 (vtable slot 6, byte offset 24).
// Effectively: g_pAudioScene->vfn_6(arg1, arg2, arg3, arg4);
// ─────────────────────────────────────────────────────────────────────────────
void audScene_DispatchRender(void* a1, void* a2, void* a3, void* a4) // @ 0x82447AB0
{
    void* scene = g_pAudSceneSingleton;
    uint32_t** vtbl = reinterpret_cast<uint32_t**>(scene);
    typedef void (*VFn)(void*, void*, void*, void*, void*);
    VFn fn = reinterpret_cast<VFn>((*vtbl)[6]);
    fn(scene, a1, a2, a3, a4);
}

} // namespace rage
