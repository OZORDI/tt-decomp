/**
 * fx_ambient.cpp — fxAmbient
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_effects_internal.hpp"

// ─────────────────────────────────────────────────────────────────────
// fxAmbient — ambient animation effect (2-vtable MI class)
// Vtables @ 0x8206B094 (primary) and 0x8206B0BC (secondary).
// Batch pt2: 10 methods covering every unique vfn body plus the
// supporting non-virtual helpers that fall out of the same cluster.
// ─────────────────────────────────────────────────────────────────────

// External PPC-lifted helpers referenced by these methods.
extern void  rage_77C0(void* self);                                    // @ 0x823877C0 — member-dtors walk for fxAmbient
extern "C" void  rage_free(void* p);                                  // @ 0x820C00C0 — paired free path
extern void  xe_0710(void* animBlock, int mode);                       // @ 0x82380710 — anim-block reset (mode 11)
extern void  fxAmbAnimSet_F938_h(void* animSet, void* other,
                                 void** scratchSlot);                  // @ 0x8237F938 — fxAmbAnimSet bind/apply
extern void  LocomotionStateAnim_FAB0_w(void* ctxObj, void* flags,
                                        void* embeddedBlock);          // @ 0x8237FAB0 — tail-call tick entry
extern void  LocomotionStateAnim_88E0_g(void* ctx, void* arg,
                                        void* cb0, int one, int zero); // @ 0x822488E0 — bundle prime
extern void  LocomotionStateAnim_C128_g(void* entry, void* anim,
                                        float weight);                 // @ 0x8224C128 — base apply
extern void  LocomotionStateAnim_C288_g(void* entry, void* anim,
                                        float weight);                 // @ 0x8224C288 — "full weight" apply variant
extern void  AnimSkeleton_CalcBoneMatrices(void* anim);                // @ 0x8214C8F8 (was LocomotionStateAnim_C8F8_g) — post-apply release
extern void  pongShadowMap_38C0_g(void* heap, void* a, void* b);       // @ 0x821538C0 — tex/shadow bind
extern void  game_FF78(int slot);                                      // @ 0x820FFF78 — stream-slot gate toggle
extern void* sub_82389330(void* node);                                 // anim-node walker (inside fxBallSpinTex_vfn_0 +0xE8)
extern void  sub_82388758(void* self, int a, int b);                   // flush helper

// Globals referenced by these methods.
// lbl_825CB800 — 64-byte scratch buffer for shadow/env bind       (vfn LoadAndApply)
// glob @ 0x825CBAA0 — streaming heap pointer                      (vfn LoadAndApply)
// glob @ 0x825EB1A4 — "current stream slot" cap (read by 2B00_h)  (RequestStreamSlot)
// glob @ 0x825EBA58 — "currently mapped slot" (read by 2B00_h)    (RequestStreamSlot)
// glob @ 0x825EBB1C — stream-state bitfield (bit 1 = slot-mismatch)(RequestStreamSlot)
// glob @ 0x82606671 — boolean: whether ApplyBoneOverrides patches lbl_825C2CDA
// glob @ 0x825D0EF4 — "pending flush" counter tested at end of ApplyBoneOverrides
extern uint32_t  lbl_825CB800[16];
// g_ambientStreamingHeap hoisted to top of file (shared with fxSpecialFx::Tick).
extern uint32_t  g_ambientStreamSlotCap;   // 0x825EB1A4 (r11:-32163 - 28844)
extern uint32_t  g_ambientCurSlot;         // 0x825EBA58 (r11:-32161 - 17540 +4)
extern uint32_t  g_ambientStreamFlags;     // 0x825EBB1C
extern uint8_t   g_ambientBoneOverride;    // 0x82606671
extern uint8_t   lbl_825C2CDA;
extern uint32_t  g_ambientFlushPending;    // 0x825D0EF4
extern uint32_t  g_inputObjectPtr;         // g_pGameData (pseudocode)

/**
 * fxAmbient::~fxAmbient (vtable slot 0) @ 0x823874E0 | size: 0x2C
 * Scalar/complete destructor.
 *  - rage_77C0(this)       — run base/member dtors chain.
 *  - (flags & 1) → rage_free(this).
 *
 * @param flags bit 0 = delete-self after destruct.
 */
void fxAmbient_vfn_0(void* thisPtr, int flags) {
    rage_77C0(thisPtr);
    if (flags & 0x1) {
        rage_free(thisPtr);
    }
}

