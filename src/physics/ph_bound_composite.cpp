/**
 * ph_bound_composite.cpp — rage::phBoundComposite, a bound made of child
 * bounds, each with its own local matrix. Vtable 0x82057FD4.
 *
 * Child bounds may be composites too. The tests against points, segments,
 * spheres and other bounds are in ph_bound_composite_tests.cpp.
 */

#include "ph_bound_layout.hpp"
#include "ph_bound_load.hpp"
#include "ph_heap.hpp"
#include "ph_physics.hpp"

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1

void ph_AdvanceSegmentedPtr(void* resource, void* pointer);  // @ 0x820C3870, relocates one pointer
extern void SinglesNetworkClient_8108_gen(void* boundPointer);          // @ 0x823D8108, relocates a bound pointer
extern void snListNode_Init(void* node);                                // @ 0x82121B00
extern void Matrix_PostMultiply(void* matrix, void* parent);           // @ 0x820C3AD8 (was LocomotionStateAnim_3AD8_g), matrix = matrix * parent
extern "C" void pongCreatureInst_E828_v12(void* bound, unsigned int flags);  // @ 0x8228E828, recomputes the extents
void* phBound_LoadFile(const char* name);                               // @ 0x8228C3C0
void* phBound_LoadFromTokenizer(void* tokenizer);                       // @ 0x8228CA78
extern "C" void* rage_Alloc(uint32_t size);                             // @ 0x820DEC88
extern "C" void rage_free(void* block);                                 // @ 0x820C00C0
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
    snListNode_Init(&composite->m_pLastChildMatrices);
    composite->m_type = PH_BOUND_COMPOSITE;
    composite->m_pChildren = 0;
    composite->m_pOwnMatrices = 0;
    composite->m_pChildMatrices = 0;
    composite->m_pLastChildMatrices = 0;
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
    snListNode_Init(&composite->m_pLastChildMatrices);
    ph_AdvanceSegmentedPtr(resource, &composite->m_pChildren);
    for (int i = 0; i < composite->m_maxChildren; i++) {
        uint32_t* child = phGuestPtr<uint32_t>(composite->m_pChildren) + i;
        if (child != nullptr) {
            SinglesNetworkClient_8108_gen(child);
        }
    }
    ph_AdvanceSegmentedPtr(resource, &composite->m_pOwnMatrices);
}

/** @ 0x8228DF50 | size: 0x188. Makes room for `count` children. Without `matrices` the bound gets its own, all identity. */
void phBoundComposite_Allocate(void* self, uint16_t count, phMat44* matrices) {
    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    composite->m_childCount = count;
    composite->m_maxChildren = count;
    const uint32_t children = phHeap_Allocate(count * sizeof(uint32_t));
    if (children != 0) {
        for (int i = 0; i < count; i++) {
            SinglesNetworkClient_8108_gen(phGuestPtr<uint32_t>(children) + i);
        }
    }
    composite->m_pChildren = children;
    if (matrices != nullptr) {
        composite->m_pOwnMatrices = 0;
        composite->m_pChildMatrices = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(matrices));
        composite->m_pLastChildMatrices = composite->m_pChildMatrices;
        return;
    }

    composite->m_pOwnMatrices = static_cast<uint32_t>(
        reinterpret_cast<uintptr_t>(rage_Alloc(composite->m_maxChildren * static_cast<uint32_t>(sizeof(phMat44)))));
    composite->m_pChildMatrices = composite->m_pOwnMatrices;
    for (int i = 0; i < composite->m_maxChildren; i++) {
        phMat44* matrix = phGuestPtr<phMat44>(composite->m_pOwnMatrices) + i;
        for (int row = 0; row < 3; row++) {  // the w lanes stay as they are
            matrix->row[row].x = row == 0 ? 1.0f : 0.0f;
            matrix->row[row].y = row == 1 ? 1.0f : 0.0f;
            matrix->row[row].z = row == 2 ? 1.0f : 0.0f;
        }
        matrix->row[3] = phSplat(0.0f);
    }
    composite->m_pLastChildMatrices = composite->m_pChildMatrices;
}

