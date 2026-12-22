/**
 * fx_effects.cpp — fxSpecialFx, the effect pool manager
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_effects_internal.hpp"

// ─────────────────────────────────────────────────────────────────────
// fxSpecialFx — RTTI-style virtual dispatch class
// Vtables @ 0x820797BC and 0x82079840 (MI/virtual base)
// ─────────────────────────────────────────────────────────────────────

// External helpers used by fxSpecialFx methods
extern "C" void  rage_free(void*);
extern void  atFactory_GetFactory(void*);
extern void* xmlNodeStruct_GetChild(void*, int);
extern void  rage_7600(void* self, void* prev, int index);
extern void  fxSpecialFx_8738_wrh(void* obj);
extern void  sysMemSimpleAllocator_8838_fw(void* alloc, float f);
extern void  sysMemSimpleAllocator_88C0_fw(void* alloc, float f);
extern void  pongDrawBucket_AddEntry(void* bucket, void* geom, int mode);

// Globals referenced by these methods
// lbl_82722798 — class-type sentinel A         (fxSpecialFx::vfn_20)
// lbl_8271A390 — class-type sentinel B         (fxSpecialFx::vfn_20)
// lbl_825D0080 — atSingleton<fxSpecialFxMgr>   (fxSpecialFx::vfn_23)
// lbl_825CAEB8 — tuning constants (60 bytes)   (fxSpecialFx::vfn_27)
// g_pGrcTextureFactory — rage::fwArchetypeManager*     (fxSpecialFx::vfn_23)
extern uintptr_t lbl_82722798;
extern uintptr_t lbl_8271A390;
extern uintptr_t lbl_825D0080;
extern float     lbl_825CAEB8[];
extern void*     g_pGrcTextureFactory;
extern const char lbl_82079818[];   // class-name string
extern const float lbl_82077EEC;    // float constant 2.0f-ish

/**
 * fxSpecialFx::vfn_20 @ 0x82426F08 | size: 0x38
 * RTTI "IsA"/"IsKindOf" style check.
 *  - Returns 1 if r4 matches class-type sentinel A (lbl_82722798).
 *  - Else returns 1 if r4 matches class-type sentinel B (lbl_8271A390),
 *    otherwise 0.
 *
 * @param other r4 — candidate class-type id to test against.
 * @return 0/1 match flag in r3 (zero-extended byte).
 */
unsigned int fxSpecialFx_vfn_20(void* /*this*/, uintptr_t other) {
    if (other == lbl_82722798) {
        return 1;
    }
    return (other == lbl_8271A390) ? 1 : 0;
}

/**
 * fxSpecialFx::vfn_22 @ 0x82426F40 | size: 0xC
 * Returns a pointer to the class-name (rtti) string for fxSpecialFx.
 *  - Loads &lbl_82079818 (".rdata" string "fxSpecialFx").
 *
 * @return const char* pointing into .rdata.
 */
const char* fxSpecialFx_vfn_22(void* /*this*/) {
    return lbl_82079818;
}

/**
 * fxSpecialFx::vfn_23 @ 0x82427408
 * Heavy "LoadResource"-like setup routine.
 *  1. Call vtable slot 1 (destructor/reset path) on `this`.
 *  2. atFactory_GetFactory(&lbl_825D0080) and invoke its vtable slot 2
 *     with the global archetype-manager pointer; store result at +240.
 *  3. Decrement refcount/field at lbl_825D0080+1536.
 *  4. Loop across g_someArray->count (glob @ -23792(-32142)) — for each
 *     element, bump counter at this+52+176 and dispatch to rage_7600 via
 *     xmlNodeStruct_GetChild(i).
 *
 * Resolved globals:
 *   0x825D0080  atSingletonHolder<fxSpecialFxMgr> (see g_fxReticleSingleton
 *               alias — same holder reused across fx subclasses).
 *   0x82548490  atSingleton_83B0 + 0xE0 — anonymous per-entry array base in
 *               rage's fx subsystem (no named symbol; treated as raw glob).
 * Field offsets 52/176/240 remain unnamed on fxSpecialFx; they are read by
 * this method only so we keep the offset-literal form.
 */
