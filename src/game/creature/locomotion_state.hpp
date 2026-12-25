/**
 * locomotion_state.hpp - states of the creature locomotion system
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A state produces the body pose for one kind of movement and can blend from
 * the state that was active before it. LocomotionStateAnim plays clips;
 * LocomotionStateMf blends clips by the direction of the movement.
 *
 * Offsets in comments are those of the original 32-bit layout. Pointers are
 * native, so these classes are not a byte image of guest memory. Methods are
 * in vtable order.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"

#include "rage/at_array.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>
#include <vector>

namespace rage {
class fiBaseTokenizer;
class mfMotionClipRAGE;
class mfRegisteredPlayback;
class mfRegistrationCurveData;
}

struct LocomotionController;
struct LocomotionState;

/** The states of a controller and which of them plays. Part of LocomotionController. */
struct LocomotionBlender {
    LocomotionBlender() = default;
    /** For an object that was loaded as a resource. @ 0x820E33A0 */
    explicit LocomotionBlender(const rage::ResourceMap& map);
    ~LocomotionBlender() { DestroyStates(); }

    /** Deletes all states. @ 0x820E3548 */
    void DestroyStates();

    /**
     * Blends to another state. The two headings and the magnitude are where
     * the new state starts; phase is passed on to its BlendFrom.
     * @ 0x820E3600
     */
    void StartState(int stateIndex, float duration, float heading, float fromHeading, float magnitude, float phase);

    /** Advances the state that plays by timeStep, played at the given rate. Expanded inline. */
    void Advance(float timeStep, float rate);

    LocomotionState*                  m_state;       // +0x00  nullptr until the controller has started
    float                             m_stateTime;   // +0x04
    float                             m_phase;       // +0x08  progress of m_state before the last step
    float                             m_scaledStep;  // +0x0C
    atArray<LocomotionState*> m_states;      // +0x10
    uint8_t                           m_paddingAfterStates[8];  // +0x18
    alignas(16) float                 m_matrix[16];  // +0x20
    LocomotionController*             m_controller;  // +0x60
    uint8_t                           m_paddingAtEnd[0x0C];  // +0x64
};

/** Base class of the states (vtable @ 0x8202E154). */
struct LocomotionState {
    /** Value of m_kind. */
    enum Kind : uint32_t {
        kKindAnim = 0,
        kKindMf   = 1,
    };

    LocomotionState() = default;
    /** For an object that was loaded as a resource. @ 0x820DF698 */
    explicit LocomotionState(const rage::ResourceMap& map);
    virtual ~LocomotionState();                 // [0]  @ 0x820DF648
    virtual void  Start(const float* world);    // [1]  @ 0x8212B088
    virtual void  ClearClips();                 // [2]  @ 0x820DF908
    virtual bool  Load(rage::fiBaseTokenizer* tokenizer);  // [3] @ 0x820DF918
    virtual void  Update(float timeStep);       // [4]  @ 0x820DFBB8
    virtual void  Stop();                       // [5]  @ 0x820DFEB8
    virtual void  BlendFrom(LocomotionState* from, float duration, float phase);  // [6] @ 0x820DFD60
    virtual bool  Evaluate(crAnimFrame* frame);   // [7]  @ 0x820DFC50
    virtual bool  GetRootMatrix(float* matrix);       // [8]  @ 0x820DFDE0
    virtual bool  GetLoopRootMatrix(float* matrix);   // [9]  @ 0x820DFE48
    virtual float GetTimeRemaining() { return 0.0f; }  // [10]
    virtual float GetDuration() { return 0.0f; }       // [11]
    virtual float GetProgress();                // [12] @ 0x820DF138
    virtual float GetMoveAmount() { return 0.0f; }     // [13]  speed of the movement in the clips
    /** Movement amount at the lowest or highest magnitude, at the current heading if asked for. */
    virtual float GetMovementLimit(bool atHeading, bool highest) { (void)atHeading; (void)highest; return 0.0f; }  // [14]
    virtual bool  IsPlayingAlternative() { return false; }  // [15]
    virtual void  OnHeadingChanged() {}         // [16]  called after m_heading or m_magnitude is set

    /** Mixes the pose of m_blendFrom into a frame. Expanded inline. */
    void BlendOutgoingPose(crAnimFrame* frame);

    /** Overwrites the bones below m_firstOverlayBone with the overlay clip's first frame. */
    void ApplyOverlay(crAnimFrame* frame);        // @ 0x820DFC78