/** Destructor @ 0x8228E0D8 | size: 0x108. Drops the children and frees the arrays that belong to this bound. */
void phBoundComposite_Destructor(void* self) {
    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    composite->m_pVtable = 0x82057FD4;
    if (composite->m_pChildren != 0) {
        for (int i = 0; i < composite->m_maxChildren; i++) {
            void* child = GetChild(composite, i);
            if (child != nullptr) {
                phBound_Release(child, 1);
            }
            phGuestPtr<uint32_t>(composite->m_pChildren)[i] = 0;
        }
        if (composite->m_pChildren != 0) {
            phHeap_Free(composite->m_pChildren);
        }
    }
    if (composite->m_pOwnMatrices != 0) {
        phHeap_Free(composite->m_pOwnMatrices);
    }
    composite->m_pVtable = 0x820276C4;
}

/** Slot 0 @ 0x8228DF00 | size: 0x50. Bit 0 of `flags` frees the object as well. */
void* phBoundComposite_Delete(void* self, uint32_t flags) {
    phBoundComposite_Destructor(self);
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

/** Slot 35 @ 0x8228F870 | size: 0x9C. The copy has the same children, and its own matrices. */
void* phBoundComposite_Clone(const void* self) {
    void* copy = phGuestPtr<void>(phHeap_Allocate(sizeof(phBoundCompositeLayout)));
    if (copy != nullptr) {
        phBoundComposite_Constructor(copy);
    }
    phBoundComposite_Allocate(copy, phLayout<phBoundCompositeLayout>(self)->m_maxChildren, nullptr);
    phGuestVCall<34>(copy, self);
    return copy;
}

// ── Centroid and centre of gravity ──────────────────────────────────────────

/** @ 0x8228F098 | size: 0x1B8. Sets the centre of gravity to that of the children, weighted by volume. */
void phBoundComposite_CalculateCentreOfGravity(void* self) {
    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    phVec4 sum = phSplat(0.0f);
    float total = 0.0f;
    for (int i = 0; i < composite->m_childCount; i++) {
        void* child = GetChild(composite, i);
        if (child == nullptr) {
            continue;
        }
        const float volume = phGuestVCall<8, float>(child);
        const phBoundLayout* bound = phLayout<phBoundLayout>(child);
        const phMat44& matrix = phGuestPtr<const phMat44>(composite->m_pChildMatrices)[i];
        const phVec4 centre =
            bound->m_hasCGOffset ? phTransformPoint(matrix, bound->m_cgOffset) : matrix.row[3];
        sum = centre * volume + sum;
        total = volume + total;
    }
    if (total > 1e-6f) {
        sum = phScale3(sum, 1.0f / total);
    }
    composite->m_cgOffset = sum;
    composite->m_hasCGOffset = 1;
}

/** @ 0x8228F250 | size: 0x18C. Sets the centroid to the average of those of the children. */
void phBoundComposite_CalculateCentroid(void* self) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    phVec4 sum = phSplat(0.0f);
    int count = 0;
    for (int i = 0; i < composite->m_childCount; i++) {
        const void* child = GetChild(composite, i);
        if (child == nullptr) {
            continue;
        }
        const phMat44& matrix = phGuestPtr<const phMat44>(composite->m_pChildMatrices)[i];
        sum = sum + (phBound_HasCentroidOffset(child)
                         ? phTransformPoint(matrix, phLayout<phBoundLayout>(child)->m_centroidOffset)
                         : matrix.row[3]);
        count++;
    }
    if (count > 0) {
        sum = phScale3(sum, 1.0f / static_cast<float>(count));
    }
    phGuestVCall<6>(self, static_cast<const phVec4*>(&sum));
}

// ── Loading ─────────────────────────────────────────────────────────────────

/**
 * Slot 36 @ 0x8228E2B0 | size: 0x4A0
 *
 * Reads "NAME count", the optional "centroid:", "cg:" and "materials:", and
 * then for each child "bound: NAME index", a file name or the bound itself, and
 * its matrix or position. One material in the header goes to all children.
 */
