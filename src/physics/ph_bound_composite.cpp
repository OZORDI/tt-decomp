/**
 * ph_bound_composite.cpp — rage::phBoundComposite, a bound made of child
 * bounds, each with its own local matrix. Vtable 0x82057FD4.
 *
 * Child bounds may be composites too. Slots 18..22, 27, 35 and 36 are not
 * decompiled. Several declarations in ph_shapes.hpp lack the arguments that
 * the code reads; those slots are free functions here.
 */

#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1

void ph_AdvanceSegmentedPtr(void* resource, void* pointer);  // @ 0x820C3870, relocates one pointer
extern void SinglesNetworkClient_8108_gen(void* boundPointer);          // @ 0x823D8108, relocates a bound pointer
extern void snListNode_Init(void* node);                                // @ 0x82121B00
extern void Matrix_PostMultiply(void* matrix, void* parent);           // @ 0x820C3AD8 (was LocomotionStateAnim_3AD8_g), matrix = matrix * parent
extern "C" void pongCreatureInst_E828_v12(void* bound, unsigned int flags);  // @ 0x8228E828, recomputes the extents
int phBound_Release(void* bound, int destroyAtZero);                    // @ 0x8228CEE0 (was ph_CEE0), drops one reference

static void* GetChild(const phBoundCompositeLayout* composite, int index) {
    return phGuestPtr(phGuestPtr<const uint32_t>(composite->m_pChildren)[index]);
}

/** @ 0x8228DE80 | size: 0x7C */
void phBoundComposite_Constructor(void* self) {
    phBound_Constructor(self);

    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    composite->m_pVtable = 0x82057FD4;
    // Resource pointer fix-ups; both words are overwritten just below.
    snListNode_Init(&composite->m_pChildMatrices);
    snListNode_Init(&composite->m_unk7C);
    composite->m_type = PH_BOUND_COMPOSITE;
    composite->m_pChildren = 0;
    composite->m_unk74 = 0;
    composite->m_pChildMatrices = 0;
    composite->m_unk7C = 0;
    composite->m_centroidOffset = phSplat(0.0f);
    composite->m_unk84[0] = 0;
    composite->m_unk84[1] = 0;
    composite->m_unk84[2] = 0;
}

/** Resource constructor @ 0x82290E50 | size: 0xE0. The children are placed through 0x823D8108. */
void phBoundComposite_ResourceConstructor(void* self, void* resource) {
    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    composite->m_pVtable = 0x82057FD4;
    snListNode_Init(&composite->m_pChildMatrices);
    snListNode_Init(&composite->m_unk7C);
    ph_AdvanceSegmentedPtr(resource, &composite->m_pChildren);
    for (int i = 0; i < composite->m_maxChildren; i++) {
        uint32_t* child = phGuestPtr<uint32_t>(composite->m_pChildren) + i;
        if (child != nullptr) {
            SinglesNetworkClient_8108_gen(child);
        }
    }
    ph_AdvanceSegmentedPtr(resource, &composite->m_unk74);
}

/** Slot 3 @ 0x8228E1E0 | size: 0xD0. Updates the world centroid of this bound and of every child. */
void phBoundComposite_CalcAABB(void* self, const phMat44* matrix) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    if (!composite->m_unk07) {
        return;
    }
    phBound_CalcAABB(self, matrix);
    for (int i = 0; i < composite->m_childCount; i++) {
        phMat44 world = phGuestPtr<const phMat44>(composite->m_pChildMatrices)[i];
        Matrix_PostMultiply(&world, const_cast<phMat44*>(matrix));
        void* child = GetChild(composite, i);
        if (child != nullptr) {
            phGuestVCall<3>(child, static_cast<const phMat44*>(&world));
        }
    }
}

/** Slot 8 @ 0x8228EE00 | size: 0x78 */
float phBoundComposite_GetVolume(const void* self) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    float volume = 0.0f;
    for (int i = 0; i < composite->m_childCount; i++) {
        void* child = GetChild(composite, i);
        if (child != nullptr) {
            volume = phGuestVCall<8, float>(child) + volume;
        }
    }
    return volume;
}

/**
 * phBoundComposite_SumInertia @ 0x8228EF10 | size: 0x188
 *
 * Sums the child inertias about this bound's centre of gravity (parallel axis
 * theorem). `masses` and `inertias` override the values per child; when null,
 * a child's mass is its volume times `density`. The rotation of the child
 * matrix is ignored, as in the original.
 */
