/**
 * look_at_driver.hpp - turning a creature's body, head and eyes towards a point
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A pongLookAtController picks what the creature looks at. Its driver turns
 * the creature: pongSkelLookAtDriver moves the bones itself,
 * pongBlendLookAtDriver blends poses of a clip. The class names come from RTTI
 * and debug strings, the names of the methods from what they do.
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "game/match/pong_context.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_frame.hpp"

#include <cstdint>

namespace rage {
struct ResourceMap;
}

/** The point to look at. */
struct alignas(16) LookAtTarget {
    phVec4 m_position;  // +0x00
    bool   m_isNew;     // +0x10  set with the first position of a new thing to look at
};

/** Speed of all look-at movements; the controller changes it. @ 0x825C9D6C */
extern float g_lookAtSpeedScale;

// ---------------------------------------------------------------------------
// Base class
// ---------------------------------------------------------------------------

/** Vtable @ 0x82028014. */
struct pongLookAtDriver {
    enum Type : int32_t { TYPE_SKELETON = 0, TYPE_BLEND = 1 };

    pongLookAtDriver() = default;
    /**
     * Restores a driver that was loaded as a resource, as the class that its
     * type says. @ 0x820C9D98
     */
    static void VirtualConstructFromPtr(const rage::ResourceMap& map, pongLookAtDriver* driver);

    virtual ~pongLookAtDriver() {}                                // [0]  @ 0x820D5238
    virtual void Reset() {                                        // [1]  @ 0x820C9E88
        m_isActive = false;
        m_isFadingIn = false;
        m_isInterrupted = false;
        m_usesCrouchedPoses = false;
        m_weight = 0.0f;
        g_lookAtSpeedScale = 1.0f;
    }
    virtual void UpdateBody(LookAtTarget*) {}                     // [2]  empty
    /** After the head has turned: the eyes. */
    virtual void UpdateFace(const LookAtTarget*) {}               // [3]  empty
    /** Puts the result into the pose of the creature, first for the body and then for the face. */
    virtual void ApplyToFrame(AnimFrame*, bool /*isFace*/) {}     // [4]  empty
    /** Returns whether the driver runs now. */
    virtual bool Start(bool isActive);                            // [5]  @ 0x820C9A10
    /** Lets the driver fade out and then stop. */
    virtual void Stop() {}                                        // [6]  empty
    virtual bool IsStopping() { return false; }                   // [7]  @ 0x8210CAF8
    virtual bool IsActive() { return m_isActive; }                // [8]  @ 0x820C9A20
    virtual void Interrupt() { m_isInterrupted = true; }          // [9]  @ 0x820C9A28
    virtual void ClearInterrupt() { m_isInterrupted = false; }    // [10] @ 0x820C9A38
    virtual bool IsInterrupted() { return m_isInterrupted; }      // [11] @ 0x820C9A48
    // A blend driver has poses for an upright creature and others for one that crouches, ready to play.
    virtual void UseCrouchedPoses() { m_usesCrouchedPoses = true; }     // [12] @ 0x820C9A50
    virtual void UseUprightPoses() { m_usesCrouchedPoses = false; }     // [13] @ 0x820C9A60
    virtual bool UsesCrouchedPoses() { return m_usesCrouchedPoses; }    // [14] @ 0x820C9A70
    /** Fades in from nothing. */
    virtual void RestartFade();                                   // [15] @ 0x820C9A78
    virtual void FadeOut() { m_isFadingIn = false; }              // [16] @ 0x820C9A90
    virtual void FadeIn() { m_isFadingIn = true; }                // [17] @ 0x820C9AA0
    virtual float GetWeight() { return m_weight; }                // [18] @ 0x820C9AB0
    virtual bool IsFadingIn() { return m_isFadingIn; }            // [19] @ 0x820C9AB8
    /** Moves the weight on. */
    virtual void UpdateWeight(float speed, float outWeight, float inWeight);  // [20] @ 0x820C9EC0

    int32_t  m_type;            // +0x04  Type
    uint32_t m_playerIndex;     // +0x08
    bool     m_isActive;        // +0x0C
    float    m_weight;          // +0x10  0: the pose is left alone, 1: full effect
    bool     m_isFadingIn;      // +0x14
    bool     m_isInterrupted;   // +0x15  while a swing hides the target
    bool     m_usesCrouchedPoses;  // +0x16
};

