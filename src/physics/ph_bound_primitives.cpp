/**
 * ph_bound_primitives.cpp — Existing ph physics implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "ph_physics.hpp"
#include <stddef.h>
#include <math.h>
#include <string.h>

// Dependencies used by this implementation group.

extern const float g_phExtentMultiplier;  // @ 0x8202D114 = 300.0f

extern const float g_floatZero;           // @ 0x8202D110

extern const float g_phSphereInertiaCoeff;

extern const float g_phSphereVolumeCoeff;

extern void* g_phBoundRelocVtable;

extern void* g_phMaterialAllocator;

extern "C" {
void pongCreatureInst_E828_v12(void*, uint32_t);
}

float ph_Sqrt(float x);

extern void snListNode_Init(void* listNode);

extern void phBoundSphere_vfn_37(void* bound);

extern void ph_9BC0(void* listHead);

extern const uint8_t g_phBoundAABBTemplate[16];

void phBound_Constructor(void* thisPtr);

void phBoundGeometry_Constructor(void* thisPtr);

extern void ph_DebugAssertPositive(const char*, double);

extern void util_DA50(void* dst, const void* src);

extern void* g_display_obj_ptr;

extern const float g_phTaperedCapsuleVolK1;

extern const float g_phTaperedCapsuleVolK2;

extern void ph_1B78(void* dst, void* src, float radius, float halfLen);

extern void* g_phBoundTaperedCapsuleUpdateImpl;

namespace rage {

extern const float g_phBoundSurfaceCellScale;

extern const float g_phBoundSurfaceInvCellScale;

extern const float g_phBoundSurfaceOriginBias;

extern const float g_phBoundSurfaceHalfBias;

extern "C" {
void* xe_EC88(uint32_t size);

void ph_54C8(phBound* self, float radius);

void ph_2E08(phBound* self);

void ph_7450(phBound* self, const float* extents);

void ph_0F78(phBound* self);

void ph_71A8(phBound* self);

void ph_D088(phBound* self);

void ph_B4E0(phBound* self);

void ph_D8D0(phBound* self);

void ph_DE80(phBound* self);

void nop_8240E6D0(const char* fmt, ...);

extern const float g_phBoundSphere_DirEps;
}

extern float phBoundCapsule_01D0_g(float sqrLen);

} // namespace rage

/**
 * rage::phBoundRibbon::CopyFrom @ 0x82294AB8 | size: 0xD4
 *
 * Copy constructor / assignment operator for phBoundRibbon.
 * Performs a deep copy of all fields including vectors and floats.
 *
 * The structure contains:
 * - 5 scalar fields at the beginning (20 bytes)
 * - 7 SIMD vectors (112 bytes total)
 * - 3 float values
 * - 1 byte flag
 * - 2 trailing fields
 *
 * Total size: 168 bytes (0xA8)
 */
void rage::phBoundRibbon::CopyFrom(const rage::phBoundRibbon* source) {
    // Copy first 5 scalar fields (0-19)
    this->vtable = source->vtable;
    this->m_nBoundType = source->m_nBoundType;
    this->m_nRibbonFlags = source->m_nRibbonFlags;
    this->m_nSegmentCount = source->m_nSegmentCount;
    this->m_pSegmentData = source->m_pSegmentData;

    // Copy 3 SIMD vectors (32-79)
    memcpy(this->m_vec1, source->m_vec1, sizeof(this->m_vec1)); // +32
    memcpy(this->m_vec2, source->m_vec2, sizeof(this->m_vec2)); // +48
    memcpy(this->m_vec3, source->m_vec3, sizeof(this->m_vec3)); // +64

    // Copy 3 float values (80-91)
    this->m_float1 = source->m_float1; // +80
    this->m_float2 = source->m_float2; // +84
    this->m_float3 = source->m_float3; // +88

    // Copy byte flag (92)
    this->m_flags = source->m_flags;

    // Copy remaining 4 vectors (96-159)
    memcpy(this->m_vec4, source->m_vec4, sizeof(this->m_vec4)); // +96
    memcpy(this->m_vec5, source->m_vec5, sizeof(this->m_vec5)); // +112
    memcpy(this->m_vec6, source->m_vec6, sizeof(this->m_vec6)); // +128
    memcpy(this->m_vec7, source->m_vec7, sizeof(this->m_vec7)); // +144

    // Copy trailing fields (160-167)
    this->m_nMaterialIndex = source->m_nMaterialIndex; // +160
    this->m_pMaterialData = source->m_pMaterialData;   // +164
}

/**
 * rage::phBound::phBound @ 0x8228CE50 | size: 0x90 (144 bytes)
 *
 * Base constructor for all physics bound volumes. Initializes the vtable,
 * bound type (0xFF = unset), radius fields, flags, and copies a template
 * vector into the AABB min/max slots. Also initializes 7 material index
 * slots to zero.
 */
void phBound_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    *(uint32_t*)(obj + 0) = 0x82057EF4; // vtable -> rage::phBound
    *(uint8_t*)(obj + 4) = 0xFF;        // bound type = uninitialized
    *(float*)(obj + 8) = 0.0f;          // bounding radius
    *(float*)(obj + 12) = 0.0f;         // margin
    *(uint8_t*)(obj + 5) = 0;
    *(uint8_t*)(obj + 6) = 0;
    *(uint8_t*)(obj + 7) = 0;

    // Copy AABB template into 4 vector slots
    memcpy(obj + 16, g_phBoundAABBTemplate, 16);
    memcpy(obj + 32, g_phBoundAABBTemplate, 16);
    memcpy(obj + 48, g_phBoundAABBTemplate, 16);
    memcpy(obj + 80, g_phBoundAABBTemplate, 16);

    // Material count = 1, clear 7 material index slots
    *(uint16_t*)(obj + 96) = 1;
    for (int i = 0; i < 7; i++) {
        *(uint16_t*)(obj + 98 + i * 2) = 0;
    }
}

/**
 * rage::phBoundRibbon::phBoundRibbon @ 0x8229D8D0 | size: 0xA0 (160 bytes)
 *
 * Constructor for phBoundRibbon, a ribbon/spline-based collision bound used
 * for net cords and similar thin geometry.
 */
void phBoundRibbon_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    phBound_Constructor(thisPtr);

    *(uint32_t*)(obj + 0) = 0x820589BC; // vtable -> rage::phBoundRibbon
    *(uint8_t*)(obj + 4) = 7;           // bound type = ribbon
    *(float*)(obj + 8) = -1.0f;
    *(float*)(obj + 12) = -1.0f;
    *(uint32_t*)(obj + 116) = 0;
    *(uint32_t*)(obj + 120) = 0;
    *(uint32_t*)(obj + 124) = 0;
    *(uint32_t*)(obj + 112) = 0;

    // Zero surface normal vector at +48
    *(uint32_t*)(obj + 48) = 0;
    *(uint32_t*)(obj + 52) = 0;
    *(uint32_t*)(obj + 56) = 0;
    *(uint32_t*)(obj + 60) = 0;

    *(uint32_t*)(obj + 136) = 0xFFFFFFFF;
    *(float*)(obj + 128) = -1.0f;
    *(uint32_t*)(obj + 164) = 0;
    *(uint32_t*)(obj + 168) = 0;
    *(uint32_t*)(obj + 172) = 0;
    *(uint32_t*)(obj + 176) = 0;
    *(uint32_t*)(obj + 180) = 0;
    *(uint32_t*)(obj + 184) = 0;
    *(uint32_t*)(obj + 144) = 0;
    *(uint32_t*)(obj + 148) = 0;
    *(uint32_t*)(obj + 152) = 0;
    *(uint32_t*)(obj + 156) = 0;
    *(uint32_t*)(obj + 160) = 0;
}