void phBoundComposite_SumInertia(phVec4* outInertia, const void* self, float density, const float* masses,
                                 const phVec4* inertias) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    *outInertia = phSplat(0.0f);
    for (int i = 0; i < composite->m_childCount; i++) {
        void* child = GetChild(composite, i);
        if (child == nullptr) {
            continue;
        }
        const float mass = masses != nullptr ? masses[i] : phGuestVCall<8, float>(child) * density;
        phVec4 inertia;
        if (inertias != nullptr) {
            inertia = inertias[i];
        } else {
            // Slot 9 returns a vector: the result pointer comes before `this`.
            const uint32_t* vtable = phGuestPtr<const uint32_t>(phLayout<phBoundLayout>(child)->m_pVtable);
            typedef const phVec4* (*GetInertia)(phVec4*, void*, float);
            phVec4 storage = {};
            inertia = *reinterpret_cast<GetInertia>(static_cast<uintptr_t>(vtable[9]))(&storage, child, mass);
        }
        const phVec4 d = phGuestPtr<const phMat44>(composite->m_pChildMatrices)[i].row[3] +
                         phLayout<phBoundLayout>(child)->m_cgOffset - composite->m_cgOffset;
        inertia.x += (d.z * d.z + d.y * d.y) * mass;
        inertia.y += (d.x * d.x + d.z * d.z) * mass;
        inertia.z += (d.x * d.x + d.y * d.y) * mass;
        *outInertia = *outInertia + inertia;
    }
}

/** Slot 9 @ 0x8228EE78 | size: 0x94. Spreads `mass` over the children by volume. */
void phBoundComposite_GetInertia(phVec4* outInertia, void* self, float mass) {
    const float volume = phGuestVCall<8, float>(self);
    if (volume > 0.0f) {
        phBoundComposite_SumInertia(outInertia, self, mass / volume, nullptr, nullptr);
    } else {
        *outInertia = phSplat(0.0f);
    }
}

/** Slot 13 @ 0x82290830 | size: 0x68 */
void phBoundComposite_SetMaterial(void* self, uint32_t materialId) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    for (int i = 0; i < composite->m_childCount; i++) {
        void* child = GetChild(composite, i);
        if (child != nullptr) {
            phGuestVCall<13>(child, materialId);
        }
    }
}

// ── Child lookup ────────────────────────────────────────────────────────────

/** @ 0x8228E750 | size: 0x68. Number of children, counting those of nested composites too. */
int phBoundComposite_CountParts(const void* self) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    int count = composite->m_childCount;
    for (int i = 0; i < composite->m_childCount; i++) {
        const void* child = GetChild(composite, i);
        if (child != nullptr && phLayout<phBoundLayout>(child)->m_type == PH_BOUND_COMPOSITE) {
            count += phBoundComposite_CountParts(child);
        }
    }
    return count;
}

/**
 * phBoundComposite_FindPart @ 0x8228F508 | size: 0xBC
 *
 * Bound of part `index`. This composite's own children come first, then the
 * parts of each nested composite. `remaining` is the index left to consume in
 * a recursive call and null at the outside. Returns null if there is none.
 */
void* phBoundComposite_FindPart(const void* self, int index, int* remaining) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    if (index < 0) {
        return nullptr;
    }
    if (index < composite->m_childCount) {
        return GetChild(composite, index);
    }

    int local = index;
    if (remaining == nullptr) {
        remaining = &local;
    }
    *remaining -= composite->m_childCount;
    for (int i = 0; i < composite->m_childCount; i++) {
        const void* child = GetChild(composite, i);
        if (child != nullptr && phLayout<phBoundLayout>(child)->m_type == PH_BOUND_COMPOSITE) {
            void* part = phBoundComposite_FindPart(child, *remaining, remaining);
            if (part != nullptr) {
                return part;
            }
        }
    }
    return nullptr;
}

// ── Per-part forwards ───────────────────────────────────────────────────────

