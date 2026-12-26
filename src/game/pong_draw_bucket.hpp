/**
 * pong_draw_bucket.hpp — Lists of what is drawn, in the order of drawing
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * While the game is updated, everything visible adds itself to one or more buckets. The render
 * thread draws the buckets one after the other. Each bucket has two lists, one for the frame that
 * is being filled (g_phFrameIndex) and one for the frame that is being drawn (g_phFrameCounter).
 *
 * The buckets are those of the shaders: a model draws only its parts whose shader is in the bucket.
 */
#pragma once

#include <cstdint>

#include "graphics/draw_frames.h"
#include "graphics/grc_state.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"

class grmShaderSorter;
namespace rage {
class fiBaseTokenizer;
struct ResourceMap;
}

/** Anything that can be in a bucket. [vtables @ 0x82030F18, 0x82032404] */
class pongRenderable {
public:
    pongRenderable() = default;
    /** For an object in a resource file. */
    explicit pongRenderable(const rage::ResourceMap&)
        : m_sortKey(m_sortKey), m_lod(m_lod), m_lightGroup(m_lightGroup) {}

    virtual void Render(int bucket) = 0;    // [0]
    /** Called when the object is added to buckets. */
    virtual void SaveDrawData() {}             // [1]

    float   m_sortKey = 0.0f;    // +0x04  distance from the camera
    uint32_t m_lod = 0;          // +0x08
    int32_t m_lightGroup = -1;   // +0x0C  the lights of the level it is drawn with; negative = the default lights
};

/** One bucket. 472 bytes. */
struct pongDrawBucket {
    static constexpr int kMaxEntries = 200;

    /** The names are those that the file of the buckets uses, see s_sortNames. */
    enum Sort {
        kNone = 0,
        kBackToFront = 1,
        kFrontToBack = 2,
        kDrawOrder = 3,     // smallest sort key first, like kFrontToBack
        kState = 4,       // objects without a light group are drawn at the end, shader by shader
    };

    explicit pongDrawBucket(int size);    // @ 0x82224F40
    ~pongDrawBucket();                    // @ 0x82225070

    /** Makes the table of callbacks. Must be called once. @ 0x822260B8 */
    static void InitStatics();
    /** Reads the sort type and the callbacks, all optional. @ 0x82225150 */
    void Load(rage::fiBaseTokenizer* pTokenizer);
    /** Sorts the entries of the frame that is being filled. @ 0x82225340 */
    void Sort();
    /** Draws the entries of the frame that is being drawn. @ 0x82225D90 */
    void Draw(int bucket);

    char     m_name[32];                       // +0x000
    int32_t  m_sort;                           // +0x020  Sort
    atArray<pongRenderable*> m_entries[2];     // +0x024  room for all, m_entryCounts are used
    int32_t  m_entryCounts[2];                 // +0x034
    int32_t  m_preDrawCallback;                // +0x03C  0 = none
    int32_t  m_postDrawCallback;               // +0x040
    uint8_t  m_order[2][kMaxEntries];          // +0x044  indices of the entries in the order of drawing
    bool     m_bEnabled;                       // +0x1D4
};

/** All buckets, as "$/tune/settings/bucket.cfg" lists them. [vtable @ 0x8204E280] */
struct pongDrawBucketManager : rage::datBase {
    static constexpr int kMaxBuckets = 32;

    pongDrawBucketManager();                // @ 0x82226F78
    ~pongDrawBucketManager() override;      // [0] @ 0x82227300

    void Load();                            // @ 0x82227430
    /** Forgets the entries of the frame that is being filled, or of both frames. @ 0x82227868 */
    void Clear(bool bothFrames);
    /** Adds an object to every bucket whose bit is set. @ 0x822278D8 */
    void AddEntry(pongRenderable* renderable, uint32_t bucketMask);
    void Draw();                            // @ 0x822279C0

    grcLightGroup*           m_pLights;                // +0x04  for everything without a light group
    atArray<pongDrawBucket*> m_buckets;                // +0x08
    char                     m_configBasename[32];     // +0x10  "bucket"
    char                     m_configExt[32];          // +0x30  "cfg"
    bool                     m_bEnabled;               // +0x50
    grmShaderSorter*         m_pSorter;                // +0x54  of the buckets that are sorted by state
    uint32_t                 m_uiBucketMask;           // +0x58  the bit of the bucket "UI"
    uint32_t                 m_effectsBucketMask;      // +0x5C  the bit of the bucket "Effects"
    uint32_t                 m_postEffects[2];         // +0x60  for each frame, see PostEffect
    bool                     m_isHudImmediate;         // +0x68  the HUD draws at once instead of using a bucket

    /** Bits of m_postEffects. */
    enum PostEffect : uint32_t {
        kPostEffect1 = 1,
        kPostEffect2 = 2,
        kPostEffect4 = 4,
    };
};

/** Sets the default states of the device for a bucket. @ 0x82225590 */
void pongDrawBucket_SetDefaultStates(int bucket);
/** Sets the default states of all samplers. @ 0x82225450 */
void pongDrawBucket_SetDefaultSamplerStates();
/** Sets a camera that sees nothing, and all states. The callback "GfxDirtyCB". @ 0x82226368 */
void pongDrawBucket_ResetDevice();

/** The callbacks "BeginPostFxCB" and "EndPostFxCB": everything between is drawn on top of the finished picture.
 *  @ 0x82226428, 0x82226880 */
void pongPostEffects_BeginCallback();
void pongPostEffects_EndCallback();
/** The callbacks "MotionBlurBeginCB" and "MotionBlurEndCB". @ 0x82226EC0, 0x82226EF0 */
void pongMotionBlur_BeginCallback();
void pongMotionBlur_EndCallback();

extern pongDrawBucketManager* g_pDrawBucketManager;  // @ 0x826064F4  the pongDrawBucketManager
