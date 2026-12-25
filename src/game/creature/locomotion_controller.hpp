/**
 * locomotion_controller.hpp - picks locomotion states and moves a creature
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A controller turns the input of a player into one of the actions below. The
 * action, the side the creature faces and the mode select a LocomotionState,
 * which produces the pose. The creature itself is moved by a velocity that
 * follows the input directly; the difference between where it is and where the
 * animation puts it is worked off over time.
 *
 *   locomotion_controller.cpp    start, update, input and the bounds
 *   locomotion_settings.cpp      tuning values
 *   locomotion_action.cpp        changes from one action to another
 *   locomotion_movement.cpp      velocity and the correction of the pose
 *   pong_locomotion_controller.cpp
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native. Methods are in vtable order.
 */
#pragma once

#include "creature_internal.hpp"
#include "game/data/xml_enum_types.hpp"
#include "locomotion_state.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

namespace rage {
struct mfHierarchy;
}

/** What a creature's legs do. The names come from the table @ 0x825C9AE4. */
enum LocomotionAction : int32_t {
    kLocomotionIdle = 0,
    kLocomotionIdleEnter = 1,
    kLocomotionIdleExit = 2,
    kLocomotionIdleInner = 3,
    kLocomotionStart = 4,
    kLocomotionMove = 5,
    kLocomotionChange = 6,           // another direction on the same side
    kLocomotionChangeFlip = 7,       // a direction on the other side
    kLocomotionChangeFlipWrong = 8,  // the same, begun with the wrong foot
    kLocomotionStop = 9,
    kLocomotionStopWrong = 10,
    kLocomotionActionCount = 11,
    kLocomotionAnyAction = 11,       // stands for every action without values of its own
};

/** Side a creature faces; also from the names @ 0x825C9B88. */
enum LocomotionSide : int32_t {
    kLocomotionLeft = 0,
    kLocomotionRight = 1,
};

/** What a match is doing; from the names @ 0x825C9B80. */
enum LocomotionMode : int32_t {
    kLocomotionServe = 0,
    kLocomotionRally = 1,
    kLocomotionModeCount = 2,
};

/** Range of the progress of an animation. It may run past the end to the start. */
struct LocomotionPhaseWindow {
    float m_begin;   // +0x00  negative when not set
    float m_center;  // +0x04
    float m_end;     // +0x08
};

/** How to go from one action to another. */
struct LocomotionTransition {
    enum Window {
        kTarget,  // where the new animation starts, for a place in the other window
        kSource,  // when the old animation may be left
    };

    atArray<LocomotionPhaseWindow> m_windows;  // +0x00  one for each Window
    uint8_t m_paddingAfterWindows[0x10];       // +0x08
    float   m_time;                            // +0x18  length of the blend, negative when not set
};

/** Changes of heading and magnitude per second. A negative value means that of kLocomotionAnyAction. */
struct LocomotionRates {
    float m_speedUp;    // +0x00
    float m_slowDown;   // +0x04
    float m_turn;       // +0x08  degrees
};

/** Tuning values of one action. Negative means that those of kLocomotionAnyAction apply. */
struct LocomotionActionSettings {
    float m_errorKept;            // +0x00  fraction of the position error left after 1/60 s
    float m_catchUpDistance[2];   // +0x04  error at which the speed starts to change, and where it is full
    float m_reservedPair[2];      // +0x0C  kind 1 of GetCatchUpValues, which nobody asks for; purpose unknown
    float m_catchUpAngle;         // +0x14  degrees; the error must be this far off the movement
    float m_catchUpTurn;          // +0x18  degrees, largest change of the heading
    float m_slowDownAmount;       // +0x1C  change of the magnitude when ahead
    float m_speedUpAmount;        // +0x20  change of the magnitude when behind
    float m_minOffset;            // +0x24  limits of LocomotionController::m_magnitudeOffset
    float m_maxOffset;            // +0x28
    float m_offsetRise;           // +0x2C  per second
    float m_offsetFall;           // +0x30  per second, negative
    float m_moverAcceleration;    // +0x34  see LocomotionController::GetMoverSpeeds
    float m_maxSpeed;             // +0x38
    float m_minSpeed;             // +0x3C
    atArray<LocomotionRates> m_rates;  // +0x40
    uint8_t m_paddingAfterRates[0x20];  // +0x48
};