// ---------------------------------------------------------------------------
// Driver that moves bones
// ---------------------------------------------------------------------------

/** Solver of one part of a LookAtRig. */
struct LookAtRigSolver {
    virtual void vfn_0() = 0;
    virtual void vfn_1() = 0;
    virtual void Solve(void* owner, void* source, struct LookAtRigPart* part, float timeStep) = 0;  // [2]

    uint8_t m_unk04[4];      // +0x04
    bool    m_hasNewTarget;  // +0x08
    uint8_t m_pad09[7];      // +0x09
    phVec4  m_rotation;      // +0x10
    phVec4  m_offset;        // +0x20
};

struct LookAtRigPart {
    enum Flags : uint16_t { HAS_TARGET = 1 << 2 };

    phVec4           m_target;    // +0x00
    uint8_t          m_pad10[0x20];  // +0x10
    float            m_weight;    // +0x30
    uint8_t          m_pad34[8];  // +0x34
    uint16_t         m_flags;     // +0x3C  Flags
    LookAtRigSolver* m_solver;    // +0x40
    uint8_t          m_pad44[0x0C];  // +0x44
};

struct LookAtRigSources {
    virtual void  vfn_0() = 0;
    virtual void  vfn_1() = 0;
    virtual void  vfn_2() = 0;
    virtual void* Get(int part) = 0;  // [3]
};

/** What turns the upper body and the head; the original class is not known. */
struct LookAtRig {
    void*             m_owner;      // +0x00
    LookAtRigSources* m_sources;    // +0x04
    LookAtRigPart*    m_parts;      // +0x08  [0] is only given the target, [1] turns
    uint16_t          m_partCount;  // +0x0C
};

/** Limits of the head's joint; the original class is not known. */
struct LookAtJoint {
    uint8_t m_pad00[0x24];  // +0x00
    float   m_unk24;        // +0x24
    float   m_unk28;        // +0x28
    uint8_t m_pad2C[0x38];  // +0x2C
    float   m_unk64;        // +0x64
    float   m_unk68;        // +0x68
};

struct pongSkelLookAtDriver;

/** Turns the eyes. */
struct LookAtEyes {
    enum State : int32_t {
        STATE_START     = 0,
        STATE_FOLLOW    = 1,
        STATE_UNK2      = 2,
        STATE_HOLD      = 3,  // keeps the last rotation
        STATE_FADED_OUT = 4,
        STATE_REST      = 5,  // follows the animation
    };

    void Update(const LookAtTarget* target);  // @ 0x820D5C40
    void UpdateState();                       // @ 0x820D5BE0

    int32_t               m_framesLeft;    // +0x00  until m_isJumpDue is set
    bool                  m_isJumpDue;     // +0x04  for one frame; nothing reads it
    int32_t               m_state;         // +0x08  State
    pongSkelLookAtDriver* m_driver;        // +0x0C
};

/** Turns the head and the upper body. */
struct LookAtHead {
    enum State : int32_t {
        STATE_START     = 0,
        STATE_FOLLOW    = 1,
        STATE_UNK2      = 2,
        STATE_HOLD      = 3,
        STATE_FADED_OUT = 4,
        STATE_REST      = 5,  // follows the animation
    };

    void Update(const LookAtTarget* target);  // @ 0x820D61C8
    void UpdateState();                       // @ 0x820D6148

    int32_t               m_state;   // +0x00  State
    pongSkelLookAtDriver* m_driver;  // +0x04
};

struct LookAtMotion {
    /** For one that was loaded as a resource; part of 0x820D66E8. */
    explicit LookAtMotion(const rage::ResourceMap& map);

    enum State : int32_t {
        STATE_START      = 0,
        STATE_FOLLOW     = 1,
        STATE_UNK2       = 2,
        STATE_HOLD       = 3,
        STATE_STOP       = 4,
        STATE_FADING_OUT = 5,
        STATE_STOPPED    = 6,
    };

    void UpdateState(LookAtTarget* target);  // @ 0x820D6550

    int32_t               m_state;        // +0x00  State
    LookAtEyes            m_eyes;         // +0x04
    LookAtHead            m_head;         // +0x14
    pongSkelLookAtDriver* m_driver;       // +0x1C
    float                 m_fadeOutTime;  // +0x20  must have passed before the driver stops
};

