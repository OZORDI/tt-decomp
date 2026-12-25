/**
 * anim_player.hpp - playback state of one animation clip
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/animation/anim_frame.hpp"
#include "rage/net_callback.hpp"

#include <cstddef>
#include <cstdint>

namespace rage {

/**
 * Function without arguments that is stored by value and called later. m_invoke
 * is given the functor itself and calls m_function. There is room for an object
 * and a pointer to a member function; the code read so far stores neither.
 */
class Functor0 {
public:
    typedef void (*Function)();

    Functor0() : m_function(nullptr), m_object(nullptr) {}
    explicit Functor0(Function function)
        : m_function(function), m_object(nullptr), m_invoke(&CallFunction) {}

    void operator()() const { m_invoke(*this); }

private:
    static void CallFunction(const Functor0& functor);  // @ 0x821E7BC0

    Function m_function;                    // +0x00
    uint32_t m_functionRest;                // +0x04  room for a pointer to a member function;  not set for a plain function
    void*    m_object;                      // +0x08
    void   (*m_invoke)(const Functor0&);    // +0x0C
};

struct crAnimPlayerGroup;

/**
 * Playback state of one clip (vtable @ 0x8204FD00), 0x170 bytes.
 *
 * Moves a phase (0 to 1) through a clip once per update. The phase before the
 * update is kept so that callers can find the events and the root motion in
 * between.
 */
class alignas(16) crAnimPlayer {
public:
    enum Mode : uint16_t {
        kModeNone  = 0,
        kModeClip  = 1,
        kModeReserved = 2,  // m_clip is a pointer; to what is not known
        kModeGroup = 3,  // m_group is used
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
        kHasStopCallback = 1 << 11,  // m_onStop holds a callback; named by its use
        kNextClipLoops = 1 << 12,
        kKeepsReserved = 1 << 13,  // m_reservedAfterRate and m_reservedInitiallyOne stay when the next clip starts
    };

    /** For an object that was loaded as a resource. @ 0x8224D0B0 */
    explicit crAnimPlayer(const ResourceMap& map);

    virtual ~crAnimPlayer() = default;       // [0] @ 0x8224E0F8

    /** Largest change of m_rateScale in one update. */
    virtual float GetRateRampStep() const;   // [1] @ 0x8224D048
    /** Phase change of one update at the current rate. */
    virtual float GetPhaseStep() const;      // [2] @ 0x8224D060

    /** Back to the initial, stopped state without a clip. @ 0x8224C810 */
    void Init();

    /** Starts a clip from its beginning. Returns false when the player is locked. @ 0x8224CDF0 */
    bool Play(const AnimClip* clip, bool loop);

    /** Advances the phase by one update. @ 0x8224C930 */
    void Update();

    /** Ends the clip and runs the stop callbacks. @ 0x8224CEA8 */
    void Stop();

    /** Writes the clip's pose at the current phase to a frame. @ 0x8224CFE0 */
    bool Sample(const AnimFrame* frame) const;

    /** The clip that is played, nullptr if it is something else. */
    const AnimClip* GetClip() const { return m_mode == kModeClip ? m_clip : nullptr; }
    bool HasClip() const { return GetClip() != nullptr; }
    bool IsPlaying() const { return (m_flags & kPlaying) != 0; }

    alignas(16) netCallback m_onStop;      // +0x10  run by Stop
    Functor0           m_onStopped;        // +0x20
    Functor0           m_onNextClip;       // +0x30
    const AnimClip*    m_nextClip;         // +0x40  follows this one
    union {
        const AnimClip*    m_clip;         // +0x44
        crAnimPlayerGroup* m_group;        // +0x44
    };
    uint16_t           m_mode;             // +0x48
    uint16_t           m_flags;            // +0x4A
    void*              m_reservedAfterFlags;  // +0x4C  set by pcrEmoteBlender::Attach, purpose unknown
    float              m_phase;            // +0x50
    float              m_previousPhase;    // +0x54
    uint8_t            m_reservedAfterPreviousPhase[0x1C];  // +0x58  no use known
    void*              m_reservedBeforeRate;  // +0x74  purpose unknown
    float              m_rate;             // +0x78  negative plays backwards
    float              m_reservedAfterRate;     // +0x7C  0 at the start of a clip, purpose unknown
    float              m_reservedInitiallyOne;  // +0x80  1 at the start of a clip, purpose unknown
    float              m_reservedBeforeRateScale;  // +0x84  0 at the start of a clip, purpose unknown
    float              m_rateScale;        // +0x88
    uint16_t           m_reservedAfterRateScale;  // +0x8C  purpose unknown
    uint16_t           m_reservedIds[3];   // +0x8E  0xFFFF after Init, purpose unknown
    void*              m_reservedBeforeTargetRateScale;  // +0x94  purpose unknown
    float              m_targetRateScale;  // +0x98
    float              m_rampSpeed;        // +0x9C  change of m_rateScale per second
    uint8_t            m_reservedAfterRampSpeed;  // +0xA0  cleared by every update, purpose unknown
    uint8_t            m_reservedAtEnd[0xCF];  // +0xA1  no use known
};

/** Several players that are advanced together. The class has no name in the original. */
struct crAnimPlayerGroup {
    uint8_t       m_reservedAtStart[0x24];  // +0x00  no use known
    int32_t       m_playerCount;  // +0x24
    crAnimPlayer* m_players;      // +0x28
    uint8_t       m_reservedAfterPlayers;  // +0x2C  purpose unknown
    bool          m_isUpdating;   // +0x2D  stops a group from updating itself again
};

static_assert(sizeof(void*) != 4 || sizeof(crAnimPlayer) == 0x170, "crAnimPlayer size");
static_assert(sizeof(void*) != 4 || offsetof(crAnimPlayerGroup, m_isUpdating) == 0x2D, "crAnimPlayerGroup layout");

}  // namespace rage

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
