/**
 * clip_player.hpp - playback of single clips, and the global playback speed
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Pointers are native; offsets are those of the original 32-bit layout. The
 * original class names are not known.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"

#include <cstdint>

/** Loops one clip. Times are fractions of the clip's length. */
struct ClipPlayer {
    uint32_t  m_unk00;       // +0x00
    float     m_rate;        // +0x04
    float     m_fadeIn;      // +0x08
    float     m_fadeOut;     // +0x0C
    uint32_t  m_unk10;       // +0x10
    float     m_phase;       // +0x14
    uint32_t  m_unk18;       // +0x18
    AnimClip* m_clip;        // +0x1C

    /** Weight of the clip at the current phase, ramping at both ends. @ 0x820C1910 */
    float GetWeight() const;

    /** Samples the clip, then advances; returns the new phase. @ 0x820C2858 */
    float SampleAndAdvance(AnimFrame* frame);

    /** Advances by one 60 Hz step, starting again at the end. @ 0x820C28B0 */
    void Advance();
};

/** Up to three clips and their weights. */
struct ClipStack {
    uint8_t   m_pad00[0x10];  // +0x00
    AnimClip* m_clips[3];     // +0x10
    float     m_weights[3];   // +0x1C
    uint8_t   m_pad28[8];     // +0x28
    float     m_unk30[4][4];  // +0x30

    void Clear();                      // @ 0x820DB9F0
    int CountClips() const;            // @ 0x820DBA60

    /** Weight of one clip relative to all clips up to and including it. @ 0x820DBB48 */
    float GetRelativeWeight(int index) const;
};

/** Reference-counted object behind g_locomotionAnimInstance. */
struct AnimInstanceRef {
    void**   m_vtable;    // +0x00
    uint32_t m_unk04;     // +0x04
    int32_t  m_refCount;  // +0x08
};

/** Makes an object current, releasing the previous one, which is returned. @ 0x820C34E8 */
AnimInstanceRef* SetCurrentAnimInstance(AnimInstanceRef* instance);

/** Drops one reference and deletes the object at zero; returns what is left. @ 0x820C36A8 */
int ReleaseAnimInstance(AnimInstanceRef* instance);

/** Speed at which clips play, from the game data block. @ 0x821CCBD0 */
float util_CBD0(const void* gameData);