/** Vtable @ 0x820287FC. */
struct pongSkelLookAtDriver : pongLookAtDriver {
    enum Bone { BONE_1 = 1, BONE_NECK = 2, BONE_HEAD = 3, BONE_EYE_A = 8, BONE_EYE_B = 9, BONE_COUNT = 10 };

    /** The skeleton of the creature and the bones that take part. */
    struct Body {
        /** For one that was loaded as a resource. @ 0x820D5280 */
        explicit Body(const rage::ResourceMap& map);

        AnimSkeleton* m_skeleton;           // +0x00
        AnimBone*     m_bones[BONE_COUNT];  // +0x04  Bone
    };


    /** For a driver that was loaded as a resource; part of 0x820C9D98. */
    explicit pongSkelLookAtDriver(const rage::ResourceMap& map);

    void Reset() override;                                      // [1] @ 0x820D54C0
    void UpdateBody(LookAtTarget* target) override;             // [2] @ 0x820D5A78
    void UpdateFace(const LookAtTarget* target) override;       // [3] @ 0x820D5BD0
    void ApplyToFrame(AnimFrame* frame, bool isFace) override;  // [4] @ 0x820D5948
    bool Start(bool isActive) override;                         // [5] @ 0x820D5518
    void Stop() override;                                       // [6] @ 0x820D55B0
    bool IsStopping() override;                                 // [7] @ 0x820D55C8

    /** Keeps the matrices that the animation gave a bone. @ 0x820D55F0 */
    void KeepBoneMatrix(int bone);
    /** Sets the world matrix of a bone, and of the bones up to the head if it is one of them. @ 0x820D5728 */
    void SetBoneMatrix(const phMat44* matrix, int bone);
    /** How much of its largest angle an eye may turn in the direction of a point. @ 0x820D59A8 */
    float GetEyeAngleScale(const phVec4* point, float unused) const;

    bool HasAllBones() const;
    phMat44* GetWorldMatrix(int bone) const;

    LookAtRig*      m_rig;             // +0x18
    LookAtJoint*    m_joint;           // +0x1C
    uint32_t        m_unk20;           // +0x20
    float           m_maxHeadAngle;    // +0x24
    float           m_maxEyeAngle;     // +0x28
    float           m_fadeSpeed;       // +0x2C
    float           m_jointUnk64;      // +0x30  these four are written to the joint
    float           m_jointUnk68;      // +0x34
    float           m_rigWeight;       // +0x38
    float           m_jointUnk24;      // +0x3C
    float           m_jointUnk28;      // +0x40
    uint32_t        m_unk44;           // +0x44
    bool            m_isStartRequested;  // +0x48
    bool            m_isStopRequested;   // +0x49
    LookAtMotion*   m_motion;          // +0x4C
    Body            m_body;            // +0x50
    uint32_t        m_unk7C;           // +0x7C
    phMat44         m_localMatrices[BONE_COUNT];  // +0x80
    phMat44         m_worldMatrices[BONE_COUNT];  // +0x300
};

// ---------------------------------------------------------------------------
// Driver that blends poses
// ---------------------------------------------------------------------------

/** Where a target is on the plane of the poses: -1 to 1 to the right and up. */
struct LookAtAim {
    float x, y;
};

/** How the direction of a target becomes a pose of the body. */
struct LookAtAimRange {
    float m_scaleX;      // +0x00  1: the poses reach 45 degrees
    float m_scaleY;      // +0x04
    float m_offsetX;     // +0x08
    float m_offsetY;     // +0x0C
    float m_highest;     // +0x10  the full range of y is mapped to these two
    float m_lowest;      // +0x14
    float m_neutralY;    // +0x18  y of the pose without effect; 0 leaves y alone
};

/** Vtable @ 0x820285A4. */
struct pongBlendLookAtDriver : pongLookAtDriver {
    /** For a driver that was loaded as a resource. @ 0x820D0790 */
    explicit pongBlendLookAtDriver(const rage::ResourceMap& map);

