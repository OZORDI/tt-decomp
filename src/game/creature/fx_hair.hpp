/**
 * fx_hair.hpp - hair that hangs from the head and swings, such as a ponytail
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

#include <cstdint>

struct crBoneData;
namespace rage {
struct crAnimFrame;
}
using rage::crAnimFrame;
struct AnimLocalBone;
struct AnimSkeleton;
struct pongCreature;
namespace rage {
struct phClothTopology;
struct phVerletCloth;
}

/**
 * A strand of bones that follows a simulated tube of cloth. The tube consists
 * of rings of three points: one that is fixed to the head and one for each bone.
 */
class fxHair : public rage::datBase {  // vtable @ 0x82030034
public:
    /** One bone of the strand; the first one is fixed to the head. */
    struct Segment {
        phMat44*       m_boneMatrix;  // +0x00  in the pose of the skeleton
        AnimLocalBone* m_localBone;   // +0x04
        float          m_stiffness;   // +0x08  how far the ring returns to its rest position in one step, 0 to 1
        uint8_t        m_paddingAfterStiffness[4];  // +0x0C
        char           m_boneName[4]; // +0x10  as long as it needs to be
    };

    /** For an object that was loaded as a resource. @ 0x820FEB38 */
    explicit fxHair(const rage::ResourceMap& map);
    ~fxHair() override;  // [0] @ 0x820FEAE8 (body 0x820FEE58)

    /** Looks up the bones in the skeleton of a creature. @ 0x820FF078 */
    void Init(const pongCreature* creature);
    /** Moves all points to their rest positions. @ 0x820FF188 */
    void Reset();
    /** Moves the points for one frame. @ 0x820FF260 */
    void Update();
    /** Puts the bones where the points are. @ 0x820FF748 */
    void UpdateBones();

    atArray<Segment*>  m_segments;            // +0x04
    atArray<phVec4>    m_restPoints;          // +0x0C  relative to the first bone
    atArray<uint32_t>  m_reservedLists[2];    // +0x14  only restored and freed, purpose unknown
    crBoneData*          m_parentBone;          // +0x24  above the first one
    phMat44*           m_parentMatrix;        // +0x28  of that bone, in the pose of the skeleton
    AnimLocalBone*     m_parentLocalBone;     // +0x2C
    const phMat44*     m_pTurnMatrices[2];    // +0x30  the head is turned by how these differ from m_restTurnMatrices
    uint8_t            m_paddingAfterTurnMatrices[8];  // +0x38
    phMat44            m_restTurnMatrices[2];  // +0x40
    phMat44            m_turnedRootMatrix;    // +0xC0  of the first bone, as Update leaves it
    phMat44            m_turnedParentMatrix;  // +0x100
    rage::phVerletCloth* m_simulation;          // +0x140
    rage::phClothTopology* m_topology;        // +0x144  of the simulation
    float              m_turnScale;           // +0x148
    float              m_turnAbsoluteScale;   // +0x14C
    float              m_turnOffset;          // +0x150
    bool               m_isRigid;             // +0x154  the points start each step at rest
};

/** All the hair of a character. */
class fxHairGroup : public rage::datBase {  // vtable @ 0x82030040
public:
    /** For an object that was loaded as a resource. @ 0x820FFBD8 */
    explicit fxHairGroup(const rage::ResourceMap& map);
    ~fxHairGroup() override;  // [0] @ 0x820FEA98 (body 0x820FFCA8)

    /**
     * Poses the bones of the hair. The frame then gets the result, so that
     * later uses of the frame keep it. @ 0x820FFDC0
     */
    void UpdatePose(crAnimFrame* frame, AnimSkeleton* skeleton);

    uint8_t           m_paddingAtStart[0x20];  // +0x04
    atArray<fxHair*>  m_hairs;        // +0x24
};