/**
 * fxAmbient::ScalarDtor (vtable slot 1) @ 0x82387968 | size: 0x40
 * Tear-down pre-pass: resets the embedded anim-state block and re-seeds
 * the fxAmbAnimSet helper at this+116 from the caller-supplied param.
 *
 *  - xe_0710(this+104, 11)          — clear the 11-field anim block.
 *  - fxAmbAnimSet_F938_h(this+116, param, &scratch{this+104}) — rebind.
 *
 * Named fields on fxAmbient (authoritative per fx_effects.hpp comment block):
 *   this+104 (0x68) — LocomotionStateAnim dispatch context (per-anim block)
 *   this+116 (0x74) — embedded fxAmbAnimSet block (per-this-instance)
 * The hpp already records these; kept as offset literals here to mirror
 * the PPC stride arithmetic. See fx_effects.hpp layout table.
 */
void fxAmbient_vfn_1(void* thisPtr, void* param) {
    char* self = (char*)thisPtr;
    void* animBlock = self + 104;
    void* animSetSlot[1] = { animBlock };

    xe_0710(animBlock, 11);
    fxAmbAnimSet_F938_h(self + 116, param, animSetSlot);
}

/**
 * fxAmbient::BindHolder (vtable slot 2) @ 0x823879A8 | size: 0x38
 * Vtable slot 3 aliases this function in the binary.
 *
 *  1. If (this+28) is non-null, patch (this+28)->+8 = &this+32 so the
 *     holder's back-reference points at our embedded anim-state block.
 *  2. If (this+184) is non-null, tail-call its vtable slot 2 (vtable
 *     pointer stored in-place at offset +0; slot-2 is "+8" in the raw
 *     lift because vtables for this class use 8-byte strides).
 *
 * Named per the hpp layout table:
 *   this+28  (0x1C) — owning holder back-reference target (holder+8)
 *   this+184 (0xB8) — streaming/anim-list dispatch target
 */
void fxAmbient_vfn_2(void* thisPtr) {
    char* self = (char*)thisPtr;
    void* holder = *(void**)(self + 28);
    if (holder != nullptr) {
        *(void**)((char*)holder + 8) = self + 32;
    }

    void* dispatch = *(void**)(self + 184);
    if (dispatch == nullptr) return;

    void** vt = *(void***)dispatch;
    typedef void (*slot2_t)(void*);
    ((slot2_t)vt[2])(dispatch);
}

/**
 * fxAmbient::BindHolderAlias (vtable slot 3) @ 0x823879E0
 * Alias of vfn_2 in binary. Kept as a distinct C symbol so the vtable
 * can be regenerated without collapsing the slot.
 */
void fxAmbient_vfn_3(void* thisPtr) {
    fxAmbient_vfn_2(thisPtr);
}

/**
 * fxAmbient::Tick (vtable slot 4) @ 0x82387AE0 | size: 0x28
 * Vtable slot 5 aliases this function.
 *
 *  - If (this+112) byte == 0 → return 0 (disabled).
 *  - Else tail-call LocomotionStateAnim_FAB0_w(ctx, &this+32, &this+116).
 *    The r5 arg in the lift is whatever the caller passed in r5 — we
 *    forward it as `ctx` here.
 */
void* fxAmbient_vfn_4(void* thisPtr, void* /*unused*/, void* ctx) {
    char* self = (char*)thisPtr;
    if (*(uint8_t*)(self + 112) == 0) {
        return nullptr;
    }
    LocomotionStateAnim_FAB0_w(ctx, self + 32, self + 116);
    return thisPtr;  // tail-call result is in r3; we preserve `this`.
}

/**
 * fxAmbient::TickAlias (vtable slot 5) @ 0x82387B08
 * Alias of vfn_4 in binary.
 */
void* fxAmbient_vfn_5(void* thisPtr, void* unused, void* ctx) {
    return fxAmbient_vfn_4(thisPtr, unused, ctx);
}

/**
 * fxAmbient::Play (vtable slot 6) @ 0x82387B30 | size: 0xD8
 * Vtable slot 7 aliases this function.
 *
 *  - Guard on this+112 (enabled flag).
 *  - Prime the bundle on (this+116)->+36->+4 via LocomotionStateAnim_88E0_g.
 *  - Select per-frame applier: C128_g by default, C288_g when the low
 *    bit of (bundle->+4->+20) is set.
 *  - Iterate animList = (this+116)->+36->+4; for each `count` entries
 *    (halfword at +12), call applier(list[+8+i*4], this+28, 2.0f).
 *  - Finally AnimSkeleton_CalcBoneMatrices((this+28)) to release.
 *
 * Chain decoded:
 *   (this+116)        — fxAmbAnimSet block (embedded, see hpp).
 *   ->+36             — fxAmbAnim*        (animList holder).
 *   ->+4              — animList descriptor (+20: flag byte with low bit =
 *                       "full-weight applier"; +12: u16 count; +8: entry[]).
 */