/** Slot 14 @ 0x82290898 | size: 0x80. Selects the material of a polygon of one part. */
void phBoundComposite_SelectPolygonMaterial(void* self, int polygonIndex, int partIndex) {
    void* part = phBoundComposite_FindPart(self, partIndex, nullptr);
    if (part != nullptr) {
        phGuestVCall<14>(part, polygonIndex, 0);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 15 @ 0x82290988 | size: 0x68 */
void phBoundComposite_SelectPartMaterial(void* self, int partIndex) {
    void* part = phBoundComposite_FindPart(self, partIndex, nullptr);
    if (part != nullptr) {
        phGuestVCall<15>(part, 0);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 16 @ 0x82290918 | size: 0x6C */
int phBoundComposite_GetPolygonMaterialIndex(void* self, int polygonIndex, int partIndex) {
    void* part = phBoundComposite_FindPart(self, partIndex, nullptr);
    return part != nullptr ? phGuestVCall<16, int>(part, polygonIndex, 0) : 0;
}

/** Slot 17 @ 0x8228F668 | size: 0x54 */
int phBoundComposite_ForwardSlot17(void* self, int partIndex) {
    void* part = phBoundComposite_FindPart(self, partIndex, nullptr);
    return part != nullptr ? phGuestVCall<17, int>(part, 0) : 0;
}

/** Slot 38 @ 0x82290708 | size: 0x7C */
void phBoundComposite_SelectMaterialOfPart(void* self, int materialIndex, int partIndex) {
    void* part = phBoundComposite_FindPart(self, partIndex, nullptr);
    if (part != nullptr) {
        phGuestVCall<11>(part, materialIndex);
    } else {
        phBound_SelectDefaultMaterial();
    }
}

/** Slot 39 @ 0x822907A0 | size: 0x68 */
uint32_t phBoundComposite_GetMaterialOfPart(void* self, int materialIndex, int partIndex) {
    void* part = phBoundComposite_FindPart(self, partIndex, nullptr);
    return part != nullptr ? phGuestVCall<12, uint32_t>(part, materialIndex) : 0;
}

/** Slot 11 @ 0x822906F0 | size: 0x14. Slot 38 for part 0. */
void phBoundComposite_SelectMaterial(void* self, int materialIndex) {
    phGuestVCall<38>(self, materialIndex, 0);
}

/** Slot 12 @ 0x82290788 | size: 0x14. Slot 39 for part 0. */
uint32_t phBoundComposite_GetMaterial(void* self, int materialIndex) {
    return phGuestVCall<39, uint32_t>(self, materialIndex, 0);
}

/** Slot 28 @ 0x8228DDA0 | size: 0x10. Pair test against type 0: tail call to the pair dispatch, slot 27. */
int phBoundComposite_ForwardPairTest(void* self, void* query) {
    return phGuestVCall<27, int>(self, query);
}

/**
 * Slot 34 @ 0x8228F6C0 | size: 0x1B0
 *
 * Copies the children and their matrices from `sourceBound`. This object keeps
 * its own arrays and capacity, so they must already hold enough entries. With
 * reference counting on, each child gains a reference and the ones replaced
 * lose one.
 */
void phBoundComposite_CopyFrom(void* self, const void* sourceBound) {
    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    const phBoundCompositeLayout* source = phLayout<phBoundCompositeLayout>(sourceBound);

    phBound_CopyBase(self, sourceBound);
    composite->m_childCount = source->m_childCount;
    for (int i = 0; i < 3; i++) {
        composite->m_unk84[i] = source->m_unk84[i];
    }
    if (g_phBoundRefCounting) {
        composite->m_refCount = 1;
    }

    uint32_t* children = phGuestPtr<uint32_t>(composite->m_pChildren);
    const uint32_t* sourceChildren = phGuestPtr<const uint32_t>(source->m_pChildren);
    phMat44* matrices = phGuestPtr<phMat44>(composite->m_unk74);
    const phMat44* sourceMatrices = phGuestPtr<const phMat44>(source->m_unk74);
    for (int i = 0; i < composite->m_childCount; i++) {
        if (g_phBoundRefCounting && children[i] != 0) {
            phBound_Release(phGuestPtr(children[i]), 0);
        }
        children[i] = 0;

        const uint32_t child = sourceChildren[i];
        if (child != 0 && g_phBoundRefCounting) {
            phLayout<phBoundLayout>(phGuestPtr(child))->m_refCount++;
        }
        // The original then releases the slot's old value again, which it has
        // just cleared, so that call can never happen.
        children[i] = child;
        matrices[i] = sourceMatrices[i];
    }
}

namespace rage {

/** Slot 10 @ 0x82290808 | size: 0x28. Forwards to slot 10 (material count) of the first child. */
void* phBoundComposite::GetFirstChildCentroid() {
    void* child = GetChild(phLayout<phBoundCompositeLayout>(this), 0);
    return child != nullptr ? phGuestPtr(phGuestVCall<10, uint32_t>(child)) : nullptr;
}

/** Slot 37 @ 0x8228E820 | size: 0x8 */
void phBoundComposite::SetDefaultFlags() {
    pongCreatureInst_E828_v12(this, 0);
}

} // namespace rage
