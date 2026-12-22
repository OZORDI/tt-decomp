/**
 * cloth.cpp — destructors of the cloth classes and the behaviour that makes a
 * verlet cloth follow and collide with physics instances.
 *
 * Free functions over partial guest layouts: the class declarations in
 * ph_soft_body.hpp have no fields and unnamed slots. The older cloth.hpp is no
 * longer included; it declared conflicting versions of the same classes.
 */

#include "ph_bound_layout.hpp"

extern "C" void rage_free(void* memory);                     // @ 0x820C00C0
extern "C" void pongCreatureInst_Cleanup(void* instance);    // @ 0x822C8FD0, destroys a phInst
extern "C" void nop_8240E6D0(const char* format, ...);

/** @ 0x82341A50, @ 0x823405A8. Not decompiled; what they do to the cloth is not known. */
void phCloth_CollideWithObjects(void* cloth, void* instances, void* colliders);
void phCloth_FinishUpdate(void* cloth);

/** @ 0x822C5D78. Not decompiled. Called whenever an instance has been moved. */
void phLevel_UpdateInstance(void* level, float previousRadius, uint16_t levelIndex);
extern void* lbl_826065E4;  // @ 0x826065E4, the physics level

/** RAGE's growable array header. */
struct clothArray {
    uint32_t m_pElements;  // +0x00
    uint16_t m_count;      // +0x04
    uint16_t m_capacity;   // +0x06
};

/** Vtable 0x82079010. */
struct clothBehaviorLayout {
    uint32_t   m_pVtable;    // +0x00
    uint32_t   m_pInstance;  // +0x04  the instance that carries the cloth
    uint32_t   m_pCloth;     // +0x08
    uint8_t    m_collides;   // +0x0C  0: contacts are ignored
    uint8_t    m_unk0D[3];
    clothArray m_instances;  // +0x10  instances touching the cloth this frame
    clothArray m_colliders;  // +0x18  the matching second pointer of the contact, or null
};
PH_CHECK_OFFSET(clothBehaviorLayout, m_instances, 0x10);
static_assert(sizeof(clothBehaviorLayout) == 0x20, "clothBehaviorLayout");

/** The parts of a cloth read here. The sphere encloses the cloth. */
struct clothLayout {
    uint8_t m_unk000[0x120];
    phVec4  m_centre;      // +0x120
    phVec4  m_radius;      // +0x130  x is used
};
PH_CHECK_OFFSET(clothLayout, m_centre, 0x120);

/** The parts of a phInst read here. */
struct clothInstLayout {
    uint32_t m_pVtable;     // +0x00
    uint32_t m_pArchetype;  // +0x04  its bound is at +0x0C
    uint16_t m_levelIndex;  // +0x08
    uint8_t  m_unk0A[6];
    phMat44  m_matrix;      // +0x10
};
PH_CHECK_OFFSET(clothInstLayout, m_matrix, 0x10);

static void* GetBound(const clothInstLayout* instance) {
    return phGuestPtr(phGuestPtr<const uint32_t>(instance->m_pArchetype)[3]);
}

static void ClearArray(clothArray* array) {
    if (array->m_capacity == 0) {
        array->m_pElements = 0;
    }
    array->m_count = 0;
}

static void FreeArray(const clothArray* array) {
    if (array->m_capacity != 0) {
        rage_free(phGuestPtr(array->m_pElements));
    }
}

static void Append(clothArray* array, uint32_t value) {
    phGuestPtr<uint32_t>(array->m_pElements)[array->m_count++] = value;
}

static void* FreeIfRequested(void* self, uint32_t flags) {
    if (flags & 1) {
        rage_free(self);
    }
    return self;
}

// ── phClothVerletBehavior ───────────────────────────────────────────────────

/** @ 0x82421F70 | size: 0x68. The base vtable is left installed. */
void phClothVerletBehavior_Destructor(void* self) {
    clothBehaviorLayout* behavior = phLayout<clothBehaviorLayout>(self);
    behavior->m_pVtable = 0x82079010;
    FreeArray(&behavior->m_colliders);
    FreeArray(&behavior->m_instances);
    behavior->m_pVtable = 0x82065080;
}

/** Slot 0. @ 0x82421F20 | size: 0x50 */
void* phClothVerletBehavior_ScalarDtor(void* self, uint32_t flags) {
    phClothVerletBehavior_Destructor(self);
    return FreeIfRequested(self, flags);
}

