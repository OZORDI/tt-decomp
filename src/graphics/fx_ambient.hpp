/**
 * fx_ambient.hpp — the bystanders of a level: the judge, people that walk by, birds, ...
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "fx_amb_anim_set.hpp"
#include "game/pong_draw_bucket.hpp"
#include "platform/layout.h"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

class pongDrawable;

/** What fxAmbient does, apart from drawing. [vtable @ 0x820276C4, rage::datBase in the original] */
class fxAmbientBase : public rage::datBase {
public:
    ~fxAmbientBase() override {}                                                        // [0]
    /** Reads the animations. */
    virtual void Load(rage::fiBaseTokenizer& tokenizer) = 0;                           // [1]
    virtual void ConnectToSkeleton() = 0;                                               // [2]
    virtual void Reset() = 0;                                                           // [3]
    /** False if it is hidden, or if it does not have the animation. */
    virtual bool Play(const char* pName, bool isImmediate) = 0;                         // [4]
    virtual void Update() = 0;                                                          // [5]
    /** The pose for a replay. */
    virtual void ShowPose(const crAnimation* pClip, float time) = 0;                       // [6]
    virtual void AddToBuckets() = 0;                                                    // [7]
};

/** fxAmbient [vtables @ 0x8206B094, 0x8206B0BC (+0x04)], 192 bytes. All objects are in resource files. */
class fxAmbient : public fxAmbientBase, public pongRenderable {
public:
    explicit fxAmbient(const rage::ResourceMap& map);                                   //     @ 0x823875C0
    fxAmbient(const fxAmbient&) = delete;
    fxAmbient& operator=(const fxAmbient&) = delete;
    /** Also deletes the rest of the list. */
    ~fxAmbient() override;                                                              // [0] @ 0x823874E0, body @ 0x823877C0

    void Load(rage::fiBaseTokenizer& tokenizer) override;                              // [1] @ 0x82387968
    void ConnectToSkeleton() override;                                                  // [2] @ 0x823879A8, for the whole list
    void Reset() override;                                                              // [3] @ 0x823879E0, for the whole list
    bool Play(const char* pName, bool isImmediate) override;                            // [4] @ 0x82387AE0
    void Update() override;                                                             // [5] @ 0x82387B08
    void ShowPose(const crAnimation* pClip, float time) override;                          // [6] @ 0x82387B30
    void AddToBuckets() override;                                                       // [7] @ 0x82387C08, for the whole list

    void Render(int bucket) override;                                                     // [0] @ 0x82387EC0
    /** Keeps the pose for the frame that is being filled. */
    void SaveDrawData() override;                                                            // [1] @ 0x82387E40

    char*                  m_pName;               // +0x14  owned
    pongDrawable*          m_pDrawable;           // +0x18  owned
    AnimSkeleton*          m_pSkeleton;           // +0x1C  owned; may be null
    rage::cmMatrix34       m_matrix;              // +0x20
    rage::cmMatrix34*      m_pFrameMatrices[2];   // +0x60  of the bones, for the frame that is filled and the one that is drawn
    fxAmbAnimSet::ClipMap  m_clips;               // +0x68  owns the clips
    bool                   m_isShown;             // +0x70
    fxAmbAnimSet           m_animations;          // +0x74
    fxAmbient*             m_pNext;               // +0xB8  owned
};
TT_ASSERT_SIZE(fxAmbient, 0xC0);
