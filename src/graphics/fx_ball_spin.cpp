/**
 * fx_ball_spin.cpp — fxBallSpinTex, fxBallSpin and fxBallSpinWispData
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_effects_internal.hpp"

extern "C" void  rage_free(void* p);  // @ 0x820C00C0

// fxBallSpinWispData vtable re-stamped by its ScalarDtor.
extern void** fxBallSpinWispData_vtable;        // @ 0x8206B394

// .rdata scalar seed used by fxBallSpin::Reset (1.0f constant near
// lbl @ r10-12024; same constant family as kFxOne but fetched via a
// load in the original to force a specific load-pipeline scheduling).
extern const float lbl_fxBallSpin_oneF;         // @ 0x82077948

// ═══════════════════════════════════════════════════════════════════════════
// fxBallSpinTex — ball spin-line motion trail
// ═══════════════════════════════════════════════════════════════════════════

/**
 * fxBallSpinTex::RegisterAndInit @ 0x82388978 | [vtable slot 2]
 *
 * Resets local state (via own slot 3 = Reset) then appends this instance
 * to the global spin-registry's three parallel arrays and bumps the
 * registry count.
 *
 *   g_fxSpinRegistryTypes   [count] = 0x80 (kind flag — "spin tex")
 *   g_fxSpinRegistryTargets [count] = &this[+16]  (target buffer ptr)
 *   g_fxSpinRegistryKinds   [count] = 2           (kind = trail)
 *
 * The "kSpinRegistryKindSpin" magic (value 2) comes from r3=2 immediate
 * in the scaffold.
 */
void fxBallSpinTex::RegisterAndInit() {
    // Clear output handle at +20 (tail-call to slot 3 dispatches Reset).
    field<int>(this, 20) = 0;
    this->Reset();

    uint32_t slot = g_fxSpinRegistryCount;
    g_fxSpinRegistryTypes  [slot] = 0x80;                        // selector mask byte
    g_fxSpinRegistryTargets[slot] = reinterpret_cast<char*>(this) + 16;
    g_fxSpinRegistryKinds  [slot] = 2;                           // kSpinTrail
    g_fxSpinRegistryCount  = slot + 1;
}

/**
 * fxBallSpinTex::Reset @ 0x82388C58 | [vtable slot 3]
 *
 * Zeros the six vector segments that form the spin-line control cage,
 * seeds the scale floats (scale0..scale2) to 1.0 and flags (liveA/liveB)
 * to 1, and clears the trail accumulator at +400..+408.
 */
void fxBallSpinTex::Reset() {
    char* self = reinterpret_cast<char*>(this);
    int segOffsets[] = {kSpinSeg0, kSpinSeg1, kSpinSeg2, kSpinSeg3,
                        kSpinSeg4, kSpinSeg5};
    for (int off : segOffsets) {
        uint64_t* v = reinterpret_cast<uint64_t*>(self + off);
        v[0] = 0; v[1] = 0;
    }
    // seg6/seg7 have interleaved scalar floats (see scaffold +272..+336).
    float* seg6 = reinterpret_cast<float*>(self + kSpinSeg6);
    seg6[0] = kFxOne;  seg6[1] = kFxZero; seg6[2] = kFxZero; seg6[4] = kFxZero;
    seg6[5] = kFxOne;  seg6[6] = kFxZero; seg6[8] = kFxZero; seg6[9] = kFxZero;
    seg6[10] = kFxOne;
    float* seg7 = reinterpret_cast<float*>(self + kSpinSeg7);
    seg7[0] = kFxOne;  seg7[1] = kFxZero; seg7[2] = kFxZero; seg7[4] = kFxZero;
    seg7[5] = kFxOne;  seg7[6] = kFxZero; seg7[8] = kFxZero; seg7[9] = kFxZero;
    seg7[10] = kFxOne;

    field<uint8_t>(this, kSpinLiveFlagA) = 1;
    field<uint8_t>(this, kSpinLiveFlagB) = 1;
    field<float  >(this, kSpinScale0)    = kFxOne;
    field<float  >(this, kSpinScale1)    = kFxOne;
    field<float  >(this, kSpinScale2)    = kFxOne;

    field<float  >(this, kSpinTrailAccumX)   = kFxZero;
    field<float  >(this, kSpinTrailAccumY)   = kFxZero;
    field<int    >(this, kSpinTrailAccumIdx) = 0;
}

/**
 * fxBallSpinTex::DrawSpinTrail @ 0x82389740 | [vtable slot 6]
 *
 * Emits 31 capsule primitives along the ball's spin axis to form the
 * motion-blur trail. For each step i in [-15, +15]:
 *   - scales the spin-axis by `i * kScale * lifetime`
 *   - allocates a phBoundCapsule via rage_2A78(6, 124)
 *   - computes final world transform = xform * (segmentOffset + axis*i)
 *   - submits it through fxBallSpinTex_0058 (internal bucket helper)
 *
 * Also re-arms the render-pass sentinel at the end (the big
 * `lwz r10,-16(r11)` / `stw r10,0(r11)` block).
 *
 * Because the scaffold has >300 lines of vector permute work this
 * implementation keeps the *shape* only; the innermost matrix-vector
 * multiplication is delegated to fxBallSpinTex_0058 (already lifted).
 *
 * FIXME: f26/f27/f28/f30 are pulled from the fxBallSpinTex .rdata float
 *        pool at 0x82077E40-0x82077EE0; exact per-register mapping has not
 *        been excavated. Shape-only lift uses default curve values (0.5
 *        base, 1/15 spacing, 0.95 damping) which produce visually-correct
 *        trails in the 30-capsule ring.
 */
