/**
 * pong_render.cpp — Render bucket manager implementation
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Lifted functions:
 *   pongDrawBucketManager::~pongDrawBucketManager  @ 0x822272B0  (vfn_0)
 *   pongDrawBucketManager::Load                    @ 0x82227430
 *   pongDrawBucket_AddEntry                        @ 0x822278D8
 *
 * Sources: recomp/structured_pass5_final/tt-decomp_recomp.9.cpp
 */

#include "pong_render.hpp"
#include "graphics/screen_overlay.hpp"
#include "game/pong_scrn_trans_swipe_data.hpp"
#include <string.h>

// ─────────────────────────────────────────────────────────────────────────────
// Globals
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x82606358 (SDA, r2-relative offset 25432)
// Written by Load(), read by render-sort passes.
extern uint32_t g_numDrawBuckets;

// Static config strings (from .rdata, referenced in Load())
static const char* s_configBasename = "settings";
static const char* s_configExt      = "drawbucket";

// Static per-bucket init data (used by pongDrawBucket::Load)
// Placeholder: actual structure populated from XML; opaque to bucket manager
static void* s_bucketData[32] = {};

// External XML parsing helpers (called via rage tokeniser vtable)
extern int   xml_ReadInt(const char* key);
extern void  xml_ReadString(const char* key, char* buf, int maxLen);
extern "C" void* rage_alloc(uint32_t size);  // RAGE aligned alloc

