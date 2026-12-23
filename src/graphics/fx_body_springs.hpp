/**
 * fx_body_springs.hpp — parts of a player's body and clothes that move on springs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The objects come out of the resource file of a character and keep the
 * original layout: pointers are 32-bit addresses.
 */
#pragma once

#include <cstdint>

#include "physics/ph_bound_layout.hpp"

namespace rage {

class datResourceMap;

/** The fields of rage::phInst that are used here. */
struct phSpringInst {
    uint32_t m_pVtable;          // +0x00
    uint32_t m_pArchetype;       // +0x04
    uint16_t m_levelIndex;       // +0x08  0xFFFF outside the level
    uint8_t  m_unk0A[6];         // +0x0A
    phMat44  m_matrix;           // +0x10
};

/**
 * rage::phSpringAninmatedAttachment [vtable @ 0x8206AD20]; the name is the
 * original's. Pulls an instance to a point that the animation moves.
 */
struct phSpringAninmatedAttachment {
    uint32_t m_pVtable;          // +0x00
    uint32_t m_pInst;            // +0x04
    uint8_t  m_unk08[8];         // +0x08
    phVec4   m_lastTarget;       // +0x10
    phVec4   m_attachPoint;      // +0x20  in the instance
    phVec4   m_target;           // +0x30
    float    m_stiffness;        // +0x40
    float    m_restLength;       // +0x44
    float    m_damping;          // +0x48
    uint8_t  m_unk4C[4];         // +0x4C

    phSpringAninmatedAttachment* PlaceResource(const datResourceMap* map);  // @ 0x823824B0
    phSpringAninmatedAttachment* DeletingDestructor(uint32_t flags);  // [0] @ 0x82382560
    void Reset();                                     // [1] @ 0x82382548
    void Update(float timeStep);                      // [5] @ 0x82421B98

    phSpringInst* Inst() const { return phGuestPtr<phSpringInst>(m_pInst); }
};
static_assert(sizeof(phSpringAninmatedAttachment) == 0x50, "phSpringAninmatedAttachment");

} // namespace rage

/** fxBoobSpring [vtable @ 0x8206AD50]. The three other slots are those of the base. */
struct fxBoobSpring : rage::phSpringAninmatedAttachment {
    /** The instance goes to where it hangs from the target. */
    void Reset();                                     // [1] @ 0x823838B0
};

/** fxBoobs [vtable @ 0x8206AD80]. A spring that changes the shape of a mesh. pongPlayer +0x181C. */
struct fxBoobs {
    uint32_t m_pVtable;          // +0x00
    uint8_t  m_unk04[0x0C];      // +0x04
    phVec4   m_shift;            // +0x10  from where the animation has them, -1 to 1
    phVec4   m_offset;           // +0x20  in the bone
    uint32_t m_pSpring;          // +0x30  fxBoobSpring
    uint32_t m_pArchetype;       // +0x34  rage::phArchetypeDamp
    uint32_t m_pCollider;        // +0x38
    uint32_t m_unk3C;            // +0x3C  an address
    uint32_t m_pMesh;            // +0x40  rage::phMorphGeometry, five shapes
    uint32_t m_pBoneMatrix;      // +0x44
    uint32_t m_unk48;            // +0x48  an address
    float    m_shiftScale;       // +0x4C
    uint8_t  m_unk50[0x10];      // +0x50
    float    m_backWeight;       // +0x60  of the fifth shape
    uint8_t  m_unk64[0x40];      // +0x64
    uint8_t  m_isReset;          // +0xA4

    fxBoobs* PlaceResource(const rage::datResourceMap* map);  // @ 0x82382630
    fxBoobs* DeletingDestructor(uint32_t flags);      // [0] @ 0x823825A8
    void Update();                                    // @ 0x823827D8
    void Reset();                                     // @ 0x82382AE8

private:
    float* Weights() const;
};
PH_CHECK_OFFSET(fxBoobs, m_isReset, 0xA4);

/** fxBoneSpringAnimSpring [vtable @ 0x8206ADD4], 0xE4 bytes or more. Mixes poses by where its instance is. */
struct fxBoneSpringAnimSpring : fxBoobSpring {
    enum Pose { REST, PLUS_Y, PLUS_X, MINUS_Y, MINUS_X, MINUS_Z, PLUS_Z };
    template <class T> struct Array {
        uint32_t m_pData;        // +0x00
        uint16_t m_count;        // +0x04
        uint16_t m_capacity;     // +0x06

        T& operator[](int index) const { return phGuestPtr<T>(m_pData)[index]; }
    };