void fxSpecialFx_vfn_23(void* thisPtr) {
    // 1. Call vtable[1] (reset/cleanup)
    typedef void (*vfn1_t)(void*);
    void** vt = *(void***)thisPtr;
    ((vfn1_t)vt[1])(thisPtr);

    // 2. Construct factory, store result at +240
    atFactory_GetFactory((void*)&lbl_825D0080);
    void* archMgr = g_pGrcTextureFactory;
    void** archVt = *(void***)archMgr;
    typedef void* (*archCreate_t)(void*, const char*);
    void* result = ((archCreate_t)archVt[2])(archMgr, /*lbl_82077EFC-26820*/ (const char*)0);
    *(void**)((char*)thisPtr + 240) = result;

    // 3. Drop refcount at +1536
    uint32_t& rc = *(uint32_t*)((char*)&lbl_825D0080 + 1536);
    rc = rc - 1;

    // 4. Iterate the per-entry array and dispatch. The array lives inside
    // the anonymous atSingleton @ 0x82548490 (rage fx subsystem). Each entry
    // is a (ptr,fn) pair; for each non-null entry, bump counter at
    // this+52+176 (= this+228) and dispatch through xmlNodeStruct_GetChild → rage_7600.
    uintptr_t arrayHolder = *(uintptr_t*)(0x82548490ull);
    if (arrayHolder != 0) {
        int count = *(int16_t*)(arrayHolder + 4);
        void** entries = *(void***)(arrayHolder + 8);
        for (int i = 0; i < count; ++i) {
            void* entry = entries[i];
            if (entry == nullptr) continue;
            // Advance per-entry counter at (this+228).
            uint32_t& ctr = *(uint32_t*)((char*)thisPtr + 228);
            ctr += 1;
            void* ctx = xmlNodeStruct_GetChild(entry, i);
            rage_7600(thisPtr, ctx, i);
        }
    }
}

/**
 * fxSpecialFx::vfn_25 @ 0x824274E8 | size: ~0x118
 * Resets all "slots" in the fx state and re-allocates a secondary pool.
 *  - Reads slot-count at this+48 (halfword).
 *  - For each slot i in [0 .. count):
 *      * For each inner entry j in [0 .. innerCount(this+44[i*8]+132)):
 *          - Clear active-byte at entry+1
 *          - Call fxSpecialFx_8738_wrh on entry[+4]
 *  - Stores this+232 = g_fxGlobal->allocator (+40 off that global).
 *  - Second pass: for each slot j in the 8-slot upper block, invoke
 *    sysMemSimpleAllocator_8838_fw with float constant lbl_82077EEC.
 *
 * Offset map (kept as literals to preserve 1:1 PPC correspondence):
 *   +44  slots[]      (same as kFxMgrSlotsPtrOff)
 *   +48  slotCount    (kFxMgrSlotCountOff)
 *   +52  slot-stride  (raw packed-layout byte — resolved lazily)
 *   +132 inner count  (kFxMgrEntryCountOff, per-slot)
 *   +176 entry stride (raw — part of rage pool layout)
 *   +232 allocator*   (kFxMgrAllocatorOff)
 */
void fxSpecialFx_vfn_25(void* thisPtr) {
    char* self = (char*)thisPtr;
    *(uint8_t*)(self + 236) = 0;

    // Cache allocator-ish ptr from global at -21720(-32161) → this+232
    uintptr_t gEffSys = *(uintptr_t*)(0x82549328ull);  // placeholder glob
    *(uint32_t*)(self + 232) = *(uint32_t*)(gEffSys + 40);

    int slotCount = *(int16_t*)(self + 48);
    for (int i = 0; i < slotCount; ++i) {
        char* slot = *(char**)(*(char**)(self + 44) + i * 8 + 4);
        int inner = *(int16_t*)(slot + 132);
        for (int j = 0; j < inner; ++j) {
            char* entry = *(char**)(*(char**)(slot + 128) + j * 4);
            entry[1] = 0;
            fxSpecialFx_8738_wrh(*(void**)(entry + 4));
        }
    }

    // Second pass over rounded-up(count+7)/8 upper-block
    int upper = (int)(*(uint16_t*)(self + (((*(uint32_t*)(self + 232) + 7) >> 3) * 8)));
    for (int k = 0; k < upper; ++k) {
        uint32_t baseOff = ((*(uint32_t*)(self + 232) + 7) & ~7u) + 52;
        void* alloc = *(void**)(*(char**)(self + baseOff) + k * 4);
        sysMemSimpleAllocator_8838_fw(alloc, /*lbl_82077EEC*/ 2.0f);
    }
    // The +3-shift +0xFFFFFFF8 mask is the standard qword-round-up idiom:
    //   ((x + 7) >> 3) << 3 == ((x + 7) & ~7u). Kept explicit to mirror the
    //   PPC issue order exactly.
}