    uint8_t          m_paddingAtStart[0x0C];  // +0x04
    uint32_t         m_kind;              // +0x10  Kind, used when a resource is loaded
    int32_t          m_index;             // +0x14  its place in LocomotionBlender::m_states
    LocomotionBlender* m_owner;           // +0x18
    crAnimFrame*       m_frame;             // +0x1C
    crAnimFrame*       m_blendFrame;        // +0x20  pose of m_blendFrom, and scratch space
    bool             m_earlyRoot;         // +0x24
    bool             m_looping;           // +0x25
    bool             m_fullMagnitude;     // +0x26
    float            m_speedup;           // +0x28
    float            m_rateScale;         // +0x2C
    crAnimation*        m_overlayClip;       // +0x30
    crBoneData*        m_firstOverlayBone;  // +0x34
    crBoneData*        m_lastOverlayBone;   // +0x38
    LocomotionState* m_blendFrom;         // +0x3C  state being blended out
    float            m_blendTimeLeft;     // +0x40
    float            m_blendDuration;     // +0x44
    float            m_heading;           // +0x48  direction of the movement
    float            m_fromHeading;       // +0x4C  direction before a change
    float            m_magnitude;         // +0x50  0 to 1, how fast the movement is
    uint8_t          m_paddingAfterMagnitude[0x0C];  // +0x54
    alignas(16) float m_blendFromMatrix[16];  // +0x60  root of m_blendFrom when the blend began
};

/** Plays clips picked by speed and stance (vtable @ 0x8202E1A4). */
struct LocomotionStateAnim : LocomotionState {
    struct ClipChoice {
        crAnimation* m_clip = nullptr;   // +0x00
        int32_t   m_speedIndex = 0;   // +0x04
        int32_t   m_stanceIndex = 0;  // +0x08
        float     m_weight = 1.0f;    // +0x0C

        ClipChoice() = default;
        ~ClipChoice() {}  // the original stores the count in front of an array, as for a type with a destructor

        /** Reads weight, stance, speed and clip name. @ 0x820E0190 */
        bool Load(const LocomotionState* state, rage::fiBaseTokenizer* tokenizer);
    };

    struct ClipList {
        ClipChoice* m_choices = nullptr;  // +0x00
        uint16_t    m_count = 0;          // +0x04
        uint16_t    m_capacity = 0;       // +0x06

        ClipList() = default;
        /** For an object that was loaded as a resource. @ 0x820E7350 */
        explicit ClipList(const rage::ResourceMap& map);

        void Resize(int count);  // @ 0x820E73E0
        void Free();
    };

    LocomotionStateAnim() = default;
    /** For an object that was loaded as a resource. Only in 0x820E33A0. */
    explicit LocomotionStateAnim(const rage::ResourceMap& map);
    ~LocomotionStateAnim() override;                 // [0]  @ 0x820DFF20
    void  Start(const float* world) override;        // [1]  @ 0x820E0048
    void  ClearClips() override;                     // [2]  @ 0x820E0178
    bool  Load(rage::fiBaseTokenizer* tokenizer) override;  // [3] @ 0x820E02D8
    void  Update(float timeStep) override;           // [4]  @ 0x820E05F8
    void  Stop() override;                           // [5]  @ 0x820E0EE8
    void  BlendFrom(LocomotionState* from, float duration, float phase) override;  // [6] @ 0x820E0C10
    bool  Evaluate(crAnimFrame* frame) override;       // [7]  @ 0x820E0A10
    bool  GetLoopRootMatrix(float* matrix) override;  // [9]  @ 0x820E0DF8
    float GetTimeRemaining() override;               // [10] @ 0x820E0FB0
    float GetDuration() override;                    // [11] @ 0x820E0FD0
    bool  IsPlayingAlternative() override;           // [15] @ 0x820DF208

    /** Weighted random choice among the clips for a speed and stance. @ 0x820E1178 */
    crAnimation* SelectClip(const ClipList* list, int speedIndex, int stanceIndex);

    /** Sets m_moverMatrix so that the current clip's root lands on world. @ 0x820E0FE8 */
    void PlaceMover(const float* world);

    /** Root matrix of a clip; nullptr and a negative time mean the current ones. @ 0x820E10D8 */
    void GetClipRootMatrix(float* matrix, float time, const crAnimation* clip);

    float RandomAlternativeDelay() const;

    ClipList  m_baseClips;             // +0xA0
    ClipList  m_alternativeClips;      // +0xA8
    float     m_minAlternativeDelay;   // +0xB0
    float     m_maxAlternativeDelay;   // +0xB4
    float     m_time;                  // +0xB8
    alignas(16) float m_startMatrix[16];       // +0xC0   m_moverMatrix when the base clip began
    alignas(16) float m_moverMatrix[16];       // +0x100  takes clip space to world space
    crAnimation* m_clip;                  // +0x140
    crAnimation* m_startClip;             // +0x144
    bool      m_playingBase;           // +0x148
    float     m_alternativeDelay;      // +0x14C  time left before an alternative may start
};

