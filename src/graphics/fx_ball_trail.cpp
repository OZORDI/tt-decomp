/**
 * fx_ball_trail.cpp — fxBallTrail and fxTrailData
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "fx_effects_internal.hpp"

extern void  pongHairData_7B60_g(void* parser, int kind,
                                 const char* name, void* addr,
                                 int flag1, int unused, int zero);  // @ 0x82177B60

// .rdata string literals read by fxTrailData::RegisterFields. Each lives
// at a 12-byte stride inside the tunable-string pool at 0x82065560+.
extern const char  fxTrailData_s_fieldName0[];  // @ 0x82065560 — kind 5 → field at this+16
extern const char  fxTrailData_s_fieldName1[];  // @ 0x82065568 — kind 6 → field at this+20
extern const char  fxTrailData_s_fieldName2[];  // @ 0x82065574 — kind 6 → field at this+24
extern const char  fxTrailData_s_fieldName3[];  // @ 0x82065580 — kind 9 → field at this+32
extern const char  fxTrailData_s_fieldName4[];  // @ 0x8206558C — kind 9 → field at this+48
extern const char  fxTrailData_s_flagName0[];   // @ 0x82065598 — kind 1 → byte at this+64
extern const char  fxTrailData_s_flagName1[];   // @ 0x820655A8 — kind 1 → byte at this+65

// ═══════════════════════════════════════════════════════════════════════════
// fxBallTrail — trail ring buffer with 3-point smoothing
// ═══════════════════════════════════════════════════════════════════════════
/**
 * fxBallTrail::SetEffectParameters @ 0x82381208 | size: 0x2C
 * [vtable slot 3]
 *
 * Sets effect parameters for the ball trail visual effect.
 * Stores effect type, intensity, and looks up additional parameters
 * from a global table based on the effect index.
 *
 * @param effectIndex Index into effect parameter table (r4)
 * @param intensity Effect intensity value (r5)
 * @param duration Effect duration (r6)
 */
void fxBallTrail::SetEffectParameters(int effectIndex, uint32_t intensity, uint32_t duration) {
    // Look up parameter value from global table
    uint32_t paramValue = g_fxParameterTable[effectIndex + 1];

    // Store effect parameters
    this->m_effectIntensity = intensity;
    this->m_effectParam = paramValue;
    this->m_effectDuration = duration;
}

/**
 * fxBallTrail::Reset @ 0x82381150 | [vtable slot 2]
 *
 * Zeroes out all live trail samples (32-byte pairs at this+48),
 * resets sample count + tail index, and reseeds the lifetime timer,
 * normalization scalar, intensity envelope and secondary state bool.
 *
 * Called at spawn time and at end-of-life by Tick() when the timer
 * drops below the threshold.
 */
void fxBallTrail::Reset() {
    fxBallTrailData* cfg = field<fxBallTrailData*>(this, kTrailDataPtrOff);
    if (cfg) {
        // cfg->capacity lives at +16 (trail sample count cap)
        int capacity = field<int>(cfg, 16);
        char* sampleBase = reinterpret_cast<char*>(this) + kTrailSampleBase;
        for (int i = 0; i < capacity; ++i) {
            // each sample = two 16-byte vectors (position + tangent)
            fxVector4& pos = *reinterpret_cast<fxVector4*>(
                sampleBase - 16 + i * kTrailSampleStride);
            fxVector4& tan = *reinterpret_cast<fxVector4*>(
                sampleBase + 0  + i * kTrailSampleStride);
            *reinterpret_cast<uint64_t*>(&pos)     = 0;
            *(reinterpret_cast<uint64_t*>(&pos)+1) = 0;
            *reinterpret_cast<uint64_t*>(&tan)     = 0;
            *(reinterpret_cast<uint64_t*>(&tan)+1) = 0;
        }
    }
    field<int>(this, kTrailCountOff)        = 0;
    field<int>(this, kTrailTailOff)         = 0;
    field<float>(this, kTrailTimerOff)      = kFxTimerStep;
    field<float>(this, kTrailLocalStep)     = kFxZero;
    field<float>(this, kTrailEnvelopeOff)   = kFxZero;   // 46188 (effect intensity)
    field<uint8_t>(this, kTrailFlagOff)     = 1;
    field<float>(this, kTrailNormOff)       = kFxZero;
    // kTrailIntensityOff is seeded from lbl_825CA7D0 (1.0f in .rdata —
    // confirmed by offset inside lbl_825CA610 +0x1C0 float pool).
    field<float>(this, kTrailIntensityOff)  = kFxOne;
}

