#include "sg_physical.hpp"

#include "physics/ph_update_object.hpp"

struct pongDrawBucketManager;
/** @ 0x822278D8, in pong_render.cpp */
void pongDrawBucket_AddEntry(pongDrawBucketManager* manager, void* renderable, uint32_t bucketMask);

extern "C" {
void*    CreatePhysicsInstance(void* physics, void* source, void* name);  // @ 0x8227F6A8
void*    CreateSimplePhysicsInstance(void* physics, void* source);        // @ 0x8227F810
extern void* g_physicsSystem;    // @ 0x82606568
extern void* g_pCameraMgr;       // @ 0x8260641C, the camera machine
extern void* g_pDrawBucketManager;  // @ 0x826064F4
}

/** The parts of the physics instance used for drawing. */
struct sgInstanceLayout {
    uint8_t  m_unk00[0x14];
    uint32_t m_unk14;      // +0x14  its matrix is at +0x10
    uint8_t  m_unk18[0x48];
    uint32_t m_pDrawable;  // +0x60
    uint8_t  m_unk64[4];
    uint32_t m_pMatrix;    // +0x68  used instead of m_unk14 if set
    uint32_t m_unk6C;      // +0x6C  if set, leads to a matrix array and an index
};
PH_CHECK_OFFSET(sgInstanceLayout, m_pDrawable, 0x60);
PH_CHECK_OFFSET(sgInstanceLayout, m_unk6C, 0x6C);

static uint32_t ReadWord(uint32_t address, uint32_t offset) {
    return *reinterpret_cast<const uint32_t*>(phGuestPtr<const uint8_t>(address) + offset);
}

static uint32_t ToGuest(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

static uint32_t GetDrawMatrix(const sgInstanceLayout* instance) {
    if (instance->m_unk6C != 0) {
        const uint32_t part = ReadWord(instance->m_unk6C, 0x0C);
        return ReadWord(ReadWord(part, 0x40), 0x14) + ReadWord(part, 0x44) * sizeof(phMat44);
    }
    return instance->m_pMatrix != 0 ? instance->m_pMatrix : instance->m_unk14 + 0x10;
}

/**
 * @ 0x823D9208 | size: 0x130
 * Queues the renderable for drawing if its drawable passes the visibility
 * test (slot 9). Slot 10 of the drawable gives the draw buckets.
 */
void sgPhysicalObject_Draw(void* self) {
    sgPhysicalObjectLayout* object = static_cast<sgPhysicalObjectLayout*>(self);
    const sgInstanceLayout* instance = phGuestPtr<const sgInstanceLayout>(object->m_pInstance);
    if (instance->m_pDrawable == 0) {
        return;
    }

    uint8_t byteResult = 0;
    float floatResult = 0.0f;
    const uint32_t view = *reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(g_pCameraMgr) + 0x28);
    const uint32_t viewData = ReadWord(ReadWord(view, 0x2C), 0x98);
    void* renderable = &object->m_pRenderableVtable;

    if (phGuestVCall<9, int, uint32_t, uint32_t, uint8_t*, float*>(phGuestPtr(instance->m_pDrawable),
                                                                   GetDrawMatrix(instance), viewData, &byteResult,
                                                                   &floatResult) != 0) {
        object->m_unk64 = floatResult;
        object->m_unk68 = byteResult;
        const uint32_t drawable = phGuestPtr<const sgInstanceLayout>(object->m_pInstance)->m_pDrawable;
        const uint32_t bucketMask = phGuestVCall<10, uint32_t>(phGuestPtr(drawable));
        pongDrawBucket_AddEntry(static_cast<pongDrawBucketManager*>(g_pDrawBucketManager), renderable, bucketMask);
    } else if (!object->m_unk70) {
        phGuestVCall<1>(renderable);
    }
}

/** @ 0x823D9368 | size: 0x14. What the instance does there is not known. */
void sgPhysicalObject_CallInstanceSlot5(void* self) {
    phGuestVCall<5>(phGuestPtr(static_cast<sgPhysicalObjectLayout*>(self)->m_pInstance));
}

/** @ 0x823D98C0 | size: 0x7C */
void sgPhysicalObject_CreateInstance(void* self) {
    sgPhysicalObjectLayout* object = static_cast<sgPhysicalObjectLayout*>(self);
    void* source = phGuestPtr(object->m_unk74);
    void* name = phGuestPtr(object->m_base.m_pName);
    if (object->m_unk72) {
        object->m_pInstance = ToGuest(CreatePhysicsInstance(g_physicsSystem, source, name));
        object->m_unk78 = ReadWord(object->m_unk74, 4);
    } else {
        void* instance = CreateSimplePhysicsInstance(g_physicsSystem, source);
        object->m_pInstance = ToGuest(instance);
        phDemoObject_Load(static_cast<phDemoObject*>(instance), static_cast<const char*>(name));
    }
}