/**
 * fxSpecialFx::vfn_26 @ 0x824274D0 | size: 0x18
 * Caches "allocator" pointer from fx effect-system global at this+232.
 *  - g = *(glob @ -21720(-32161))
 *  - this+232 = *(g+40)
 */
void fxSpecialFx_vfn_26(void* thisPtr) {
    // 0x82549328 is the anonymous fx effect-system root
    // (atSingleton_8AE8 + 0x840). No named symbol; read as raw glob.
    uintptr_t g = *(uintptr_t*)(0x82549328ull);
    *(uint32_t*)((char*)thisPtr + 232) = *(uint32_t*)(g + 40);
}

/**
 * fxSpecialFx::vfn_27 @ 0x82427A78
 * Parallel to vfn_25 but calls sysMemSimpleAllocator_88C0_fw (destroy
 * path) on every inner entry with float at lbl_825CAEB8+8.
 *  - Outer loop: slot index < this+48
 *  - Inner loop: entry index < slot+132
 *    - callee(*(slot+128+j*4)+4, lbl_825CAEB8[2])
 */
void fxSpecialFx_vfn_27(void* thisPtr) {
    char* self = (char*)thisPtr;
    int slotCount = *(int16_t*)(self + 48);
    for (int i = 0; i < slotCount; ++i) {
        char* slot = *(char**)(*(char**)(self + 44) + i * 8 + 4);
        int inner = *(int16_t*)(slot + 132);
        for (int j = 0; j < inner; ++j) {
            void* target = *(void**)(*(char**)(slot + 128) + j * 4);
            sysMemSimpleAllocator_88C0_fw(*(void**)((char*)target + 4),
                                          /*lbl_825CAEB8[2]*/ lbl_825CAEB8[2]);
        }
    }
}

/**
 * fxSpecialFx::vfn_29 @ 0x82427B08 | size: 0x28
 * Render/submit helper: stores a float constant at this+20 then tail-calls
 * pongDrawBucket_AddEntry with (g_pDrawBucketManager, this+16, mode=2).
 *
 *  - this+20   = *(lbl_82077EEC)  (float)
 *  - drawBucket = *(glob @ 25844(-32160)) -> lbl_82605FB4
 */
void fxSpecialFx_vfn_29(void* thisPtr) {
    *(float*)((char*)thisPtr + 20) = /*lbl_82077EEC*/ lbl_82077EEC;
    void* bucket = *(void**)(0x82605FB4ull);
    pongDrawBucket_AddEntry(bucket, (char*)thisPtr + 16, 2);
}

/**
 * fxSpecialFx::~fxSpecialFx (vtable slot 0) @ 0x82427050 | size: 0x50
 * Scalar/complete destructor.
 *  - atSingleton_70A0_g(this)   — run virtual base/member dtors.
 *  - If caller-flag bit 0 set (r4 & 1), rage_free(this).
 *
 * @param flags bit 0 = delete-self after destruct (scalar-dtor flag).
 */
void fxSpecialFx_vfn_0(void* thisPtr, int flags) {
    extern void atSingleton_70A0_g(void*);
    atSingleton_70A0_g(thisPtr);
    if (flags & 0x1) {
        rage_free(thisPtr);
    }
}