/**
 * Tuning values of one mode; 0x44 bytes in the original.
 *
 * The compiler makes the destructors of the arrays: 0x820E7520 is that of an array of this class, 0x820E74B8 and
 * 0x820E7628 belong to m_transitions and the arrays in it, and 0x820E7588 deletes the elements of m_actions.
 */
struct LocomotionSpeedSettings {
    struct AngleRange {
        float m_begin;  // +0x00  degrees
        float m_end;    // +0x04
    };

    LocomotionSpeedSettings() = default;
    /** For an object that was loaded as a resource. @ 0x820E3758 */
    explicit LocomotionSpeedSettings(const rage::ResourceMap& map);

    /** Frees the arrays. @ 0x820E3A50 */
    void Clear();

    ~LocomotionSpeedSettings() { Clear(); }     // @ 0x820E39C0

    /** Looks for (from, to), then (from, any), then (any, any). @ 0x820DF220 */
    float GetTransitionTime(int from, int to) const;

    /** Phase window of a transition. @ 0x820DF380 */
    void GetPhaseWindow(int from, int to, bool isTarget, float* begin, float* center, float* end) const;

    /** Where to start a movement of the given magnitude that turns to the other side. @ 0x820DF290 */
    float GetStartPhase(bool isLeft, float magnitude) const;

    /** kind 0: m_errorKept in both, 1: m_reservedPair, 2: m_catchUpDistance, 3: angle and turn. @ 0x820DF420 */
    void GetCatchUpValues(int action, int kind, float* first, float* second) const;

    /** @ 0x820DF4E8 */
    void GetCatchUpAmounts(int action, float* slowDown, float* speedUp) const;

    /** @ 0x820DF548 */
    void GetOffsetLimits(int action, float* minimum, float* fall, float* rise, float* maximum) const;

    /** @ 0x820D3408 */
    void GetMoverSpeeds(int action, float* minSpeed, float* acceleration, float* maxSpeed) const;

    atArray<atArray<LocomotionTransition>> m_transitions;  // +0x00  by old and new action
    atArray<LocomotionActionSettings> m_actions;     // +0x08  one for each action and one for any
    atArray<AngleRange> m_blockedAngles;             // +0x10  headings to stay out of
    atArray<float> m_leftStartPhases;                // +0x18  samples over the magnitude
    atArray<float> m_rightStartPhases;               // +0x20
    uint8_t m_paddingAfterStartPhases[4];  // +0x28
    float   m_idleErrorTaken;       // +0x2C  fraction of the error the creature moves by while idle
    uint8_t m_paddingAfterErrorTaken[4];  // +0x30
    float   m_playbackRate;         // +0x34
    float   m_nearDistance;         // +0x38  closer than this to the edge the creature stops
    float   m_farDistance;          // +0x3C  farther than this it moves freely
    bool    m_startsAtMagnitude;    // +0x40  a start begins with the magnitude of the input
};

/** What the player wants the creature to do. */
struct LocomotionInput {
    rage::cmVec4 m_direction = {};  // +0x00  on the floor; its length is the magnitude
    float        m_heading = 0.0f;  // +0x10
    float        m_magnitude = 0.0f;  // +0x14
    bool         m_isStopped = true;  // +0x18
    bool         m_wantsInnerIdle = false;  // +0x19
};

/** Vtable @ 0x8202E244. */
struct LocomotionController : rage::datBase {
    class xmlNodeStructEntryPose;

    LocomotionController() = default;
    /** For an object that was loaded as a resource. @ 0x820E3B70 */
    explicit LocomotionController(const rage::ResourceMap& map);
    ~LocomotionController() override;                // [0]  @ 0x820E3B20 (body 0x820E3CD0)
    /** Returns true if this only started the controller. */
    virtual bool  Update(float timeStep);            // [1]  @ 0x820E3E48
    virtual void  GetMoverPosition(float* position) const;  // [2]  @ 0x820D3468
    /** world may be nullptr. */
    virtual void  Start(int mode, const float* world, int stance);  // [3]  @ 0x820E3FF8
    virtual crAnimation* FindClip(const char* name);    // [4]  @ 0x820E6978
    virtual float GetFrameTime() const;              // [5]  @ 0x820DF638
    virtual int   GetSpeedIndex() { return 0; }      // [6]
    /** Called while an alternative clip plays, with its normalised times before and after a step. */
    virtual void  OnClipAdvanced(const char* clipName, float from, float to) { (void)clipName; (void)from; (void)to; }  // [7]
    /** True while no alternative idle clip may start. */
    virtual bool  AreAlternativesBlocked() { return false; }  // [8]
    virtual bool  ReadInput(LocomotionInput* input);  // [9]  @ 0x820E4408
    /** Side for the inner idle state. */
    virtual int   GetIdleSide();                     // [10] @ 0x820DF5C8
    virtual float GetDistanceToEdge(float angle);    // [11] @ 0x820E6C48
    virtual bool  GetBounds(float* lower, float* upper);  // [12] @ 0x820DF618
    virtual rage::cmVec4 GetPosition() const;        // [13] @ 0x820E6C38
    virtual bool  IsTurnedAround() { return false; }  // [14] true when the angles are turned by half a circle
    /** With isLimited the speeds are kept to what the animations can follow. */
    virtual void  GetMoverSpeeds(float* minSpeed, float* acceleration, float* maxSpeed, bool isLimited);  // [15] @ 0x820D3478
    virtual float GetReservedAfterMoverSpeeds() const { return 1.0f; }  // [16] @ 0x822C94F0; no caller found, purpose unknown
    virtual void  SetStopTarget() {}                 // [17]

