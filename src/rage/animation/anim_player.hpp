/**
 * anim_player.hpp - playback state of one animation clip
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/animation/anim_frame.hpp"
#include "platform/host_address.h"

#include <cstddef>
#include <cstdint>

/**
 * A callback stored by value. m_invoke is given the callback itself and calls
 * m_target. The second word is never written by the code read so far.
 */
struct AnimPlayerCallback {
    uint32_t m_target;  // +0x00
    uint32_t m_unk04;   // +0x04
    uint32_t m_unk08;   // +0x08
    uint32_t m_invoke;  // +0x0C
};

/**
 * rage::crAnimPlayer (vtable @ 0x8204FD00), 0x170 bytes.
 *
 * Moves a phase (0 to 1) through a clip once per update. The phase before the
 * update is kept so that callers can find the events and the root motion in
 * between.
 *
 * Unlike the structs in anim_frame.hpp this one has the original byte layout,
 * because the player code reads it by offset. Pointers are 32-bit addresses.
 * The destructor in slot 0 @ 0x8224E0F8 (also for arrays) only frees the memory.
 */
struct alignas(16) AnimPlayer {
    enum Mode : uint16_t {
        kModeNone  = 0,
        kModeClip  = 1,
        kModeUnk2  = 2,    // m_clip is a pointer; to what is not known
        kModeGroup = 3,  // m_clip points at an AnimPlayerGroup
    };

    enum Flags : uint16_t {
        kPlaying       = 1 << 0,
        kPaused        = 1 << 1,
        kReachedEnd    = 1 << 2,   // the phase left [0, 1) in the last update
        kLoop          = 1 << 5,
        kHoldAtEnd     = 1 << 6,
        kPingPong      = 1 << 7,   // turn round at each end
        kLocked        = 1 << 8,   // refuses a new clip
        kRateRamp      = 1 << 10,  // m_rateScale is moving to m_targetRateScale
        kUnk0800       = 1 << 11,  // m_onStop holds a callback
        kNextClipLoops = 1 << 12,
        kUnk2000       = 1 << 13,  // keep +0x7C and +0x80 when the next clip starts
    };

    AnimPlayer() = default;
    /** For an object that was loaded as a resource. @ 0x8224D0B0 */
    explicit AnimPlayer(const rage::ResourceMap& map);

    uint32_t           m_vtable;           // +0x00
    uint8_t            m_pad04[0x0C];      // +0x04
    uint32_t           m_onStop[4];        // +0x10  a netCallback, run by Stop
    AnimPlayerCallback m_onStopped;        // +0x20
    AnimPlayerCallback m_onNextClip;       // +0x30
    uint32_t           m_nextClip;         // +0x40  AnimClip that follows this one
    uint32_t           m_clip;             // +0x44  AnimClip
    uint16_t           m_mode;             // +0x48
    uint16_t           m_flags;            // +0x4A
    uint32_t           m_unk4C;            // +0x4C  a pointer
    float              m_phase;            // +0x50
    float              m_previousPhase;    // +0x54
    uint8_t            m_pad58[0x1C];      // +0x58
    uint32_t           m_unk74;            // +0x74  a pointer
    float              m_rate;             // +0x78  negative plays backwards
    float              m_unk7C;            // +0x7C
    float              m_unk80;            // +0x80
    float              m_unk84;            // +0x84
    float              m_rateScale;        // +0x88
    uint16_t           m_unk8C;            // +0x8C
    uint16_t           m_unk8E;            // +0x8E
    uint16_t           m_unk90;            // +0x90
    uint16_t           m_unk92;            // +0x92
    uint32_t           m_unk94;            // +0x94  a pointer
    float              m_targetRateScale;  // +0x98
    float              m_rampSpeed;        // +0x9C  change of m_rateScale per second
    uint8_t            m_unkA0;            // +0xA0  cleared by every update
    uint8_t            m_padA1[0xCF];      // +0xA1

    /** Largest change of m_rateScale in one update (slot 1). @ 0x8224D048 */
    float GetRateRampStep() const;

    /** Phase change of one update at the current rate (slot 2). @ 0x8224D060 */
    float GetPhaseStep() const;

    /** Advances the phase by one update. @ 0x8224C930 */
    void Update();

    /** Ends the clip and runs the stop callbacks. @ 0x8224CEA8 */
    void Stop();

    /** Writes the clip's pose at the current phase to a frame. @ 0x8224CFE0 */
    bool Sample(const AnimFrame* frame) const;

    const AnimClip* GetClip() const {
        return static_cast<const AnimClip*>(HostPointer(m_clip));
    }
    bool HasClip() const { return m_mode == kModeClip && m_clip != 0; }
    bool IsPlaying() const { return (m_flags & kPlaying) != 0; }
};

/** Several players that are advanced together. */
struct AnimPlayerGroup {
    uint8_t  m_pad00[0x24];  // +0x00
    int32_t  m_playerCount;  // +0x24
    uint32_t m_players;      // +0x28  AnimPlayer array
    uint8_t  m_unk2C;        // +0x2C
    uint8_t  m_isUpdating;   // +0x2D  stops a group from updating itself again
};

static_assert(sizeof(AnimPlayer) == 0x170, "AnimPlayer must keep the original size");
static_assert(offsetof(AnimPlayer, m_clip) == 0x44, "AnimPlayer layout");
static_assert(offsetof(AnimPlayer, m_phase) == 0x50, "AnimPlayer layout");
static_assert(offsetof(AnimPlayer, m_unkA0) == 0xA0, "AnimPlayer layout");
static_assert(offsetof(AnimPlayerGroup, m_isUpdating) == 0x2D, "AnimPlayerGroup layout");

/** Puts a player into its initial, stopped state; the vtable is not set. @ 0x8224C810 */
void crAnimBlenderState_Init(void* player);

/** Starts a clip from its beginning. Returns false when the player is locked. @ 0x8224CDF0 */
bool AnimPlayer_PlayClip(void* player, const void* clip, uint32_t loop);

// ── Root motion ─────────────────────────────────────────────────────────────

/**
 * How far the clip's mover (dofs 5 and 6) travels in the `step` seconds before
 * `time`, as rotation and translation. Returns false, leaving motion alone,
 * when the clip has no mover. @ 0x82248C58
 */
bool AnimClip_GetMoverMotion(const AnimClip* clip, float time, float step, QuatPose* motion);

/**
 * Samples a clip into a frame. For a clip with a mover the frame's mover dofs
 * receive the motion of the last `step` seconds, not the position. @ 0x82248AF8
 */
bool AnimClip_SampleWithMotion(const AnimClip* clip, float time, float step, const AnimFrame* frame);

/**
 * Replaces a mover position, held in a rotation and a translation dof, by the
 * motion since `step` seconds earlier. Always returns true. @ 0x82248DB0
 */
bool AnimClip_MakeMoverRelative(const AnimClip* clip, float time, float step, AnimDof* rotationDof,
                                AnimDof* translationDof);
