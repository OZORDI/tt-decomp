/**
 * pcr_face_anim_blender.hpp - animations of the face, on top of the body's
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "anim/clip_player.hpp"

#include <cstdint>

namespace rage {
struct ResourceMap;
}

/** Hash map of face clips by the name of a body clip, see atHashMap_Find. */
struct FaceClipMap {
    struct Node {
        const char* m_key;    // +0x00
        ClipPlayer* m_clip;   // +0x04
        Node*       m_next;   // +0x08
    };

    Node**   m_buckets;      // +0x00
    uint16_t m_bucketCount;  // +0x04
    uint16_t m_entryCount;   // +0x06
};

/** Face clips to choose from. */
struct FaceClipList {
    ClipPlayer** m_clips;     // +0x00
    uint16_t     m_count;     // +0x04
    uint16_t     m_capacity;  // +0x06
};

/** Up to 32 blocks. What they hold is not known; both words are pointers. */
struct FaceUnkTable {
    struct Entry {
        void* m_data;   // +0x00
        void* m_unk04;  // +0x04
    };
    Entry*  m_entries[32];  // +0x00
    int32_t m_count;        // +0x80
};

/** Plays face animations (vtable @ 0x820276D0). */
struct pcrFaceAnimBlender {
    /** Index into m_lists. The first 14 belong to swings. */
    enum ListIndex {
        FACE_LIST_NORMAL          = 0,
        FACE_LIST_JUST_IN_TIME    = 1,
        FACE_LIST_OVER_TABLE      = 2,
        FACE_LIST_FLAG0           = 3,
        FACE_LIST_LUNGE           = 4,
        FACE_LIST_LUNGE_FAR       = 5,
        FACE_LIST_SLAM            = 6,
        FACE_LIST_LOW             = 7,
        FACE_LIST_FLAG1           = 9,
        FACE_LIST_SIDE_OF_TABLE   = 10,
        FACE_LIST_ABORT           = 11,
        FACE_LIST_MISS            = 12,
        FACE_LIST_OTHER           = 13,
        FACE_LIST_BLINK           = 14,
        FACE_LIST_IDLE            = 15,
        FACE_LIST_IDLE_ALTERNATE  = 16,  // while the shell's byte +0x240 is set
        FACE_LIST_COUNT           = 17,
    };

    /** Bits of the first argument of StartSwing. */
    enum SwingFlags {
        kFlag0 = 1 << 0,
        kFlag1 = 1 << 1,
        kAbort = 1 << 2,
        kMiss  = 1 << 3,
    };

    void**        m_vtable;            // +0x00
    uint8_t       m_isEnabled;         // +0x04
    uint8_t       m_pad05[3];          // +0x05
    int32_t       m_playerIndex;       // +0x08
    float         m_unk0C;             // +0x0C  zeroed by Reset
    float         m_unk10;             // +0x10  zeroed by Reset
    float         m_blinkTimer;        // +0x14  seconds until the next blink
    float         m_eventTime;         // +0x18  match clock when m_active starts, 0 if it has
    int32_t       m_listIndex;         // +0x1C  of m_active
    int32_t       m_clipOffset;        // +0x20  added to the random index
    int32_t       m_clipIndex;         // +0x24
    float         m_anticipationTime;  // +0x28  copied from pcrPlayback
    float         m_contactTime;       // +0x2C  match clock
    float         m_endTime;           // +0x30  match clock
    AnimFrame*    m_frame;             // +0x34  the finished face
    AnimFrame*    m_clipFrame;         // +0x38
    AnimFrame*    m_idleFrame;         // +0x3C
    void*         m_unk40;             // +0x40
    ClipPlayer*   m_active;            // +0x44  clip of a swing or after a point
    ClipPlayer*   m_base;              // +0x48  always played
    ClipPlayer*   m_idle;              // +0x4C
    ClipPlayer*   m_blink;             // +0x50
    AnimBoneWeightFilter* m_faceFilter;   // +0x54
    AnimBoneWeightFilter* m_blinkFilter;  // +0x58
    FaceClipList* m_lists[FACE_LIST_COUNT];  // +0x5C
    FaceClipMap   m_serveClips;        // +0xA0  by the name of the body clip, as are the next two
    FaceClipMap   m_emoteClips;        // +0xA8
    FaceClipMap   m_postPointClips;    // +0xB0
    void*         m_unkB8;             // +0xB8
    FaceUnkTable* m_unkBC;             // +0xBC
    FaceUnkTable* m_unkC0;             // +0xC0
    FaceUnkTable* m_unkC4;             // +0xC4

    pcrFaceAnimBlender() = default;
    explicit pcrFaceAnimBlender(const rage::ResourceMap& map);  // @ 0x820C0CA0
    /** Deleting destructor; slot 0. @ 0x820C0C50 */
    pcrFaceAnimBlender* Destroy(int flags);
    void Destruct();                                // @ 0x820C1188

    /** Back to the idle face. Only used in 0x820CBBC8, where it is written out. */
    void Reset();

    /** Plays everything and blends the face into the body's frame. @ 0x820C1E68 */
    void Update(AnimFrame* bodyFrame);
    /** The face for the clip of a serve. @ 0x820C2770 */
    void StartServe(const char* bodyClipName);
    /** The face for the clip of an emote. @ 0x820C2678 */
    void StartEmote(const char* bodyClipName, float startTime);
    /** Chooses the face for a swing, whose times come from pcrPlayback. @ 0x820C2358 */
    void StartSwing(uint8_t swingFlags, uint32_t hitZone);

private:
    /** Stops the clip that plays now and takes the one of a body clip. No function of its own. */
    bool Choose(FaceClipMap* clips, const char* bodyClipName);
    /** Weight of a clip at its current phase, ramping at both ends. @ 0x820C1910 */
    float GetWeight(const ClipPlayer* clip) const;
    void UpdateBlink();                             // @ 0x820C1978
    void UpdateActive();                            // @ 0x820C1B90
    void UpdateIdle();                              // @ 0x820C1CE8
    void ScheduleActive();                          // @ 0x820C1FF0
    void ChooseIdle();                              // @ 0x820C2130
    bool ChooseFrom(int32_t listIndex);             // @ 0x820C2290
    void AnnounceActive();                          // no function of its own
};
