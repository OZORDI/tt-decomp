/**
 * pong_blender.hpp - pongBlender, the animations of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * It belongs to a creature (pongCreature::m_blender) and owns the blenders for
 * swings, serves, the face, emotes and movement. In every step it takes the
 * pose of the one that plays now and puts it on the skeleton.
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "pong_player.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/data/dat_base.hpp"

struct SwingPlan;
struct gdBallPredictSample;
struct pcrFaceAnimBlender;
struct pcrServeBlender;
struct pcrSwingSpaceMgr;
struct phMat44;
namespace rage {
struct ResourceMap;
}

/** pongBlender — vtables @ 0x82028254 and, as pongMessageSink, 0x82028260 */
struct pongBlender : public rage::datBase, public pongMessageSink {
    int32_t                    m_playerIndex;        // +0x08
    uint8_t                    m_paddingAfterPlayerIndex[7];  // +0x0C
    uint8_t                    m_isInServeMode;      // +0x13  set by PrepareServe, cleared by Reset
    uint8_t                    m_isEmoteStarted;     // +0x14
    void*                      m_pReservedBeforeSkeleton;  // +0x18  in the resource file; purpose unknown, nothing reads it
    AnimSkeleton*              m_skeleton;           // +0x1C
    AnimFrame                  m_frame;              // +0x20  the pose
    AnimFrame                  m_emoteFrame;         // +0x30  of the emote after a point, while a swing ends
    AnimFrame                  m_keptFrame;          // +0x40  the pose that BlendFrame starts from
    AnimFrame                  m_blendFrame;         // +0x50  result of BlendFrame
    pcrSwingSpaceMgr*          m_swingSpaces;        // +0x60
    pcrSwingSolver*            m_swingSolvers[5];    // +0x64  SelectSwing takes one of them
    pcrSwingSolver*            m_selectedSolver;     // +0x78  the one that SelectSwing took
    pcrSwingBlender*           m_swingBlender;       // +0x7C
    pcrServeBlender*           m_serveBlender;       // +0x80
    pcrFaceAnimBlender*        m_faceBlender;        // +0x84
    pcrJunkSwingBlender*       m_junkSwingBlender;   // +0x88  the swings that a player makes while he waits
    pcrEmoteBlender*           m_emoteBlender;       // +0x8C
    pcrPostPointBlender*       m_postPointBlender;   // +0x90
    pongLocomotionController*  m_locomotion;         // +0x94  moves the creature when no clip does
    AnimBoneSlotWeightFilter*  m_bodyPartFilter;     // +0x98
    AnimFrame*                 m_extraFrame;         // +0x9C  laid over everything, or null
    float                      m_fadeInEnd;          // +0xA0  phase at which a clip hides the movement
    float                      m_fadeOutStart;       // +0xA4  phase at which the movement comes back
    float                      m_movementWeight;     // +0xA8  of the movement against the clip, 0 to 1
    int32_t                    m_swingSelectResult;  // +0xAC  last result of SelectSwing
    float                      m_blendWeight;        // +0xB0  of m_blendFrame, -1 when it is over

    /** For an object that was loaded as a resource. @ 0x820CE658 */
    explicit pongBlender(const rage::ResourceMap& map);
    ~pongBlender() override;                              // [0] @ 0x820CB910 (body 0x820CB960); through the sink 0x820CEB70
    void Process(const pongMessage* message) override;    // pongMessageSink [1] @ 0x820CD3B8

    /** Also starts listening to messages. @ 0x820CBA40 */
    void SetPlayerIndex(int32_t playerIndex);
    void Reset();                                         // @ 0x820CBBC8

    // ── What plays now (pong_player_state.cpp) ─────────────────────────
    bool IsSwinging() const;                              // @ 0x820CD550 (was IsSwingTimerActive)
    bool IsServing() const;                               // @ 0x820CD598 (was IsRecovering)
    bool IsJunkSwinging() const;                          // @ 0x820CD5F0 (was IsSwingPhaseBlocked)
    bool IsEmoting() const;                               // @ 0x820CD660 (was IsCreatureStateReady)
    bool IsReactingToPoint() const;                       // @ 0x820CD6B8 (was IsCreatureState2Active)
    bool CanStartJunkSwing() const;                       // @ 0x820CC3C8 (was CanAcceptSwingInput)
    bool IsAnticipating() const;                          // @ 0x820CDCD8 (was IsBeforeSwingPeak)
    bool IsPastBlendOut() const;                          // @ 0x820CDA58 (was IsSwingApexReached)
    bool IsSwingSystemIdle() const;                       // @ 0x820CDDC0
    bool IsInReturnPosition() const;                      // @ 0x820CDE98
    /** How far the running clip moved the creature. @ 0x820CD7B0 */
    vec3 GetSwingTargetVector() const;
    /** The ball at the contact that the running swing plans, or null. @ 0x820CE000 */
    const gdBallPredictSample* GetPlannedContact() const;
    /** Swing solver 0 to 4, null for another index. @ 0x820CE3F0 */
    pcrSwingSolver* GetSolver(uint32_t index) const;

    /** Index of the chosen solver, -1 without one. @ 0x820CE380 (pong_net_messages_swing.cpp) */
    int GetSelectedSolverIndex() const;

    // ── Swings and serves ──────────────────────────────────────────────
    /** Stores the target position in every solver, unless a swing runs. @ 0x820CD468 */
    void SetSwingTarget(const vec3* targetPosition);
    int32_t SelectSwing(const uint32_t* swingFlags, float strength, bool reselect);  // @ 0x820CBF18
    /** Whether a selected swing has to wait for the ball. @ 0x820CC2C0 */
    bool MustQueueSwing(const SwingPlan* plan) const;
    void StartSwing();                                    // @ 0x820CE170
    void CancelSwing();                                   // @ 0x820CD908
    void PrepareServe();                                  // @ 0x820CE2B8
    /** Starts an emote for the end of a point and the face that goes with it. @ 0x820CC490 */
    bool StartPostPoint();
    /** Velocity of the paddle after the hit, for the running swing or serve. @ 0x820CE458 */
    vec3 GetPaddleVelocity() const;

    // ── Poses ──────────────────────────────────────────────────────────
    void UpdateAnimationState();                          // @ 0x820CD228
    void UpdateFrame();                                   // @ 0x820CC678
    /** Fades from the kept frame to `frame`; returns the result. @ 0x820CC5A8 */
    AnimFrame* BlendFrame(const AnimFrame* frame);
    bool IsPlayingAlternative() const;                    // @ 0x820CD738
    /** Place of a ball held in the hand. @ 0x820CE090 */
    void GetHeldBallMatrix(phMat44* outMatrix) const;
};

static_assert(sizeof(void*) != 4 || (offsetof(pongBlender, m_playerIndex) == 0x08
                                     && offsetof(pongBlender, m_isInServeMode) == 0x13
                                     && offsetof(pongBlender, m_frame) == 0x20
                                     && offsetof(pongBlender, m_swingBlender) == 0x7C
                                     && offsetof(pongBlender, m_blendWeight) == 0xB0),
              "pongBlender layout");
