/**
 * ph_bound_composite.cpp — rage::phBoundComposite, a bound made of child
 * bounds, each with its own local matrix.
 *
 * The tests against points, segments, spheres and other bounds are in
 * ph_bound_composite_tests.cpp, and the extents in composite_bound.cpp.
 */

#include "ph_bound_load.hpp"
#include "ph_heap.hpp"

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1

extern void FixupResourcePointer(void* node);                 // @ 0x82121B00 (was snListNode_Init), constructor of a pointer in a resource
extern void Matrix_PostMultiply(void* matrix, void* parent);  // @ 0x820C3AD8, matrix = matrix * parent
extern "C" void* rage_Alloc(uint32_t size);                   // @ 0x820DEC88

/** @ 0x8228DE80 | size: 0x7C */
phBoundComposite::phBoundComposite() {
    // Both words are overwritten just below.
    FixupResourcePointer(&m_pChildMatrices);
    FixupResourcePointer(&m_pLastChildMatrices);
    m_type = PH_BOUND_COMPOSITE;
    m_pChildren = 0;
    m_pOwnMatrices = 0;
    m_pChildMatrices = 0;
    m_pLastChildMatrices = 0;
    m_centroidOffset = phSplat(0.0f);
    m_reservedAtEnd[0] = 0;
    m_reservedAtEnd[1] = 0;
    m_reservedAtEnd[2] = 0;
}

/** @ 0x82290E50 | size: 0xE0 */
phBoundComposite::phBoundComposite(const rage::ResourceMap& map) : phBound(map) {
    FixupResourcePointer(&m_pChildMatrices);
    FixupResourcePointer(&m_pLastChildMatrices);
    rage::Relocate(m_pChildren, map);
    for (int i = 0; i < m_maxChildren; i++) {
        phBoundRef* child = phGuestPtr<phBoundRef>(m_pChildren) + i;
        if (child != nullptr) {
            new (child) phBoundRef;
        }
    }
    rage::Relocate(m_pOwnMatrices, map);
}

/** @ 0x8228DF50 | size: 0x188 */
void phBoundComposite::Allocate(uint16_t count, phMat44* matrices) {
    m_childCount = count;
    m_maxChildren = count;
    m_pChildren = phGuestAddress(new phBoundRef[count]);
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

/** @ 0x8228E0D8 | size: 0x108. The deleting destructor is @ 0x8228DF00 | size: 0x50. */
phBoundComposite::~phBoundComposite() {
    if (m_pChildren != 0) {
        for (int i = 0; i < m_maxChildren; i++) {
            phBound* child = GetChild(i);
            if (child != nullptr) {
                child->Release(true);
            }
            phGuestPtr<uint32_t>(m_pChildren)[i] = 0;
        }
        if (m_pChildren != 0) {
            phHeap_Free(m_pChildren);
        }
    }
    if (m_pOwnMatrices != 0) {
        phHeap_Free(m_pOwnMatrices);
    }
}

/** Slot 35 @ 0x8228F870 | size: 0x9C. A failed allocation is not checked. */
phBound* phBoundComposite::Clone() const {
    phBoundComposite* copy = new phBoundComposite;
    copy->Allocate(m_maxChildren, nullptr);
    copy->Copy(this);
    return copy;
}

// ── Centroid and center of gravity ──────────────────────────────────────────

/** @ 0x8228F098 | size: 0x1B8 */
void phBoundComposite::CalculateCenterOfGravity() {
    phVec4 sum = phSplat(0.0f);
    float total = 0.0f;
    for (int i = 0; i < m_childCount; i++) {
        phBound* child = GetChild(i);
        if (child == nullptr) {
            continue;
        }
        const float volume = child->GetVolume();
        const phMat44& matrix = phGuestPtr<const phMat44>(m_pChildMatrices)[i];
        const phVec4 center = child->m_hasCGOffset ? phTransformPoint(matrix, child->m_cgOffset) : matrix.row[3];
        sum = phAddScaled(sum, center, volume);
        total = volume + total;
    }
    if (total > 1e-6f) {
        sum = phDivide3(sum, total);
    }
    m_cgOffset = sum;
    m_hasCGOffset = true;
}

/** @ 0x8228F250 | size: 0x18C */
void phBoundComposite::CalculateCentroid() {
    phVec4 sum = phSplat(0.0f);
    int count = 0;
    for (int i = 0; i < m_childCount; i++) {
        const phBound* child = GetChild(i);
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
        sum = phDivide3(sum, static_cast<float>(count));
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
    const bool hasCenterOfGravity = fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true);
    if (hasCenterOfGravity) {
        phVec4 centerOfGravity;
        phTokenizer_GetVector3(tokenizer, &centerOfGravity.x);
        m_cgOffset = centerOfGravity;
        m_hasCGOffset = true;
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
        phBound* child;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "name:", true)) {
            char name[128];
            phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
            child = phBound::LoadFile(name);
        } else {
            child = phBound::LoadFromTokenizer(tokenizer);
        }
        if (child != nullptr) {
            child->AddRef();
        }
        phBound* old = GetChild(index);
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
            phBound* child = GetChild(i);
            if (child != nullptr) {
                child->SetMaterial(materialId);
            }
        }
    }
    if (!hasCenterOfGravity) {
        CalculateCenterOfGravity();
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
        phBound* child = GetChild(i);
        if (child != nullptr) {
            child->UpdateWorldSpace(&world);
        }
    }
}