    ~pongBlendLookAtDriver() override;                          // [0]  @ 0x820D0740 (body 0x820D0A88)
    void Reset() override;                                      // [1]  @ 0x820D0C20
    void UpdateBody(LookAtTarget* target) override;             // [2]  @ 0x820D0DA0
    void UpdateFace(const LookAtTarget* target) override;       // [3]  @ 0x820D10B0
    void ApplyToFrame(AnimFrame* frame, bool isFace) override;  // [4]  @ 0x820D12B0
    bool Start(bool isActive) override;                         // [5]  @ 0x820D16F8
    void Stop() override;                                       // [6]  @ 0x820D1738
    bool IsStopping() override { return m_isStopping; }         // [7]  @ 0x820D1750
    void Interrupt() override;                                  // [9]  @ 0x820D1758
    void UseCrouchedPoses() override { m_uprightTarget = 0.0f; }  // [12] @ 0x820D0C80
    void UseUprightPoses() override { m_uprightTarget = 1.0f; }   // [13] @ 0x820D0C90
    /** No effect at the moment the poses are exchanged. */
    float GetWeight() override;                                 // [18] @ 0x820D0CA0
    void UpdateWeight(float speed, float outWeight, float inWeight) override;  // [20] @ 0x820D0CD0

    /** The frame of reference for the aim: the eyes, or the root's direction, held upright. @ 0x820D1EC0 */
    void GetAimMatrix(phMat44* out, bool isFace) const;
    /** @ 0x820D1770 */
    void CalcAim(LookAtAim* out, const phVec4* target, float scaleX, float scaleY, float offsetX,
                 float offsetY, const phMat44* matrix) const;
    /** For a clip with the frames neutral, right, up, left and down. @ 0x820D18B0 */
    void SampleFivePoses(const LookAtAim* aim, AnimFrame* frame, AnimFrame* scratch, const AnimClip* clip) const;
    /** For a clip with a neutral frame and eight in a circle. @ 0x820D1BB0 */
    void SampleNinePoses(const LookAtAim* aim, AnimFrame* frame, AnimFrame* scratch, const AnimClip* clip) const;

    AnimClip* GetBodyClip() const { return m_usesCrouchedPoses ? m_crouchedBodyClip : m_uprightBodyClip; }
    AnimClip* GetFaceClip() const { return m_usesCrouchedPoses ? m_crouchedFaceClip : m_uprightFaceClip; }
    const LookAtAimRange& GetAimRange() const { return m_usesCrouchedPoses ? m_crouchedRange : m_uprightRange; }
    void ApplyFiltered(AnimFrame* frame, const AnimFrame* pose, const AnimBoneWeightFilter* filter, float weight);
    void OffsetBone(const AnimBone* bone, float angle, float y, float z);

    AnimSkeleton*         m_skeleton;         // +0x18
    AnimBone*             m_referenceBone;    // +0x1C
    AnimBone*             m_bentBones[3];     // +0x20  from the root up; the last one is that of the eyes
    AnimBone*             m_eyeBones[2];      // +0x2C
    float                 m_bentBoneRest[3][2];  // +0x34  y and z
    AnimClip*             m_uprightBodyClip;     // +0x4C
    AnimClip*             m_crouchedBodyClip;    // +0x50
    AnimBoneWeightFilter* m_bodyFilter;       // +0x54
    AnimFrame*            m_bodyFrame;        // +0x58
    AnimFrame*            m_bodyScratch;      // +0x5C
    AnimClip*             m_uprightFaceClip;     // +0x60
    AnimClip*             m_crouchedFaceClip;    // +0x64
    AnimBoneWeightFilter* m_eyeFilterA;       // +0x68
    AnimFrame*            m_eyeFrameA;        // +0x6C
    AnimFrame*            m_eyeScratchA;      // +0x70
    AnimBoneWeightFilter* m_eyeFilterB;       // +0x74
    AnimFrame*            m_eyeFrameB;        // +0x78
    AnimFrame*            m_eyeScratchB;      // +0x7C
    LookAtAim             m_bodyAim;          // +0x80
    LookAtAim             m_eyeAimA;          // +0x88
    LookAtAim             m_eyeAimB;          // +0x90
    uint8_t               m_pad98[0x10];      // +0x98
    bool                  m_unkA8;            // +0xA8  only ever cleared
    uint8_t               m_padA9[0x1F];      // +0xA9
    bool                  m_unkC8;            // +0xC8  only ever cleared
    uint8_t               m_padC9[0x17];      // +0xC9
    float                 m_upright;        // +0xE0  1: poses for upright, 0: for crouched; exchanged at 0.5
    float                 m_uprightTarget;  // +0xE4
    bool                  m_isStopping;       // +0xE8
    float                 m_bodyWeight;       // +0xEC
    float                 m_bodySpeed;        // +0xF0
    LookAtAimRange        m_uprightRange;        // +0xF4
    LookAtAimRange        m_crouchedRange;       // +0x110
    float                 m_faceWeight;       // +0x12C
    float                 m_faceSpeed;        // +0x130
    float                 m_faceScale;        // +0x134
    float                 m_restPitch;        // +0x138
    uint32_t              m_unk13C;           // +0x13C
    float                 m_bendY;            // +0x140
    float                 m_bendZ;            // +0x144
};