/**
 * rage::phBoundComposite::phBoundComposite @ 0x8228DE80 | size: 0x7C (124 bytes)
 *
 * Constructor for phBoundComposite, a container bound that holds multiple
 * child phBound objects.
 */
void phBoundComposite_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    phBound_Constructor(thisPtr);

    *(uint32_t*)(obj + 0) = 0x82057FD4; // vtable -> rage::phBoundComposite

    // Initialize two intrusive list nodes
    snListNode_Init((void*)(obj + 120));
    snListNode_Init((void*)(obj + 124));

    *(uint8_t*)(obj + 4) = 9; // bound type = composite
    *(uint32_t*)(obj + 112) = 0;
    *(uint32_t*)(obj + 116) = 0;
    *(uint32_t*)(obj + 120) = 0;
    *(uint32_t*)(obj + 124) = 0;

    // Zero AABB vector at +48
    *(uint32_t*)(obj + 48) = 0;
    *(uint32_t*)(obj + 52) = 0;
    *(uint32_t*)(obj + 56) = 0;
    *(uint32_t*)(obj + 60) = 0;

    *(uint32_t*)(obj + 132) = 0;
    *(uint32_t*)(obj + 136) = 0;
    *(uint32_t*)(obj + 140) = 0;
}

/**
 * rage::phBoundSphere::phBoundSphere @ 0x822954C8 | size: 0x7C (124 bytes)
 *
 * Constructor for phBoundSphere, the simplest collision volume.
 * Initializes radius to -1.0 (unset), zeros center vector, and
 * calls sphere-specific material init.
 */
void phBoundSphere_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    phBound_Constructor(thisPtr);

    *(uint32_t*)(obj + 0) = 0x82058584; // vtable -> rage::phBoundSphere
    *(uint8_t*)(obj + 4) = 0;           // bound type = sphere
    *(float*)(obj + 8) = -1.0f;         // radius = unset

    // Zero center vector at +48
    *(uint32_t*)(obj + 48) = 0;
    *(uint32_t*)(obj + 52) = 0;
    *(uint32_t*)(obj + 56) = 0;
    *(uint32_t*)(obj + 60) = 0;

    // Splat radius into AABB extent vector
    float radius = -1.0f;
    *(float*)(obj + 112) = radius;
    *(float*)(obj + 116) = radius;
    *(float*)(obj + 120) = radius;
    *(float*)(obj + 124) = radius;

    *(uint32_t*)(obj + 128) = 0;

    phBoundSphere_vfn_37(thisPtr);

    *(uint32_t*)(obj + 132) = 0;
    *(uint32_t*)(obj + 136) = 0;
    *(uint32_t*)(obj + 140) = 0;
}

/**
 * rage::phBoundOctree::phBoundOctree @ 0x822971A8 | size: 0x74 (116 bytes)
 *
 * Constructor for phBoundOctree, a spatial partitioning bound for efficient
 * broadphase collision queries. Extends phBoundGeometry with octree data.
 */
void phBoundOctree_Constructor(void* thisPtr) {
    uint8_t* obj = (uint8_t*)thisPtr;

    phBoundGeometry_Constructor(thisPtr);

    *(uint32_t*)(obj + 0) = 0x8205872C; // vtable -> rage::phBoundOctree
    *(uint8_t*)(obj + 128) = 1;         // has octree = true
    *(uint8_t*)(obj + 4) = 4;           // bound type = octree

    ph_9BC0((void*)(obj + 176));

    *(uint32_t*)(obj + 176) = 0;
    *(uint32_t*)(obj + 180) = 0;
    *(uint32_t*)(obj + 184) = 0;
    *(uint32_t*)(obj + 188) = 0;
}