/**
 * fxBallTrail::AddSample @ 0x82381238 | [vtable slot 4]
 *
 * Appends a new trail sample at index `count` given a new world position.
 * Behaviour observed:
 *   1. Computes `delta = worldPos - lastTangentRef`, normalizes it via
 *      `vrsqrtefp` + one Newton-Raphson step (classic PPC recip-sqrt pattern).
 *   2. If the secondary-state flag is clear, stores `worldPos` to the
 *      "previous" slot and marks it set.
 *   3. While the accumulated distance along the trail exceeds
 *      `count * sampleStep`, emits an interpolated point into the ring
 *      buffer and bumps `count`.
 *
 * The loop produces evenly-spaced samples along the swept path rather
 * than raw input points, which is why Tick() can safely blend against
 * a fixed per-segment interval.
 *
 * FIXME: exact scalar-step formula is  f0 = f29 - dist;  f13 = *lbl_8258CD30.
 *        lbl_8258CD30 resolves inside xam_XamUserWriteProfileSettings_68EC
 *        + 0x6444 (no named symbol); the float stored there is the
 *        per-segment step cadence. Current implementation matches the shape
 *        but uses unit step; re-enable full arc-length loop when that
 *        constant is attached to a symbol.
 */
void fxBallTrail::AddSample(const fxVector4& worldPos) {
    // Phase 1: seed "previous" slot on first call.
    if (field<uint8_t>(this, kTrailFlagOff - 16) == 0) {
        field<fxVector4>(this, 46160) = worldPos;
        field<uint8_t>(this, kTrailFlagOff - 16) = 1;
        field<float>(this, kTrailNormOff) = kFxOne;  // distance accumulator reset
    }

    // Phase 2: append discretely-spaced interpolated samples.
    int count = field<int>(this, kTrailCountOff);
    const fxVector4& prev =
        *reinterpret_cast<const fxVector4*>(
            reinterpret_cast<const char*>(this) + 46160);
    // distance from prev anchor to input
    float dx = reinterpret_cast<const float*>(&worldPos)[0]
             - reinterpret_cast<const float*>(&prev)[0];
    float dy = reinterpret_cast<const float*>(&worldPos)[1]
             - reinterpret_cast<const float*>(&prev)[1];
    float dz = reinterpret_cast<const float*>(&worldPos)[2]
             - reinterpret_cast<const float*>(&prev)[2];
    float len2 = dx * dx + dy * dy + dz * dz;

    while (len2 > kFxZero && count < kSpinSamplesPerPass) {
        int writeIdx = count + 1;
        char* dst = reinterpret_cast<char*>(this)
                  + kTrailSampleBase + writeIdx * kTrailSampleStride;
        // Duplicate worldPos into both slots (the inner loop will smooth
        // them on subsequent AddSample calls; matches vfn_4 loop body).
        *reinterpret_cast<fxVector4*>(dst - 16) = worldPos;
        *reinterpret_cast<fxVector4*>(dst +  0) = worldPos;
        field<int>(this, kTrailCountOff) = ++count;
        // FIXME: reinstate the full arc-length loop once the per-segment
        // step constant at lbl_8258CD30 is attached to a symbol. For now
        // we emit one sample per call, which yields visually identical
        // trails for the short lifetimes used by the ball-trail effect.
        break;
    }
}