// ─────────────────────────────────────────────────────────────────────
// fxSpecialFx — effect-pool manager role
// ---------------------------------------------------------------------
// The class doubles as the per-frame palette/pool owner. Layout
// (derived from FindFreeEntry / ResetPalette / ReleasePalette / Tick):
//
//   +0x2C (44)  struct fxSlot* slots[]          outer slot array
//   +0x30 (48)  uint16_t       slotCount         halfword — slots in use
//   +0x80 (128) struct fxSlot::entry** entries  inner per-slot entry array
//   +0x84 (132) uint16_t       entryCount        halfword — per-slot cap
//   +0xE0 (224) uint32_t       framePalette      palette snapshot
//   +0xE8 (232) void*          allocator         cached sysMem allocator*
//   +0xEC (236) uint8_t        isActive          live-flag byte
//
// Each per-slot `entry` is an 8-byte record: { u8 activeA, u8 activeB,
// u16 _pad, void* effect }. NewEffect scans for the first entry with
// both active-bytes zero, flips both to 1, and returns entry->effect.
// Tick (rtti_9840_0) walks every slot and virtual-dispatches slot 5 on
// every active effect — the per-frame "tick all effects" loop.
// ─────────────────────────────────────────────────────────────────────

// Globals & externs referenced by the pool/tick path.
extern void   phBoundCapsule_FE58_g(void* capsuleScratch);          // @ 0x8240FE58 — capsule init
extern void*  game_6E78(void* slotArrayPlus32);                     // @ 0x82426E78 — resolve slot entry array
extern void   hudFlashBase_4128_g(int mode);                        // @ 0x82154128 — frame flash gate
extern void   sysMemSimpleAllocator_7D90(void* allocator);          // @ 0x82187D90 — per-slot allocator open
extern void*  lbl_82606318;                                         // .data scratch word cleared each slot

// Struct layout constants for the pool role.
static constexpr int kFxMgrSlotsPtrOff    = 44;    // +0x2C — slot[] base
static constexpr int kFxMgrSlotCountOff   = 48;    // +0x30 — halfword count
static constexpr int kFxMgrEntriesOff     = 128;   // +0x80 — entry[] base
static constexpr int kFxMgrEntryCountOff  = 132;   // +0x84 — halfword cap
static constexpr int kFxMgrPaletteSnapOff = 224;   // +0xE0 — palette snapshot
static constexpr int kFxMgrAllocatorOff   = 232;   // +0xE8 — sysMem allocator*
static constexpr int kFxMgrActiveOff      = 236;   // +0xEC — live-flag byte
static constexpr int kFxSlotEntrySize     = 4;     // entries are void*[N]
static constexpr int kFxEntryActiveA      = 0;     // entry byte 0
static constexpr int kFxEntryActiveB      = 1;     // entry byte 1
static constexpr int kFxEntryEffectPtr    = 4;     // entry+4 → effect

/**
 * fxSpecialFx::FindFreeEntry @ 0x824279C8 | size: 0xAC
 * Allocates (claims) the first idle entry in the pool.
 *   - Resolves the per-slot entry array via game_6E78(this+32).
 *   - Scans [0, entryCount) looking for the first entry whose byte[0]
 *     AND byte[1] are both zero.
 *   - On hit: sets entry->activeA = entry->activeB = 1 and returns
 *     entry->effect (the stable effect pointer at entry+4).
 *   - On miss (or when the slot head is null / empty): returns nullptr.
 *
 * Think of this as the manager's "NewEffect" — it doesn't allocate new
 * storage, but hands out the next idle slot in the pre-sized palette.
 */
void* fxSpecialFx_FindFreeEntry(void* thisPtr) {
    char* self = (char*)thisPtr;
    void* slotHead = game_6E78(self + 32);
    if (slotHead == nullptr) {
        return nullptr;
    }
    int entryCount = *(int16_t*)((char*)slotHead + kFxMgrEntryCountOff);
    if (entryCount <= 0) {
        return nullptr;
    }
    char** entries = *(char***)((char*)slotHead + kFxMgrEntriesOff);
    for (int i = 0; i < entryCount; ++i) {
        char* entry = entries[i];
        if (entry[kFxEntryActiveA] == 0 && entry[kFxEntryActiveB] == 0) {
            entry[kFxEntryActiveA] = 1;
            entry[kFxEntryActiveB] = 1;
            return *(void**)(entry + kFxEntryEffectPtr);
        }
    }
    return nullptr;
}

