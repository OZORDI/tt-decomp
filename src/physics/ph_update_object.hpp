/**
 * ph_update_object.hpp — phDemoObject and phUpdateObject, the drawable objects
 * that follow a physics instance.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

struct phMat44;

namespace rage {
struct ResourceMap;
}

enum phObjectUpdateMode {
    PH_UPDATE_ADD    = 1,  // Reset adds the instance to the level
    PH_UPDATE_REMOVE = 2,  // Reset removes it
    PH_UPDATE_ACTIVE = 4,  // set when a demo object is created
};

/**
 * phDemoObject  [vtable @ 0x82056C3C], phUpdateObject  [vtable @ 0x82027AC0]
 *
 * The two classes have the same fields and differ only in the deleting
 * destructor in slot 2. The slots are called through m_pVtable, so the methods
 * are not virtual here. Pointers are 32-bit addresses.
 */
struct phDemoObject {
    uint32_t m_pVtable;           // +0x00
    float    m_unk04;             // +0x04  written by the drawable's visibility test
    uint32_t m_lodLevel;          // +0x08  as above, passed to the drawable when drawing
    int32_t  m_unk0C;             // +0x0C  -1
    int32_t  m_updateMode;        // +0x10  phObjectUpdateMode
    uint32_t m_pInstance;         // +0x14  phInst
    uint8_t  m_unk18[8];          // +0x18
    float    m_resetMatrix[16];   // +0x20  given to the instance by Reset
    uint32_t m_pDrawable;         // +0x60
    uint32_t m_pTextureDictionary;  // +0x64
    uint32_t m_pMatrixOverride;   // +0x68  used in place of the instance's matrix
    uint32_t m_pCloth;            // +0x6C  if set, supplies the matrices; what it is is not verified
    float    m_scale[4];          // +0x70  scales the first three matrix rows
    uint32_t m_pFrameMatrices;    // +0x80  one matrix per buffered frame
    uint8_t  m_unk84;             // +0x84
    uint8_t  m_isVisible;         // +0x85  DrawMatrix does nothing when 0
    uint8_t  m_unk86;             // +0x86
    uint8_t  m_unk87[9];          // +0x87

    void Draw(uint32_t pass);                               // [0] @ 0x8227DA08
    void StoreFrameMatrix();                                // [1] @ 0x8227D960
    phDemoObject* DeletingDestructor(uint32_t flags);       // [2] @ 0x8227CF50
    void AddToDrawBucket(bool skipVisibilityTest);          // [4] @ 0x8227D768
    void DrawShadow(void* pass, float scale);               // [5] @ 0x8227D898
    void DrawMatrix(const phMat44* matrix, uint32_t pass);  // [6] @ 0x8227DA40
};
static_assert(sizeof(phDemoObject) == 0x90, "phDemoObject");
static_assert(offsetof(phDemoObject, m_pFrameMatrices) == 0x80, "phDemoObject");

struct phUpdateObject : phDemoObject {
    phUpdateObject* DeletingDestructor(uint32_t flags);     // [2] @ 0x820C41E8
};

/** Slot 3 of both classes @ 0x8227D5B0; the name is used by pong_creature.cpp. */
extern "C" void phUpdateObject_Reset(void* object, void* level, void* simulator);

// In ph_demo_object.cpp
phDemoObject* phDemoObject_Construct(phDemoObject* object);                                 // @ 0x8227CDC8
/** For an object that was loaded as a resource. @ 0x8227DB78 */
void phDemoObject_Restore(phDemoObject* object, const rage::ResourceMap& map);
void phDemoObject_Destruct(phDemoObject* object);                                           // @ 0x8227CFA0
void phDemoObject_SetInstance(phDemoObject* object, void* instance, const phMat44* matrix); // @ 0x8227D150
void phDemoObject_Load(phDemoObject* object, const char* assetFolder);                      // @ 0x8227D220
phDemoObject* phDemoWorld_AddObject(void* world);                                           // @ 0x8227F4C0

extern "C" {
void* CreatePhysicsInstance(void* world, void* instance, void* assetName);  // @ 0x8227F6A8, ph_archetype_mgr.cpp
void* CreateSimplePhysicsInstance(void* world, void* instance);             // @ 0x8227F810
}
