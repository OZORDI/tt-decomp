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
#include "game/camera/camera_viewport.hpp"
#include "graphics/screen_overlay.hpp"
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