/** Slot 8 @ 0x8228EE00 | size: 0x78 */
float phBoundComposite::GetVolume() const {
    float volume = 0.0f;
    for (int i = 0; i < m_childCount; i++) {
        phBound* child = GetChild(i);
        if (child != nullptr) {
            volume = child->GetVolume() + volume;
        }
    }
    return volume;
}

/**
 * @ 0x8228EF10 | size: 0x188
 *
 * The rotation of the child matrices is ignored, as in the original.
 */
phVec4 phBoundComposite::SumInertia(float density, const float* masses, const phVec4* inertias) const {
    phVec4 sum = phSplat(0.0f);
    for (int i = 0; i < m_childCount; i++) {
        const phBound* child = GetChild(i);
        if (child == nullptr) {
            continue;
        }
        const float mass = masses != nullptr ? masses[i] : child->GetVolume() * density;
        phVec4 inertia = inertias != nullptr ? inertias[i] : child->GetInertia(mass);
        const phVec4 d = phGuestPtr<const phMat44>(m_pChildMatrices)[i].row[3] +
                         child->m_cgOffset - m_cgOffset;
        const phVec4 square = phRoundedScale(d, d);
        inertia.x += (square.z + square.y) * mass;
        inertia.y += (square.x + square.z) * mass;
        inertia.z += (square.x + square.y) * mass;
        sum = sum + inertia;
    }
    return sum;
}

/** Slot 9 @ 0x8228EE78 | size: 0x94. Spreads `mass` over the children by volume. */
phVec4 phBoundComposite::GetInertia(float mass) const {
    const float volume = GetVolume();
    if (!(volume > 0.0f)) {
        return phSplat(0.0f);
    }
    return SumInertia(mass / volume, nullptr, nullptr);
}

/** Slot 13 @ 0x82290830 | size: 0x68 */
void phBoundComposite::SetMaterial(uint32_t materialId) {
    for (int i = 0; i < m_childCount; i++) {
        phBound* child = GetChild(i);
        if (child != nullptr) {
            child->SetMaterial(materialId);
        }
    }
}

// ── Child lookup ────────────────────────────────────────────────────────────

/** @ 0x8228E750 | size: 0x68 */
int phBoundComposite::CountComponents() const {
    int count = m_childCount;
    for (int i = 0; i < m_childCount; i++) {
        const phBound* child = GetChild(i);
        if (child != nullptr && child->m_type == PH_BOUND_COMPOSITE) {
            count += static_cast<const phBoundComposite*>(child)->CountComponents();
        }
    }
    return count;
}

/** @ 0x8228F5C8 | size: 0xA0 */
int phBoundComposite::GetChildOfComponent(int component) const {
    const int childCount = m_childCount;
    if (component < childCount) {
        return component;
    }
    component -= childCount;
    for (int i = 0; i < childCount; i++) {
        const phBound* child = GetChild(i);
        if (child != nullptr && child->m_type == PH_BOUND_COMPOSITE) {
            const int count = static_cast<const phBoundComposite*>(child)->CountComponents();
            if (component < count) {
                return i;
            }
            component -= count;
        }
    }
    return 0;
}