    uint32_t m_pArchetype;       // +0x50  rage::phArchetypeDamp
    uint32_t m_pCollider;        // +0x54
    uint32_t m_unk58;            // +0x58  an address
    uint32_t m_unk5C;            // +0x5C  an address
    Array<uint32_t> m_ownFrames;  // +0x60  AnimFrame, 0x10 bytes each
    Array<uint32_t> m_frames;    // +0x68  AnimFrame pointers
    Array<float>    m_weights;   // +0x70  of the frames
    Array<int32_t>  m_poses;     // +0x78  by Pose: index of the frame
    struct Frame {
        uint32_t m_pVtable;
        uint32_t m_unk04;
        Array<uint32_t> m_dofs;  // AnimDof pointers
    } m_pose;                    // +0x80
    uint32_t m_pBoneMatrix;      // +0x90
    uint8_t  m_unk94[0x1C];      // +0x94
    phVec4   m_shift;            // +0xB0  -1 to 1
    phVec4   m_offset;           // +0xC0  in the bone
    float    m_unkD0;            // +0xD0  goes to the damping of the archetype
    float    m_shiftScale;       // +0xD4
    uint8_t  m_unkD8[4];         // +0xD8
    uint8_t  m_hasAxis[3];       // +0xDC  x, y and z change the pose
    uint8_t  m_unkDF;            // +0xDF
    uint32_t m_unkE0;            // +0xE0  an address

    fxBoneSpringAnimSpring* PlaceResource(const rage::datResourceMap* map);  // @ 0x82383428
    void Destruct();                                  // @ 0x82383738
    fxBoneSpringAnimSpring* DeletingDestructor(uint32_t flags);  // [0] @ 0x823836C8
    void Update(float timeStep);                      // [5] @ 0x82383BF8
};
PH_CHECK_OFFSET(fxBoneSpringAnimSpring, m_unkE0, 0xE0);

/** fxBoneSpringAnim [vtable @ 0x8206ADC8]. Springs that come and go together. pongPlayer +0x1814. */
struct fxBoneSpringAnim {
    uint32_t m_pVtable;          // +0x00
    uint32_t m_pSprings;         // +0x04  array of fxBoneSpringAnimSpring pointers
    uint16_t m_springCount;      // +0x08
    uint16_t m_springCapacity;   // +0x0A
    uint32_t m_pSkeleton;        // +0x0C
    uint8_t  m_unk10[0x20];      // +0x10
    float    m_amount;           // +0x30  0 to 1
    uint8_t  m_section;          // +0x34  non-zero moves the amount to 1, zero to 0
    uint8_t  m_unk35[3];         // +0x35
    float    m_duration;         // +0x38  seconds
    uint8_t  m_reached;          // +0x3C  section whose goal has been reached
    uint8_t  m_isConstant;       // +0x3D  the amount is always 1
    uint8_t  m_isReset;          // +0x3E

    fxBoneSpringAnim* PlaceResource(const rage::datResourceMap* map);  // @ 0x82383A70
    fxBoneSpringAnim* DeletingDestructor(uint32_t flags);  // [0] @ 0x823839E0
    void AddToSimulator();                            // @ 0x82383B78
    void Update();                                    // @ 0x82383C58
    void UpdateAmount();                              // @ 0x82384438
    void Reset();                                     // @ 0x82384510
    float GetAmount() const { return m_isConstant ? 1.0f : m_amount; }    // @ 0x82383718

    fxBoneSpringAnimSpring* Spring(int index) const {
        return phGuestPtr<fxBoneSpringAnimSpring>(phGuestPtr<uint32_t>(m_pSprings)[index]);
    }

private:
    void UpdateSpring(fxBoneSpringAnimSpring* spring);
    float SetAxisWeights(fxBoneSpringAnimSpring* spring, float shift, fxBoneSpringAnimSpring::Pose positive,
                         fxBoneSpringAnimSpring::Pose negative);
};
PH_CHECK_OFFSET(fxBoneSpringAnim, m_isReset, 0x3E);