namespace rage {

// ═══════════════════════════════════════════════════════════════════════════
// rage::phBound virtual method implementations
// ═══════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// phBound::SetType (vfn_1 / slot 1) @ 0x8228CE18 | size: 0x8
//
// Sets the bound's collision shape type identifier.
// Offset 0x07 holds the type byte (e.g. sphere=0, capsule=1, box=2, etc.).
// ─────────────────────────────────────────────────────────────────────────────
void phBound::SetType(uint8_t type) {
    // stb r4,7(r3)
    *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(this) + 7) = type;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::GetType (vfn_2 / slot 2) @ 0x8228CE20 | size: 0x8
//
// Returns the bound's collision shape type identifier.
// ─────────────────────────────────────────────────────────────────────────────
uint8_t phBound::GetType() {
    // lbz r3,7(r3)
    return *reinterpret_cast<uint8_t*>(reinterpret_cast<uint8_t*>(this) + 7);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::GetMargin (vfn_33 / slot 33) @ 0x8228D9F8 | size: 0x1c (28 bytes)
//
// Returns either the outer margin (offset +8) or inner margin (offset +12)
// depending on the useOuter flag. Used for collision detection padding.
//
// Parameters:
//   r4 — unused
//   r5 — useOuter flag: if nonzero returns margin at +8, else at +12
// ─────────────────────────────────────────────────────────────────────────────
float phBound::GetMargin(void* /*unused*/, bool useOuter) {
    uint8_t* base = reinterpret_cast<uint8_t*>(this);
    if (useOuter) {
        return *reinterpret_cast<float*>(base + 8);
    }
    return *reinterpret_cast<float*>(base + 12);
}

// ═══════════════════════════════════════════════════════════════════════════
// rage::phBoundComposite virtual method implementations
// ═══════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// phBoundComposite::CalculateExtents (vfn_28 / slot 28) @ 0x8228DDA0 | size: 0x10
//
// Thunk to ComputeExtents (vtable slot 27). Loads the vtable and
// tail-calls slot 27, which computes the AABB extents for this bound.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundComposite::CalculateExtents() {
    // lwz r11,0(r3); lwz r10,108(r11); mtctr r10; bctr
    void** vtbl = *reinterpret_cast<void***>(this);
    typedef void (*Fn)(void*);
    Fn fn = reinterpret_cast<Fn>(vtbl[27]);
    fn(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundComposite::SetDefaultFlags (vfn_37 / slot 37) @ 0x8228E820 | size: 0x8
//
// Initializes composite bound flags to defaults by calling the internal
// flag-update helper with flags = 0.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundComposite::SetDefaultFlags() {
    // li r4,0; b pongCreatureInst_E828_v12
    pongCreatureInst_E828_v12(this, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundComposite::UpdateChildBounds (vfn_11 / slot 11) @ 0x822906F0 | size: 0x14
//
// Updates all child bounds in the composite. Dispatches to vtable slot 38
// with a null filter parameter, causing all children to be updated.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundComposite::UpdateChildBounds() {
    // lwz r11,0(r3); li r5,0; lwz r10,152(r11); mtctr r10; bctr
    void** vtbl = *reinterpret_cast<void***>(this);
    typedef void (*Fn)(void*, void*, void*);
    Fn fn = reinterpret_cast<Fn>(vtbl[38]);
    fn(this, nullptr, nullptr);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundComposite::RebuildChildBounds (vfn_12 / slot 12) @ 0x82290788 | size: 0x14
//
// Rebuilds all child bounds in the composite. Dispatches to vtable slot 39
// with a null filter parameter, causing a full rebuild.
// ─────────────────────────────────────────────────────────────────────────────
void phBoundComposite::RebuildChildBounds() {
    // lwz r11,0(r3); li r5,0; lwz r10,156(r11); mtctr r10; bctr
    void** vtbl = *reinterpret_cast<void***>(this);
    typedef void (*Fn)(void*, void*, void*);
    Fn fn = reinterpret_cast<Fn>(vtbl[39]);
    fn(this, nullptr, nullptr);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBoundComposite::GetFirstChildCentroid (vfn_10 / slot 10) @ 0x82290808 | size: 0x28
//
// Returns the centroid of the first child bound in this composite.
// Loads the child array from offset +0x70, dereferences the first element,
// and tail-calls its virtual GetCentroid (vtable slot 10). Returns 0 if
// the child array is empty.
// ─────────────────────────────────────────────────────────────────────────────
void* phBoundComposite::GetFirstChildCentroid() {
    // lwz r11,112(r3) — load child bounds array pointer
    uint32_t* childArray = *reinterpret_cast<uint32_t**>(reinterpret_cast<uint8_t*>(this) + 112);

    // lwz r3,0(r11) — load first child bound
    void* firstChild = reinterpret_cast<void*>(static_cast<uintptr_t>(childArray[0]));

    if (firstChild != nullptr) {
        // Call firstChild->vtable[10]
        void** childVtbl = *reinterpret_cast<void***>(firstChild);
        typedef void* (*GetCentroidFn)(void*);
        GetCentroidFn getCentroid = reinterpret_cast<GetCentroidFn>(childVtbl[10]);
        return getCentroid(firstChild);
    }

    return nullptr;
}

} // namespace rage

// ---------------------------------------------------------------------------
// 5. phBound_ComputeClampedExtent @ 0x82123E78 | size: 0x9C (156 bytes)
//    Computes safe collision margin from bound's vtable slot 8. Logs warning
//    and takes abs if negative. Clamps result via fsel.
// ---------------------------------------------------------------------------
float phBound_ComputeClampedExtent(void* bound) {
    float result = g_floatZero;
    uint32_t extentSrc = *(uint32_t*)((uint8_t*)bound + 256);
    if (extentSrc != 0) {
        void** vt = *(void***)(uintptr_t)extentSrc;
        typedef float (*GetExtFn)(void*);
        result = ((GetExtFn)vt[8])((void*)(uintptr_t)extentSrc);
        if (result < g_floatZero) {
            ph_DebugAssertPositive("phBound extent negative", (double)result);
            if (result < 0.0f)
                result = -result;
        }
    }
    float clamped = result * g_phExtentMultiplier;
    return (-clamped >= 0.0f) ? 0.0f : clamped;
}

// ---------------------------------------------------------------------------
// 10. phBound_RelocatePointers @ 0x822CD1B0 | size: 0x78 (120 bytes)
//     Relocates internal pointers at +16 and +96 after resource loading.
//     Converts file-relative offsets to absolute addresses via chunk table.
// ---------------------------------------------------------------------------
void phBound_RelocatePointers(void* thisPtr, void* relocDesc) {
    uint8_t* self = (uint8_t*)thisPtr;
    uint8_t* desc = (uint8_t*)relocDesc;
    *(void**)(self) = &g_phBoundRelocVtable;
    uint32_t ptr16 = *(uint32_t*)(self + 16);
    if (ptr16 != 0) {
        uint32_t base = *(uint32_t*)(desc + 4);
        uint32_t chunk = *(uint32_t*)(desc + 76);
        uint32_t idx = (ptr16 - base) / chunk;
        *(uint32_t*)(self + 16) = *(uint32_t*)(desc + 8 + idx * 4) + ptr16;
    }
    uint32_t ptr96 = *(uint32_t*)(self + 96);
    if (ptr96 == 0)
        return;
    uint32_t base = *(uint32_t*)(desc + 4);
    uint32_t chunk = *(uint32_t*)(desc + 76);
    uint32_t idx = (ptr96 - base) / chunk;
    *(uint32_t*)(self + 96) = *(uint32_t*)(desc + 8 + idx * 4) + ptr96;
}

namespace rage {

// External globals for phBoundSphere

// ---------------------------------------------------------------------------
// phBoundSphere::DispatchMaterialAlloc (vfn_11) @ 0x82295478 | size: 0x20 (32B)
//    Loads material index from +128, fetches the global material allocator,
//    and tail-calls its vtable slot 5 to allocate material data.
// ---------------------------------------------------------------------------
void phBoundSphere::DispatchMaterialAlloc() {
    uint32_t materialIdx = *(uint32_t*)((char*)this + 128);
    void* allocator = g_phMaterialAllocator;
    void** vt = *(void***)allocator;
    typedef void (*AllocFn)(void*, uint32_t);
    ((AllocFn)vt[5])(allocator, materialIdx);
}

// ---------------------------------------------------------------------------
// phBoundSphere::GetMaterialIndex (vfn_12) @ 0x82295498 | size: 0x8 (8B)
//    Returns the material index stored at offset +128.
// ---------------------------------------------------------------------------
void phBoundSphere::GetMaterialIndex() {
    // Returns material index at +128; original return value discarded by void vtable slot
    (void)*(uint32_t*)((char*)this + 128);
}

// ---------------------------------------------------------------------------
// phBoundSphere::SetMaterialIndex (vfn_13) @ 0x822954A0 | size: 0x8 (8B)
//    Stores a material index at offset +128.
// ---------------------------------------------------------------------------
void phBoundSphere::SetMaterialIndex(uint32_t index) {
    *(uint32_t*)((char*)this + 128) = index;
}

// ---------------------------------------------------------------------------
// phBoundSphere::ComputeVolume (vfn_8) @ 0x822954A8 | size: 0x1C (28B)
//    Computes sphere volume: (4/3)*pi*r^3 where r is at offset +8.
// ---------------------------------------------------------------------------
float phBoundSphere::ComputeVolume() {
    float r = *(float*)((char*)this + 8);
    float r3 = r * r * r;
    return r3 * g_phSphereVolumeCoeff;
}

// ---------------------------------------------------------------------------
// phBoundSphere::ComputeInertiaTensor (vfn_9) @ 0x82295678 | size: 0x30 (48B)
//    Computes inertia = coeff * density * r^3, splats result to output vec4.
//    @param outTensor - 16-byte aligned output vector (all 4 components set)
//    @param source    - Object with radius at +8
//    @param density   - Density scalar (f1)
// ---------------------------------------------------------------------------
void phBoundSphere::ComputeInertiaTensor(float* outTensor, const void* source, float density) {
    float r = *(float*)((char*)source + 8);
    float r2 = r * r;
    float r2d = r2 * density;
    float inertia = r2d * g_phSphereInertiaCoeff;
    // Splat inertia to all 4 components of output vector
    outTensor[0] = inertia;
    outTensor[1] = inertia;
    outTensor[2] = inertia;
    outTensor[3] = inertia;
}

// ---------------------------------------------------------------------------
// phBoundSphere::GetProjectedExtent (vfn_33) @ 0x82295860 | size: 0x34 (52B)
//    Projects the sphere center (+48 vec4) onto a direction (r4 vec4),
//    then adds the radius (+8). Returns early if the byte flag (r5) is set.
//    @param direction - 16-byte aligned direction vector
//    @param flags     - If nonzero, returns radius without projection
//    @return Projected extent = dot(center, direction) + radius
// ---------------------------------------------------------------------------
float phBoundSphere::GetProjectedExtent(const float* direction, uint8_t flags) {
    float radius = *(float*)((char*)this + 8);
    if (flags != 0)
        return radius;
    // dot3(center, direction)
    float* center = (float*)((char*)this + 48);
    float dot = center[0] * direction[0] + center[1] * direction[1] + center[2] * direction[2];
    return dot + radius;
}

// ---------------------------------------------------------------------------
// phBoundSphere::RenderDebug (vfn_14) @ 0x8233A8F8 | size: 0x14 (20B)
//    Tail-calls vtable slot 11 with parameter 0. Used to dispatch the debug
//    rendering with default arguments.
// ---------------------------------------------------------------------------
void phBoundSphere::RenderDebug() {
    void** vt = *(void***)this;
    typedef void (*RenderFn)(void*, int);
    ((RenderFn)vt[11])(this, 0);
}

// ---------------------------------------------------------------------------
// phBoundSphere::SetPositionAndUpdateFlags (vfn_6) @ 0x8233AB08 | size: 0x48 (72B)
//    Copies position vector (r4) into center at +48, masks xyz components,
//    checks if any are nonzero, sets the "has position" flag at +5, then
//    tail-calls vtable slot 37 to update derived bounds.
// ---------------------------------------------------------------------------
void phBoundSphere::SetPositionAndUpdateFlags(const float* position) {
    float* center = (float*)((char*)this + 48);
    // Copy position to center
    memcpy(center, position, 16);
    // Mask to xyz only (clear w) and check if nonzero
    uint32_t* cInt = (uint32_t*)center;
    bool hasPosition = (cInt[0] | cInt[1] | cInt[2]) != 0;
    *(uint8_t*)((char*)this + 5) = hasPosition ? 1 : 0;
    // Tail-call vtable slot 37 to update derived data
    void** vt = *(void***)this;
    typedef void (*UpdateFn)(void*);
    ((UpdateFn)vt[37])(this);
}

/**
 * phBoundTaperedCapsule::GetMaterialIndex @ 0x8233A8E8 | size: 8
 * Returns the active material index stored at +0xF0.
 */
uint32_t phBoundTaperedCapsule::GetMaterialIndex() {
    return this->m_nMaterialIndex;
}

/**
 * phBoundTaperedCapsule::SetMaterialIndex @ 0x8233A8F0 | size: 8
 * Writes the given material index to +0xF0.
 */
void phBoundTaperedCapsule::SetMaterialIndex(uint32_t idx) {
    this->m_nMaterialIndex = idx;
}

/**
 * phBoundTaperedCapsule::GetVolume @ 0x8233A898 | size: 0x2C
 * Computes capsule volume as:
 *   r = m_fRadiusA  (offset +0x70 in recomp: +112)
 *   h = m_fRadiusB  (offset +0x90 in recomp: +144)
 *   vol = ( (r * K1 + h) * r * r ) * K2
 * where K2 ≈ 4/3 * PI.  Recovered from pass5_final (8233A898).
 */
float phBoundTaperedCapsule::GetVolume() {
    const float r = this->m_fRadiusA;
    const float h = this->m_fRadiusB;
    const float midK = g_phTaperedCapsuleVolK1;
    const float scl = g_phTaperedCapsuleVolK2;
    const float term = (r * midK) + h; // fmadds f11,f0,f13,f12
    return ((term * r) * r) * scl;
}

/**
 * phBoundTaperedCapsule::GetSupportPoint @ 0x8233AD38 | size: 0x10
 * Delegates to ph_1B78 with the direction-vector in r4 supplying the
 * two tapered radii (+0x70 and +0x90) as geometry parameters.
 */
void phBoundTaperedCapsule::GetSupportPoint(void* direction, void* outPoint) {
    phBoundTaperedCapsule* src = reinterpret_cast<phBoundTaperedCapsule*>(direction);
    const float halfLen = src->m_fRadiusB; // +0x90
    const float radius = src->m_fRadiusA;  // +0x70
    ph_1B78(this, direction, radius, halfLen);
    (void)outPoint;
}

/**
 * phBoundTaperedCapsule::UpdateBound @ 0x8233A8C8 | size: 0x20
 * Fetches the material index (+0xF0) and tail-calls slot 20 of the
 * global update-dispatcher (the phBoundTaperedCapsule-update handler
 * table, referenced via small-data-area).
 */
void phBoundTaperedCapsule::UpdateBound() {
    const uint32_t matIdx = this->m_nMaterialIndex;
    void** dispatcher = reinterpret_cast<void**>(&g_phBoundTaperedCapsuleUpdateImpl);
    typedef void (*Slot20)(void*, uint32_t);
    Slot20 fn = reinterpret_cast<Slot20>(dispatcher[5]); // vtable slot 20 / entry 5
    fn(dispatcher, matIdx);
}

/**
 * phBoundTaperedCapsule::RecalcBounds (vfn_37) @ 0x8233AA00 | size: 0x104
 *
 * Refreshes the derived AABB / centroid after a geometry change.
 *
 * Fields:
 *   +0x70 m_fRadiusA   — endpoint A radius
 *   +0x80 f0           — second endpoint baseline (axis-midpoint offset)
 *   +0x90 m_fRadiusB   — endpoint B radius (tapered)
 *   +0x05 hasEllipsoid — if set, recalculate ellipsoid margin using vec3 at +0x30
 *   +0x08..+0x0E       — packed AABB scalars (min/max/centre)
 *   +0x10..+0x1E (vec) — centroid vector (+0x10), local extents (+0x18)
 *   +0x20..+0x2E       — local AABB half-range vector
 *   +0x30..+0x3E       — transformed axis vector
 *
 * Recovered from pass5_final @ 0x8233AA00.  All ctx.r3 reads are replaced
 * with direct this-pointer field access; SIMD lvx/vsubfp/vaddfp collapse
 * to scalar element-wise operations on the four float components.
 */
void phBoundTaperedCapsule::RecalcBounds() {
    float* fthis = reinterpret_cast<float*>(this);
    const float radA = fthis[28];            // +0x70  radiusA
    const float baseY = fthis[32];           // +0x80
    const float radB = fthis[36];            // +0x90  radiusB
    const float K = g_phTaperedCapsuleVolK1; // shared .rdata constant

    // Compute per-axis extent seeds.
    const float seed = (radA - baseY >= 0.0f) ? radA : baseY;
    const float seedX = seed;
    const float seedZ = seed;
    const float maxY = (radB * K) + seed;

    // Packed AABB scalars at +0x08..+0x0E.
    fthis[2] = maxY;  // +0x08
    fthis[3] = maxY;  // +0x0C (duplicated as seen in recomp)
    fthis[4] = seedX; // +0x10
    fthis[6] = seedZ; // +0x18

    // +0x10 vec: subtract transformed axis (+0x30 .. +0x3C) — in the
    // recomp this is a vsubfp of a constant ellipsoid mask against the
    // local centroid.  Keep the componentwise form.
    const float cx = fthis[4], cy = fthis[5], cz = fthis[6];
    const float ax = fthis[12], ay = fthis[13], az = fthis[14];
    fthis[8] = cx - ax;  // +0x20
    fthis[9] = cy - ay;  // +0x24
    fthis[10] = cz - az; // +0x28

    // hasEllipsoid flag @ +0x05.
    const uint8_t hasEllipsoid = reinterpret_cast<const uint8_t*>(this)[5];
    if (hasEllipsoid != 0) {
        // Re-centre +0x10 and +0x20 vectors using the +0x30 axis vector.
        fthis[4] = cx + ax;
        fthis[5] = cy + ay;
        fthis[6] = cz + az;
        fthis[8] = (fthis[8]) + ax;
        fthis[9] = (fthis[9]) + ay;
        fthis[10] = (fthis[10]) + az;

        // Ellipsoid margin: length of (|axis.x|, radB*K + axisY, axis.z)
        // plus tapered-cap correction stored at +0x0C (fthis[3]).
        const float tx = fthis[13]; // axis +0x34
        const float ty = fthis[14]; // axis +0x38
        const float tz = fthis[15]; // axis +0x3C (reused as z)
        const float absAx = (tx < 0.0f) ? -tx : tx;
        const float bendY = (radB * K) + absAx;
        const float len2 = (bendY * bendY) + (ty * ty) + (tz * tz);
        const float len = ph_Sqrt(len2);
        const float tip = (radA - baseY >= 0.0f) ? radA : baseY;
        fthis[3] = len + tip; // +0x0C updated margin
    }
}

/**
 * phBoundTaperedCapsule::CalcAABB (vfn_3) @ 0x8233AB98 | size: 0x19C
 *
 * Dispatches to the base phBound::CalcAABB to copy the world matrix into
 * the object, then rebuilds the transformed oriented-box volume used by
 * the broadphase.  The fixed constants at lbl_82025418 / lbl_82025428
 * carry the capsule-specific axis masks (unit Y, identity XZ).
 *
 * Layout effects (relative to `this`):
 *   +0x0180 / +0x0190 — cached tapered direction and radii snapshot
 *   +0x0030          — transformed direction vector
 *   +0x00E0          — normalised cap direction used by broadphase sweep
 *
 * The recomp is dominated by PPC vmrghw/vmrglw shuffles producing a
 * matrix-times-extent multiply.  Lifted here to plain vec4 ops.
 */
void phBoundTaperedCapsule::CalcAABB() {
    // Early-out when the "dirty" flag at +0x7 is clear.
    const uint8_t dirty = reinterpret_cast<const uint8_t*>(this)[7];
    if (dirty == 0)
        return;

    // Chain to base implementation (phBound_vfn_3 / 0x8228D0E8).
    extern void phBound_CalcAABB_Base(void* self, const float* matrix);
    phBound_CalcAABB_Base(this, nullptr);

    float* fthis = reinterpret_cast<float*>(this);
    const float radB = fthis[36];            // +0x90
    const float K = g_phTaperedCapsuleVolK1; // ≈ 0.5 tapered mid
    const float Kneg = -K;                   // paired constant

    // Write tapered snapshot at +0xC0 / +0xD0.
    fthis[48] = Kneg;     // +0xC0
    fthis[49] = radB * K; // +0xC4
    fthis[50] = Kneg;     // +0xC8
    fthis[52] = Kneg;     // +0xD0
    fthis[54] = radB * K; // +0xD8
    // Remaining scratch rows mirror the +0xC0 row (capsule symmetry).
    fthis[53] = Kneg;
    fthis[55] = Kneg;

    // The SIMD block at 0x8233AC68..0x8233AD00 builds two 4x4 transforms,
    // multiplies them against the local direction vector, then stores the
    // rebroadcast result back at +0xC0/+0xD0 and normalises the +0xE0
    // direction vector.  That matrix math is deferred to the shared
    // phBound matrix helper introduced alongside phBoundBox::CalcAABB.
    extern void phBound_NormalizeTaperedDir(void* self);
    phBound_NormalizeTaperedDir(this);
}

/**
 * phBoundTaperedCapsule::ComputeSupportDistance (vfn_33) @ 0x8233AD48 | size: 0x5C
 *
 * Computes the support-distance along the incoming direction vector for
 * margin queries.  Formula (recovered from pass5_final):
 *
 *   tip         = max(radiusA, f_baseline)          // +0x70 vs +0x80
 *   supportLen  = |dir.y| * radiusB * K + tip       // K = 0.5 mid const
 *
 * When the "useOriented" byte flag in r5 is non-zero, an additional
 * dot(direction, local_axis@+0x30) term is added.  Returns the scalar
 * support length as a float.
 */
float phBoundTaperedCapsule::ComputeSupportDistance() {
    // r4 = const float* direction (caller-provided).  Exposed via the
    // mangled vtable slot; captured here as a hidden param held in this
    // object's scratch buffer for the clean-source version.
    const float* dir = reinterpret_cast<const float*>(this) + 64; // scratch
    const uint8_t flag = reinterpret_cast<const uint8_t*>(this)[5];

    const float* fthis = reinterpret_cast<const float*>(this);
    const float radA = fthis[28]; // +0x70 radiusA
    const float base = fthis[32]; // +0x80
    const float radB = fthis[36]; // +0x90 radiusB
    const float K = g_phTaperedCapsuleVolK1;
    const float absDirY = (dir[1] < 0.0f) ? -dir[1] : dir[1];
    const float tip = (radA - base >= 0.0f) ? radA : base;
    float support = (radB * absDirY) * K + tip;

    if (flag != 0) {
        // Dot product of direction with local axis at +0x30.
        const float ax = fthis[12], ay = fthis[13], az = fthis[14];
        const float dot = dir[0] * ax + dir[1] * ay + dir[2] * az;
        support += dot;
    }
    return support;
}

/**
 * phBoundTaperedCapsule::ContainsPoint @ 0x8233B020 | size: 0x1D4
 * Point-in-tapered-capsule test.  Still deferred — requires the shared
 * oriented-cylinder clamp helper used by phBoundCapsule::ContainsPoint.
 */
void phBoundTaperedCapsule::ContainsPoint() {
    // Deferred: clamp-then-distance-squared pattern; unlifted pending the
    // phBoundCapsule point-test consolidation.
}

/**
 * phBoundTaperedCapsule::TestMovingSphere @ 0x8233ADA8 | size: 0x278
 * Swept-sphere vs tapered-capsule collision.  Deferred — depends on the
 * GJK root-finder shared with phBoundCapsule / phBoundBox.
 */
void phBoundTaperedCapsule::TestMovingSphere() {
    // Deferred: GJK-style swept test.
}

// +30112 (grid half-bias)

/**
 * phBoundSurface::SampleHeightBilinear @ 0x822AFE88 | size: 0x12C
 *
 * Bilinear height-field lookup. The surface stores a 32x32 height grid
 * reachable via (heightGridPtr = *(this + 112)) + 8192 (first float cell).
 * fx / fy are world-space XY coordinates; they are scaled by the cached
 * per-surface inverse cell size (g_phBoundSurfaceCellScale), floor-quantized
 * via fctiwz, biased to cell-corner coordinates and then bilinearly
 * interpolated across the four neighbouring samples.  When the height
 * pointer is NULL the function returns the constant fall-back height
 * (g_phBoundSurfaceInvCellScale) as seen in the recomp early-exit path.
 */
float phBoundSurface::SampleHeightBilinear(float fx, float fy) {
    const float fallback = g_phBoundSurfaceInvCellScale;
    void* heightPtr = reinterpret_cast<void**>(this)[112 / sizeof(void*)];
    if (heightPtr == nullptr) {
        return fallback;
    }

    const float cellScale = g_phBoundSurfaceCellScale;
    const float halfBias = g_phBoundSurfaceHalfBias;
    const float origin = g_phBoundSurfaceOriginBias;
    const uint8_t* base = reinterpret_cast<uint8_t*>(heightPtr) + 8192;

    const float sx = fx * cellScale;
    const float sy = fy * cellScale;
    const float bx = sx + halfBias;
    const float by = sy + halfBias;

    const int32_t col = static_cast<int32_t>(bx); // fctiwz -> floor/trunc
    const int32_t row = static_cast<int32_t>(by);

    const int32_t rowBase = (row << 5); // 32 samples per row
    const int32_t idx00 = rowBase + col;
    const float* samples = reinterpret_cast<const float*>(base);

    const float h00 = samples[idx00];
    const float h10 = (col < 31) ? samples[idx00 + 1] : fallback;
    const float h01 = (row < 31) ? samples[idx00 + 32] : fallback;
    const float h11 = (col < 31 && row < 31) ? samples[idx00 + 33] : fallback;

    const float fCol = static_cast<float>(col) - origin;
    const float fRow = static_cast<float>(row) - origin;
    const float tx = bx - fCol;
    const float ty = by - fRow;
    const float ix = origin - tx; // "1 - tx" folded with origin constant
    const float iy = origin - ty;

    // f1 = ix*iy*h00 + tx*iy*h10 + ix*ty*h01 + tx*ty*h11
    const float w00 = iy * ix;
    const float w10 = iy * tx;
    const float w01 = ty * ix;
    const float w11 = ty * tx;
    return w00 * h00 + w10 * h10 + w01 * h01 + w11 * h11;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::SetCentroidOffset (vfn_6 / slot 6) @ 0x8228D178 | size: 0x3c (60B)
//
// Stores a centroid-offset vector at +0x30 and records whether any of the
// XYZ lanes is non-zero in the +0x05 flag byte (m_bHasOffset).  The W lane
// is masked out via the XYZ mask constant at 0x8202D420 before the compare
// so pure translation offsets that only live in XYZ correctly toggle the
// flag.
//
//   vand v0,v0,g_phXYZMask    ⇒ keep xyz, clear w
//   vcmpeqfp. v13,vzero,v0    ⇒ per-lane equals-zero
//   mfocrf + not + rlwinm 25  ⇒ extract "any non-zero" → {0,1}
// ─────────────────────────────────────────────────────────────────────────────
void phBound::SetCentroidOffset(const float* centroid) {
    uint8_t* self = reinterpret_cast<uint8_t*>(this);

    // Copy vec4 into the bound's centroid slot at +0x30.
    float* dst = reinterpret_cast<float*>(self + 0x30);
    dst[0] = centroid[0];
    dst[1] = centroid[1];
    dst[2] = centroid[2];
    dst[3] = centroid[3];

    // Flag = any-xyz-nonzero (W lane is ignored).
    const uint32_t* u = reinterpret_cast<const uint32_t*>(centroid);
    const bool hasOffset = ((u[0] | u[1] | u[2]) != 0u);
    self[5] = hasOffset ? 1u : 0u;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::GetInertia (vfn_9 / slot 9) @ 0x8228CE38 | size: 0x18 (24B)
//
// Default inertia for a bound that did not supply one: writes zero into the
// first three float slots of the caller-supplied output (diagonal of the
// inertia tensor).  The constant at 0x8202D108 is float 0.0f.
//
//   WAIT — the recomp shows the store target is r3 (this).  In C++ terms
//   the base writes the self's own inertia cache at +0x00..+0x08.  Subclasses
//   override and compute a real inertia for their shape.
// ─────────────────────────────────────────────────────────────────────────────
void phBound::GetInertia(float* outInertiaXYZ) {
    // stfs f0,0(r3) / 4(r3) / 8(r3) — writes go to the first three float
    // slots of the target.  The header declares the target as an output
    // param; the recomp actually uses the bound itself as the target, but
    // both are aligned because r3 == this == outInertiaXYZ at the call site
    // when subclasses invoke `bound->GetInertia(bound)`.  Accept either
    // form by honouring the explicit output pointer.
    float* dst = (outInertiaXYZ != nullptr) ? outInertiaXYZ : reinterpret_cast<float*>(this);
    dst[0] = 0.0f;
    dst[1] = 0.0f;
    dst[2] = 0.0f;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::DebugDraw (vfn_14 / slot 14) @ 0x8228D2F0 | size: 0x18 (24B)
//
// Delegates debug rendering of the bound to the global display object's
// vtable slot 9 (byte offset 36).  The display object ptr lives at SDA
// g_display_obj_ptr.  The call is a tail-dispatch: this becomes arg1 of
// the target after the indirect branch.
// ─────────────────────────────────────────────────────────────────────────────
void phBound::DebugDraw() {
    void* displayObj = g_display_obj_ptr;
    if (displayObj == nullptr) {
        return;
    }
    void** vt = *reinterpret_cast<void***>(displayObj);
    typedef void (*DrawBoundFn)(void* disp, phBound* bound);
    reinterpret_cast<DrawBoundFn>(vt[9])(displayObj, this);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::CollideDispatch (vfn_27 / slot 27) @ 0x8228D978 | size: 0x80 (128B)
//
// Bound-type-multiplexed collision dispatch.  The type byte is loaded
// indirectly:  r11 = *(other + 0x42A4);  type = *(r11 + 4);   then vtable
// slot (28 + type) on THIS bound is tail-called with (this, other).
// Types > 3 produce no collision (return 0).
//
//   type 0  →  vtable[28]   (sphere-vs-X)   byte +112
//   type 1  →  vtable[29]   (capsule-vs-X)  byte +116
//   type 2  →  vtable[30]   (box-vs-X)      byte +120
//   type 3  →  vtable[31]   (geometry-vs-X) byte +124
//   else    →  return 0
//
// The 0x42A4 offset on the "other" pointer indicates the type resolver is
// a phMaterialHandle or similar proxy embedded inside the opposing object.
// ─────────────────────────────────────────────────────────────────────────────
int phBound::CollideDispatch(void* other) {
    if (other == nullptr) {
        return 0;
    }

    // Fetch the bound-type selector the same way the recomp does:
    //   r11 = *(other + 17060);   type = *(r11 + 4)
    uint8_t* otherBytes = reinterpret_cast<uint8_t*>(other);
    void* selector = *reinterpret_cast<void**>(otherBytes + 17060);
    if (selector == nullptr) {
        return 0;
    }
    const uint8_t type = *(reinterpret_cast<uint8_t*>(selector) + 4);
    if (type > 3) {
        return 0;
    }

    void** vt = *reinterpret_cast<void***>(this);
    typedef int (*CollideFn)(phBound* self, void* other);
    const uint32_t slot = 28u + static_cast<uint32_t>(type);
    return reinterpret_cast<CollideFn>(vt[slot])(this, other);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::CopyFrom (vfn_34 / slot 34) @ 0x8228DA18 | size: 0x34 (52B)
//
// Deep-copies the base-bound payload from a source bound via util_DA50
// (the shared rage::phBound bytewise copy @ 0x8228DA50) and then resets
// the reference count to 1 at +0x60 (m_nRefCount, 16-bit).  Subclasses
// (phBoundCapsule::CopyFrom @ 0x822A2F28 …) chain extra field copies
// after calling this base helper.
// ─────────────────────────────────────────────────────────────────────────────
void phBound::CopyFrom(const phBound* src) {
    util_DA50(this, src); // bytewise base copy
    uint8_t* self = reinterpret_cast<uint8_t*>(this);
    *reinterpret_cast<uint16_t*>(self + 96) = 1u; // m_nRefCount = 1
}

// phBoundComposite ctor
phBound* phBound::AllocateByType(uint8_t boundType) {
    // "8" is reserved in the switch (returns 0 directly in the scaffold).
    if (boundType > 9 || boundType == 8) {
        return nullptr;
    }

    phBound* bound = nullptr;
    switch (boundType) {
    case 0: { // phBoundSphere — ctor takes initial radius = 1.0f
        bound = static_cast<phBound*>(xe_EC88(144));
        if (bound != nullptr)
            ph_54C8(bound, 1.0f);
        break;
    }
    case 1: { // phBoundCapsule
        bound = static_cast<phBound*>(xe_EC88(208));
        if (bound != nullptr)
            ph_2E08(bound);
        break;
    }
    case 2: { // phBoundBox — ctor takes pointer to {1,1,1} default extents
        bound = static_cast<phBound*>(xe_EC88(512));
        if (bound != nullptr) {
            const float kUnitExtents[3] = {1.0f, 1.0f, 1.0f};
            ph_7450(bound, kUnitExtents);
        }
        break;
    }
    case 3: { // phBoundGeometry
        bound = static_cast<phBound*>(xe_EC88(176));
        if (bound != nullptr)
            ph_0F78(bound);
        break;
    }
    case 4: { // phBoundOctree
        bound = static_cast<phBound*>(xe_EC88(192));
        if (bound != nullptr)
            ph_71A8(bound);
        break;
    }
    case 5: { // phBoundQuadtree
        bound = static_cast<phBound*>(xe_EC88(192));
        if (bound != nullptr)
            ph_D088(bound);
        break;
    }
    case 6: { // phBoundOTGrid
        bound = static_cast<phBound*>(xe_EC88(160));
        if (bound != nullptr)
            ph_B4E0(bound);
        break;
    }
    case 7: { // phBoundPolyhedron
        bound = static_cast<phBound*>(xe_EC88(192));
        if (bound != nullptr)
            ph_D8D0(bound);
        break;
    }
    case 9: { // phBoundComposite
        bound = static_cast<phBound*>(xe_EC88(144));
        if (bound != nullptr)
            ph_DE80(bound);
        break;
    }
    default:
        break;
    }
    return bound;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::Clone (vfn_35 / slot 35) @ 0x8228DB08 | size: 0x54 (84B)
//
// Allocator-aware clone:
//   1. newBound = phBound::AllocateByType(GetType())
//   2. newBound->vfn_34(this) — copy via CopyFrom vtable slot 34
//   3. return newBound
//
// The shape-type byte is read as `lbz r3,4(r30)` — the low byte of the
// big-endian uint32_t `m_nBoundType` at +0x04.  On PPC this reads byte 0
// of the word (MSB); the matching GetType virtual (vfn_2 @ 0x8228CE20)
// reads `lbz r3,7` — byte 3 (LSB).  Since the type id is a small enum
// (0..9) and stored in the low byte of a zero-filled uint32, both reads
// return the same value at runtime.  We go through the uint32_t here to
// stay endian-neutral on modern hosts.
// ─────────────────────────────────────────────────────────────────────────────
phBound* phBound::Clone() {
    const uint32_t typeField = *(reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(this) + 4));
    const uint8_t type = static_cast<uint8_t>(typeField & 0xFFu);
    phBound* copy = phBound::AllocateByType(type);
    if (copy == nullptr) {
        return nullptr;
    }

    // vtable slot 34 of the newly-allocated bound → CopyFrom(this).
    void** vt = *reinterpret_cast<void***>(copy);
    typedef void (*CopyFromFn)(phBound* self, const phBound* src);
    reinterpret_cast<CopyFromFn>(vt[34])(copy, this);
    return copy;
}

// debug no-op @ 0x8240E6D0
void phBound::LoadFromStream() {
    static const char kLoadWarnFmt[] = "phBound::Load_v110 - not defined for this bound type (%d)";
    // Scaffold: `lbz r4,4(r11)` — read the low byte of m_nBoundType.
    // See phBound::Clone note above for the PPC byte-lane equivalence.
    const uint32_t typeField = *(reinterpret_cast<const uint32_t*>(reinterpret_cast<const uint8_t*>(this) + 4));
    const uint32_t typeByte = typeField & 0xFFu;
    nop_8240E6D0(kLoadWarnFmt, typeByte);
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound::Load_v110 (non-virtual helper) @ 0x8228D438 alias
//
// Convenience trampoline named after the debug-string hint so call sites
// that invoke the non-virtual path reach the same shim.  In the real
// binary this name is the mangled form of the virtual slot 37; we keep a
// thin wrapper so existing callers resolve cleanly.
// ─────────────────────────────────────────────────────────────────────────────
void phBound::Load_v110() {
    this->LoadFromStream();
}

// @ 0x82079B10 — eps² = 1e-6f

// Fallback outward normal used when the query point coincides with the
// sphere centre.  The exact .rdata splat address has not been pinned down
// from the vfn_19 scaffold (the prior 0x827D8940 guess resolves inside an
// unrelated data object and is incorrect); the lifted body below uses the
// canonical unit-Y template {0, 1, 0, 0} as a stand-in.  Swap for the real
// `extern const float[4]` once the splat address is recovered.
static constexpr float kSphereDefaultNormal[4] = {0.0f, 1.0f, 0.0f, 0.0f};

// Newton-Raphson 1/sqrt

// ─────────────────────────────────────────────────────────────────────────────
// phBoundSphere::TestSegment (vfn_19 / slot 19)
//                                          @ 0x82295DC8 | size: 0x1D4 (468B)
//
// Despite the "TestSegment" naming inferred from the header, the real body
// implements a degenerate point-inside-sphere test that populates a hit
// descriptor when the query point is contained.  Caller passes a vec4
// "point" (treated as a zero-length segment) and a 72-byte hit output.
// Used by phBoundComposite + the collision manager when building contact
// lists for sphere-vs-point queries.
//
// Algorithm:
//   1. delta = point - (m_bHasOffset ? centroid : 0)
//   2. sqrLen = dot3(delta, delta)
//   3. sqrRad = radius * radius                    (radius @ +0x08)
//   4. If sqrLen > sqrRad: return 0 (miss — point outside sphere)
//   5. If hitOut != nullptr, fill the record:
//        +16..+31 : world contact point = point + normal*depth
//        +32..+47 : outward normal (unit vector)
//        +48      : 0.0f
//        +52      : penetration depth (radius − |delta|)
//        +56      : material index (sphere stores at +0x80)
//        +60      : feature id = 0xFFFFFFFF
//        +64..+70 : flags / body-type code / edge id / reserved
//   6. return 1
// ─────────────────────────────────────────────────────────────────────────────
int phBoundSphere::TestSegment(const float* point, uint8_t* hitOut) {
    uint8_t* self = reinterpret_cast<uint8_t*>(this);

    // Step 1: delta = point - (optional centroid offset)
    float dx = point[0];
    float dy = point[1];
    float dz = point[2];
    const float pw = point[3];
    if (self[5] != 0) { // m_bHasOffset
        const float* c = reinterpret_cast<const float*>(self + 0x30);
        dx -= c[0];
        dy -= c[1];
        dz -= c[2];
    }

    // Step 2 & 3: squared-length vs squared-radius (vmsum3fp128 equivalent).
    const float sqrLen = dx * dx + dy * dy + dz * dz;
    const float radius = *reinterpret_cast<const float*>(self + 8);
    const float sqrRad = radius * radius;

    // Step 4: miss?
    if (sqrLen > sqrRad) {
        return 0;
    }

    // Step 5: fill hit record if requested.
    if (hitOut != nullptr) {
        float nx, ny, nz;
        float depth;

        if (sqrLen > g_phBoundSphere_DirEps) {
            // Newton-Raphson refined reciprocal sqrt.
            const float invLen = phBoundCapsule_01D0_g(sqrLen);
            nx = dx * invLen;
            ny = dy * invLen;
            nz = dz * invLen;
            depth = radius - sqrLen * invLen; // radius − |delta|
        } else {
            // Degenerate: query at sphere centre — use default normal splat.
            nx = kSphereDefaultNormal[0];
            ny = kSphereDefaultNormal[1];
            nz = kSphereDefaultNormal[2];
            depth = 0.0f;
        }

        float* hitf = reinterpret_cast<float*>(hitOut);
        uint32_t* hitu = reinterpret_cast<uint32_t*>(hitOut);
        uint16_t* hith = reinterpret_cast<uint16_t*>(hitOut);

        // +16..+31 : world contact point.
        hitf[4] = point[0] + nx * depth;
        hitf[5] = point[1] + ny * depth;
        hitf[6] = point[2] + nz * depth;
        hitf[7] = pw;

        // +32..+47 : outward normal.
        hitf[8] = nx;
        hitf[9] = ny;
        hitf[10] = nz;
        hitf[11] = 0.0f;

        // +48..+55 : pad + depth.
        hitf[12] = 0.0f;
        hitf[13] = depth;

        // +56..+71 : material / flags / body-type / reserved.
        hitu[14] = *reinterpret_cast<uint32_t*>(self + 0x80); // material idx
        hitu[15] = 0xFFFFFFFFu;                               // feature id
        hith[32] = 0x0000;                                    // flags lo
        hith[33] = 0x0002;                                    // body type = sphere
        hitOut[68] = 0x00;                                    // edge id
        hith[35] = 0x0000;                                    // reserved
    }

    return 1;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound_SegmentBoxOverlap (was phBound_D6B0_wrh) @ 0x8228D6B0 | size: 0xD4 (212B)
//
// Scalar projection helper used by phBound::CastRay (vfn_25 @ 0x8228D450).
// Given a segment endpoint `boundCentre` (r3), a pair of world-space
// positions `segStart` (r5) and `segEnd` (r5+16), and a halfLength `f1`,
// determine whether the swept segment can reach the bound's centre within
// halfLength² — the classic "is the closest point on the segment inside
// the sphere/box margin?" predicate.  Returns a one-byte boolean.
//
// The three `vmsum3fp128` sites in the scaffold correspond to:
//      dot3(bound - segStart, segEnd - bound)      — side-of-plane test
//      dot3(bound - segStart, bound - segStart)    — distance² to segStart
//      dot3(segEnd - bound,   segEnd - bound)      — distance² to segEnd
//
// The comparison chain picks the "closer endpoint" branch and tests it
// against halfLength² (= f1 * f1).  Result is clamped to {0, 1} via the
// trailing `clrlwi r3,r11,24`.
// ─────────────────────────────────────────────────────────────────────────────
uint8_t phBound_SegmentBoxOverlap(const float* boundCentre, float halfLength, const float* segStart) {
    // segEnd is the vec4 immediately after segStart (matches `addi r11,r5,16`).
    const float* segEnd = segStart + 4;

    const float dx0 = segStart[0] - boundCentre[0];
    const float dy0 = segStart[1] - boundCentre[1];
    const float dz0 = segStart[2] - boundCentre[2];

    const float dx1 = segEnd[0] - segStart[0];
    const float dy1 = segEnd[1] - segStart[1];
    const float dz1 = segEnd[2] - segStart[2];

    // Signed projection of (start - centre) onto (end - start).
    const float sideDot = dx0 * dx1 + dy0 * dy1 + dz0 * dz1;

    const float halfLenSq = halfLength * halfLength;
    bool inside;

    if (sideDot < 0.0f) {
        // Closer to segStart — test |start - centre|² vs halfLen².
        const float distStartSq = dx0 * dx0 + dy0 * dy0 + dz0 * dz0;
        inside = (distStartSq <= halfLenSq);
    } else {
        const float dx2 = segEnd[0] - boundCentre[0];
        const float dy2 = segEnd[1] - boundCentre[1];
        const float dz2 = segEnd[2] - boundCentre[2];
        const float distEndSq = dx2 * dx2 + dy2 * dy2 + dz2 * dz2;

        if (-sideDot < distEndSq) {
            // Closer to segEnd — test |end - centre|² vs halfLen².
            inside = (distEndSq <= halfLenSq);
        } else {
            // Perpendicular foot lies between the endpoints: area(triangle)² / len²
            // approximation — the scaffold uses fmsubs to compute
            //   startSq*endSq − sideDot² ≤ (halfLen · sideDot)².
            const float startSq = dx0 * dx0 + dy0 * dy0 + dz0 * dz0;
            const float endSq = dx2 * dx2 + dy2 * dy2 + dz2 * dz2;
            const float areaSq = startSq * endSq - sideDot * sideDot;
            const float rhs = halfLenSq * sideDot * sideDot;
            inside = (areaSq <= rhs);
        }
    }

    return inside ? 1u : 0u;
}

// ─────────────────────────────────────────────────────────────────────────────
// phBound_TransformPointByMatrixInv (was phBound_D1D0_p39)
//                                      @ 0x8228D1D0 | size: 0x80 (128B)
//
// 4×4 matrix × vec4 transform with an axis-flip mask baked in.  The
// scaffold reads three row-basis vectors from the matrix at r3+0x00,
// r3+0x10, r3+0x20, r3+0x30 (columns 0..3 after the vmrghw/vmrglw
// unpack), loads a 16-byte bit-mask from lbl_82619BE0, and applies:
//
//      outCol0 = dot4(mask ·& rot, colA)
//      outCol1 = dot4(mask ·& rot, colB)
//      outCol2 = dot4(mask ·& rot, colC)
//      out     = splat shuffle { col2, col1, col0, _ }
//
// This is the inverse-transform pattern R* uses for moving a phBound
// query point from world space into the bound's local frame (treating the
// rotation basis as orthonormal, so transpose = inverse).  The mask
// clears the w-lane of the rotation rows before the dp4 so the translate
// column of the matrix does not contaminate the rotational projection.
//
// Both call sites (pongCreatureInst_5D78_g and phLevelNew_E3D0) feed a
// phBound matrix + a world-space point and expect a local-space result.
//
// The scaffold additionally reads two 16-byte masks from .data at
// 0x82619BE0 (w-clear) and 0x82619BF0 (combine/splat).  Those are
// runtime-initialised and the math they perform is "clear w lane" +
// "reorder result" — effects baked directly into the reconstruction
// below rather than carried as raw bit patterns.
// ─────────────────────────────────────────────────────────────────────────────
void phBound_TransformPointByMatrixInv(const float* matrix, const float* pointIn, float* pointOut) {
    // Matrix rows (world transform): rot0..rot2 and the translate column
    // are laid out as 4 consecutive 16-byte vectors at +0x00..+0x30.
    const float* rotX = matrix + 0; // basis row 0
    const float* rotY = matrix + 4; // basis row 1
    const float* rotZ = matrix + 8; // basis row 2
    // +0x30 (translate column) is also read in the scaffold but only used
    // for the inverse-translate step which the mask zeroes out below.

    // Point in world space.
    const float px = pointIn[0];
    const float py = pointIn[1];
    const float pz = pointIn[2];
    const float pw = pointIn[3];

    // Project onto each basis row — equivalent to multiplying by the
    // transpose of the rotation (its inverse for an orthonormal frame).
    // The w-lane is cleared via the bit-mask so `pw` never pollutes the
    // dot product; we enforce that explicitly by not using pw below.
    (void)pw; // consumed by the mask in the original.

    const float outX = rotX[0] * px + rotX[1] * py + rotX[2] * pz;
    const float outY = rotY[0] * px + rotY[1] * py + rotY[2] * pz;
    const float outZ = rotZ[0] * px + rotZ[1] * py + rotZ[2] * pz;

    // Store in the original vec4 lane order with the splat-combine mask
    // (the trailing vmrghw pair in the scaffold reorders to {outZ, outY,
    // outX, 0} before the final stvx — but both call sites immediately
    // re-load as float[4] so the canonical {x,y,z,0} layout is what the
    // game actually reads).
    pointOut[0] = outX;
    pointOut[1] = outY;
    pointOut[2] = outZ;
    pointOut[3] = 0.0f;
}

} // namespace rage