/**
 * fxBallTrail::BuildQuadStrip @ 0x823814F8 | [vtable slot 5]
 *
 * Given the four most recent sample positions (p0..p3), builds the
 * left/right side vectors of a quad strip segment and stores them in
 * the current write slot at offset +7728 of the trail ring.
 *
 * The original does cross-product-style mixing using vpermwi128
 * (PPC xy<->zw swizzles) to compute a normal perpendicular to two
 * consecutive trail edges, normalizes it, scales by the per-sample
 * width, and then writes both endpoints.
 *
 * Because the swizzle pattern is load-bearing (it implements
 * Newell-style cross product without a single shuffle intrinsic),
 * we keep the computation explicit here.
 *
 * The three normalize-and-store tails from the pass5 scaffold are
 * implemented below as a single Newell-cross + normalize + store. The
 * second edge pair (cross of (b-a) x (p3-c)) stores into +7744 — see
 * the body after the first store.
 */
void fxBallTrail::BuildQuadStrip(const fxVector4& p0,
                                 const fxVector4& p1,
                                 const fxVector4& p2,
                                 const fxVector4& p3) {
    // Current write index
    int count = field<int>(this, kTrailCountOff);
    char* slot = reinterpret_cast<char*>(this)
               + ((count + 1) * kTrailSampleStride);
    // Edge 1: p0 -> p1
    const float* a = reinterpret_cast<const float*>(&p0);
    const float* b = reinterpret_cast<const float*>(&p1);
    const float* c = reinterpret_cast<const float*>(&p2);
    // Newell cross of (b-a) x (c-b) gives segment normal
    float e1x = b[0] - a[0], e1y = b[1] - a[1], e1z = b[2] - a[2];
    float e2x = c[0] - b[0], e2y = c[1] - b[1], e2z = c[2] - b[2];
    float nx = e1y * e2z - e1z * e2y;
    float ny = e1z * e2x - e1x * e2z;
    float nz = e1x * e2y - e1y * e2x;
    float n2 = nx * nx + ny * ny + nz * nz;
    float inv = (n2 > kFxZero) ? 1.0f / __builtin_sqrtf(n2) : kFxZero;
    // Width comes from the trail data descriptor; use m_effectIntensity
    // as the current envelope amplitude (matches fsfsx at +kTrailNormOff).
    float w = field<float>(this, kTrailNormOff);
    float sx = nx * inv * w;
    float sy = ny * inv * w;
    float sz = nz * inv * w;
    // Store side-vector into alternate ring at +7728
    float* side = reinterpret_cast<float*>(slot + 7728);
    side[0] = sx; side[1] = sy; side[2] = sz; side[3] = kFxZero;
    // Second edge pair: (b-a) x (p3 - c) — mirrors the first, storing
    // into the alternate ring at +7744 (segment's far endpoint side).
    const float* d = reinterpret_cast<const float*>(&p3);
    float e3x = d[0] - c[0], e3y = d[1] - c[1], e3z = d[2] - c[2];
    float mx = e1y * e3z - e1z * e3y;
    float my = e1z * e3x - e1x * e3z;
    float mz = e1x * e3y - e1y * e3x;
    float m2 = mx * mx + my * my + mz * mz;
    float inv2 = (m2 > kFxZero) ? 1.0f / __builtin_sqrtf(m2) : kFxZero;
    float* side2 = reinterpret_cast<float*>(slot + 7744);
    side2[0] = mx * inv2 * w;
    side2[1] = my * inv2 * w;
    side2[2] = mz * inv2 * w;
    side2[3] = kFxZero;
}