/** Slot 1. Forgets the contacts. @ 0x823D7C50 | size: 0x40 */
void phClothVerletBehavior_Reset(void* self) {
    clothBehaviorLayout* behavior = phLayout<clothBehaviorLayout>(self);
    ClearArray(&behavior->m_instances);
    ClearArray(&behavior->m_colliders);
}

/**
 * Slot 5 @ 0x82421FD8 | size: 0x188
 *
 * Updates the cloth against the instances collected since the last call, then
 * moves its own instance to the cloth's centre (without rotation) and gives
 * the instance's bound the cloth's radius.
 */
void phClothVerletBehavior_Update(void* self) {
    clothBehaviorLayout* behavior = phLayout<clothBehaviorLayout>(self);
    const float previousRadius = phGuestPtr<const clothLayout>(behavior->m_pCloth)->m_radius.x;

    phCloth_CollideWithObjects(phGuestPtr(behavior->m_pCloth), &behavior->m_instances, &behavior->m_colliders);
    phCloth_FinishUpdate(phGuestPtr(behavior->m_pCloth));
    phClothVerletBehavior_Reset(self);

    const clothLayout* cloth = phGuestPtr<const clothLayout>(behavior->m_pCloth);
    clothInstLayout* instance = phGuestPtr<clothInstLayout>(behavior->m_pInstance);
    const float radius = cloth->m_radius.x;
    // w of the axes is not set in the original.
    instance->m_matrix = {
        {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, cloth->m_centre}};

    void* bound = GetBound(instance);
    *reinterpret_cast<float*>(static_cast<uint8_t*>(bound) + 0x08) = radius;
    *reinterpret_cast<phVec4*>(static_cast<uint8_t*>(bound) + 0x70) = phSplat(radius);
    phGuestVCall<37>(bound);  // recalculate extents
    const phVec4 zero = phSplat(0.0f);  // @ 0x82606750
    phGuestVCall<6, void, const phVec4*>(bound, &zero);  // set centroid offset

    phLevel_UpdateInstance(lbl_826065E4, previousRadius, instance->m_levelIndex);
}

/** A pair of touching instances; only what the next function reads. */
struct clothContactLayout {
    uint32_t m_entryCount;         // +0x0000  0xB0-byte entries, starting at +0xB0
    uint8_t  m_unk0004[0x42A4];
    uint32_t m_colliders[2];       // +0x42A8
    uint32_t m_instances[2];       // +0x42B0  null: taken from the last entry
};
PH_CHECK_OFFSET(clothContactLayout, m_instances, 0x42B0);

/**
 * Slot 6 @ 0x82422160 | size: 0x15C
 *
 * Records the other party of a contact for the next update. Its bound is told
 * through slots 1 (with 1) and 3 (with +0xA0 of the collider). The original
 * does not check for a null collider here; nor does this.
 */
void phClothVerletBehavior_AddContact(void* self, const void* contactPtr) {
    clothBehaviorLayout* behavior = phLayout<clothBehaviorLayout>(self);
    const clothContactLayout* contact = static_cast<const clothContactLayout*>(contactPtr);
    if (!behavior->m_collides) {
        return;
    }

    const uint32_t* lastEntry = reinterpret_cast<const uint32_t*>(static_cast<const uint8_t*>(contactPtr) +
                                                                  contact->m_entryCount * 0xB0);
    uint32_t other = contact->m_instances[0] != 0 ? contact->m_instances[0] : lastEntry[0];
    if (other == behavior->m_pInstance) {
        other = contact->m_instances[1] != 0 ? contact->m_instances[1] : lastEntry[1];
    }

    uint32_t collider = 0;
    if (other == contact->m_instances[0]) {
        collider = contact->m_colliders[0];
    } else if (other == contact->m_instances[1]) {
        collider = contact->m_colliders[1];
    }

    if (behavior->m_instances.m_count >= 255) {
        nop_8240E6D0("max collision objects exceeded for cloth");
        return;
    }

    uint8_t* colliderObject = phGuestPtr<uint8_t>(collider);
    const uint32_t* colliderInstance = reinterpret_cast<const uint32_t*>(colliderObject + 0x10);
    phGuestVCall<1, void, int>(GetBound(phGuestPtr<const clothInstLayout>(*colliderInstance)), 1);
    phGuestVCall<3, void, const void*>(GetBound(phGuestPtr<const clothInstLayout>(*colliderInstance)),
                                       colliderObject + 0xA0);

    Append(&behavior->m_instances, other);
    Append(&behavior->m_colliders, collider);
}

