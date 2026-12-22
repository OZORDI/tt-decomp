/**
 * fx_crowd.cpp — fxCrowdGfx and fxCrowdAnim
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_effects_internal.hpp"

// ═══════════════════════════════════════════════════════════════════════════
// fxCrowdGfx — crowd rendering
// ═══════════════════════════════════════════════════════════════════════════
/**
 * fxCrowdGfx::vfn_2 @ 0x823856E0 | size: 0x50
 * [vtable slot 2]
 *
 * Cleanup and conditional free for crowd graphics effect.
 * Calls base class cleanup (rage_5908) and optionally frees the object
 * memory if the delete-self flag (bit 0 of flags parameter) is set.
 *
 * @param flags Flags (bit 0 = free self after cleanup)
 */
void fxCrowdGfx::vfn_2(int flags) {
    rage_5908(this);

    if (flags & 0x1) {
        rage_free(this);
    }
}

/**
 * fxCrowdGfx::UnloadResource @ 0x82385998 | [vtable slot 3]
 *
 * Releases the cached mesh/bound at +kCrowdMeshOff via AnimSkeleton_ResetLocalMatrices
 * (rage resource disposer) and clears the manager back-pointer at
 * +kCrowdMgrPtrOff so the crowd manager will rebuild on next use.
 */
void fxCrowdGfx::UnloadResource() {
    void* mesh = field<void*>(this, kCrowdMeshOff);
    AnimSkeleton_ResetLocalMatrices(mesh);
    field<void*>(this, kCrowdMgrPtrOff) = nullptr;
}

/**
 * fxCrowdGfx::SubmitDraw @ 0x823859D0 | [vtable slot 4]
 *
 * Seeds per-frame render state (LOD scale @ +4, flag word @ +8,
 * state counter @ +12 set to kCrowdStateInitial=3), invokes the
 * material's vtable slot 10 to resolve the draw handle, then pushes
 * an entry into the global pongDrawBucket.
 */
void fxCrowdGfx::SubmitDraw() {
    field<float >(this, kCrowdLodScaleOff) = kFxZero;
    field<int   >(this, kCrowdFlagsOff)    = 0;
    field<int   >(this, kCrowdStateOff)    = kCrowdStateInitial;

    grcMaterial* mat = field<grcMaterial*>(this, kCrowdMaterialOff);
    void**       mvt = *reinterpret_cast<void***>(mat);
    using ResolveFn  = int (*)(grcMaterial*, int);
    ResolveFn    fn  = reinterpret_cast<ResolveFn>(mvt[kCrowdMaterialDrawSlot]);
    int handle       = fn(mat, 0);

    void* bucket = reinterpret_cast<void*>(g_pongDrawBucketGlobal);
    pongDrawBucket_AddEntry(bucket, this, handle);
}

// ─────────────────────────────────────────────────────────────────────
// fxCrowdAnim — RTTI helpers (2 methods to round the batch to 10)
// ─────────────────────────────────────────────────────────────────────

extern uintptr_t lbl_82722BE4;  // class-type sentinel A for fxCrowdAnim
extern uintptr_t lbl_8271813C;  // class-type sentinel B
extern uintptr_t lbl_82718138;  // class-type sentinel C
extern const char lbl_82079778[]; // class-name string for fxCrowdAnim

/**
 * fxCrowdAnim::IsType @ 0x82387040 | size: 0x48
 * Three-way "IsA" check: returns 1 if `other` matches any of the three
 * stored class-type sentinels, else 0.
 */
unsigned int fxCrowdAnim_vfn_20(void* /*this*/, uintptr_t other) {
    if (other == lbl_82722BE4) return 1;
    if (other == lbl_8271813C) return 1;
    return (other == lbl_82718138) ? 1 : 0;
}

/**
 * fxCrowdAnim::GetTypeName @ 0x82387088 | size: 0xC
 * Returns pointer to class-name string in .rdata.
 */
const char* fxCrowdAnim_vfn_22(void* /*this*/) {
    return lbl_82079778;
}
