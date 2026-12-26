/**
 * ph_update_object.hpp — phDemoObject and phUpdateObject, the drawable objects
 * that follow a physics instance.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include "game/pong_draw_bucket.hpp"
#include "ph_level.hpp"
#include "rage/animation/anim_frame.hpp"

namespace rage {
struct ResourceMap;
struct phSimulator;
}

enum phObjectUpdateMode {
    PH_UPDATE_ADD    = 1,  // Reset adds the instance to the level
    PH_UPDATE_REMOVE = 2,  // Reset removes it
    PH_UPDATE_ACTIVE = 4,  // set when a demo object is created
};

/**
 * phDemoObject  [vtable @ 0x82056C3C], 0x90 bytes. Pointers in it are 32-bit addresses.
 * Its matrix makes it 16-byte aligned: as the second base of pongCreature it starts at +0x10
 * (0x820C8150, 0x820C8618), right after a first base of 4 bytes.
 */
class alignas(16) phDemoObject : public pongRenderable {
public:
    phDemoObject();                                                          // @ 0x8227CDC8
    /** For an object that was loaded as a resource. @ 0x8227DB78 */
    explicit phDemoObject(const rage::ResourceMap& map);

    void Render(int bucket) override;                                          // [0] @ 0x8227DA08
    void SaveDrawData() override;                                                 // [1] @ 0x8227D960
    virtual ~phDemoObject();                                                 // [2] @ 0x8227CF50 (body 0x8227CFA0)
    virtual void Reset(rage::phLevelNew* level, rage::phSimulator* simulator);  // [3] @ 0x8227D5B0
    virtual void AddToDrawBucket(bool skipVisibilityTest);                   // [4] @ 0x8227D768
    /** The first argument selects the coarse model. */
    virtual void DrawShadow(bool useThirdLod, float scale);                  // [5] @ 0x8227D898
    virtual void DrawMatrix(const phMat44* matrix, int bucket);              // [6] @ 0x8227DA40

    /** Matrix of the root bone. Only for an object with a skeleton. */
    const phMat44* GetRootBoneMatrix() const {
        const AnimLocalBone& root = *phGuestPtr<AnimSkeleton>(m_pSkeleton)->m_localBones;
        return reinterpret_cast<const phMat44*>(&root.m_skeleton->m_boneMatrices[root.m_boneIndex]);
    }

    void SetInstance(rage::phInst* instance, const phMat44* matrix);                 // @ 0x8227D150
    /** Gives the object an archetype and a place. An object without an instance gets a new one. @ 0x8227D040 */
    void SetArchetype(rage::phArchetype* archetype, const phMat44* matrix);
    void Load(const char* assetFolder);                                      // @ 0x8227D220

    // The visibility test of the drawable writes m_sortKey and m_unk08, which is
    // the level of detail that is passed on for drawing.
    int32_t  m_updateMode;        // +0x10  phObjectUpdateMode
    uint32_t m_pInstance = 0;     // +0x14  phInst
    uint8_t  m_paddingAfterInstance[8];  // +0x18
    phMat44  m_resetMatrix = {};  // +0x20  given to the instance by Reset
    uint32_t m_pDrawable = 0;     // +0x60
    uint32_t m_pTextureDictionary = 0;  // +0x64
    uint32_t m_pMatrixOverride = 0;     // +0x68  used in place of the instance's matrix
    uint32_t m_pSkeleton = 0;     // +0x6C  optional AnimSkeleton, then its bones are drawn; named by its layout
    float    m_scale[4] = {1.0f, 1.0f, 1.0f, 1.0f};  // +0x70  scales the first three matrix rows
    uint32_t m_pFrameMatrices;    // +0x80  one matrix per buffered frame
    uint8_t  m_isOwnedByWorld = 1;  // +0x84
    uint8_t  m_isVisible = 1;     // +0x85  DrawMatrix does nothing when 0
    uint8_t  m_ownsInstance = 1;  // +0x86
    uint8_t  m_paddingAfterOwnsInstance[9];  // +0x87
};
PH_CHECK_OFFSET32(phDemoObject, m_updateMode, 0x10);
PH_CHECK_OFFSET32(phDemoObject, m_pFrameMatrices, 0x80);
static_assert(sizeof(void*) != 4 || sizeof(phDemoObject) == 0x90, "phDemoObject");

/** phUpdateObject  [vtable @ 0x82027AC0]: a demo object that is told about the steps of the world. */
class phUpdateObject : public phDemoObject {
public:
    phUpdateObject() = default;
    explicit phUpdateObject(const rage::ResourceMap& map) : phDemoObject(map) {}
    ~phUpdateObject() override = default;   // [2] @ 0x820C41E8

    /** After a step of the simulation. */
    virtual void FinishUpdate() {}          // [7] @ 0x8240E6D0, shared code
    /** At the start of a frame. */
    virtual void BeginUpdate() {}           // [8] @ 0x8240E6D0, shared code
};

phDemoObject* phDemoWorld_AddObject(void* world);                           // @ 0x8227F4C0

extern "C" {
void* CreatePhysicsInstance(void* world, rage::phInst* instance, void* assetName);  // @ 0x8227F6A8, ph_archetype_mgr.cpp
void* CreateSimplePhysicsInstance(void* world, rage::phInst* instance);          // @ 0x8227F810
}