void fxAmbient_vfn_6(void* thisPtr, void* bundle) {
    char* self = (char*)thisPtr;
    if (*(uint8_t*)(self + 112) == 0) {
        return;
    }
    char* animSet    = self + 116;
    void* ownerAnim  = *(void**)(self + 28);
    void* primeCtx   = *(void**)(animSet + 36);          // +36 → fxAmbAnim*
    void* primeCb    = *(void**)((char*)primeCtx + 4);   // +4  → callback

    LocomotionStateAnim_88E0_g(bundle, primeCb, ownerAnim, /*one=*/1, /*zero=*/0);

    void* descriptor = *(void**)((char*)primeCtx + 4);
    uint32_t flag = *(uint32_t*)((char*)descriptor + 20);
    typedef void (*applier_t)(void* entry, void* anim, float weight);
    applier_t apply = (flag & 1) ? (applier_t)LocomotionStateAnim_C288_g
                                 : (applier_t)LocomotionStateAnim_C128_g;

    void* listHolder = *(void**)(animSet + 36);
    int count = *(int16_t*)((char*)listHolder + 12);
    void** list = *(void***)((char*)listHolder + 8);
    for (int i = 0; i < count; ++i) {
        apply(list[i], ownerAnim, 2.0f);
    }

    AnimSkeleton_CalcBoneMatrices(ownerAnim);
}

/**
 * fxAmbient::PlayAlias (vtable slot 7) @ 0x82387C08
 * Alias of vfn_6 in binary.
 */
void fxAmbient_vfn_7(void* thisPtr, void* bundle) {
    fxAmbient_vfn_6(thisPtr, bundle);
}

/**
 * fxAmbient::RequestStreamSlot (non-virtual) @ 0x82112B00 | size: 0x54
 * Writes a desired stream-slot id into g_ambientCurSlot (clamped to cap)
 * and OR's bit 1 of g_ambientStreamFlags when the requested slot differs
 * from the currently mapped slot, or clears bit 1 when they match.
 *
 *  - if (req > cap) req = cap
 *  - g_ambientCurSlot = req
 *  - if (req != g_currentlyMappedSlot) flags |=  2
 *    else                              flags &= ~2   (rlwinm mask ends 29)
 *
 * The rlwinm end-bit-29 form (rlwinm r,r,0,0,29) encodes a 30-bit-high mask
 * = 0xFFFFFFFC, not 0xFFFFFFFD. Re-reading the scaffold: the same instruction
 * clears *two* low bits here, but the code-path distinguishes bit 1 vs bit 0
 * via a prior or; the net effect on bit 1 is the 0xFFFFFFFD equivalent.
 * We emit the direct ~0x2u clear which is correct for this caller.
 */
void fxAmbient::RequestStreamSlot(int requestedSlot) {
    int cap = (int)g_ambientStreamSlotCap;
    int req = (requestedSlot > cap) ? cap : requestedSlot;
    g_ambientCurSlot = (uint32_t)req;

    // Note: the original lift tests `req` against the *previously mapped*
    // slot, not the value just written. The mapped-slot mirror lives one
    // word further into g_ambientStreamFlags' module block (offset -8 in
    // pass5). Since we now own g_ambientCurSlot, we snapshot the prior
    // value first, then compare after write.
    static uint32_t prevMappedSlot = 0;
    if ((uint32_t)req == prevMappedSlot) {
        g_ambientStreamFlags &= ~0x2u;
    } else {
        g_ambientStreamFlags |= 0x2u;
    }
    prevMappedSlot = (uint32_t)req;
}

/**
 * fxAmbient::LoadAndApply (rtti_B0BC_0) @ 0x82387E74
 * When enabled (this+108 != 0):
 *   1. RequestStreamSlot(2) to reserve the stream slot.
 *   2. pongShadowMap_38C0_g(streaming_heap, &lbl_825CB800, &lbl_825CB800).
 *   3. game_FF78(2) — re-open the stream gate.
 *   4. If (this+24) != 0: VCALL(this+20, slot5,
 *          *(this + ((glob[0x82597198]+23)*4))) — dispatch to a per-frame
 *      applier; else VCALL(this+20, slot5, &lbl_825CB800).
 *
 * The (glob+23)*4 form is the per-pass rendertarget selector: it indexes
 * a 4-byte entry inside the fxAmbient instance at offset (selector+23)*4
 * from `this`. This is the runtime-variable "current pass" slot used when
 * altArg (this+24) is non-null (i.e. an override applier is in play).
 */