    /** Deletes the states and all settings. @ 0x820E3D70 */
    void Unload();

    /**
     * Turns a movement angle towards the edge of the bounds when the creature
     * is close to it, so that it slides along instead of stopping. @ 0x820E6E90
     */
    float SteerAlongEdge(float angle);

    /** Movement weight that fades out near the edge of the bounds. @ 0x820E6DD8 */
    float LimitWeightNearEdge(float maxWeight, float angle);

    /** SteerAlongEdge, then to the closer end of a blocked range. @ 0x820E71D0 */
    float SteerHeading(float angle);

    /** The state for an action; a negative argument stands for the current value. @ 0x820E6930 */
    int GetStateIndex(int action, int side, int mode) const;

    /** Works out from the move states how magnitudes and mover speeds correspond. @ 0x820E4188 */
    void UpdateMagnitudeRange();

    /** Changes the action if the input and the progress of the current one ask for it. @ 0x820E45A0 */
    void UpdateAction(float timeStep, const LocomotionInput* input);

    /** Moves the creature and brings the pose in line with it. @ 0x820E5E40 */
    void UpdateMovement(float timeStep, const LocomotionInput* input);

    /**
     * True if the animation may be left for another action. Place is where in
     * the window it is, from 0 to 1. lastPhase is the progress one step ago.
     * @ 0x820E69B8
     */
    bool FindTransition(int from, int to, float phase, float lastPhase, float* place) const;

    /** Where to start the new animation for such a place. @ 0x820E6B70 */
    float GetTransitionPhase(int from, int to, float place) const;

    const LocomotionSpeedSettings& Settings() const { return m_speedSettings[m_mode]; }

    crSkeletonData*        m_skeletonData;       // +0x04
    crAnimFrame                m_frame;              // +0x08  the pose
    rage::mfHierarchy*       m_hierarchy;          // +0x18  given to the motion clip factory
    int32_t                  m_mode;               // +0x1C  LocomotionMode
    int32_t                  m_side;               // +0x20  LocomotionSide
    int32_t                  m_action;             // +0x24  LocomotionAction
    float                    m_reservedFactor;     // +0x28  1 from the start on; nothing reads it, purpose unknown
    uint8_t                  m_paddingAfterFactor[4];  // +0x2C
    rage::cmVec4             m_position;           // +0x30
    rage::cmVec4             m_velocity;           // +0x40
    rage::cmVec4             m_animationOffset;    // +0x50  from m_position to the root of the animation
    rage::cmVec4             m_error;              // +0x60  the part of it that is still visible
    float                    m_catchUpHeading;     // +0x70  added to the heading of the input
    float                    m_magnitudeOffset;    // +0x74  added to the magnitude of the states
    float                    m_minMoveAmount[kLocomotionModeCount];  // +0x78  of the move states
    float                    m_maxMoveAmount[kLocomotionModeCount];  // +0x80
    float                    m_minMagnitude[kLocomotionModeCount];   // +0x88  for the lowest mover speed
    float                    m_maxMagnitude[kLocomotionModeCount];   // +0x90
    float                    m_magnitudeKey;       // +0x98  hash of the speeds these are for
    int32_t                  m_stanceIndex;        // +0x9C
    uint8_t                  m_paddingAfterStance[0x20];  // +0xA0
    LocomotionBlender        m_blender;            // +0xC0
    atArray<LocomotionSpeedSettings> m_speedSettings;  // +0x130  one per mode

private:
    // Parts of UpdateAction, see locomotion_action.cpp.
    struct ActionUpdate;
    void UpdateIdle(const ActionUpdate& update);
    void UpdateIdleEnter(const ActionUpdate& update);
    void UpdateIdleExit(const ActionUpdate& update);
    void UpdateIdleInner(const ActionUpdate& update);
    void UpdateStart(const ActionUpdate& update);
    void UpdateMove(const ActionUpdate& update);
    void UpdateChange(const ActionUpdate& update);
    void UpdateStop(const ActionUpdate& update);
    bool CanChange() const;
    void StartAction(float duration, float heading, float fromHeading, float magnitude, float phase);

