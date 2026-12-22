/**
 * locomotion_state.hpp - states of the creature locomotion system
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A state produces the body pose for one kind of movement and can blend from
 * the state that was active before it. LocomotionStateAnim plays clips;
 * LocomotionStateMf plays motion fields and is only partly decompiled.
 *
 * Offsets in comments are those of the original 32-bit layout. Pointers are
 * native, so these classes are not a byte image of guest memory. Methods are
 * in vtable order.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"

#include <cstdint>

namespace rage {
class fiAsciiTokenizer;
}

struct LocomotionController;
struct LocomotionState;

/** An array that owns its elements when its capacity is not 0. */
template <class T>
struct LocomotionArray {
    T*       m_elements = nullptr;  // +0x00
    uint16_t m_count = 0;           // +0x04
    uint16_t m_capacity = 0;        // +0x06

    LocomotionArray() = default;
    LocomotionArray(const LocomotionArray&) = delete;
    LocomotionArray& operator=(const LocomotionArray&) = delete;
    ~LocomotionArray() {
        if (m_capacity != 0) {
            delete[] m_elements;
        }
    }

    void Clear() {
        delete[] m_elements;
        m_elements = nullptr;
        m_count = 0;
        m_capacity = 0;
    }

    T& operator[](int index) const { return m_elements[index]; }
};

/** The states of a controller and which of them plays. Part of LocomotionController. */
struct LocomotionBlender {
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
    LocomotionArray<LocomotionState*> m_states;      // +0x10
    uint8_t                           m_pad18[8];    // +0x18
    alignas(16) float                 m_matrix[16];  // +0x20
    LocomotionController*             m_controller;  // +0x60
    uint8_t                           m_pad64[0x0C]; // +0x64
};

/** Base class of the states (vtable @ 0x8202E154). */
struct LocomotionState {
    virtual ~LocomotionState();                 // [0]  @ 0x820DF648
    virtual void  Start(const float* world);    // [1]  @ 0x8212B088
    virtual void  ClearClips();                 // [2]  @ 0x820DF908
    virtual bool  Load(rage::fiAsciiTokenizer* tokenizer);  // [3] @ 0x820DF918
    virtual void  Update(float timeStep);       // [4]  @ 0x820DFBB8
    virtual void  Stop();                       // [5]  @ 0x820DFEB8
    virtual void  BlendFrom(LocomotionState* from, float duration, float phase);  // [6] @ 0x820DFD60
    virtual bool  Evaluate(AnimFrame* frame);   // [7]  @ 0x820DFC50
    virtual bool  GetRootMatrix(float* matrix);       // [8]  @ 0x820DFDE0
    virtual bool  GetLoopRootMatrix(float* matrix);   // [9]  @ 0x820DFE48
    virtual float GetTimeRemaining() { return 0.0f; }  // [10]
    virtual float GetDuration() { return 0.0f; }       // [11]
    virtual float GetProgress();                // [12] @ 0x820DF138
    virtual float vfn_13() { return 0.0f; }     // [13] a movement amount in LocomotionStateMf
    /** Movement amount at the lowest or highest magnitude, at the current heading if asked for. */
    virtual float GetMovementLimit(bool atHeading, bool highest) { (void)atHeading; (void)highest; return 0.0f; }  // [14]
    virtual bool  IsPlayingAlternative() { return false; }  // [15]
    virtual void  OnHeadingChanged() {}         // [16]  called after m_heading or m_magnitude is set

    /** Overwrites the bones below m_firstOverlayBone with the overlay clip's first frame. */
    void ApplyOverlay(AnimFrame* frame);        // @ 0x820DFC78

    uint8_t          m_pad04[0x10];       // +0x04
    int32_t          m_index;             // +0x14  its place in LocomotionBlender::m_states
    LocomotionBlender* m_owner;           // +0x18
    AnimFrame*       m_frame;             // +0x1C
    AnimFrame*       m_blendFrame;        // +0x20  pose of m_blendFrom, and scratch space
    bool             m_earlyRoot;         // +0x24
    bool             m_looping;           // +0x25
    bool             m_fullMagnitude;     // +0x26
    float            m_speedup;           // +0x28
    float            m_rateScale;         // +0x2C
    AnimClip*        m_overlayClip;       // +0x30
    AnimBone*        m_firstOverlayBone;  // +0x34
    AnimBone*        m_lastOverlayBone;   // +0x38
    LocomotionState* m_blendFrom;         // +0x3C  state being blended out
    float            m_blendTimeLeft;     // +0x40
    float            m_blendDuration;     // +0x44
    float            m_heading;           // +0x48  direction of the movement
    float            m_fromHeading;       // +0x4C  direction before a change
    float            m_magnitude;         // +0x50  0 to 1, how fast the movement is
    uint8_t          m_pad54[0x0C];       // +0x54
    alignas(16) float m_blendFromMatrix[16];  // +0x60  root of m_blendFrom when the blend began
};