/** Clips for a registered playback. */
struct LocomotionClips {
    std::vector<rage::mfMotionClipRAGE*> m_clips;                // +0x00
    bool                                 m_isUnlimited = false;  // +0x0C  Add lets the list get longer than 30

    LocomotionClips() = default;
    /** For an object that was loaded as a resource. @ 0x82232F18 */
    explicit LocomotionClips(const rage::ResourceMap& map);
    ~LocomotionClips() { m_clips.clear(); }

    /** Makes room for more clips, unless there would be too many. Expanded inline. */
    void Add(int count);
};

/** Blends clips that are lined up by a registration curve (vtable @ 0x8202E1F4). See locomotion_state_mf.cpp. */
struct LocomotionStateMf : LocomotionState {
    /**
     * What picks the clips. The clips of a direction are 45 degrees apart: 8
     * for the whole circle, fewer for the half that begins at m_direction.
     */
    enum Pattern : int32_t {
        kHeading                  = 1,
        kHeadingApproach          = 2,  // three sets, for three directions before the change
        kHeadingMagnitude         = 3,  // two sets, for the lowest and the highest magnitude
        kHeadingApproachMagnitude = 4,  // both
    };
    enum Direction : int32_t {
        kLeft  = 1,
        kRight = 2,
    };

    /** The highest magnitude for a heading. */
    struct Limit {
        float m_heading;    // +0x00  radians
        float m_magnitude;  // +0x04
    };

    LocomotionStateMf() = default;
    /** For an object that was loaded as a resource. @ 0x820E13A0 */
    explicit LocomotionStateMf(const rage::ResourceMap& map);
    ~LocomotionStateMf() override;                   // [0]  @ 0x820E1310
    void  Start(const float* world) override;        // [1]  @ 0x820E1570
    void  ClearClips() override;                     // [2]  @ 0x820E15D8
    bool  Load(rage::fiBaseTokenizer* tokenizer) override;  // [3] @ 0x820E16C0
    void  Update(float timeStep) override;           // [4]  @ 0x820E2120
    void  BlendFrom(LocomotionState* from, float duration, float phase) override;  // [6] @ 0x820E23A8
    bool  Evaluate(crAnimFrame* frame) override;       // [7]  @ 0x820E2218
    bool  GetLoopRootMatrix(float* matrix) override;  // [9]  @ 0x820E2598
    float GetTimeRemaining() override;               // [10] @ 0x820E2658
    float GetDuration() override;                    // [11] @ 0x820E26C8
    float GetProgress() override;                    // [12] @ 0x820E2718
    float GetMoveAmount() override;                  // [13] @ 0x820E3140
    float GetMovementLimit(bool atHeading, bool highest) override;  // [14] @ 0x820E31B0
    void  OnHeadingChanged() override;               // [16] @ 0x820E2820

    /** The speed of the clips blended by these weights; 0 unless looping. @ 0x820E3148 */
    float GetBlendedSpeed(const std::vector<float>& weights) const;

    /** Weights of the clips for a movement. @ 0x820E2958 */
    void SetWeights(float heading, float fromHeading, float magnitude, std::vector<float>* weights) const;

    /** Puts the root on the ground at the place of a matrix. @ 0x820E2E40 */
    void PlaceMover(const float* world);

    /** The blended root of the clips at u; the current one for a negative u. @ 0x820E2ED0 */
    void GetClipRootMatrix(float* matrix, float u);

    LocomotionClips*               m_clips;          // +0xA0
    rage::mfRegistrationCurveData* m_curve;          // +0xA4
    rage::mfRegisteredPlayback*    m_playback;       // +0xA8
    std::vector<float>*            m_weights;        // +0xAC  one per clip
    atArray<float>         m_clipSpeeds;     // +0xB0  only filled for looping states
    int32_t                        m_pattern;        // +0xB8  Pattern
    int32_t                        m_direction;      // +0xBC  Direction
    int32_t                        m_approachDirection;  // +0xC0  Direction
    float                          m_realignment;    // +0xC4  see rage::mfRegisteredRoot, per 60th of a second
    atArray<Limit>         m_limits;         // +0xC8  sorted by heading
};

/** Random generator shared by the locomotion and look-at code: {state, carry}. @ 0x825CA2B8 */
extern uint32_t g_locomotionRngState[2];
