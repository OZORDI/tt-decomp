/**
 * fx_body_springs.hpp — parts of a player's body and clothes that move on springs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "physics/ph_archetype.hpp"
#include "physics/ph_collider.hpp"
#include "physics/ph_inst_behavior.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"

namespace rage {

struct phMorphGeometry;

/**
 * rage::phSpringAninmatedAttachment [vtable @ 0x8206AD20]; the name is the
 * original's. Pulls an instance to a point that the animation moves.
 */
class phSpringAninmatedAttachment : public phInstBehavior {
public:
    /** For an object in a resource file. @ 0x823824B0 */
    explicit phSpringAninmatedAttachment(const ResourceMap& map);

    void Reset() override;                            // [1] @ 0x82382548
    bool GetReservedAfterReset() override { return true; }  // [2] shared
    void Update(float timeStep) override;             // [5] @ 0x82421B98
    bool AcceptsImpacts(phImpactList*, phInstBehavior*) override { return false; }    // [6] shared
    bool CanActivate() const override { return false; }  // [7] shared

    alignas(16) phVec4 m_lastTarget;    // +0x10
    phVec4   m_attachPoint;      // +0x20  in the instance
    phVec4   m_target;           // +0x30
    float    m_stiffness;        // +0x40
    float    m_restLength;       // +0x44
    float    m_damping;          // +0x48
    uint8_t  m_padding[4];       // +0x4C  as a member, or a derived class could begin here
};
static_assert(sizeof(void*) != 4 || sizeof(phSpringAninmatedAttachment) == 0x50, "phSpringAninmatedAttachment");

} // namespace rage

/** fxBoobSpring [vtable @ 0x8206AD50]. The other functions are those of the base. */
class fxBoobSpring : public rage::phSpringAninmatedAttachment {
public:
    explicit fxBoobSpring(const rage::ResourceMap& map) : phSpringAninmatedAttachment(map) {}

    /** The instance goes to where it hangs from the target. */
    void Reset() override;                            // [1] @ 0x823838B0
};

/** fxBoobs [vtable @ 0x8206AD80]. A spring that changes the shape of a mesh. pongPlayer +0x181C. */
class fxBoobs : public rage::datBase {
public:
    /** For an object in a resource file. @ 0x82382630 */
    explicit fxBoobs(const rage::ResourceMap& map);
    ~fxBoobs() override;                              // [0] @ 0x823825A8

    void Update();                                    // @ 0x823827D8
    void Reset();                                     // @ 0x82382AE8

    uint8_t  m_reservedAtStart[0x0C];  // +0x04  not used by the code, purpose unknown
    phVec4   m_shift;            // +0x10  from where the animation has them, -1 to 1
    phVec4   m_offset;           // +0x20  in the bone
    fxBoobSpring* m_pSpring;     // +0x30  owned
    rage::phArchetypeDamp* m_pArchetype;    // +0x34
    rage::phCollider* m_pCollider;          // +0x38
    void*    m_pReservedAfterCollider;  // +0x3C  only relocated, purpose unknown
    rage::phMorphGeometry* m_pMesh;    // +0x40  five shapes
    phMat44* m_pBoneMatrix;      // +0x44
    void*    m_pReservedAfterBoneMatrix;  // +0x48  only relocated, purpose unknown
    float    m_shiftScale;       // +0x4C
    uint8_t  m_reservedAfterShiftScale[0x10];  // +0x50  purpose unknown
    float    m_backWeight;       // +0x60  of the fifth shape
    uint8_t  m_reservedAfterBackWeight[0x40];  // +0x64  purpose unknown
    bool     m_isReset;          // +0xA4  the next Update begins with a Reset

private:
    float* Weights() const;
};

/** fxBoneSpringAnimSpring [vtable @ 0x8206ADD4], 0xE4 bytes or more. Mixes poses by where its instance is. */
class fxBoneSpringAnimSpring : public rage::phSpringAninmatedAttachment {
public:
    enum Pose { REST, PLUS_Y, PLUS_X, MINUS_Y, MINUS_X, MINUS_Z, PLUS_Z };

