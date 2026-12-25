/**
 * registered_playback.hpp - plays a set of similar clips as one
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"
#include "rage/animation/motion_clip.hpp"
#include "rage/animation/registered_root.hpp"
#include "rage/animation/registration_curve.hpp"

#include <memory>
#include <vector>

namespace rage {

/**
 * Blends the clips of a registration curve. The position in the motion is u,
 * from 0 to 1; the curve gives the frame of every clip that belongs to it.
 * Vtable @ 0x8204EC44.
 */
class mfRegisteredPlayback {
public:
    mfRegisteredPlayback(mfRegistrationCurveData* curve, std::vector<mfMotionClipRAGE*>* clips);  // @ 0x8222B1E8
    /** For an object that was loaded as a resource. @ 0x8222AF98 */
    explicit mfRegisteredPlayback(const ResourceMap& map);
    mfRegisteredPlayback(const mfRegisteredPlayback&) = delete;
    virtual ~mfRegisteredPlayback();                                     // [0] @ 0x8222AF48 (body 0x8222B5C0)

    /** Back to the start, at the origin. @ 0x8222B738 */
    void Reset();

    /** Goes on by a time. The step ends in the pose of the time before it. @ 0x8222B7E8 */
    void Update(float timeStep, const std::vector<float>& weights);

    /** Puts the mover to a place, with the pose at u. @ 0x8222C188 */
    void SetPosition(const float* mover, const std::vector<float>& weights, float u);

    /** The pose at m_u. @ 0x8222C128 */
    void Evaluate(const std::vector<float>& weights);

    /** The time from here to the end of the motion. @ 0x8222C818 */
    float GetTimeLeft(const std::vector<float>& weights) const;

    uint8_t                                   m_pad04[0x0C];         // +0x004
    mfRegistrationCurveData*                  m_curve;               // +0x010
    AnimFrame                                 m_ownFrame;            // +0x014
    AnimFrame*                                m_frame;               // +0x024  the blended pose; m_ownFrame
    std::vector<mfMotionClipRAGE*>*           m_clips;               // +0x028
    std::vector<mfNativeAnimationController*> m_controllers;         // +0x02C  one per clip
    float                                     m_u = 0.0f;            // +0x038  of the current pose
    bool                                      m_hasLooped = false;   // +0x03C  since the last update
    bool                                      m_isLooping = true;    // +0x03D
    bool                                      m_isFinished = false;  // +0x03E  Advance came to the end
    std::vector<float>                        m_lastWeights;         // +0x040
    mfMatrix                                  m_mover;               // +0x050
    mfMatrix                                  m_root;                // +0x090
    mfRegisteredRoot*                         m_registeredRoot;      // +0x0D0
    bool                                      m_keepsRootOnLoop = false;  // +0x0D4  never set in the code read so far
    bool                                      m_startsAtMover = true;     // +0x0D5  where the next round begins; else at the origin
    mfMatrix                                  m_masterRoot;          // +0x0E0  root of the master clip
    std::vector<mfMatrix>                     m_clipMatrices;        // +0x120  one per clip: the displacements of its rounds so far
    float                                     m_nextU = 0.0f;        // +0x12C  position for the next update
    float                                     m_leftTime;            // +0x130  the part of the last step after the end; not set by the constructor
    mfName                                    m_label;               // +0x134  for debug output

private:
    /** The rest of Evaluate, once the frames of the clips are known. */
    void EvaluateFrames(const std::vector<float>& weights, const std::vector<float>& frames);
    void SampleClips(const std::vector<float>& weights, const std::vector<float>& frames);  // @ 0x8222BEC8
    void BlendPoses(const std::vector<float>& weights);                                     // @ 0x8222C3F0
    /** Sets the event dofs of the frame: 1 while an event is on. @ 0x8222BF90 */
    void UpdateEvents();
    /** Begins the next round. @ 0x8222C8A0 */
    void Restart(const std::vector<float>& weights);
    /** Looks after a time step whether the end was passed. @ 0x8222C9E8 */
    void CheckEnd(float timeStep, const std::vector<float>& weights);
    /** Goes on by a part of the motion. @ 0x8222CAB8 */
    void Advance(float step, const std::vector<float>& weights);
    /** The part of such a step after the end. @ 0x8222CB70 */
    void AdvanceRest(const std::vector<float>& weights, float step);
    void DebugPrint(const std::vector<float>& weights, const std::vector<float>& frames) const;  // @ 0x8222B8F8
};

}  // namespace rage