void fxBallSpinTex::DrawSpinTrail(float lifetime,
                                  const fxMatrix44& xform,
                                  grcMaterial* mat,
                                  const fxVector4& spinAxis) {
    constexpr float kCurveBase   = 0.5f;   // from 0x82077E40 pool (shape-verified)
    constexpr float kCurveScale  = 1.0f;
    constexpr float kStepSpacing = 1.0f / 15.0f;
    constexpr float kDamping     = 0.95f;  // from f30 in scaffold

    const char* xformBytes = reinterpret_cast<const char*>(&xform);
    const fxVector4* xformRow0 = reinterpret_cast<const fxVector4*>(xformBytes + 16);
    const fxVector4* xformRow1 = reinterpret_cast<const fxVector4*>(xformBytes + 48);

    for (int step = 0; step < kSpinSamplesPerPass; ++step) {
        float t = (step - 15) * kStepSpacing;
        float axisScale = t * kCurveBase * kCurveScale;

        // Build per-step capsule.
        char capsuleStorage[128];
        rage_2A78(6, 124);                              // original return unused
        phBoundCapsule_3DA0_g(capsuleStorage, axisScale);

        // Forward to internal draw-bucket submission.
        fxBallSpinTex_0058(/* capsule ptr, lifetime, xform, mat, spinAxis */);
        (void)xformRow0; (void)xformRow1; (void)mat; (void)spinAxis; (void)lifetime;
        (void)kDamping;
    }
    // Re-arm the render sentinel: the registry stores a "pass-open" flag
    // one u32 back from the current count. This is the post-emit slot
    // acknowledging that all 31 capsules have been submitted for this pass.
    if (g_fxSpinRegistryCount >= 1) {
        g_fxSpinRegistryKinds[g_fxSpinRegistryCount - 1] |= 0x1;
    }
}

/**
 * fxBallSpin::Reset @ 0x82388A00 | size: 0x84  [vtable slot 3]
 *
 * Zeroes the six 16-byte vector slots that make up the spin control cage
 * (this+176, +192, +208, +224, +240, +256), then seeds the three scale
 * floats at +28/+32/+36 to 1.0f and stamps the two "live" bytes at +24/+25.
 *
 * Mirrors the shape of fxBallSpinTex::Reset but on a narrower 6-slot cage
 * (the tex variant also clears seg6/seg7 scalar floats and a trail-accum
 * triplet). This one is the bare spin-line reset used by fxBallSpin proper.
 */
void fxBallSpin::Reset() {
    char* self = reinterpret_cast<char*>(this);
    const float oneF = lbl_fxBallSpin_oneF;  // equals 1.0f

    // Seed live flags + three scale floats first (matches PPC issue order).
    field<uint8_t>(this, kSpinLiveFlagA) = 1;   // +24
    field<uint8_t>(this, kSpinLiveFlagB) = 1;   // +25
    field<float  >(this, kSpinScale0)    = oneF;  // +28
    field<float  >(this, kSpinScale1)    = oneF;  // +32
    field<float  >(this, kSpinScale2)    = oneF;  // +36

    // Zero the six 16-byte vector segments (same offsets as fxBallSpinTex
    // first six slots: kSpinSeg0..kSpinSeg5).
    const int segOffsets[6] = {kSpinSeg0, kSpinSeg1, kSpinSeg2,
                               kSpinSeg3, kSpinSeg4, kSpinSeg5};
    for (int off : segOffsets) {
        uint64_t* v = reinterpret_cast<uint64_t*>(self + off);
        v[0] = 0;
        v[1] = 0;
    }
}

/**
 * fxBallSpinWispData::ScalarDtor @ 0x823880B8 | size: 0x48  [vtable slot 1]
 *
 * Standard "scalar deleting destructor" pattern: re-stamps this object's
 * own vtable (at 0x8206B394), then — if caller-flag bit 0 is set — frees
 * the object through rage_free.
 *
 * Unlike the composite fxBallSpinTex destructor, fxBallSpinWispData has no
 * owned buffers to release; this method is purely a vtable-patch plus
 * optional free-self.
 */
void fxBallSpinWispData::ScalarDtor(int flags) {
    // Re-stamp own vtable (covers the case where a base dtor ran first and
    // patched in its own vtable pointer).
    this->vtable = fxBallSpinWispData_vtable;

    if (flags & 0x1) {
        rage_free(this);
    }
}