    // Parts of UpdateMovement, see locomotion_movement.cpp.
    void UpdateVelocity(float timeStep, const LocomotionInput* input);
    void CatchUp(float* magnitudeChange);
};
XML_ENUM_FIELD_TYPE(LocomotionController::xmlNodeStructEntryPose, g_entryPoseFieldType, 4);  // @ 0x825CA008, vtable @ 0x8202E294

struct pongCreature;

/** Controller of a player's creature; bounds are its half of the court. Vtable @ 0x8202863C. */
struct pongLocomotionController : LocomotionController {
    pongLocomotionController() = default;
    /** For an object that was loaded as a resource. Only in 0x820CE658. */
    explicit pongLocomotionController(const rage::ResourceMap& map)
        : LocomotionController(map),
          m_stopTarget(m_stopTarget),
          m_animationRoot(m_animationRoot),
          m_moverVelocity(m_moverVelocity) {
        rage::Relocate(m_creature, map);
    }
    ~pongLocomotionController() override = default;          // [0]  @ 0x820D34F0
    bool  Update(float timeStep) override;                   // [1]  @ 0x820D37C0
    void  Start(int mode, const float* world, int stance) override;  // [3]  @ 0x820D3E40
    crAnimation* FindClip(const char* name) override;           // [4]  @ 0x820D3FC0
    float GetFrameTime() const override;                     // [5]  @ 0x820D4040
    int   GetSpeedIndex() override;                          // [6]  @ 0x820D41F8
    void  OnClipAdvanced(const char* clipName, float from, float to) override;  // [7]  @ 0x820D4490
    bool  AreAlternativesBlocked() override;                 // [8]  @ 0x820D44A0
    bool  ReadInput(LocomotionInput* input) override;        // [9]  @ 0x820D3550
    int   GetIdleSide() override { return m_idleSide; }      // [10] @ 0x820D34E8
    float GetDistanceToEdge(float angle) override;           // [11] @ 0x820D3F18
    bool  GetBounds(float* lower, float* upper) override;    // [12] @ 0x820D3F68
    rage::cmVec4 GetPosition() const override;               // [13] @ 0x820D3FA8
    bool  IsTurnedAround() override;                         // [14] @ 0x820D3EF0
    void  GetMoverSpeeds(float* minSpeed, float* acceleration, float* maxSpeed, bool isLimited) override;  // [15] @ 0x820D4050
    void  SetStopTarget() override;                          // [17] @ 0x820D4430

    /** Where the creature comes to rest if it stops now, and when, but not later than maxTime. @ 0x820D42E0 */
    void PredictStop(float maxTime, float* time, float* position);

    /** False while the mover has a target and is not at it yet. @ 0x820D44B0 */
    bool IsMoverFree() const;

    float         m_heightOffset;     // +0x138  added to the root of the pose
    float         m_inputExponent;    // +0x13C
    float         m_snapAngle;        // +0x140  degrees; headings this close to an axis are put on it
    uint8_t       m_paddingAfterSnapAngle[0x0C];  // +0x144
    pongCreature* m_creature;         // +0x150
    bool          m_isEnabled;        // +0x154
    bool          m_isMoverIgnored;   // +0x155
    bool          m_hasStopTarget;    // +0x156  set by SetStopTarget
    float         m_stopTime;         // +0x158  time left until m_stopTarget
    rage::cmVec4  m_stopTarget;       // +0x160
    rage::cmVec4  m_animationRoot;    // +0x170  root of the animation without the error
    rage::cmVec4  m_moverVelocity;    // +0x180
    int32_t       m_idleSide;         // +0x190
    bool          m_hasJustStarted;   // +0x194

private:
    void ChooseIdleSide();
    void SetMoverVelocity(float x, float z);
    void SteerToStopTarget(float timeStep);
    void SendIdleMessages(int previousAction);
};