// ── Other classes ───────────────────────────────────────────────────────────

/** Slot 0 of phClothVerletInst, which adds nothing to phInst. @ 0x823D7C90 | size: 0x50 */
void* phClothVerletInst_ScalarDtor(void* self, uint32_t flags) {
    pongCreatureInst_Cleanup(self);
    return FreeIfRequested(self, flags);
}

/** Deletes the six objects at +0x04. @ 0x823D7D30 | size: 0x100 */
void environmentCloth_Destructor(void* self) {
    uint32_t* cloth = static_cast<uint32_t*>(self);
    cloth[0] = 0x82071C34;
    for (int i = 1; i <= 6; i++) {
        if (cloth[i] != 0) {
            phGuestVCall<0, void, int>(phGuestPtr(cloth[i]), 1);
        }
    }
    cloth[0] = 0x820276C4;  // rage::datBase
}

/** Slot 0. @ 0x823D7CE0 | size: 0x50 */
void* environmentCloth_ScalarDtor(void* self, uint32_t flags) {
    environmentCloth_Destructor(self);
    return FreeIfRequested(self, flags);
}

/**
 * mfResource_Free @ 0x82115B40 | size: 0x98
 *
 * delete[] for an array of arrays: frees what each element points to, from the
 * last to the first, then the block, which starts with the element count four
 * bytes before `elements`. The compiler passes 3 as flags; they are not used.
 * Other files call it too, so it keeps their name for it.
 */
void mfResource_Free(void* elements, int flags) {
    (void)flags;
    uint32_t* block = static_cast<uint32_t*>(elements) - 1;
    const clothArray* arrays = static_cast<const clothArray*>(elements);
    for (int32_t i = static_cast<int32_t>(block[0]) - 1; i >= 0; --i) {
        FreeArray(&arrays[i]);
    }
    rage_free(block);
}

/** The object embedded at +0x0C of a cloth. */
struct clothMember0C {
    clothArray m_unk00[4];  // +0x00
    uint32_t   m_pUnk20;    // +0x20  owned, three clothArrays
};

/** @ 0x82339CC8 | size: 0xD0. Destructor. */
void phCloth_DestroyMember0C(void* member) {
    const clothMember0C* self = static_cast<const clothMember0C*>(member);
    if (self->m_pUnk20 != 0) {
        clothArray* arrays = phGuestPtr<clothArray>(self->m_pUnk20);
        for (int i = 2; i >= 0; --i) {
            FreeArray(&arrays[i]);
        }
        rage_free(arrays);
    }
    for (int i = 3; i >= 0; --i) {
        FreeArray(&self->m_unk00[i]);
    }
}

/** Destroys the object that clothController owns. @ 0x8233F1D0 | size: 0xDC */
void phCloth_Destructor(void* self) {
    uint8_t* cloth = static_cast<uint8_t*>(self);
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0x148));
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0x140));
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0x118));
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0x110));
    const clothArray* objects = reinterpret_cast<clothArray*>(cloth + 0x108);
    if (objects->m_capacity != 0 && objects->m_pElements != 0) {
        mfResource_Free(phGuestPtr(objects->m_pElements), 3);
    }
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0x100));
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0xA8));
    FreeArray(reinterpret_cast<clothArray*>(cloth + 0xA0));
    phCloth_DestroyMember0C(cloth + 0x0C);
}

/** Leaves its own vtable installed. @ 0x823D8710 | size: 0xA8 */
void clothController_Destructor(void* self) {
    uint32_t* controller = static_cast<uint32_t*>(self);
    controller[0] = 0x82071C40;
    if (controller[1] != 0) {
        void* cloth = phGuestPtr(controller[1]);
        phCloth_Destructor(cloth);
        rage_free(cloth);
    }
    static const int kOwnedBlocks[] = {0x0C / 4, 0x10 / 4, 0x30 / 4, 0x34 / 4, 0x38 / 4};
    for (int index : kOwnedBlocks) {
        if (controller[index] != 0) {
            rage_free(phGuestPtr(controller[index]));
        }
    }
}

/** Slot 0. @ 0x823D86C0 | size: 0x50 */
void* clothController_ScalarDtor(void* self, uint32_t flags) {
    clothController_Destructor(self);
    return FreeIfRequested(self, flags);
}
