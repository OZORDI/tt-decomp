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
extern void phBoundRef_Construct(void* boundPointer);          // @ 0x823D8108, relocates a bound pointer
extern void snListNode_Init(void* node);                                // @ 0x82121B00
extern void Matrix_PostMultiply(void* matrix, void* parent);           // @ 0x820C3AD8 (was LocomotionStateAnim_3AD8_g), matrix = matrix * parent
extern "C" void phBoundComposite_UpdateExtents(void* bound, unsigned int flags);  // @ 0x8228E828 (was pongCreatureInst_E828_v12), recomputes the extents
extern "C" void* rage_Alloc(uint32_t size);                             // @ 0x820DEC88
extern "C" void rage_free(void* block);                                 // @ 0x820C00C0

static void* GetChild(const phBoundComposite* composite, int index) {
    return phGuestPtr(phGuestPtr<const uint32_t>(composite->m_pChildren)[index]);
}

/** @ 0x8228DE80 | size: 0x7C */
void phBoundComposite_Constructor(phBoundComposite* composite) {
    phBound_Constructor(composite);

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
void phBoundComposite_ResourceConstructor(phBoundComposite* composite, void* resource) {
    composite->m_pVtable = 0x82057FD4;
    snListNode_Init(&composite->m_pChildMatrices);
    snListNode_Init(&composite->m_pLastChildMatrices);
    ph_AdvanceSegmentedPtr(resource, &composite->m_pChildren);
    for (int i = 0; i < composite->m_maxChildren; i++) {
        uint32_t* child = phGuestPtr<uint32_t>(composite->m_pChildren) + i;
        if (child != nullptr) {
            phBoundRef_Construct(child);
        }
    }
    ph_AdvanceSegmentedPtr(resource, &composite->m_pOwnMatrices);
}

/** @ 0x8228DF50 | size: 0x188. Makes room for `count` children. Without `matrices` the bound gets its own, all identity. */
void phBoundComposite::Allocate(uint16_t count, phMat44* matrices) {
    m_childCount = count;
    m_maxChildren = count;
    const uint32_t children = phHeap_Allocate(count * sizeof(uint32_t));
    if (children != 0) {
        for (int i = 0; i < count; i++) {
            phBoundRef_Construct(phGuestPtr<uint32_t>(children) + i);
        }
    }
    m_pChildren = children;
    if (matrices != nullptr) {
        m_pOwnMatrices = 0;
        m_pChildMatrices = phGuestAddress(matrices);
        m_pLastChildMatrices = m_pChildMatrices;
        return;
    }

    m_pOwnMatrices = phGuestAddress(rage_Alloc(m_maxChildren * static_cast<uint32_t>(sizeof(phMat44))));
    m_pChildMatrices = m_pOwnMatrices;
    for (int i = 0; i < m_maxChildren; i++) {
        phMat44* matrix = phGuestPtr<phMat44>(m_pOwnMatrices) + i;
        for (int row = 0; row < 3; row++) {  // the w lanes stay as they are
            matrix->row[row].x = row == 0 ? 1.0f : 0.0f;
            matrix->row[row].y = row == 1 ? 1.0f : 0.0f;
            matrix->row[row].z = row == 2 ? 1.0f : 0.0f;
        }
        matrix->row[3] = phSplat(0.0f);
    }
    m_pLastChildMatrices = m_pChildMatrices;
}

/** Destructor @ 0x8228E0D8 | size: 0x108. Drops the children and frees the arrays that belong to this bound. */
void phBoundComposite_Destructor(phBoundComposite* composite) {
    composite->m_pVtable = 0x82057FD4;
    if (composite->m_pChildren != 0) {
        for (int i = 0; i < composite->m_maxChildren; i++) {
            void* child = GetChild(composite, i);
            if (child != nullptr) {
                child->Release(true);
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
void* phBoundComposite_Delete(phBoundGeometry* bound, uint32_t flags) {
    phBoundComposite_Destructor(bound);
    if ((flags & 1) != 0) {
        rage_free(bound);
    }
    return bound;
}

/** Slot 35 @ 0x8228F870 | size: 0x9C. The copy has the same children, and its own matrices. */
void* phBoundComposite::Clone() const {
    void* copy = phGuestPtr<void>(phHeap_Allocate(sizeof(phBoundComposite)));
    if (copy != nullptr) {
        phBoundComposite_Constructor(copy);
    }
    copy->Allocate(m_maxChildren, nullptr);
    copy->Copy(this);
    return copy;
}

// ── Centroid and centre of gravity ──────────────────────────────────────────

/** @ 0x8228F098 | size: 0x1B8. Sets the centre of gravity to that of the children, weighted by volume. */
void phBoundComposite::CalculateCentreOfGravity() {
    phVec4 sum = phSplat(0.0f);
    float total = 0.0f;
    for (int i = 0; i < m_childCount; i++) {
        void* child = GetChild(this, i);
        if (child == nullptr) {
            continue;
        }
        const float volume = child->GetVolume();
        const phBound* bound = phLayout<phBound>(child);
        const phMat44& matrix = phGuestPtr<const phMat44>(m_pChildMatrices)[i];
        const phVec4 centre =
            bound->m_hasCGOffset ? phTransformPoint(matrix, bound->m_cgOffset) : matrix.row[3];
        sum = centre * volume + sum;
        total = volume + total;
    }
    if (total > 1e-6f) {
        sum = phScale3(sum, 1.0f / total);
    }
    m_cgOffset = sum;
    m_hasCGOffset = 1;
}

/** @ 0x8228F250 | size: 0x18C. Sets the centroid to the average of those of the children. */
void phBoundComposite::CalculateCentroid() {
    phVec4 sum = phSplat(0.0f);
    int count = 0;
    for (int i = 0; i < m_childCount; i++) {
        const void* child = GetChild(this, i);
        if (child == nullptr) {
            continue;
        }
        const phMat44& matrix = phGuestPtr<const phMat44>(m_pChildMatrices)[i];
        sum = sum + (child->HasCentroidOffset()
                         ? phTransformPoint(matrix, child->m_centroidOffset)
                         : matrix.row[3]);
        count++;
    }
    if (count > 0) {
        sum = phScale3(sum, 1.0f / static_cast<float>(count));
    }
    SetCentroidOffset(&sum);
}

// ── Loading ─────────────────────────────────────────────────────────────────

/**
 * Slot 36 @ 0x8228E2B0 | size: 0x4A0
 *
 * Reads "NAME count", the optional "centroid:", "cg:" and "materials:", and
 * then for each child "bound: NAME index", a file name or the bound itself, and
 * its matrix or position. One material in the header goes to all children.
 */
bool phBoundComposite::Load_v110(void* tokenizer) {
    char token[64];
    token[0] = '\0';
    phTokenizer_GetToken(tokenizer, token, static_cast<int>(sizeof token));
    Allocate(static_cast<uint16_t>(phTokenizer_GetInt(tokenizer)), nullptr);

    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        SetCentroidOffset(&centroid);
    }
    const bool hasCentreOfGravity = fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true);
    if (hasCentreOfGravity) {
        phVec4 centreOfGravity;
        phTokenizer_GetVector3(tokenizer, &centreOfGravity.x);
        m_cgOffset = centreOfGravity;
        m_hasCGOffset = 1;
    }
    const bool hasMaterial = phBoundLoad_MaterialCount(tokenizer) == 1;
    const uint32_t materialId = hasMaterial ? phBound_LoadMaterial(tokenizer) : 0;

    for (int i = 0; i < m_childCount; i++) {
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
            child = phBound::LoadFile(name);
        } else {
            child = phBound::LoadFromTokenizer(tokenizer);
        }
        if (child != nullptr && g_phBoundRefCounting) {
            child->m_refCount++;
        }
        void* old = GetChild(this, index);
        if (old != nullptr) {
            old->Release(true);
        }
        phGuestPtr<uint32_t>(m_pChildren)[index] = phGuestAddress(child);
        child->Release(true);  // the reference of the loader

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
        phGuestPtr<phMat44>(m_pOwnMatrices)[index] = matrix;
    }

    if (hasMaterial) {
        for (int i = 0; i < m_childCount; i++) {
            void* child = GetChild(this, i);
            if (child != nullptr) {
                child->SetMaterial(materialId);
            }
        }
    }
    if (!hasCentreOfGravity) {
        CalculateCentreOfGravity();
    }
    CalculateExtents();
    return true;
}

// ── Properties ──────────────────────────────────────────────────────────────

/** Slot 3 @ 0x8228E1E0 | size: 0xD0. Updates the world centroid of this bound and of every child. */
void phBoundComposite::UpdateWorldSpace(const phMat44* matrix) {
    if (!m_updatesWorldSpace) {
        return;
    }
    phBound::UpdateWorldSpace(matrix);
    for (int i = 0; i < m_childCount; i++) {
        phMat44 world = phGuestPtr<const phMat44>(m_pChildMatrices)[i];
        Matrix_PostMultiply(&world, const_cast<phMat44*>(matrix));
        void* child = GetChild(this, i);
        if (child != nullptr) {
            child->UpdateWorldSpace(&world);
        }
    }
}

/** Slot 8 @ 0x8228EE00 | size: 0x78 */
float phBoundComposite::GetVolume() const {
    float volume = 0.0f;
    for (int i = 0; i < m_childCount; i++) {
        void* child = GetChild(this, i);
        if (child != nullptr) {
            volume = child->GetVolume() + volume;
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
void phBoundComposite_SumInertia(phVec4* outInertia, const phBoundComposite* composite, float density, const float* masses,
                                 const phVec4* inertias) {
    *outInertia = phSplat(0.0f);
    for (int i = 0; i < composite->m_childCount; i++) {
        void* child = GetChild(composite, i);
        if (child == nullptr) {
            continue;
        }
        const float mass = masses != nullptr ? masses[i] : child->GetVolume() * density;
        phVec4 inertia;
        if (inertias != nullptr) {
            inertia = inertias[i];
        } else {
            // Slot 9 returns a vector: the result pointer comes before `this`.
            const uint32_t* vtable = phGuestPtr<const uint32_t>(child->m_pVtable);
            typedef const phVec4* (*GetInertia)(phVec4*, void*, float);
            phVec4 storage = {};
            inertia = *reinterpret_cast<GetInertia>(static_cast<uintptr_t>(vtable[9]))(&storage, child, mass);
        }
        const phVec4 d = phGuestPtr<const phMat44>(composite->m_pChildMatrices)[i].row[3] +
                         child->m_cgOffset - composite->m_cgOffset;
        inertia.x += (d.z * d.z + d.y * d.y) * mass;
        inertia.y += (d.x * d.x + d.z * d.z) * mass;
        inertia.z += (d.x * d.x + d.y * d.y) * mass;
        *outInertia = *outInertia + inertia;
    }
}

/** Slot 9 @ 0x8228EE78 | size: 0x94. Spreads `mass` over the children by volume. */
void phBoundComposite_GetInertia(phVec4* outInertia, void* self, float mass) {
    const float volume = self->GetVolume();
    if (volume > 0.0f) {
        phBoundComposite_SumInertia(outInertia, self, mass / volume, nullptr, nullptr);
    } else {
        *outInertia = phSplat(0.0f);
    }
}

/** Slot 13 @ 0x82290830 | size: 0x68 */
void phBoundComposite::SetMaterial(uint32_t materialId) {
    for (int i = 0; i < m_childCount; i++) {
        void* child = GetChild(this, i);
        if (child != nullptr) {
            child->SetMaterial(materialId);
        }
    }
}

// ── Child lookup ────────────────────────────────────────────────────────────

/** @ 0x8228E750 | size: 0x68. Number of children, counting those of nested composites too. */
int phBoundComposite::CountComponents() const {
    int count = m_childCount;
    for (int i = 0; i < m_childCount; i++) {
        const void* child = GetChild(this, i);
        if (child != nullptr && child->m_type == PH_BOUND_COMPOSITE) {
            count += child->CountComponents();
        }
    }
    return count;
}

/** @ 0x8228F5C8 | size: 0xA0. The child that is part `part` or contains it; 0 if there is none. */
int phBoundComposite::GetChildOfComponent(int part) const {
    const int childCount = m_childCount;
    if (part < childCount) {
        return part;
    }
    part -= childCount;
    for (int i = 0; i < childCount; i++) {
        const void* child = GetChild(this, i);
        if (child != nullptr && child->m_type == PH_BOUND_COMPOSITE) {
            const int count = child->CountComponents();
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
void* phBoundComposite::FindComponent(int index, int* remaining) const {
    if (index < 0) {
        return nullptr;
    }
    if (index < m_childCount) {
        return GetChild(this, index);
    }

    int local = index;
    if (remaining == nullptr) {
        remaining = &local;
    }
    *remaining -= m_childCount;
    for (int i = 0; i < m_childCount; i++) {
        const void* child = GetChild(this, i);
        if (child != nullptr && child->m_type == PH_BOUND_COMPOSITE) {
            void* part = child->FindComponent(*remaining, remaining);
            if (part != nullptr) {
                return part;
            }
        }
    }
    return nullptr;
}

// ── Per-part forwards ───────────────────────────────────────────────────────

/** Slot 14 @ 0x82290898 | size: 0x80. The material of a polygon of one part. */
const rage::phMaterial* phBoundComposite::GetMaterialFromPartIndex(int polygonIndex, int partIndex) const {
    void* part = FindComponent(partIndex);
    return part != nullptr ? part->GetMaterialFromPartIndex(polygonIndex, 0) : phBound_GetDefaultMaterial();
}

/** Slot 15 @ 0x82290988 | size: 0x68 */
const rage::phMaterial* phBoundComposite::GetComponentMaterial(int partIndex) const {
    void* part = FindComponent(partIndex);
    return part != nullptr ? part->GetComponentMaterial(0) : phBound_GetDefaultMaterial();
}

/** Slot 16 @ 0x82290918 | size: 0x6C */
int phBoundComposite::GetMaterialIndexFromPartIndex(int polygonIndex, int partIndex) const {
    void* part = FindComponent(partIndex);
    return part != nullptr ? part->GetMaterialIndexFromPartIndex(polygonIndex, 0) : 0;
}

/** Slot 17 @ 0x8228F668 | size: 0x54 */
bool phBoundComposite::IsPolygonal(int partIndex) const {
    void* part = FindComponent(partIndex);
    return part != nullptr ? part->IsPolygonal(0) : 0;
}

/** Slot 38 @ 0x82290708 | size: 0x7C */
const rage::phMaterial* phBoundComposite::GetMaterialOfComponent(int materialIndex, int partIndex) const {
    void* part = FindComponent(partIndex);
    return part != nullptr ? part->GetMaterial(materialIndex) : phBound_GetDefaultMaterial();
}

/** Slot 39 @ 0x822907A0 | size: 0x68 */
uint32_t phBoundComposite::GetMaterialIdOfComponent(int materialIndex, int partIndex) const {
    void* part = FindComponent(partIndex);
    return part != nullptr ? part->GetMaterialId(materialIndex) : 0;
}

/** Slot 11 @ 0x822906F0 | size: 0x14. Slot 38 for part 0. */
const rage::phMaterial* phBoundComposite::GetMaterial(int materialIndex) const {
    return phGuestVCall<38, const rage::phMaterial*>(this, materialIndex, 0);
}

/** Slot 12 @ 0x82290788 | size: 0x14. Slot 39 for part 0. */
uint32_t phBoundComposite::GetMaterialId(int materialIndex) const {
    return phGuestVCall<39, uint32_t>(this, materialIndex, 0);
}

/** Slot 28 @ 0x8228DDA0 | size: 0x10. Pair test against type 0: tail call to the pair dispatch, slot 27. */
bool phBoundComposite::FindImpactsToSphere(void* query) {
    return FindImpacts(query);
}

/**
 * Slot 34 @ 0x8228F6C0 | size: 0x1B0
 *
 * Copies the children and their matrices from `sourceBound`. This object keeps
 * its own arrays and capacity, so they must already hold enough entries. With
 * reference counting on, each child gains a reference and the ones replaced
 * lose one.
 */
void phBoundComposite::Copy(const void* sourceBound) {
    const phBoundComposite* source = phLayout<phBoundComposite>(sourceBound);

    phBound_CopyBase(this, sourceBound);
    m_childCount = source->m_childCount;
    for (int i = 0; i < 3; i++) {
        m_unk84[i] = source->m_unk84[i];
    }
    if (g_phBoundRefCounting) {
        m_refCount = 1;
    }

    uint32_t* children = phGuestPtr<uint32_t>(m_pChildren);
    const uint32_t* sourceChildren = phGuestPtr<const uint32_t>(source->m_pChildren);
    phMat44* matrices = phGuestPtr<phMat44>(m_pOwnMatrices);
    const phMat44* sourceMatrices = phGuestPtr<const phMat44>(source->m_pOwnMatrices);
    for (int i = 0; i < m_childCount; i++) {
        if (g_phBoundRefCounting && children[i] != 0) {
            phGuestPtr(children[i])->Release(false);
        }
        children[i] = 0;

        const uint32_t child = sourceChildren[i];
        if (child != 0 && g_phBoundRefCounting) {
            phLayout<phBound>(phGuestPtr(child))->m_refCount++;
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
    void* child = GetChild(phLayout<phBoundComposite>(this), 0);
    return child != nullptr ? phGuestPtr(child->GetMaterialCount()) : nullptr;
}

/** Slot 37 @ 0x8228E820 | size: 0x8 */
void phBoundComposite::SetDefaultFlags() {
    phBoundComposite_UpdateExtents(this, 0);
}

} // namespace rage