    /** For an object in a resource file. @ 0x82383428 */
    explicit fxBoneSpringAnimSpring(const rage::ResourceMap& map);
    ~fxBoneSpringAnimSpring() override;               // [0] @ 0x823836C8, body @ 0x82383738

    void Reset() override;                            // [1] the code of fxBoobSpring::Reset, kept only once
    void Update(float timeStep) override;             // [5] @ 0x82383BF8

    rage::phArchetypeDamp* m_pArchetype;    // +0x50
    rage::phCollider* m_pCollider;          // +0x54
    void*    m_pReservedAfterCollider;  // +0x58  only relocated, purpose unknown
    void*    m_pReservedBeforeFrames;  // +0x5C  only relocated, purpose unknown
    atArray<AnimFrame>  m_ownFrames;    // +0x60
    atArray<AnimFrame*> m_frames;       // +0x68
    atArray<float>      m_weights;      // +0x70  of the frames
    atArray<int32_t>    m_poses;        // +0x78  by Pose: index of the frame
    AnimFrame m_pose;            // +0x80
    phMat44* m_pBoneMatrix;      // +0x90
    uint8_t  m_reservedAfterBoneMatrix[0x1C];  // +0x94  purpose unknown
    phVec4   m_shift;            // +0xB0  -1 to 1
    phVec4   m_offset;           // +0xC0  in the bone
    float    m_dampingLinearV;   // +0xD0  damping by the speed, for the archetype
    float    m_shiftScale;       // +0xD4
    uint8_t  m_reservedBeforeAxes[4];  // +0xD8  purpose unknown
    bool     m_hasAxis[3];       // +0xDC  x, y and z change the pose
    void*    m_pReservedAtEnd;   // +0xE0  only relocated, purpose unknown
};
PH_CHECK_OFFSET32(fxBoneSpringAnimSpring, m_pArchetype, 0x50);
PH_CHECK_OFFSET32(fxBoneSpringAnimSpring, m_pose, 0x80);
PH_CHECK_OFFSET32(fxBoneSpringAnimSpring, m_pReservedAtEnd, 0xE0);

/** fxBoneSpringAnim [vtable @ 0x8206ADC8]. Springs that come and go together. pongPlayer +0x1814. */
class fxBoneSpringAnim : public rage::datBase {
public:
    /** For an object in a resource file. @ 0x82383A70 */
    explicit fxBoneSpringAnim(const rage::ResourceMap& map);
    ~fxBoneSpringAnim() override;                     // [0] @ 0x823839E0

    void AddToSimulator();                            // @ 0x82383B78
    void Update();                                    // @ 0x82383C58
    void UpdateAmount();                              // @ 0x82384438
    void Reset();                                     // @ 0x82384510
    float GetAmount() const { return m_isConstant ? 1.0f : m_amount; }    // @ 0x82383718

    atArray<fxBoneSpringAnimSpring*> m_springs;       // +0x04
    AnimSkeleton* m_pSkeleton;   // +0x0C
    uint8_t  m_reservedAfterSkeleton[0x20];  // +0x10  purpose unknown
    float    m_amount;           // +0x30  0 to 1
    uint8_t  m_section;          // +0x34  non-zero moves the amount to 1, zero to 0
    float    m_duration;         // +0x38  seconds
    uint8_t  m_reached;          // +0x3C  section whose goal has been reached
    bool     m_isConstant;       // +0x3D  the amount is always 1
    bool     m_isReset;          // +0x3E  the next Update begins with a Reset of the springs

private:
    void UpdateSpring(fxBoneSpringAnimSpring* spring);
    float SetAxisWeights(fxBoneSpringAnimSpring* spring, float shift, fxBoneSpringAnimSpring::Pose positive,
                         fxBoneSpringAnimSpring::Pose negative);
};
static_assert(sizeof(void*) != 4 || sizeof(fxBoneSpringAnim) == 0x40, "fxBoneSpringAnim");