/** Plays clips picked by speed and stance (vtable @ 0x8202E1A4). */
struct LocomotionStateAnim : LocomotionState {
    struct ClipChoice {
        AnimClip* m_clip = nullptr;   // +0x00
        int32_t   m_speedIndex = 0;   // +0x04
        int32_t   m_stanceIndex = 0;  // +0x08
        float     m_weight = 1.0f;    // +0x0C

        /** Reads weight, stance, speed and clip name. @ 0x820E0190 */
        bool Load(const LocomotionState* state, rage::fiAsciiTokenizer* tokenizer);
    };

    struct ClipList {
        ClipChoice* m_choices = nullptr;  // +0x00
        uint16_t    m_count = 0;          // +0x04
        uint16_t    m_capacity = 0;       // +0x06

        void Resize(int count);  // @ 0x820E73E0
        void Free();
    };

    ~LocomotionStateAnim() override;                 // [0]  @ 0x820DFF20
    void  Start(const float* world) override;        // [1]  @ 0x820E0048
    void  ClearClips() override;                     // [2]  @ 0x820E0178
    bool  Load(rage::fiAsciiTokenizer* tokenizer) override;  // [3] @ 0x820E02D8
    void  Update(float timeStep) override;           // [4]  @ 0x820E05F8
    void  Stop() override;                           // [5]  @ 0x820E0EE8
    void  BlendFrom(LocomotionState* from, float duration, float phase) override;  // [6] @ 0x820E0C10
    bool  Evaluate(AnimFrame* frame) override;       // [7]  @ 0x820E0A10
    bool  GetLoopRootMatrix(float* matrix) override;  // [9]  @ 0x820E0DF8
    float GetTimeRemaining() override;               // [10] @ 0x820E0FB0
    float GetDuration() override;                    // [11] @ 0x820E0FD0
    bool  IsPlayingAlternative() override;           // [15] @ 0x820DF208

    /** Weighted random choice among the clips for a speed and stance. @ 0x820E1178 */
    AnimClip* SelectClip(const ClipList* list, int speedIndex, int stanceIndex);

    /** Sets m_moverMatrix so that the current clip's root lands on world. @ 0x820E0FE8 */
    void PlaceMover(const float* world);

    /** Root matrix of a clip; nullptr and a negative time mean the current ones. @ 0x820E10D8 */
    void GetClipRootMatrix(float* matrix, float time, const AnimClip* clip);

    float RandomAlternativeDelay() const;

    ClipList  m_baseClips;             // +0xA0
    ClipList  m_alternativeClips;      // +0xA8
    float     m_minAlternativeDelay;   // +0xB0
    float     m_maxAlternativeDelay;   // +0xB4
    float     m_time;                  // +0xB8
    alignas(16) float m_startMatrix[16];       // +0xC0   m_moverMatrix when the base clip began
    alignas(16) float m_moverMatrix[16];       // +0x100  takes clip space to world space
    AnimClip* m_clip;                  // +0x140
    AnimClip* m_startClip;             // +0x144
    bool      m_playingBase;           // +0x148
    float     m_alternativeDelay;      // +0x14C  time left before an alternative may start
};

/** Blends animations of a motion field (vtable @ 0x8202E1F4). Its other slots are not lifted. */
struct LocomotionStateMf : LocomotionState {
    /** Parameter position inside the motion field. */
    struct Coordinates {
        const float* m_begin;  // +0x00
        const float* m_end;    // +0x04
    };

    /** Coordinates weighted by m_unkB0, times the speedup; 0 unless looping. @ 0x820E3148 */
    float GetWeightedCoordinates(const Coordinates* coordinates) const;

    uint8_t      m_padA0[0x10];  // +0xA0
    const float* m_unkB0;        // +0xB0  one factor per coordinate
};

/** Random generator shared by the locomotion and look-at code: {state, carry}. @ 0x825CA2B8 */
extern uint32_t g_locomotionRngState[2];