/** @ 0x8228F508 | size: 0xBC */
phBound* phBoundComposite::FindComponent(int component, int* remaining) const {
    if (component < 0) {
        return nullptr;
    }
    if (component < m_childCount) {
        return GetChild(component);
    }

    int local = component;
    if (remaining == nullptr) {
        remaining = &local;
    }
    *remaining -= m_childCount;
    for (int i = 0; i < m_childCount; i++) {
        const phBound* child = GetChild(i);
        if (child != nullptr && child->m_type == PH_BOUND_COMPOSITE) {
            phBound* found = static_cast<const phBoundComposite*>(child)->FindComponent(*remaining, remaining);
            if (found != nullptr) {
                return found;
            }
        }
    }
    return nullptr;
}

// ── Materials ──────────────────────────────────────────────────────────────

/** Slot 14 @ 0x82290898 | size: 0x80 */
const rage::phMaterial* phBoundComposite::GetMaterialFromPartIndex(int partIndex, int component) const {
    const phBound* bound = FindComponent(component);
    return bound != nullptr ? bound->GetMaterialFromPartIndex(partIndex) : phBound_GetDefaultMaterial();
}

/** Slot 15 @ 0x82290988 | size: 0x68 */
const rage::phMaterial* phBoundComposite::GetComponentMaterial(int component) const {
    const phBound* bound = FindComponent(component);
    return bound != nullptr ? bound->GetComponentMaterial(0) : phBound_GetDefaultMaterial();
}

/** Slot 16 @ 0x82290918 | size: 0x6C */
int phBoundComposite::GetMaterialIndexFromPartIndex(int partIndex, int component) const {
    const phBound* bound = FindComponent(component);
    return bound != nullptr ? bound->GetMaterialIndexFromPartIndex(partIndex) : 0;
}

/** Slot 17 @ 0x8228F668 | size: 0x54 */
bool phBoundComposite::IsPolygonal(int component) const {
    const phBound* bound = FindComponent(component);
    return bound != nullptr ? bound->IsPolygonal(0) : false;
}

/** Slot 38 @ 0x82290708 | size: 0x7C */
const rage::phMaterial* phBoundComposite::GetMaterialOfComponent(int index, int component) const {
    const phBound* bound = FindComponent(component);
    return bound != nullptr ? bound->GetMaterial(index) : phBound_GetDefaultMaterial();
}

/** Slot 39 @ 0x822907A0 | size: 0x68 */
uint32_t phBoundComposite::GetMaterialIdOfComponent(int index, int component) const {
    const phBound* bound = FindComponent(component);
    return bound != nullptr ? bound->GetMaterialId(index) : 0;
}

/** Slot 11 @ 0x822906F0 | size: 0x14 */
const rage::phMaterial* phBoundComposite::GetMaterial(int index) const {
    return GetMaterialOfComponent(index, 0);
}

/** Slot 12 @ 0x82290788 | size: 0x14 */
uint32_t phBoundComposite::GetMaterialId(int index) const {
    return GetMaterialIdOfComponent(index, 0);
}

/** Slot 28 @ 0x8228DDA0 | size: 0x10 */
bool phBoundComposite::FindImpactsToSphere(phImpactListLayout* impacts) {
    return FindImpacts(impacts);
}

/**
 * Slot 34 @ 0x8228F6C0 | size: 0x1B0
 *
 * With reference counting on, each child gains a reference and the ones
 * replaced lose one.
 */
void phBoundComposite::Copy(const phBound* sourceBound) {
    const phBoundComposite* source = static_cast<const phBoundComposite*>(sourceBound);

    phBound::operator=(*source);
    m_childCount = source->m_childCount;
    for (int i = 0; i < 3; i++) {
        m_reservedAtEnd[i] = source->m_reservedAtEnd[i];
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
            phGuestPtr<phBound>(children[i])->Release(false);
        }
        children[i] = 0;

        const uint32_t child = sourceChildren[i];
        if (child != 0) {
            phGuestPtr<phBound>(child)->AddRef();
        }
        // The original then releases the slot's old value again, which it has
        // just cleared, so that call can never happen.
        children[i] = child;
        matrices[i] = sourceMatrices[i];
    }
}

/** Slot 10 @ 0x82290808 | size: 0x28. That of the first child. */
int phBoundComposite::GetMaterialCount() const {
    const phBound* child = GetChild(0);
    return child != nullptr ? child->GetMaterialCount() : 0;
}

/** Slot 37 @ 0x8228E820 | size: 0x8 */
void phBoundComposite::CalculateExtents() {
    UpdateExtents(false);
}
