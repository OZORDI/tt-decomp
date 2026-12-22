/**
 * fx_effects_internal.hpp — declarations shared by the fx_*.cpp files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "fx_effects.hpp"
#include "../rage/memory.hpp"

// ── fxVector4 definition ──────────────────────────────────────────────
// 16-byte SIMD vector. Only fwd-declared in the header; the cpp owns the
// real layout so callers can assign / copy it. Explicit operator= avoids
// any implicit-copy ambiguity on types the lift treats as raw 16-byte
// bundles (D3D9LTCG often marks these non-copyable in real headers).
struct fxVector4 {
    float x, y, z, w;
    fxVector4& operator=(const fxVector4& o) {
        x = o.x; y = o.y; z = o.z; w = o.w;
        return *this;
    }
};

// Global effect parameter table @ 0x8271A394
extern uint32_t* g_fxParameterTable;

// Ambient streaming heap pointer @ 0x825CBAA0 — shared by fxSpecialFx::Tick
// and fxAmbient::LoadAndApply. Declared once up top so both call-sites see
// the same symbol (no canonical header yet — see fxAmbient block below for
// the full ambient global map).
extern void* g_ambientStreamingHeap;

// Base class cleanup for fxCrowdGfx hierarchy
extern void rage_5908(void*);

// ── Forward declarations of helpers referenced in implementations ──
extern void AnimSkeleton_ResetLocalMatrices(void* meshPtr);  // mesh/resource releaser @ 0x8214C880 (was util_C880)
extern int  rage_2A78(int type, int size);            // rage resource allocator @ 0x82152A78
extern void phBoundCapsule_3DA0_g(void* out, float radius);  // capsule builder @ 0x820C3DA0
extern void fxBallSpinTex_0058(/*…*/);                // internal draw submission helper @ 0x82410058
extern int  util_F840(void* /*tmp*/, float arg);      // scratch conversion @ 0x8223F840
extern void pongDrawBucket_AddEntry(void* bucket, fxCrowdGfx* self, int handle);

// Global draw registry slot referenced by fxBallSpinTex::RegisterAndInit
// (r9+14436 / r6+14440 / r7+14952 / r5+14696 — registry counter + 3 parallel arrays
// in the big static table at 0x82056000+).
extern uint32_t g_fxSpinRegistryCount;          // @ 0x820599A4 (= 14436)
extern uint8_t  g_fxSpinRegistryTypes[128];     // @ 0x8205A3A8 (= 14952)
extern void*    g_fxSpinRegistryTargets[128];   // @ 0x82059BA8 (= 14440)
extern int      g_fxSpinRegistryKinds[128];     // @ 0x82059CA8 (= 14696)
extern uint32_t g_pongDrawBucketGlobal;         // @ 0x8207A5F4 (= r11:-32160 + 25844)

// Fixed-point constants sourced from .rdata (not hex magic — real floats)
static constexpr float kFxTimerStep       = 0.0f;      // from lbl @ -32164, +22840
static constexpr float kFxOne             = 1.0f;
static constexpr float kFxZero            = 0.0f;

// Trail layout constants (all decoded offsets, 0 hex in bodies)
static constexpr int kTrailSampleStride   = 32;   // bytes per trail sample
static constexpr int kTrailCountOff       = 16;
static constexpr int kTrailTailOff        = 20;
static constexpr int kTrailSampleBase     = 48;   // first sample block (this+48)
static constexpr int kTrailTimerOff       = 15392;
static constexpr int kTrailDataPtrOff     = 15400;
static constexpr int kTrailLocalStep      = 15396;
static constexpr int kTrailFlagOff        = 46176;
static constexpr int kTrailNormOff        = 46180;
static constexpr int kTrailIntensityOff   = 46188;
static constexpr int kTrailEnvelopeOff    = 46192;
static constexpr int kTrailSecondaryOff   = 46160;

// fxBallSpinTex layout
static constexpr int kSpinSeg0            = 176;
static constexpr int kSpinSeg1            = 192;
static constexpr int kSpinSeg2            = 208;
static constexpr int kSpinSeg3            = 224;
static constexpr int kSpinSeg4            = 240;
static constexpr int kSpinSeg5            = 256;
static constexpr int kSpinSeg6            = 272;   // plus scalar floats at +0..+40
static constexpr int kSpinSeg7            = 336;
static constexpr int kSpinLiveFlagA       = 24;
static constexpr int kSpinLiveFlagB       = 25;
static constexpr int kSpinScale0          = 28;
static constexpr int kSpinScale1          = 32;
static constexpr int kSpinScale2          = 36;
static constexpr int kSpinTrailAccumX     = 400;
static constexpr int kSpinTrailAccumY     = 404;
static constexpr int kSpinTrailAccumIdx   = 408;
static constexpr int kSpinSamplesPerPass  = 31;

// fxCrowdGfx layout
static constexpr int kCrowdMaterialOff    = 32;    // +32 = grc material ptr
static constexpr int kCrowdMeshOff        = 36;    // +36 = mesh / bound ptr
static constexpr int kCrowdMgrPtrOff      = 1080;
static constexpr int kCrowdLodScaleOff    = 4;
static constexpr int kCrowdFlagsOff       = 8;
static constexpr int kCrowdStateOff       = 12;
static constexpr int kCrowdMaterialDrawSlot = 10;  // grcMaterial vtable slot
static constexpr int kCrowdStateInitial   = 3;

// Raw field helpers — typed, no raw arith at call sites
template <typename T>
static inline T& field(void* self, int off) {
    return *reinterpret_cast<T*>(reinterpret_cast<char*>(self) + off);
}
template <typename T>
static inline const T& field(const void* self, int off) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const char*>(self) + off);
}
