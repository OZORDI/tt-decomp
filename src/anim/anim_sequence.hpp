/**
 * anim_sequence.hpp - a short queue of clips played one after another
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Pointers are native; offsets are those of the original 32-bit layout. The
 * original class name is not known.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"

#include <cstdint>

struct AnimSequenceEntry {
    AnimClip*  m_clip;             // +0x00
    AnimFrame* m_frame;            // +0x04  scratch pose for the clip
    uint8_t    m_pad08[0x14];      // +0x08
    uint8_t    m_randomise;        // +0x1C  pick the speed and m_randomValue at random
    float      m_speed;            // +0x20  largest speed when random
    uint8_t    m_pad24[0x0C];      // +0x24
    float      m_eulers[4];        // +0x30
    uint8_t    m_lookAtFlagA;      // +0x40  both flags set: face m_lookAt instead of using m_eulers
    uint8_t    m_lookAtFlagB;      // +0x41
    uint8_t    m_pad42[0x0E];      // +0x42
    float      m_position[4];      // +0x50
    union {
        float     m_lookAt[4];     // +0x60
        struct {
            float m_randomMin;     // +0x60
            float m_randomMax;     // +0x64
        };
    };
};

struct AnimSequence {
    enum State : int32_t {
        kForward = 0,
        kPaused  = 1,
        kStopped = 2,  // also entered for a negative speed
    };

    uint8_t            m_holdA;         // +0x00  either flag keeps an empty sequence from starting
    uint8_t            m_holdB;         // +0x01
    int32_t            m_state;         // +0x04
    float              m_time;          // +0x08  seconds into the current clip
    float              m_speed;         // +0x0C
    float              m_randomValue;   // +0x10
    uint32_t           m_unk14;         // +0x14
    int32_t            m_restartCount;  // +0x18
    int32_t            m_restartLimit;  // +0x1C  0 means no limit
    AnimSequenceEntry* m_next;          // +0x20
    AnimSequenceEntry* m_current;       // +0x24
    AnimSequenceEntry* m_queue[4];      // +0x28
    uint32_t           m_unk38;         // +0x38
    int32_t            m_queueIndex;    // +0x3C
    int32_t            m_queueCount;    // +0x40

    /** Starts the current entry and writes where the model stands. @ 0x82380268 */
    void StartEntry(float* matrix);

    /** Moves on to the next queued entry; a stopped sequence becomes paused. @ 0x823804C0 */
    void Advance(float* matrix);

    /** Poses a skeleton at the current time. @ 0x82380540 */
    void ApplyToSkeleton(AnimSkeleton* skeleton) const;
};

/** Holder of a skeleton at +0x24. */
struct AnimSkeletonOwner {
    uint8_t       m_pad00[0x24];  // +0x00
    AnimSkeleton* m_skeleton;     // +0x24
};

/** Poses the owner's skeleton from a frame. @ 0x82386380 */
void LocomotionStateAnim_6380_g(AnimSkeletonOwner* owner, const AnimFrame* frame);