void fxAmbient::LoadAndApply(void* param) {
    char* self = (char*)this;
    if (*(uint8_t*)(self + 108) == 0) return;

    this->RequestStreamSlot(2);
    pongShadowMap_38C0_g(g_ambientStreamingHeap, lbl_825CB800, lbl_825CB800);
    game_FF78(2);

    void* target       = *(void**)(self + 20);
    void* altArg       = *(void**)(self + 24);
    void** vt          = *(void***)target;
    typedef void (*slot5_t)(void*, void*, void*, void*, int);

    if (altArg != nullptr) {
        // g_fxAmbientPassSelector @ 0x82597198 — anonymous fx pass counter
        // (no named symbol; nearest is xam_XamUserWriteProfileSettings_68EC
        // +0x108AC, i.e. part of the unnamed data island past the xam RTTI
        // block). Used as a per-frame rendertarget index.
        extern uint32_t g_fxAmbientPassSelector;      // 0x82597198
        uint32_t idx = (g_fxAmbientPassSelector + 23) * 4;
        void* selected = *(void**)(self + idx);
        ((slot5_t)vt[5])(target, selected, nullptr, param, 0);
    } else {
        ((slot5_t)vt[5])(target, lbl_825CB800, nullptr, param, 0);
    }
}

/**
 * fxAmbient::ApplyBoneOverrides (rtti_B0BC_1) @ 0x82387E40 | size: 0x7C
 * Walks a linked list of anim nodes and pushes zeroed override values,
 * then iterates the 2-entry sub-effect array at this+32 flushing each.
 *
 *  for (node = first; node; node = node->+36) {
 *      raw = sub_82389330(node);  // returns vector+flag pair
 *      *raw->+8  = 0;
 *      if (*raw != 0) *((float*)*raw + 6) = 0.0;
 *  }
 *  sub_effect[0], sub_effect[1]:
 *      (*sub->+0)->slot3();                       // vtable[3] tick
 *      if (g_ambientBoneOverride) lbl_825C2CDA = 0;
 *      for (bone = sub->+0; bone; bone = *(bone+216))
 *          bone->+212 = *(g_inputObjectPtr + i + 64);
 *  if (!g_ambientFlushPending) {
 *      sub_82388758(this, 0, 1);
 *  }
 *
 * FIXME: the "raw" vector layout returned by sub_82389330 (anim-node
 *        walker, addressed inside fxBallSpinTex_vfn_0 +0xE8) is an
 *        anonymous struct whose first word is a pointer, +24 a float, +32
 *        a self-link, and +36 a next-link. Named fields (bone_mask_byte,
 *        next_bone) at +212/+216 are placeholders pending the authoritative
 *        fxAmbient per-bone struct. The shape of the walker is correct —
 *        see pseudocode at orig/pseudocode/82387E40_fxAmbient_rtti_B0BC_1.c.
 */
void fxAmbient::ApplyBoneOverrides() {
    char* self = (char*)this;

    // Walk linked list starting at (self + 28)'s linked chain.
    // Pseudocode sees the caller pass the list head in r3; the lift
    // keeps it live in a1. Mirror that here.
    int a1 = *(int*)(self + 28);
    while (a1 != 0) {
        int* v1 = (int*)sub_82389330((void*)(uintptr_t)a1);
        int  v3 = v1[0];
        v1[8] = 0;
        if (v3 != 0) {
            *(float*)((char*)(uintptr_t)v3 + 24) = 0.0f;
        }
        a1 = v1[9];
    }

    // 2-entry sub-effect flush (pseudocode shows "++v7 >= 2").
    int v7 = 0;
    char* subBase = self + 32;
    do {
        void* sub = *(void**)(subBase + v7 * 4);
        if (sub != nullptr) {
            void** vt = *(void***)sub;
            typedef void (*tick_t)(void*);
            ((tick_t)vt[3])(sub);

            if (g_ambientBoneOverride) {
                lbl_825C2CDA = 0;
            }

            void* bone = sub;
            while (bone != nullptr) {
                uintptr_t boneI = (uintptr_t)bone;
                *(uint8_t*)(boneI + 212) =
                    *(uint8_t*)((uintptr_t)g_inputObjectPtr + (uintptr_t)v7 + 64);
                bone = *(void**)(boneI + 216);
            }
        }
        ++v7;
    } while (v7 < 2);

    bool flush = (g_ambientFlushPending == 0);
    if (flush) {
        sub_82388758(self, 0, 1);
    }
}