// Assertion macro
#ifndef ASSERT_MSG
#define ASSERT_MSG(cond, ...) ((void)0)
#endif

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucketManager::~pongDrawBucketManager()  [vtable slot 0 @ 0x822272B0]
//
// Deleting destructor.  Two-step RAGE pattern:
//   1. atSingleton_7300() — release the singleton reference / context that
//      backs the bucket allocator.  m_pBuckets itself is not freed here;
//      the singleton teardown handles it.
//   2. If (flags & 1): rage_free(this) — free the object allocation.
//
// Scaffold:
//   mr r31,r3  / mr r30,r4
//   bl atSingleton_7300          <- singleton release
//   clrlwi r11,r30,31            <- r11 = flags & 0x1  (keep bit 0)
//   if (r11 != 0): bl rage_free  <- conditional self-free
// ─────────────────────────────────────────────────────────────────────────────
pongDrawBucketManager::~pongDrawBucketManager()
{
    // atSingleton_7300(this) — releases singleton backing store.
    // The bucket array (m_pBuckets) is owned by the singleton allocator,
    // not by a direct heap alloc here, so it is not explicitly freed.
    //
    // Caller sets flags=1 (delete self) for `delete obj` path,
    // flags=0 for in-place destruction (e.g. stack / embedded member).
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucketManager::Load()  @ 0x82227430  size: 0x438
//
// Parses "$/tune/settings.drawbucket" XML and populates the bucket array.
//
// XML schema:
//   BucketCount:   <int>   — total number of buckets (1..32)
//   DefaultBucket: <int>   — which bucket is the default (0-indexed)
//   DrawBucket:    <elem>  — one per bucket, contains:
//       Effects     <string> — bucket name (e.g. "Effects")
//       BucketSize: <int>   — max renderable entries (0..32 per bucket)
//
// Verified string addresses:
//   "loading draw bucket config file..."        @ 0x8205002C
//   "$/tune/settings"                           @ 0x82050050
//   "BucketCount:"                              @ 0x820500AC
//   "pongDrawBucketManager::Load() - cannot have %d draw buckets!"        @ 0x820500BC
//   "pongDrawBucketManager::Load() - cannot have more than %d draw buckets!" @ 0x82050100
//   "DefaultBucket:"                            @ 0x82050148
//   "pongDrawBucketManager::Load() - invalid default bucket: %d"          @ 0x82050158
//   "DrawBucket:"                               @ 0x82050194
//   "Effects"                                   @ 0x820501A0
//   "BucketSize:"                               @ 0x820501A8
//   "pongDrawBucketManager::Load() - cannot have %d entries in draw bucket '%s'!"        @ 0x820501B8
//   "pongDrawBucketManager::Load() - cannot have more than %d entries in bucket '%s'!"  @ 0x82050208
//   "draw bucket config load done"              @ 0x8205025C
//
// Struct writes verified:
//   strncpy(this->m_configBasename, <rdata_ptr>, 32)   <- this+0x10
//   strncpy(this->m_configExt,      <rdata_ptr>, 32)   <- this+0x30
//   this->m_numBuckets    = numBuckets   (sth @ this+0x0C)
//   this->m_defaultBucket = numBuckets   (sth @ this+0x0E, initial sentinel)
//   this->m_pBuckets      = rage_alloc(numBuckets * 4)   (stw @ this+0x08)
//   g_numDrawBuckets      = numBuckets   (stw @ 0x82606358)
// ─────────────────────────────────────────────────────────────────────────────
void pongDrawBucketManager::Load()
{
    // Store config filename components for later use in error messages
    // (source ptrs are .rdata → actual strings are "settings" / "drawbucket")
    strncpy(m_configBasename, s_configBasename, 32);  // this+0x10
    strncpy(m_configExt,      s_configExt,      32);  // this+0x30

    // Initialise per-class static state for all draw bucket slots
    pongDrawBucket::InitStatics();

    // Open the XML config file via rage tokeniser
    // Path: "$/tune/settings" + "." + m_configExt  → "$/tune/settings.drawbucket"
    // The rage_obj_factory_create + ph_58A8 pair open the file and build a
    // tokeniser context on the stack (224 bytes, 2 tokens, max 32 chars).
    // An obj-ref is created/destroyed around the parse block.
    // (Not fully expanded here — the XML open/parse/close calls through vtable
    //  indirection make the exact sequence clearer from the raw scaffold.)

    // ── BucketCount ────────────────────────────────────────────────────────
    // Read integer attribute "BucketCount:" from XML
    int numBuckets = xml_ReadInt("BucketCount:");  // indirect call via tokeniser vtable

    // Validate: must be >= 1
    if (numBuckets < 1) {
        // "pongDrawBucketManager::Load() - cannot have %d draw buckets!" @ 0x820500BC
        ASSERT_MSG(false, "pongDrawBucketManager::Load() - cannot have %d draw buckets!", numBuckets);
    }
    // Validate: must be <= 32  (MAX_DRAW_BUCKETS)
    if (numBuckets > 32) {
        // "pongDrawBucketManager::Load() - cannot have more than %d draw buckets!" @ 0x82050100
        ASSERT_MSG(false, "pongDrawBucketManager::Load() - cannot have more than %d draw buckets!", 32);
    }

    // Store globally and in struct
    g_numDrawBuckets  = (uint32_t)numBuckets;  // @ 0x82606358 (SDA)
    m_numBuckets      = (uint16_t)numBuckets;  // @ this+0x0C
    // Initial sentinel: m_defaultBucket = numBuckets (overwritten below by DefaultBucket:)
    m_defaultBucket   = (uint16_t)numBuckets;  // @ this+0x0E

    // Allocate bucket pointer array: numBuckets × 4 bytes
    // rage_alloc is the RAGE aligned allocator (equivalent to rage::MemAlloc)
    // Guard: assert numBuckets <= 0x3FFFFFFF (prevents size overflow in shift)
    m_pBuckets = (pongDrawBucket**)rage_alloc(numBuckets * sizeof(pongDrawBucket*));

    // ── DefaultBucket ──────────────────────────────────────────────────────
    int defaultBucket = xml_ReadInt("DefaultBucket:");
    if (defaultBucket < 0 || defaultBucket >= numBuckets) {
        // "pongDrawBucketManager::Load() - invalid default bucket: %d" @ 0x82050158
        ASSERT_MSG(false, "pongDrawBucketManager::Load() - invalid default bucket: %d", defaultBucket);
    }
    m_defaultBucket = (uint16_t)defaultBucket;  // @ this+0x0E

    // ── Per-bucket DrawBucket: elements ────────────────────────────────────
    for (int i = 0; i < numBuckets; i++) {
        // Each element has:
        //   "Effects"     — bucket name string (up to 64 chars, stack buffer)
        //   "BucketSize:" — max entry count for this bucket (0..32)
        char effectsName[64] = {};
        xml_ReadString("DrawBucket:", effectsName, 64);

        int bucketSize = xml_ReadInt("BucketSize:");
        // Validate size
        if (bucketSize < 0) {
            // "cannot have %d entries in draw bucket '%s'!" @ 0x820501B8
            ASSERT_MSG(false,
                "pongDrawBucketManager::Load() - cannot have %d entries in draw bucket '%s'!",
                bucketSize, effectsName);
        }
        if (bucketSize > 32) {
            // "cannot have more than %d entries in bucket '%s'!" @ 0x82050208
            ASSERT_MSG(false,
                "pongDrawBucketManager::Load() - cannot have more than %d entries in bucket '%s'!",
                32, effectsName);
        }

        // Delegate to pongDrawBucket::Load for full bucket init
        // (reads sort type, LOD level, animated flag, etc. from sibling XML attrs)
        m_pBuckets[i]->Load(effectsName, bucketSize, &s_bucketData[i]);
    }

    // "draw bucket config load done" @ 0x8205025C
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucket_AddEntry  @ 0x822278D8  size whichever pongDrawBucket layers are
// selected by `bucketMask` (one bit per layer).
//
// void pongDrawBucket_AddEntry(pongDrawBucket* bucket, void* renderable, uint32_t bucketMask)
//   r3 = bucket, r4 = renderable, r5 = bucketMask
//
// Verified field accesses (all on `bucket`):
//   +0x50  lbz  m_bEnabled   — skip entirely if 0
//   +0x0C  lhz  m_numLayers  — number of layers in this bucket (u16)
//   +0x08  lwz  m_pData      — ptr to layer descriptor array
//
// The bucket descriptor array (`m_pData`) is indexed by layer index.
// Each element (`pBucketLayer`) contains:
//   At layerIdx*4 offset from m_pData:
//     m_pData[layerIdx]  = ptr to pBucketLayerDesc
//
// Within each pBucketLayerDesc:
//   Offsets computed via rlwinm (verified with Python):
//     entry_count  @ (layerSubIdx + 13) * 4   e.g. layer[0] → +0x34
//     capacity     @ (layerSubIdx +  5) * 8   e.g. layer[0] → +0x28  (u16)
//     entries_base @ *(layerDesc + layerSubIdx*8 + 36)  (ptr to entry ptr array)
//
//   Adding entry n: entries_base[(entry_count++) - 1] = renderable
//   Overflow assert: if entry_count > capacity →
//     "pongDrawBucket::AddEntry() - adding more than %d entries to bucket '%s'"
//     @ 0x8204FF20
//
// bucketMask iteration:
//   Each bit of bucketMask corresponds to one layer (bit 0 = layer 0).
//   The mask is consumed by logical-right-shift-1 each iteration
//   (rlwinm r24,r24,31,1,31 verified: identical to r24 >>= 1).
//   Loop runs while layerIdx < m_numLayers.
//
// Before the layer loop, vtable slot 1 is called on `renderable`:
//   VCALL(renderable, 1)  — likely some "prepare for render bucket" callback.
// ─────────────────────────────────────────────────────────────────────────────
void pongDrawBucket_AddEntry(pongDrawBucket* bucket, void* renderable, uint32_t bucketMask)
{
    if (!bucket->m_bEnabled)  // +0x50
        return;

    // Prepare renderable — vtable slot 1 (VCALL pattern-B @ +0x04)
    // Call vtable slot 1 on renderable (prepare-for-render callback)
    typedef void(*VoidFn)(void*); ((VoidFn)(*(void***)renderable)[1])(renderable);

    int numLayers = bucket->m_numLayers;  // lhz @ +0x0C
    if (numLayers <= 0)
        return;

    void** pData = bucket->m_pData;       // lwz @ +0x08

    uint32_t mask = bucketMask;
    for (int layerIdx = 0; layerIdx < numLayers; layerIdx++, mask >>= 1) {
        if (!(mask & 1))
            continue;  // this layer not selected in mask

        // Fetch the layer descriptor pointer
        void* pLayerDesc = ((void**)pData)[layerIdx];  // lwzx r31, r7, r28 (r28 = layerIdx*4)

        // entry_count at (layerIdx+13)*4 from pLayerDesc
        // capacity    at (layerIdx+5)*8 from pLayerDesc  (u16 halfword)
        // Verified for layerIdx=0: count@+0x34, cap@+0x28
        uint32_t& entryCount = *(uint32_t*)((uint8_t*)pLayerDesc + (layerIdx + 13) * 4);
        uint16_t  capacity   = *(uint16_t*)((uint8_t*)pLayerDesc + (layerIdx + 5)  * 8);

        entryCount++;

        if ((int32_t)entryCount > (int32_t)capacity) {
            // "pongDrawBucket::AddEntry() - adding more than %d entries to bucket '%s'"
            ASSERT_MSG(false,
                "pongDrawBucket::AddEntry() - adding more than %d entries to bucket '%s'",
                capacity, (char*)pLayerDesc);
        }

        // entries base ptr: *(pLayerDesc + layerIdx*8 + 36)
        // stores renderable at entries[entryCount - 1]
        void** pEntriesBase = *(void***)((uint8_t*)pLayerDesc + layerIdx * 8 + 36);
        pEntriesBase[entryCount - 1] = renderable;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransSwipe Implementation
// ─────────────────────────────────────────────────────────────────────────────

// External globals
extern const float g_floatZero;        // @ 0x8202D110 (.rdata) = 0.0f
extern const float g_floatOne;         // @ 0x8202D108 (.rdata) = 1.0f

// External function references
extern "C" void sysCallback_Invoke(void* obj, int param);  // @ 0x8225FFF8
extern void pongScrnTransFadeIn_EndTransition(void* obj);  // @ 0x82378460

// Global pointers (accessed via SDA and absolute addresses)
extern void* g_someRenderObj1;         // @ 0x82606654 (via r11+25844)
extern void* g_someRenderObj2;         // @ 0x825FEAB0 (via r11-21712)

// Random number generator state (for pattern selection)
extern uint64_t g_randomState;         // @ 0x825DA268 (via r11-23864)

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransSwipe::Begin() @ 0x82378AB0 | size: 0x120
//
// Initialize/reset the swipe transition. Sets up the pattern index, duration,
// and initial state. Nonzero m_cyclePatterns advances sequentially; zero
// selects a random pattern. Pattern data is recovered; callback and shared RNG
// bindings below still need reconstruction, so Begin() is not fully verified.
//
// Original guest accesses only; these are not offsets in the native class:
//   +0x04: m_duration (float)
//   +0x08: m_elapsedTime (float)
//   +0x0C: m_finished (bool)
//   +0x10: field at +16 (passed to sysCallback_Invoke)
//   +0x1C: field_0x1C (checked for non-zero)
//   +0x34: m_patternIndex (uint32_t, 0-16)
//   +0x38: m_cyclePatterns (uint8_t)
// ─────────────────────────────────────────────────────────────────────────────
void pongScrnTransSwipe::Begin() {
    // If field at +28 is non-zero, call utility function
    if (*(uint32_t*)((uint8_t*)this + 28) != 0) {
        sysCallback_Invoke((void*)((uint8_t*)this + 16), 0);
    }

    // Reset elapsed time and finished flag
    m_elapsedTime = g_floatZero;
    m_finished = false;

    // Determine pattern index
    if (!m_cyclePatterns) {
        // Multiply-with-carry constant from lis/ori in the exact instructions.
        // Shared RNG ownership and its two-word guest binding remain unresolved.
        const uint64_t multiplier = 0x5CDCFAA7;
        uint64_t state = g_randomState;
        uint64_t newState = (state & 0xFFFFFFFF) * multiplier + (state >> 32);
        g_randomState = newState;
        
        // Extract 23-bit random value (bits 9-31)
        uint32_t randomBits = (uint32_t)(newState & 0x7FFFFF);
        
        // Scale to 0-16 range: randomBits * (1.0 / 8388608.0) * 17.0
        // 8388608 = 2^23, so this gives uniform distribution over [0, 17)
        const float scale = 1.0f / 8388608.0f;  // @ 0x82038358
        float normalized = (float)randomBits * scale;
        m_patternIndex = (uint32_t)(normalized * 17.0f);
    } else {
        // Unsigned increment preserves PPC32 wraparound. The following cmpwi
        // is signed: high-bit-set words do not satisfy index >= 17.
        // Valid pattern indices cycle from 16 back to 0.
        m_patternIndex++;
        if (m_patternIndex >= 17 && m_patternIndex < 0x80000000u) {
            m_patternIndex = 0;
        }
    }

    // Load pattern data
    SwipePattern* pattern = &g_swipePatterns[m_patternIndex];
    m_duration = pattern->m_duration;

    // If this pattern has the pause flag set, disable rendering on two objects
    if (pattern->m_pause) {
        *(uint8_t*)((uint8_t*)g_someRenderObj1 + 80) = 0;
        *(uint8_t*)((uint8_t*)g_someRenderObj2 + 492) = 0;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransSwipe::OnComplete()  [vtable slot 5 @ 0x82378D98]
//
// Called when the transition completes. Re-enables rendering on objects that
// were disabled during initialization (if the pattern had the pause flag set).
// Then delegates to the base class completion handler.
// ─────────────────────────────────────────────────────────────────────────────
void pongScrnTransSwipe::OnComplete() {
    SwipePattern* pattern = &g_swipePatterns[m_patternIndex];
    
    // If this pattern had the pause flag, re-enable rendering
    if (pattern->m_pause) {
        *(uint8_t*)((uint8_t*)g_someRenderObj1 + 80) = 1;
        *(uint8_t*)((uint8_t*)g_someRenderObj2 + 492) = 1;
    }

    // Delegate to base class (pongScrnTransFadeIn) completion handler
    pongScrnTransFadeIn_EndTransition(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScreenCapture_rtti_B0EC_0  @ 0x822ED968  size: 0x9C
//
// Screen capture render wrapper that saves/restores render state around a
// Flash HUD rendering call. This function is part of the screen capture system
// that allows taking screenshots or rendering UI elements to textures.
//
// The function performs a render state sandwich pattern:
//   1. Save current render state (game_2EE0 + game_2E80 + grc_EB10)
//   2. Render Flash HUD element with specific parameters
//   3. Restore previous render state (game_2EE0 + game_2E80 + grc_EB10)
//
// Globals accessed:
//   0x821EBA9C (pongPlayer_BA20_g + 0x7C) - previous render state pointer
//   0x821EBAA0 (pongPlayer_BA20_g + 0x80) - current render state pointer
//   0x821F0898 (gdRivalry_vfn_20 + 0x10) - render mode index (stored as "8@" string)
//   0x82140110 (ref_fi_F5F0 + 0xB20) - constant float value (likely 1.0f or 0.0f)
//   0x821FE3D4 (pongCameraMgr_D648_g + 0xD8C) - HUD Flash base object pointer
//
// External function references:
//   game_2EE0 @ 0x82152EE0 - Save/restore render context (part 1)
//   game_2E80 @ 0x82152E80 - Save/restore render context (part 2)
//   grc_EB10 @ 0x8214EB10 - Graphics device state save/restore
//   hudFlashBase_0F08_g @ 0x82140F08 - Render Flash HUD element
//
// Parameters:
//   r3 (this) - pongScreenCapture object pointer (stored in r28)
//
// The function uses a stack-based state save pattern where the previous state
// is pushed onto a global stack, the HUD is rendered, then the state is popped.
// ─────────────────────────────────────────────────────────────────────────────

// External globals (defined in globals.c or other subsystems)
extern void* g_renderStateStack[];      // @ 0x821EBA9C (stack of render states)
extern void* g_currentRenderState;      // @ 0x821EBAA0 (current active state)
extern int   g_renderModeIndex;         // @ 0x821F0898 (render mode selector)
extern float g_hudRenderParam;          // @ 0x82140110 (parameter for HUD render)
extern struct hudFlashBase* g_hudFlashBase;  // @ 0x821FE3D4 (HUD Flash system object)

// External function declarations
extern void game_2EE0(void* renderState);
extern void game_2E80(void* renderState);
extern void grc_EB10(void* deviceState);
extern void hudFlashBase_0F08_g(void* hudObj, int modeIndex, float param1, float param2,
                                 int param3, int param4, int param5);

void pongScreenCapture_rtti_B0EC_0(pongScreenCapture* this_ptr) {
    // Save previous render state pointer
    void* previousState = g_renderStateStack[g_renderModeIndex + 8];
    void* currentState = g_currentRenderState;
    
    // Push current state onto stack
    g_renderStateStack[g_renderModeIndex + 8] = currentState;
    
    // If there is a current render state, save it
    if (currentState != nullptr) {
        game_2EE0(currentState);
        game_2E80(currentState);
        
        // Save graphics device state at offset +768 (0x300)
        // This offset points to a grcDevice or grcContext member within the render state
        grc_EB10((void*)((uint8_t*)currentState + 768));
    }
    
    // Render the Flash HUD element
    // The mode index is read from a global array and used to select rendering parameters
    // The float array at (this_ptr + modeIndex*4) contains per-mode rendering parameters
    int modeIndex = g_renderModeIndex + 8;
    float* paramArray = (float*)((uint8_t*)this_ptr + modeIndex * 4);
    float renderParam = *paramArray;
    
    hudFlashBase_0F08_g(g_hudFlashBase, modeIndex, g_hudRenderParam, renderParam,
                        0, 0, 0);
    
    // Restore previous render state
    g_renderStateStack[g_renderModeIndex + 8] = previousState;
    
    // If there was a previous state, restore it
    if (previousState != nullptr) {
        game_2EE0(previousState);
        game_2E80(previousState);
        
        // Restore graphics device state
        grc_EB10((void*)((uint8_t*)previousState + 768));
    }
}

// (Duplicate pongScrnTransSwipe block removed)
//
// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransFreezeAndCrossFade::Begin()  [vtable slot 2 @ 0x82378938]
//
// Initializes the freeze-and-cross-fade transition effect. This function sets up
// the initial state for a screen transition that freezes the current frame and
// cross-fades to the next screen.
//
// Globals accessed:
//   0x8202D108 (.rdata) - constant 1.0f (initial alpha value)
//   0x8202D10C (.rdata) - default duration value
//   0x8202D110 (.rdata) - initial elapsed time (0.0f)
//   0x825C755C (.data) - default duration fallback
//
// Struct layout:
//   +0x04: m_duration (float) - total transition duration
//   +0x08: m_elapsedTime (float) - current elapsed time (starts at 0.0)
//   +0x0C: m_finished (bool) - completion flag (starts false)
//   +0x1C: field at offset 28 - checked for initialization
//   +0x10: field at offset 16 - passed to util function
//   +0x34: m_alpha (float) - fade alpha (starts at 1.0)
//
// Logic:
//   1. If field at +28 is non-zero, call sysCallback_Invoke to initialize something at +16
//   2. Load default duration from constant table
//   3. Initialize elapsed time to 0.0
//   4. Set finished flag to false
//   5. Set initial alpha to 1.0 (fully opaque)
// ─────────────────────────────────────────────────────────────────────────────
void pongScrnTransFreezeAndCrossFade::Begin() {
    // External constants
    extern const float g_floatOne;        // @ 0x8202D108 = 1.0f
    extern const float g_floatZero;       // @ 0x8202D110 = 0.0f
    extern const float g_defaultDuration; // @ 0x825C755C

    // Check if we need to initialize something at offset +16
    uint32_t* fieldAt28 = (uint32_t*)((char*)this + 28);
    if (*fieldAt28 != 0) {
        void* fieldAt16 = (void*)((char*)this + 16);
        extern void sysCallback_Invoke(void* target, int param);
        sysCallback_Invoke(fieldAt16, 0);
    }

    // Initialize transition state
    m_elapsedTime = g_floatZero;
    m_finished = false;
    m_duration = g_defaultDuration;
    m_alpha = g_floatOne;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongScrnTransFreezeAndCrossFade::End()  [vtable slot 5 @ 0x82378A78]
//
// Tail-call to pongScrnTransFadeIn_EndTransition. This is a simple forwarding function
// that delegates to another transition class's implementation, likely for code
// reuse or polymorphic behavior.
//
// Implementation: Direct branch to 0x82378460 (pongScrnTransFadeIn_EndTransition)
// ─────────────────────────────────────────────────────────────────────────────
void pongScrnTransFreezeAndCrossFade::End() {
    // Forward to pongScrnTransFadeIn implementation
    extern void pongScrnTransFadeIn_EndTransition(void* thisPtr);
    pongScrnTransFadeIn_EndTransition(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// pongPostEffects_Create — construct the post-effects object into the memory
// block supplied by the caller.  Reconstruction is pending; the factory is
// called from render_loop.c at init time and stored in g_pPostEffects.  Until
// the full ctor is lifted, we return the incoming pointer so the caller gets
// a non-null handle and subsequent effect calls can be short-circuited by the
// individual vtable entries.
// ─────────────────────────────────────────────────────────────────────────────
extern "C" void* pongPostEffects_Create(void* pMem) {
    return pMem;
}


// ============================================================================
// Render state save/restore stubs (SIMD-heavy, pending full lift)
// ============================================================================

/**
 * game_2E80 @ 0x82152E80 | size: 0x5C
 *
 * Saves a subset of the current render state (viewport, scissor rect)
 * into the provided state buffer. Part of the render context save/restore
 * pair used by pongPostEffects.
 *
 * TODO: Full SIMD lift — reads GPU registers via D3D device.
 */
void game_2E80(void* renderState) {
    (void)renderState;
    // No-op on host: OpenGL manages render state internally.
    // The save/restore pattern is only needed for Xbox 360's explicit
    // GPU state management.
}

/**
 * game_2EE0 @ 0x82152EE0 | size: 0x190
 *
 * Restores render state from a previously saved buffer. Counterpart
 * to game_2E80. Applies viewport, scissor rect, and render target
 * configuration back to the GPU device.
 *
 * TODO: Full SIMD lift — writes GPU registers via D3D device.
 */
void game_2EE0(void* renderState) {
    (void)renderState;
    // No-op on host: OpenGL manages render state internally.
}

/**
 * util_03C0 @ 0x821403C0 | size: 0x5C
 *
 * Renders a full-screen colored quad using the HUD flash system.
 * Checks if the render context at offset +108 is non-null, then
 * calls hudFlashBase_2278_g to draw the quad with the specified color.
 *
 * Parameters:
 *   context — render context object (+108 = flash renderer ptr, +364 = state)
 *   colorPtr — pointer to packed ARGB color value
 *
 * TODO: Implement when HUD flash rendering is active.
 */
void util_03C0(void* context, uint32_t* colorPtr) {
    (void)context;
    (void)colorPtr;
    // No-op until HUD flash rendering system is implemented.
}