// ---------------------------------------------------------------------------
// Controller
// ---------------------------------------------------------------------------

/** Between points the creature looks around, mostly at its opponent or the ball. */
struct LookAtWanderer {
    enum Mode : int32_t {
        MODE_MAIN_TARGET = 0,  // the opponent, or the ball
        MODE_AROUND      = 1,  // some point around the main target
        MODE_AROUND_MORE = 2,  // another one
        MODE_NEAR        = 3,  // the same, but at nearly the height of the main target
        MODE_POINT       = 4,  // a point given by a message
        MODE_COUNT       = 5,
    };

    void Start(bool isCrouched);               // @ 0x820D2200
    void Reset();                              // expanded inline
    void LookAtPoint();                        // @ 0x820D22D8
    void Update();                             // @ 0x820D2610
    int32_t ChooseNextMode(int32_t mode) const;                     // @ 0x820D2730
    int32_t ChoosePosition(phVec4* out, int32_t mode) const;        // @ 0x820D2828
    void ChoosePointAround(phVec4* out, const phMat44* center, float width, float height) const;  // @ 0x820D20B8
    void ChooseDuration();

    int32_t m_playerIndex;      // +0x00
    bool    m_isActive;         // +0x04
    bool    m_isAllowed;        // +0x05  if not, only the main target counts
    bool    m_isCrouched;       // +0x06
    bool    m_isBallTarget;     // +0x07  the main target is the ball, for a server about to serve
    int32_t m_mode;             // +0x08  Mode
    alignas(16) phVec4 m_position;  // +0x10
    float   m_timeLeft;         // +0x20
};

struct pongLookAtController;

/** Reacts to the messages of a match. */
struct LookAtReactions {
    enum Mode : int32_t {
        MODE_OFF        = 0,
        MODE_OPPONENT   = 1,
        MODE_FADED_OUT  = 2,  // while the creature walks or is about to serve
        MODE_BALL       = 3,
    };

    void OnMessage(pongLookAtController* controller, const pongMessage* message);  // @ 0x820D2D70
    void Update(pongLookAtController* controller);                                 // @ 0x820D2AA0

    int32_t m_playerIndex;     // +0x00
    int32_t m_mode;            // +0x04  Mode
    bool    m_isServing;       // +0x08
    bool    m_isCrouched;      // +0x09
};

/** Vtable @ 0x82027AEC. */
struct pongLookAtController : pongMessageSink {
    /** For a controller that was loaded as a resource; part of 0x820C8698. */
    explicit pongLookAtController(const rage::ResourceMap& map) {
        m_reactions.m_playerIndex = -1;
        m_reactions.m_mode = LookAtReactions::MODE_OFF;
        m_reactions.m_isServing = false;
        m_reactions.m_isCrouched = false;
        rage::Relocate(m_driver, map);
        rage::Relocate(m_wanderer, map);
    }

    ~pongLookAtController() override { UnregisterMessageSink(this); }   // [0] @ 0x820C52F0
    void Process(const pongMessage* message) override;                // [1] @ 0x820D28E0

    /** Expanded inline in pongCreature::Reset. */
    void Reset();

    // One update of the pose is UpdateBody, ApplyToFrame, UpdateFace and ApplyToFrame again.
    void UpdateBody();                                 // @ 0x820D2950
    void UpdateFace();                                 // @ 0x820D2A40
    void ApplyToFrame(AnimFrame* frame, bool isFace);  // @ 0x820D28F0

    LookAtTarget      m_target;     // +0x10
    LookAtWanderer*   m_wanderer;   // +0x30  optional
    pongLookAtDriver* m_driver;     // +0x34
    LookAtReactions   m_reactions;  // +0x38
};