bool phBoundComposite_Load(void* self, void* tokenizer) {
    phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    char token[64];
    token[0] = '\0';
    phTokenizer_GetToken(tokenizer, token, static_cast<int>(sizeof token));
    phBoundComposite_Allocate(self, static_cast<uint16_t>(phTokenizer_GetInt(tokenizer)), nullptr);

    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        phGuestVCall<6>(self, static_cast<const phVec4*>(&centroid));
    }
    const bool hasCentreOfGravity = fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true);
    if (hasCentreOfGravity) {
        phVec4 centreOfGravity;
        phTokenizer_GetVector3(tokenizer, &centreOfGravity.x);
        composite->m_cgOffset = centreOfGravity;
        composite->m_hasCGOffset = 1;
    }
    const bool hasMaterial = phBoundLoad_MaterialCount(tokenizer) == 1;
    const uint32_t materialId = hasMaterial ? phBound_LoadMaterial(tokenizer) : 0;

    for (int i = 0; i < composite->m_childCount; i++) {
        if (!fiAsciiTokenizer_CheckToken(tokenizer, "bound:", false)) {
            continue;
        }
        token[0] = '\0';
        phTokenizer_GetToken(tokenizer, token, static_cast<int>(sizeof token));
        const int index = phTokenizer_GetInt(tokenizer);
        void* child;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "name:", true)) {
            char name[128];
            phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
            child = phBound_LoadFile(name);
        } else {
            child = phBound_LoadFromTokenizer(tokenizer);
        }
        if (child != nullptr && g_phBoundRefCounting) {
            phLayout<phBoundLayout>(child)->m_refCount++;
        }
        void* old = GetChild(composite, index);
        if (old != nullptr) {
            phBound_Release(old, 1);
        }
        phGuestPtr<uint32_t>(composite->m_pChildren)[index] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(child));
        phBound_Release(child, 1);  // the reference of the loader

        phMat44 matrix;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "matrix:", true)) {
            for (int row = 0; row < 4; row++) {
                phTokenizer_GetVector3(tokenizer, &matrix.row[row].x);
            }
        } else if (fiAsciiTokenizer_CheckToken(tokenizer, "position:", true)) {
            matrix.row[0] = {1.0f, 0.0f, 0.0f, 0.0f};  // the original leaves all w lanes unset
            matrix.row[1] = {0.0f, 1.0f, 0.0f, 0.0f};
            matrix.row[2] = {0.0f, 0.0f, 1.0f, 0.0f};
            phTokenizer_GetVector3(tokenizer, &matrix.row[3].x);
        } else {
            continue;
        }
        phGuestPtr<phMat44>(composite->m_pOwnMatrices)[index] = matrix;
    }

    if (hasMaterial) {
        for (int i = 0; i < composite->m_childCount; i++) {
            void* child = GetChild(composite, i);
            if (child != nullptr) {
                phGuestVCall<13>(child, materialId);
            }
        }
    }
    if (!hasCentreOfGravity) {
        phBoundComposite_CalculateCentreOfGravity(self);
    }
    phGuestVCall<37>(self);
    return true;
}

// ── Properties ──────────────────────────────────────────────────────────────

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

/** @ 0x8228F5C8 | size: 0xA0. The child that is part `part` or contains it; 0 if there is none. */
int phBoundComposite_ChildOfPart(const void* self, int part) {
    const phBoundCompositeLayout* composite = phLayout<phBoundCompositeLayout>(self);
    const int childCount = composite->m_childCount;
    if (part < childCount) {
        return part;
    }
    part -= childCount;
    for (int i = 0; i < childCount; i++) {
        const void* child = GetChild(composite, i);
        if (child != nullptr && phLayout<phBoundLayout>(child)->m_type == PH_BOUND_COMPOSITE) {
            const int count = phBoundComposite_CountParts(child);
            if (part < count) {
                return i;
            }
            part -= count;
        }
    }
    return 0;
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
    phMat44* matrices = phGuestPtr<phMat44>(composite->m_pOwnMatrices);
    const phMat44* sourceMatrices = phGuestPtr<const phMat44>(source->m_pOwnMatrices);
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
