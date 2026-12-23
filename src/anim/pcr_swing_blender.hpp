/**
 * pcr_swing_blender.hpp - playing the swing that pcrSwingSolver has chosen
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "anim/pcr_swing.hpp"

#include <cstdint>

struct pongCreature;

/** An animation frame followed by one more pointer, which it owns. */
/** First base of the blenders (vtable @ 0x820276C4). */
struct pcrBlenderBase {
    virtual ~pcrBlenderBase() = default;  // [0]
};

extern uint8_t  g_swingInFlightFlag;  // @ 0x8260633C
extern uint32_t g_swingCountFlag;     // @ 0x82606340

/** Second base (vtable @ 0x82027B34). The second slot is empty in pcrSwingBlender. */
struct pcrBlenderBase2 {
    virtual ~pcrBlenderBase2() = default;  // [0]
    virtual void vfn_1() = 0;              // [1]
};

/**
 * Plays a SwingPlan so that the contact frame falls on the contact time
 * (vtables @ 0x820289DC and 0x820289E8). Phases are fractions of the clip.
 */
struct pcrSwingBlender : pcrBlenderBase, pcrBlenderBase2 {
    pongCreature*     m_creature;           // +0x08
    float             m_contactTime;        // +0x0C  match clock
    float             m_anticipationTime;   // +0x10  match clock
    float             m_startTime;          // +0x14  match clock
    float             m_previousPhase;      // +0x18
    float             m_phase;              // +0x1C
    float             m_contactPhase;       // +0x20
    float             m_anticipationPhase;  // +0x24
    float             m_catchUpPhase;       // +0x28  the clip has its own speed again from here on
    int32_t           m_catchUpFrames;      // +0x2C  length of that stretch after the contact
    float             m_blendEndPhase;      // +0x30  the swing is over
    uint8_t           m_pad34[12];          // +0x34
    vec3              m_targetPosition;     // +0x40  where the creature is to be at the contact
    vec3              m_motion;             // +0x50  movement of the creature in this step
    FilteredAnimFrame m_frame;              // +0x60
    FilteredAnimFrame m_blendFrame;         // +0x74  scratch space of ClipStack::Sample
    int32_t           m_playerIndex;        // +0x88
    uint8_t           m_hasAnticipation;    // +0x8C  there is time to wait at the anticipation frame
    uint8_t           m_unk8D;              // +0x8D

    explicit pcrSwingBlender(const rage::ResourceMap& map);  // @ 0x820DB458
    ~pcrSwingBlender() override;  // [0] @ 0x820DA170, through the second base 0x820DB500
    void vfn_1() override {}      // [1] of the second base, shared empty function 0x8240E6D0

    // NaN counts as running.
    bool IsRunning() const { return !(m_phase >= m_blendEndPhase); }

    /** Ends the swing. Written out at every place in the original. */
    void Stop();

    /** @param targetPosition ignored by the plan for a broken-off swing. @ 0x820DA200 */
    void Start(const SwingPlan* plan, const vec3* targetPosition);
    /** Advances the phase by one step. The name comes from a debug string. @ 0x820DA6F0 */
    void UpdatePhase(const SwingPlan* plan);
    void UpdatePhaseWithAnticipation(const SwingPlan* plan);  // @ 0x820DA920
    void UpdatePhaseToContact(const SwingPlan* plan);         // @ 0x820DAAA0
    /** Samples the pose and finds the movement of this step. @ 0x820DAC40 */
    void UpdatePose(const SwingPlan* plan);
    /** Sends the messages for the frames that were passed in this step. @ 0x820DADC0 */
    void PostEvents(const SwingPlan* plan);

private:
    bool GetContactCorrection(const SwingPlan* plan, vec3* outMotion) const;  // @ 0x820DAF80
    void FillPlayback(const SwingPlan* plan) const;                          // @ 0x820DB138
};

inline void pcrSwingBlender::Stop() {
    m_contactTime = 0.0f;
    m_anticipationTime = 0.0f;
    m_startTime = 0.0f;
    m_contactPhase = 0.0f;
    m_anticipationPhase = 0.0f;
    m_previousPhase = 1.0f;
    m_phase = 1.0f;
    g_swingInFlightFlag = 0;
    g_swingCountFlag = 0;
    // The fourth lanes are left alone.
    m_targetPosition.x = m_targetPosition.y = m_targetPosition.z = 0.0f;
    m_motion.x = m_motion.y = m_motion.z = 0.0f;
    m_unk8D = 0;
}

/** What a player's running serve or swing will do. One per player at 0x82619990. */
struct pcrPlayback {
    uint8_t m_isServe;            // +0x00
    uint8_t m_isKindOne;          // +0x01  serves only
    uint8_t m_pad02[2];           // +0x02
    int32_t m_hitZone;            // +0x04  HitZone
    float   m_endTime;            // +0x08  match clock when the clip ends
    uint8_t m_pad0C[4];           // +0x0C
    vec3    m_endPosition;        // +0x10
    float   m_contactTime;        // +0x20  match clock
    uint8_t m_pad24[12];          // +0x24
    vec3    m_contactPosition;    // +0x30
    float   m_anticipationTime;   // +0x40  match clock; swings only
    uint8_t m_pad44[12];          // +0x44
};
static_assert(sizeof(pcrPlayback) == 0x50, "pcrPlayback");

extern uint8_t g_recoveryPlayback[];  // @ 0x82619990  pcrPlayback[2]

inline pcrPlayback* PlaybackOf(int32_t playerIndex) {
    return reinterpret_cast<pcrPlayback*>(g_recoveryPlayback) + playerIndex;
}
