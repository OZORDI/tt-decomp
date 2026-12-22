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
#include <strings.h>

#define _stricmp strcasecmp

// ─────────────────────────────────────────────────────────────────────────────
// Globals
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x82606358. Holds the "DefaultBucket:" index from the config file. The
// name is from an earlier reading that took it for the bucket count.
extern uint32_t g_numDrawBuckets;

// Index of the renderable list being filled this frame. @ 0x826065DC
extern "C" uint32_t g_phFrameIndex;

extern void* g_pDrawBucketManager;               // @ 0x826064F4

// Bucket pointers by index, filled by Load. @ 0x825EB1D8
static pongDrawBucket* s_drawBuckets[32] = {};

extern void rage_debugLog(const void* fmt, ...); // @ 0x8240E6D0, no-op in the shipped game

// Config file reader. The original builds a rage::fiAsciiTokenizer on the
// stack and calls it directly; these two stand for its "expect this label,
// then read a value" sequences until the tokenizer is usable from here.
extern "C" int  xml_ReadInt(const char* key);
extern "C" void xml_ReadString(const char* key, char* buf, int maxLen);

static const int kMaxDrawBuckets = 32;
static const int kMaxBucketSize = 200;

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucket::pongDrawBucket  @ 0x82224F40 | size: 0x12C
// ─────────────────────────────────────────────────────────────────────────────
pongDrawBucket::pongDrawBucket(int size)
    : m_unk20(0), m_unk3C(0), m_unk40(0), m_unk1D4(1)
{
    for (int i = 0; i < 2; ++i) {
        m_entryCounts[i] = 0;

        List& list = m_lists[i];
        list.m_pEntries = size != 0 ? new void*[size] : nullptr;
        list.m_capacity = static_cast<uint16_t>(size);
        list.m_size = static_cast<uint16_t>(size);
        for (int slot = 0; slot < size; ++slot) {
            list.m_pEntries[slot] = nullptr;
        }

        memset(m_unk44[i], 0, sizeof(m_unk44[i]));
    }

    m_name[0] = '\0';
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucket::~pongDrawBucket  @ 0x82225070 | size: 0xE0
//
// The original also clears every slot, counter and the name before freeing,
// and skips blocks that the address registry (0x820F90D0) knows about.
// ─────────────────────────────────────────────────────────────────────────────
pongDrawBucket::~pongDrawBucket()
{
    for (int i = 1; i >= 0; --i) {
        if (m_lists[i].m_capacity != 0) {
            delete[] m_lists[i].m_pEntries;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucketManager::~pongDrawBucketManager
//   [0] @ 0x822272B0 (deleting wrapper), body @ 0x82227300 | size: 0x130
// ─────────────────────────────────────────────────────────────────────────────
pongDrawBucketManager::~pongDrawBucketManager()
{
    for (int i = 0; i < m_numBuckets; ++i) {
        delete m_pBuckets[i];
    }
    delete[] m_pBuckets;

    m_pBuckets = nullptr;
    m_numBuckets = 0;
    m_bucketCapacity = 0;
    m_configExt[0] = '\0';
    m_configBasename[0] = '\0';
    m_effectsBucketMask = 0;
    m_uiBucketMask = 0;
    g_pDrawBucketManager = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucketManager::Load  @ 0x82227430 | size: 0x438
//
// Reads "$/tune/settings/bucket.cfg":
//   BucketCount: <1..32>
//   DefaultBucket: <0..32>
//   DrawBucket: <name> { BucketSize: <1..200> ... }   once per bucket
// Values out of range are only logged; the original carries on with them.
// ─────────────────────────────────────────────────────────────────────────────
void pongDrawBucketManager::Load()
{
    strncpy(m_configBasename, "bucket", sizeof(m_configBasename));
    strncpy(m_configExt, "cfg", sizeof(m_configExt));

    pongDrawBucket::InitStatics();
    rage_debugLog("loading draw bucket config file...");

    const int bucketCount = xml_ReadInt("BucketCount:");
    if (bucketCount < 1) {
        rage_debugLog("pongDrawBucketManager::Load() - cannot have %d draw buckets!", bucketCount);
    } else if (bucketCount > kMaxDrawBuckets) {
        rage_debugLog("pongDrawBucketManager::Load() - cannot have more than %d draw buckets!",
                      kMaxDrawBuckets);
    }

    // The limit is the fixed maximum, not bucketCount, and 32 itself passes.
    const uint32_t defaultBucket = static_cast<uint32_t>(xml_ReadInt("DefaultBucket:"));
    if (defaultBucket <= static_cast<uint32_t>(kMaxDrawBuckets)) {
        g_numDrawBuckets = defaultBucket;
    } else {
        rage_debugLog("pongDrawBucketManager::Load() - invalid default bucket: %d", defaultBucket);
    }

    if (m_bucketCapacity == 0) {
        m_bucketCapacity = static_cast<uint16_t>(bucketCount);
        m_pBuckets = bucketCount != 0 ? new pongDrawBucket*[bucketCount] : nullptr;
    }
    m_numBuckets = static_cast<uint16_t>(bucketCount);

    for (int i = 0; i < bucketCount; ++i) {
        char name[0x20];
        xml_ReadString("DrawBucket:", name, sizeof(name));

        if (_stricmp(name, "UI") == 0) {
            m_uiBucketMask = 1u << i;
        } else if (_stricmp(name, "Effects") == 0) {
            m_effectsBucketMask = 1u << i;
        }

        const int bucketSize = xml_ReadInt("BucketSize:");
        if (bucketSize < 1) {
            rage_debugLog("pongDrawBucketManager::Load() - cannot have %d entries in draw bucket '%s'!",
                          bucketSize, name);
        } else if (bucketSize > kMaxBucketSize) {
            rage_debugLog("pongDrawBucketManager::Load() - cannot have more than %d entries in bucket '%s'!",
                          kMaxBucketSize, name);
        }

        pongDrawBucket* bucket = new pongDrawBucket(bucketSize);
        m_pBuckets[i] = bucket;
        strncpy(bucket->m_name, name, sizeof(bucket->m_name));
        s_drawBuckets[i] = bucket;
        // TODO: verify — the original passes its open tokenizer, which reads
        // the rest of the bucket's block.
        bucket->Load(nullptr);
    }

    // The original touches 15 and 12 without checking that they exist. The
    // check is needed here because the config readers are still placeholders.
    if (m_numBuckets > 15) {
        m_pBuckets[15]->m_unk1D4 = 0;
        m_pBuckets[12]->m_unk1D4 = 0;
    }
    if (m_numBuckets > 16) {
        m_pBuckets[16]->m_unk1D4 = 0;
    }

    rage_debugLog("draw bucket config load done");
}

// ─────────────────────────────────────────────────────────────────────────────
// pongDrawBucket_AddEntry  @ 0x822278D8 | size: 0xE8
//
// Going over a bucket's size is only logged. The original still stores the
// entry past the end of the list.
// ─────────────────────────────────────────────────────────────────────────────
void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask)
{
    if (!manager->m_bEnabled) {
        return;
    }

    // Slot 1 of every renderable: its last chance to prepare for drawing.
    typedef void (*PrepareDrawFn)(void*);
    (*reinterpret_cast<PrepareDrawFn**>(renderable))[1](renderable);

    const uint32_t list = g_phFrameIndex;
    for (int i = 0; i < manager->m_numBuckets && bucketMask != 0; ++i, bucketMask >>= 1) {
        if ((bucketMask & 1) == 0) {
            continue;
        }

        pongDrawBucket* bucket = manager->m_pBuckets[i];
        const int entryCount = ++bucket->m_entryCounts[list];
        if (entryCount > bucket->m_lists[list].m_size) {
            rage_debugLog("pongDrawBucket::AddEntry() - adding more than %d entries to bucket '%s'",
                          bucket->m_lists[list].m_size, bucket->m_name);
        }
        bucket->m_lists[list].m_pEntries[entryCount - 1] = renderable;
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
extern uint64_t g_randomState;         // @ 0x825CA2C8  value, carry; shared with g_prngState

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