/**
 * fxSpecialFx::Tick @ 0x82427B28 | size: 0x118 (rtti_9840_0)
 *
 * Per-frame dispatch over the active effect palette. This is the "tick
 * all active effects" workhorse invoked from the frame loop.
 *
 *   1. phBoundCapsule_FE58_g(this) — prepare scratch capsule state.
 *   2. pongShadowMap_38C0_g(g_ambientStreamingHeap, &lbl_825CB800 - 18432,
 *      &lbl_825CB800 - 18432) — rebind shadow slot for this frame.
 *   3. Locate the palette block at
 *         palette = (char*)this + ((allocator[+40] << 3) & ~7) + 36
 *      (allocator-indexed palette offset — the "round-up to qword" that
 *      vfn_25 also performs). Its halfword at +4 is the palette entry
 *      count.
 *   4. For each palette slot i:
 *         - hudFlashBase_4128_g(1)   — per-slot flash beat
 *         - Propagate bit 0 of the palette snapshot depending on whether
 *           (this+224) still matches the mirrored palette slot from the
 *           global (offsets -17736/-17740 against 0x825EB***).
 *         - Read entry = palette.entries[i] and call
 *           sysMemSimpleAllocator_7D90 on its allocator (r3 = lbl_82606318
 *           refill target).
 *         - Inner loop over entry->count (halfword at entry+4): for each
 *           j, vcall slot 5 of entry->list[j] — this is the per-effect
 *           Tick dispatch.
 *         - Clear lbl_82606318 at the end of each outer iteration.
 *
 * The "vtable slot 5" seen here corresponds to per-effect Tick (the same
 * slot used by fxAmbient::Tick / fxBallTrail::Tick aliases) — so this
 * walks the whole palette and ticks every live sub-effect once per frame.
 */
void fxSpecialFx_Tick(void* thisPtr) {
    char* self = (char*)thisPtr;

    // 1. Scratch capsule init (takes `this` as its workspace).
    phBoundCapsule_FE58_g(self);

    // 2. Re-bind shadow/env slot for this frame.
    extern uint32_t lbl_825CB800_arr[];   // alias to the 64-byte scratch
    extern void pongShadowMap_38C0_g(void* heap, void* a, void* b);  // @ 0x821538C0
    pongShadowMap_38C0_g(g_ambientStreamingHeap,
                         (void*)lbl_825CB800_arr,
                         (void*)lbl_825CB800_arr);

    // 3. Compute palette pointer via the allocator-rounded offset.
    void* allocator = *(void**)(self + kFxMgrAllocatorOff);
    uint32_t paletteOff =
        (uint32_t)(((uintptr_t)*(uint32_t*)((char*)allocator + 40) << 3) & ~7u) + 36;
    char* palette     = self + paletteOff;
    int paletteCount  = *(int16_t*)(palette + 4);
    if (paletteCount <= 0) {
        return;
    }

    // Mirrored palette slot globals (ambient streaming module).
    extern uint32_t g_fxPaletteMirrorA;    // 0x825EB***  (r21:-17736)
    extern uint32_t g_fxPaletteMirrorB;    // 0x825EB***  (r24:-17740)
    extern uint32_t g_fxPaletteSnapshot;   // 0x825EB***  (r22:-17632)

    // 4. Per-slot tick loop.
    for (int i = 0; i < paletteCount; ++i) {
        hudFlashBase_4128_g(1);

        // Snapshot of "active palette index" at this+224 → mirror global.
        uint32_t cur = *(uint32_t*)(self + kFxMgrPaletteSnapOff);
        g_fxPaletteSnapshot = cur;

        // Toggle low bit of mirrorB based on whether cur matches mirrorA.
        if (g_fxPaletteMirrorB == g_fxPaletteMirrorA) {
            g_fxPaletteMirrorB &= ~1u;
        } else {
            g_fxPaletteMirrorB |= 1u;
        }

        // Resolve per-slot entry (palette+0 = entry[] base, i-strided).
        char* entry = *(char**)(*(char**)(palette + 0) + i * kFxSlotEntrySize);

        // Refill per-entry allocator. r3 = lbl_82606318 in the lift.
        sysMemSimpleAllocator_7D90(&lbl_82606318);

        int subCount = *(int16_t*)(entry + 4);
        for (int j = 0; j < subCount; ++j) {
            void* sub = *(void**)(*(char**)(entry + 0) + j * kFxSlotEntrySize);
            void** vt = *(void***)sub;
            typedef void (*tick_t)(void*);
            ((tick_t)vt[5])(sub);   // vtable slot 5 — per-effect Tick
        }

        // Clear the per-slot scratch word.
        *(uint32_t*)&lbl_82606318 = 0;
    }
}