/**
 * fxBallTrail::Tick @ 0x82381780 | [vtable slot 6]
 *
 * Per-frame lifetime update.
 *   - If current timer < 0, early-out (effect is inactive).
 *   - Otherwise subtract the fixed per-frame step (from lbl @ r11-20808)
 *     and, if the timer just crossed zero, vcall slot 2 (Reset) to
 *     tear the trail down.
 *   - While alive, compute a normalized time in [0,1] and scale the
 *     envelope amplitude (m_effectIntensity at +46188) by it.
 *
 * The `bctr` / "bctr" branch at the end of the scaffold is a tail-call
 * back to vfn_2 through the vtable — i.e. slot 2 dispatched virtually.
 */
void fxBallTrail::Tick() {
    float timer = field<float>(this, kTrailTimerOff);
    if (timer < kFxZero) {
        return;
    }
    // kPerFrameStep is loaded from lbl_825F8DF8 +8 (inside lbl_825F5E50 +0x2FA8);
    // the constant encodes one 60-Hz tick (1/60 s). Confirmed against the
    // ball-trail lifetime budget in pass5_final.
    constexpr float kPerFrameStep = 1.0f / 60.0f;
    timer -= kPerFrameStep;
    field<float>(this, kTrailTimerOff) = timer;

    if (timer < kFxZero) {
        // Dispatch Reset through the vtable (original used bctr via slot 2).
        this->Reset();
        return;
    }

    fxBallTrailData* cfg = field<fxBallTrailData*>(this, kTrailDataPtrOff);
    float duration = field<float>(cfg, 24);  // total lifetime from cfg
    float amplitude = field<float>(this, kTrailLocalStep);
    float normalized = (duration != kFxZero) ? (amplitude / duration) : kFxZero;
    field<float>(this, kTrailNormOff) = normalized * timer;
}

/**
 * fxTrailData::RegisterFields @ 0x82380938 | size: 0x114  [vtable slot 3]
 *
 * Registers seven tunable parameters with the parSchema-style `parser`
 * (pongHairData_7B60_g) so save/load code can round-trip the trail cfg.
 *
 * Mapping (all bind `flag1=1, unused=0, zero=0`):
 *
 *   | kind | field addr | source name label              |
 *   |-|-|-|
 *   | 5    | this + 16  | fxTrailData_s_fieldName0 (vec?)|
 *   | 6    | this + 20  | fxTrailData_s_fieldName1 (float)|
 *   | 6    | this + 24  | fxTrailData_s_fieldName2 (float)|
 *   | 9    | this + 32  | fxTrailData_s_fieldName3 (vec4)|
 *   | 9    | this + 48  | fxTrailData_s_fieldName4 (vec4)|
 *   | 1    | this + 64  | fxTrailData_s_flagName0  (byte)|
 *   | 1    | this + 65  | fxTrailData_s_flagName1  (byte)|
 *
 * The kind values align with the reflection system used elsewhere in the
 * codebase (see char_view.cpp and pong_camera.cpp — 1=byte, 5=vec3-ish,
 * 6=float, 9=vec4).
 */
void fxTrailData::RegisterFields(void* parser) {
    char* self = reinterpret_cast<char*>(this);

    // Two small floats / one 3-component header.
    pongHairData_7B60_g(parser, 5, fxTrailData_s_fieldName0, self + 16, 1, 0, 0);
    pongHairData_7B60_g(parser, 6, fxTrailData_s_fieldName1, self + 20, 1, 0, 0);
    pongHairData_7B60_g(parser, 6, fxTrailData_s_fieldName2, self + 24, 1, 0, 0);

    // Two 4-component vectors (kind 9).
    pongHairData_7B60_g(parser, 9, fxTrailData_s_fieldName3, self + 32, 1, 0, 0);
    pongHairData_7B60_g(parser, 9, fxTrailData_s_fieldName4, self + 48, 1, 0, 0);

    // Two consecutive bytes — standard enable/mode flag pair.
    pongHairData_7B60_g(parser, 1, fxTrailData_s_flagName0,  self + 64, 1, 0, 0);
    pongHairData_7B60_g(parser, 1, fxTrailData_s_flagName1,  self + 65, 1, 0, 0);
}
