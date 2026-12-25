/**
 * registered_root.hpp - keeps the roots of several clips together while they are blended
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native.
 */
#pragma once

#include "rage/animation/motion_points.hpp"
#include "rage/animation/registration_curve.hpp"

#include <vector>

namespace rage {
struct crAnimFrame;
}
using rage::crAnimFrame;

namespace rage {

class mfMotionClipRAGE;

/**
 * The clips of a registration curve start at different places and in different
 * directions. The root offsets of the curve move each of them to a common path,
 * and m_alignment moves that path to where the character is. The class has no
 * name in the image; this one is made up.
 */
struct mfRegisteredRoot {
    mfRegisteredRoot(mfRegistrationCurveData* curve, std::vector<mfMotionClipRAGE*>* clips);  // @ 0x82233A40
    /** For an object that was loaded as a resource. In 0x8222D398, which also relocates the pointer. */
    explicit mfRegisteredRoot(const ResourceMap& map)
        : m_offsets(m_offsets), m_frames(RestoreVector(m_frames, map)) {
        Relocate(m_curve, map);
        Relocate(m_clips, map);
    }

    /** Takes new root offsets and forgets the alignment. */
    void Reset(const mfRootOffsets& offsets) {
        m_offsets = offsets;
        m_alignment = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0}};
    }

    /** Sets the alignment that moves the place `from` to the place `to`. @ 0x82233970 */
    void Align(const float* from, const float* to);

    /** The time from u to u + step. @ 0x82233B38 */
    float GetTime(float u, float step, const std::vector<float>& weights) const;

    /** How far u moves in a time. */
    float GetStep(float u, float timeStep, const std::vector<float>& weights) const {
        return timeStep == 0.0f ? 0.0f : m_curve->GetStep(u, timeStep, weights, *m_clips);
    }

    /** The frame of every clip at u, in m_frames. @ 0x82233C60 */
    const std::vector<float>& UpdateFrames(float u);

    /** The blended root at u. @ 0x82233CF0 */
    mfMatrix GetRoot(float u, const std::vector<float>& weights) const;

    /**
     * Goes on to the next offsets and moves the roots of the frames, one per
     * clip, to the common path. @ 0x822335F0
     */
    void Update(const mfRootOffsets& offsets, const std::vector<float>& weights,
                const std::vector<crAnimFrame*>& frames);

    mfRootOffsets                   m_offsets;                       // +0x000
    uint8_t                         m_paddingAfterOffsets[8];        // +0x168
    mfMatrix                        m_alignment;                     // +0x170
    float                           m_realignment;                   // +0x1B0  share of the turn per update
    uint8_t                         m_paddingAfterRealignment[0xC];  // +0x1B4
    std::vector<float>              m_frames;                        // +0x1C0  a frame per clip
    mfRegistrationCurveData*        m_curve;                         // +0x1CC
    std::vector<mfMotionClipRAGE*>* m_clips;                         // +0x1D0
};

/** Blends frames into out, which takes over the first one that has a weight. @ 0x822E0898 */
void BlendFrames(const std::vector<float>& weights, const std::vector<crAnimFrame*>& frames, crAnimFrame* out);

}  // namespace rage
