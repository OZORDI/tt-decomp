/**
 * cloth.cpp — rage::phClothVerletBehavior and the destructors of the cloth classes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "environment_cloth.hpp"
#include "ph_collider.hpp"
#include "ph_inst.hpp"
#include "ph_level.hpp"
#include "ph_verlet_cloth.hpp"
#include "ph_world.hpp"

extern "C" void rage_free(void* memory);                     // @ 0x820C00C0
extern "C" void nop_8240E6D0(const char* format, ...);
extern "C" float g_hitVectorFlip[4];                         // @ 0x82606750  zero

using rage::phClothArray;
using rage::phVerletCloth;

static void ClearArray(phClothArray* array) {
    if (array->m_capacity == 0) {
        array->m_pElements = 0;
    }
    array->m_count = 0;
}

static void FreeArray(const phClothArray* array) {
    if (array->m_capacity != 0) {
        rage_free(phGuestPtr(array->m_pElements));
    }
}

static void Append(phClothArray* array, uint32_t value) {
    phGuestPtr<uint32_t>(array->m_pElements)[array->m_count++] = value;
}

static void* FreeIfRequested(void* self, uint32_t flags) {
    if (flags & 1) {
        rage_free(self);
    }
    return self;
}

// ── phClothVerletBehavior ───────────────────────────────────────────────────

namespace rage {

phClothVerletBehavior::phClothVerletBehavior(const ResourceMap& /*map*/) : m_instances{}, m_colliders{} {
    ResourceMap::PlacePointer(m_pCloth);
}

/** phClothVerletBehavior::~phClothVerletBehavior @ 0x82421F70 | size: 0x68 */
phClothVerletBehavior::~phClothVerletBehavior() {
    FreeArray(&m_colliders);
    FreeArray(&m_instances);
}

/** phClothVerletBehavior::Reset @ 0x823D7C50 | size: 0x40 */
void phClothVerletBehavior::Reset() {
    ClearArray(&m_instances);
    ClearArray(&m_colliders);
}

/**
 * phClothVerletBehavior::Update @ 0x82421FD8 | size: 0x188
 *
 * Moves the cloth, then its instance to the middle of the cloth, without a rotation. The bound of the instance gets
 * the radius of the cloth.
 */
void phClothVerletBehavior::Update(float timeStep) {
    const float previousRadius = m_pCloth->m_radius.x;
    m_pCloth->Update(timeStep, &m_instances, &m_colliders);
    m_pCloth->UpdateSphere();
    ClearArray(&m_instances);
    ClearArray(&m_colliders);

    const float radius = m_pCloth->m_radius.x;
    // w of the axes is not set in the original.
    m_pInst->m_matrix = {
        {{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, m_pCloth->m_centre}};

    void* bound = m_pInst->Bound();
    *reinterpret_cast<float*>(static_cast<uint8_t*>(bound) + 0x08) = radius;
    *reinterpret_cast<phVec4*>(static_cast<uint8_t*>(bound) + 0x70) = phSplat(radius);
    phGuestVCall<37>(bound);  // recalculate extents
    phGuestVCall<6, void, const phVec4*>(bound, reinterpret_cast<const phVec4*>(g_hitVectorFlip));  // set centroid offset

    static_cast<phLevelNew*>(g_pPhLevel)->UpdateRadius(m_pInst->m_levelIndex, previousRadius);
}

/**
 * phClothVerletBehavior::AcceptsImpacts @ 0x82422160 | size: 0x168
 *
 * Never lets the simulator handle a contact. Keeps the other instance for the next step of the cloth, which handles it
 * itself. Like the original it does not check for an instance without a collider.
 */
bool phClothVerletBehavior::AcceptsImpacts(phImpactList* impacts, phInstBehavior* /*other*/) {
    constexpr int kMaxInstances = 255;
    if (!m_collides) {
        return false;
    }

    uint32_t other = impacts->LastInst(0);
    if (other == phGuestAddress(m_pInst)) {
        other = impacts->LastInst(1);
    }
    uint32_t colliderAddress = 0;
    if (other == impacts->m_pInst[0]) {
        colliderAddress = impacts->m_pCollider[0];
    } else if (other == impacts->m_pInst[1]) {
        colliderAddress = impacts->m_pCollider[1];
    }
    if (m_instances.m_count >= kMaxInstances) {
        nop_8240E6D0("max collision objects exceeded for cloth");
        return false;
    }

    const phCollider* const collider = phGuestPtr<const phCollider>(colliderAddress);
    phGuestVCall<1, void, int>(phGuestPtr<const phInst>(collider->m_pInstance)->Bound(), 1);
    phGuestVCall<3, void, const phMat44*>(phGuestPtr<const phInst>(collider->m_pInstance)->Bound(),
                                          &collider->m_matrix);
    Append(&m_instances, other);
    Append(&m_colliders, colliderAddress);
    return false;
}

} // namespace rage

// ── Other classes ───────────────────────────────────────────────────────────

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
    const phClothArray* arrays = static_cast<const phClothArray*>(elements);
    for (int32_t i = static_cast<int32_t>(block[0]) - 1; i >= 0; --i) {
        FreeArray(&arrays[i]);
    }
    rage_free(block);
}

/** The object embedded at +0x0C of a cloth. */
struct clothMember0C {
    phClothArray m_unk00[4];  // +0x00
    uint32_t   m_pUnk20;    // +0x20  owned, three phClothArrays
};

/** @ 0x82339CC8 | size: 0xD0. Destructor. */
void phCloth_DestroyMember0C(void* member) {
    const clothMember0C* self = static_cast<const clothMember0C*>(member);
    if (self->m_pUnk20 != 0) {
        phClothArray* arrays = phGuestPtr<phClothArray>(self->m_pUnk20);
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
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0x148));
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0x140));
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0x118));
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0x110));
    const phClothArray* objects = reinterpret_cast<phClothArray*>(cloth + 0x108);
    if (objects->m_capacity != 0 && objects->m_pElements != 0) {
        mfResource_Free(phGuestPtr(objects->m_pElements), 3);
    }
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0x100));
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0xA8));
    FreeArray(reinterpret_cast<phClothArray*>(cloth + 0xA0));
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
