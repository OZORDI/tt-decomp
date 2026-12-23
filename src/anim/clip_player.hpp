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

/** Loops one clip; also the entry of a face clip list. Times are fractions of the clip's length. */
struct ClipPlayer {
    uint32_t  m_unk00;       // +0x00
    float     m_rate;        // +0x04
    float     m_fadeIn;      // +0x08
    float     m_fadeOut;     // +0x0C
    float     m_eventPhase;  // +0x10  face clips of a swing: the phase at the contact
    float     m_phase;       // +0x14
    char*     m_name;        // +0x18  allocated
    AnimClip* m_clip;        // +0x1C

    /** Samples the clip, then advances; returns the new phase. @ 0x820C2858 */
    float SampleAndAdvance(AnimFrame* frame);

    /** Advances by one 60 Hz step, starting again at the end. @ 0x820C28B0 */
    void Advance();
};

/** target = a moved towards b. Any two of the three may be the same frame. @ 0x820DB860 */
AnimFrame* AnimFrame_SetToBlend(AnimFrame* target, float weight, const AnimFrame* a, const AnimFrame* b);

class gdReplayMgr;
/** Speed at which the replay plays. @ 0x821CCBD0 */
float gdGameData_GetPlaybackSpeed(const gdReplayMgr* replay);

#include "anim/pcr_swing.hpp"  // TODO: goes when pong_player_messages.cpp includes it itself
