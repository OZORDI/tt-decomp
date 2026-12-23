/**
 * ph_archetype.cpp — rage::phArchetype, phArchetypePhys and phArchetypeDamp.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_layout.hpp"
#include "ph_physics.hpp"
#include "ph_tokenizer.hpp"
#include "rage/data/resource_map.hpp"

#include <string.h>
#include <strings.h>

extern "C" void rage_free(void* memory);  // operator delete @ 0x820C00C0

// Constructors of the two reference fields. They relocate the pointer while a
// resource is being loaded and otherwise clear it.
extern void snListNode_Init(void* reference);                       // @ 0x82121B00
extern void phBoundRef_Construct(void* reference);  // @ 0x823D8108

extern void* phBound_LoadFile(const char* name);  // loads a bound file @ 0x8228C3C0
extern void* phBound_LoadFromTokenizer(void* tokenizer);   // reads a bound from a tokenizer @ 0x8228CA78

extern uint16_t    g_phDefaultPropertyFlags;  // @ 0x826065E8
extern const float g_phVectorOne[4];          // @ 0x825CB7C0  { 1, 1, 1, 0 }

namespace rage {

namespace {

const uint32_t kVtableBase = 0x82059B40;
const uint32_t kVtableArchetype = 0x82059B4C;
const uint32_t kVtablePhys = 0x82059B9C;
const uint32_t kVtableDamp = 0x82059BEC;

const int kArchetypeFileVersion = 100;
const float kWaterDensity = 1000.0f;   // densities in the files are relative to this
const float kDefaultDensity = 300.0f;

} // namespace

// =============================================================================
// phArchetypeBase
// =============================================================================

/** phArchetypeBase::ScalarDestructor @ 0x822C9498 | size: 0x48 | slot 0 */
void* phArchetypeBase::ScalarDestructor(uint32_t flags) {
    m_pVtable = kVtableBase;
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

// =============================================================================
// phArchetype
// =============================================================================

/** phArchetype::Construct (ph_98B8) @ 0x822C98B8 | size: 0x5C */
phArchetype* phArchetype::Construct(void* memory) {
    phArchetype* self = static_cast<phArchetype*>(memory);
    self->m_pVtable = kVtableArchetype;
    snListNode_Init(&self->m_unk08);
    phBoundRef_Construct(&self->m_pBound);
    self->m_type = PH_ARCHETYPE_BASE;
    self->m_refCount = 0;
    self->m_pBound = 0;
    self->m_unk08 = 0;
    self->Reset();
    return self;
}

/** phArchetype::Destruct (ph_99C8) @ 0x822C99C8 | size: 0x5C */
void phArchetype::Destruct() {
    m_pVtable = kVtableArchetype;
    if (m_pBound != 0) {
        phBound_Release(phGuestPtr(m_pBound), 1);
    }
    m_pBound = 0;
    m_pVtable = kVtableBase;
}

/** phArchetype::ScalarDestructor @ 0x822C9918 | size: 0x50 | slot 0 */
void* phArchetype::ScalarDestructor(uint32_t flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** phArchetype::GetTypeName @ 0x822C94E0 | size: 0xC | slot 2 */
const char* phArchetype::GetTypeName() {
    return "BASE";
}

/** phArchetype_PlacePointer @ 0x82243DA0 | size: 0x80 (was SinglesNetworkClient_3DA0_w) */
void phArchetype_PlacePointer(const ResourceMap& map, uint32_t& pointer) {
    Relocate(pointer, map);
    if (pointer != 0) {
        phArchetype* const archetype = phGuestPtr<phArchetype>(pointer);
        archetype->m_pVtable = kVtableArchetype;
        snListNode_Init(&archetype->m_unk08);
        phBoundRef_Construct(&archetype->m_pBound);
    }
}

/** phArchetype::Reset @ 0x822C9968 | size: 0x60 | slot 3 */
void phArchetype::Reset() {
    if (m_pBound != 0) {
        phBound_Release(phGuestPtr(m_pBound), 1);
    }
    m_pBound = 0;
    m_typeFlags = 1;
    m_includeFlags = 0xFFFFFFFF;
    m_propertyFlags = g_phDefaultPropertyFlags;
}

/**
 * phArchetype::LoadData @ 0x822C9A28 | size: 0x1F0 | slot 4
 *
 * Reads the fields common to all types. Without a `bound` from the caller the
 * bound comes from "boundsource: file <name>", from "boundsource: local { ... }"
 * or, by default, from the file with the same name as this one.
 */
void phArchetype::LoadData(void* tokenizer, void* bound) {
    if (bound == nullptr) {
        if (fiAsciiTokenizer_CheckToken(tokenizer, "boundsource:", true)) {
            char token[128];
            phTokenizer_GetToken(tokenizer, token, sizeof token);
            if (strcasecmp(token, "file") == 0) {
                phTokenizer_GetToken(tokenizer, token, sizeof token);
                bound = phBound_LoadFile(token);
            } else if (strcasecmp(token, "local") == 0) {
                phTokenizer_SkipToken(tokenizer, "{");
                bound = phBound_LoadFromTokenizer(tokenizer);
                phTokenizer_SkipToken(tokenizer, "}");
            } else {
                nop_8240E6D0("phArchetype:Load - boundsource unknown, '%s'", token);
            }
        } else {
            bound = phBound_LoadFile(phTokenizer_GetFileName(tokenizer));
        }
    }
    SetBound(bound);

    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "TypeFlags:", 1)) {
        m_typeFlags = static_cast<uint32_t>(phTokenizer_GetInt(tokenizer));
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "IncludeFlags:", 1)) {
        m_includeFlags = static_cast<uint32_t>(phTokenizer_GetInt(tokenizer));
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "PropertyFlags:", 1)) {
        m_propertyFlags = static_cast<uint16_t>(phTokenizer_GetInt(tokenizer));
    }
}

/**
 * phArchetype::CopyFrom @ 0x822C9C18 | size: 0xB4 | slot 5
 *
 * Copies into the existing bound (bound slot 34) or takes a clone of the source's
 * (bound slot 35). The new object starts without references.
 */
void phArchetype::CopyFrom(const phArchetype* source) {
    m_typeFlags = source->m_typeFlags;
    m_includeFlags = source->m_includeFlags;
    m_propertyFlags = source->m_propertyFlags;
    m_refCount = 0;
    m_unk08 = source->m_unk08;

    if (m_pBound != 0) {
        phGuestVCall<34>(phGuestPtr(m_pBound), source->m_pBound);
    } else if (source->m_pBound != 0) {
        SetBound(phGuestVCall<35, void*>(phGuestPtr(source->m_pBound)));
        phBound_Release(phGuestPtr(m_pBound), 1);  // the clone's own reference
    }
    m_refCount = 0;
}

/**
 * phArchetype::Clone @ 0x822C9CD0 | size: 0xC8 | slot 6
 *
 * As in the original, a failed allocation or an unknown type ends in a call
 * through a null object.
 */
phArchetype* phArchetype::Clone() const {
    phArchetype* self = const_cast<phArchetype*>(this);
    phArchetype* copy = phArchetype_CreateByType(phGuestVCall<1, int32_t>(self));
    phGuestVCall<5>(copy, self);
    return copy;
}

/** phArchetype::GetUnitMass @ 0x822C94F0 | size: 0xC | slots 7, 8 and 12 */
float phArchetype::GetUnitMass() {
    return 1.0f;
}

/** phArchetype::GetUnitInertia @ 0x822C9500 | size: 0xC | slots 9 and 10 */
const float* phArchetype::GetUnitInertia() {
    return g_phVectorOne;
}

/**
 * phArchetype::CalcInvInertiaMatrix @ 0x822C9510 | size: 0x48 | slot 11
 *
 * Writes the identity matrix with a zero fourth row. The w lanes of the first
 * three rows are left alone.
 */
void phArchetype::CalcInvInertiaMatrix(const phArchetype* /*self*/, const float* /*matrix*/, float* out) {
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            out[row * 4 + column] = row == column ? 1.0f : 0.0f;
        }
    }
    out[12] = out[13] = out[14] = out[15] = 0.0f;
}

/** phArchetype::SetBound (ph_9E50) @ 0x822C9E50 | size: 0x70 — swaps the counted reference */
void phArchetype::SetBound(void* bound) {
    if (bound != nullptr && g_phBoundRefCounting != 0) {
        static_cast<phBoundLayout*>(bound)->m_refCount++;
    }
    if (m_pBound != 0) {
        phBound_Release(phGuestPtr(m_pBound), 1);
    }
    m_pBound = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bound));
}

/**
 * phArchetype::CreateOfType (ph_9750) @ 0x822C9750 | size: 0x164
 *
 * Reads "version: 100" and "type: BASE|PHYS|DAMP" and makes an empty object of
 * that type. Null for another version or type.
 */
phArchetype* phArchetype::CreateOfType(void* tokenizer) {
    phTokenizer_SkipToken(tokenizer, "version:");
    const int version = phTokenizer_GetInt(tokenizer);
    if (version != kArchetypeFileVersion) {
        nop_8240E6D0("phArchetype:CreateOfType - unknown version number, %d", version);
        return nullptr;
    }

    phTokenizer_SkipToken(tokenizer, "type:");
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "BASE", 1)) {
        return phArchetype_CreateByType(PH_ARCHETYPE_BASE);
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "PHYS", 1)) {
        return phArchetype_CreateByType(PH_ARCHETYPE_PHYS);
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "DAMP", 1)) {
        return phArchetype_CreateByType(PH_ARCHETYPE_DAMP);
    }
    return nullptr;
}

/**
 * phArchetype::Load @ 0x822C9610 | size: 0x13C
 *
 * Reads "<name>.phys". The file is opened once to find out whether it exists and
 * then again to be read. Bit 7 of the collision flags silences the message about
 * a missing file.
 */
phArchetype* phArchetype::Load(const char* name, void* bound) {
    if (fiStreamBuf* probe = fiStreamBuf_OpenAll(&g_assetManager, name, "phys", 1, true)) {
        fiStreamBuf_Close(probe);
        if (fiStreamBuf* stream = fiStreamBuf_OpenAll(&g_assetManager, name, "phys", 0, true)) {
            phTokenizerStorage tokenizer;
            tokenizer.Init(name, stream);

            phArchetype* archetype = CreateOfType(&tokenizer);
            phGuestVCall<4>(archetype, &tokenizer, bound);
            fiStreamBuf_Close(static_cast<fiStreamBuf*>(stream));
            return archetype;
        }
    }

    if ((g_phCollisionFlags & 0x80) == 0) {
        nop_8240E6D0("phArchetype::Load() -- .phys file %s does not exist", name);
    }
    return nullptr;
}

// =============================================================================
// phArchetypePhys
// =============================================================================

/** phArchetypePhys::Construct (ph_9EC0_1) @ 0x822C9EC0 | size: 0x78 */
phArchetypePhys* phArchetypePhys::Construct(void* memory) {
    phArchetypePhys* self = static_cast<phArchetypePhys*>(phArchetype::Construct(memory));
    self->m_type = PH_ARCHETYPE_PHYS;
    self->m_pVtable = kVtablePhys;
    self->m_mass = 1.0f;
    self->m_invMass = 1.0f;
    self->m_gravityFactor = 1.0f;
    self->m_unk28[0] = 0;
    self->m_unk28[1] = 0;
    for (int axis = 0; axis < 3; axis++) {
        self->m_angInertia[axis] = 1.0f;
        self->m_invAngInertia[axis] = 1.0f;
    }
    return self;
}

/** phArchetypePhys::GetTypeName @ 0x822C9558 | size: 0xC | slot 2 */
const char* phArchetypePhys::GetTypeName() {
    return "PHYS";
}

/** phArchetypePhys::Reset @ 0x822C9F38 | size: 0x58 | slot 3 */
void phArchetypePhys::Reset() {
    phArchetype::Reset();
    m_mass = 1.0f;
    m_invMass = 1.0f;
    m_gravityFactor = 1.0f;
    for (int axis = 0; axis < 3; axis++) {
        m_angInertia[axis] = 1.0f;
        m_invAngInertia[axis] = 1.0f;
    }
}

/**
 * phArchetypePhys::LoadData @ 0x822C9F90 | size: 0x2A8 | slot 4
 *
 * The mass is given as "mass:" or "density:"; by default the density is 300
 * kg/m3. The angular inertia is given as "angInertia:", as the edge lengths of a
 * solid box in "inertiaBox:", or comes from the bound, optionally scaled by
 * "inertiaScale:".
 */
void phArchetypePhys::LoadData(void* tokenizer, void* bound) {
    phArchetype::LoadData(tokenizer, bound);
    void* ownBound = phGuestPtr(m_pBound);

    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "mass:", 1)) {
        m_mass = phTokenizer_GetFloat(tokenizer);
    } else if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "density:", 1)) {
        const float density = phTokenizer_GetFloat(tokenizer);
        if (ownBound != nullptr) {
            m_mass = phGuestVCall<8, float>(ownBound) * density * kWaterDensity;
        }
    } else if (ownBound != nullptr) {
        m_mass = phGuestVCall<8, float>(ownBound) * kDefaultDensity;
    }
    if (m_mass != 0.0f) {
        m_invMass = 1.0f / m_mass;
    }

    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "angInertia:", 1)) {
        phTokenizer_GetVector3(tokenizer, m_angInertia);
    } else if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "inertiaBox:", 1)) {
        float size[3];
        phTokenizer_GetVector3(tokenizer, size);
        const float xx = size[0] * size[0];
        const float yy = size[1] * size[1];
        const float zz = size[2] * size[2];
        const float scale = m_mass * (1.0f / 12.0f);
        m_angInertia[0] = (zz + yy) * scale;
        m_angInertia[1] = (xx + zz) * scale;
        m_angInertia[2] = (xx + yy) * scale;
    } else {
        if (ownBound != nullptr) {
            float inertia[4];
            memcpy(m_angInertia, phBound_CalcInertia(ownBound, m_mass, inertia), sizeof m_angInertia);
        }
        if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "inertiaScale:", 1)) {
            const float scale = phTokenizer_GetFloat(tokenizer);
            for (float& component : m_angInertia) {
                component *= scale;
            }
        }
    }
    phGuestVCall<14>(this, m_angInertia);

    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "gravityFactor:", 1)) {
        m_gravityFactor = phTokenizer_GetFloat(tokenizer);
    }
}

/** phArchetypePhys::CopyFrom @ 0x822CA288 | size: 0xC8 | slot 5 */
void phArchetypePhys::CopyFrom(const phArchetype* source) {
    phArchetype::CopyFrom(source);
    void* other = const_cast<phArchetype*>(source);
    m_mass = phGuestVCall<7, float>(other);
    m_invMass = phGuestVCall<8, float>(other);
    memcpy(m_angInertia, phGuestVCall<9, const float*>(other), sizeof m_angInertia);
    memcpy(m_invAngInertia, phGuestVCall<10, const float*>(other), sizeof m_invAngInertia);
    m_gravityFactor = phGuestVCall<12, float>(other);
}

/** phArchetypePhys::GetInvAngInertia @ 0x822C95F8 | size: 0x8 | slot 10 */
const float* phArchetypePhys::GetInvAngInertia() const {
    return m_invAngInertia;
}

/** phArchetypePhys::CalcInvInertiaMatrix @ 0x822CA278 | size: 0x10 | slot 11 */
void phArchetypePhys::CalcInvInertiaMatrix(const float* matrix, float* out) const {
    phMatrix33_ScaleInFrame(matrix, m_invAngInertia, out);
}

/**
 * phArchetypePhys::SetMass @ 0x822C9568 | size: 0x84 | slot 13
 *
 * Also recomputes the angular inertia from the bound. A zero mass keeps the old
 * inverse.
 */
void phArchetypePhys::SetMass(float mass) {
    m_mass = mass;
    if (mass != 0.0f) {
        m_invMass = 1.0f / mass;
    }
    if (m_pBound != 0) {
        float inertia[4];
        phGuestVCall<14>(this, phBound_CalcInertia(phGuestPtr(m_pBound), mass, inertia));
    }
}

/**
 * phArchetypePhys::SetAngInertia @ 0x822CA238 | size: 0x3C | slot 14
 *
 * The stored value is limited to a ratio of 20 between the components.
 */
void phArchetypePhys::SetAngInertia(const float* angInertia) {
    memmove(m_angInertia, angInertia, sizeof m_angInertia);
    phVec3_LimitAspectRatio(m_angInertia);
    phVec3_InvertSafe(m_invAngInertia, m_angInertia);
}

/** phArchetypePhys::SetGravityFactor @ 0x822C95F0 | size: 0x8 | slot 15 */
void phArchetypePhys::SetGravityFactor(float factor) {
    m_gravityFactor = factor;
}

// =============================================================================
// phArchetypeDamp
// =============================================================================

/** phArchetypeDamp::Construct (ph_A350) @ 0x822CA350 | size: 0x88 */
phArchetypeDamp* phArchetypeDamp::Construct(void* memory) {
    phArchetypeDamp* self = static_cast<phArchetypeDamp*>(phArchetypePhys::Construct(memory));
    self->m_type = PH_ARCHETYPE_DAMP;
    self->m_pVtable = kVtableDamp;
    memset(self->m_damping, 0, sizeof self->m_damping);
    memset(self->m_dampingEnabled, 0, sizeof self->m_dampingEnabled);
    memset(self->m_unkB6, 0, sizeof self->m_unkB6);
    return self;
}

/**
 * phArchetype_ResourceConstruct @ 0x822CA700 | size: 0xD4
 * Constructor for an archetype in a resource. An unknown type stays as it is.
 */
void phArchetype_ResourceConstruct(const ResourceMap* /*map*/, phArchetype* archetype) {
    const uint32_t type = static_cast<uint32_t>(archetype->m_type);
    if (type > PH_ARCHETYPE_DAMP) {
        return;
    }
    archetype->m_pVtable = kVtableArchetype;
    snListNode_Init(&archetype->m_unk08);
    phBoundRef_Construct(&archetype->m_pBound);
    if (type == PH_ARCHETYPE_DAMP) {
        archetype->m_pVtable = kVtableDamp;
    } else if (type == PH_ARCHETYPE_PHYS) {
        archetype->m_pVtable = kVtablePhys;
    }
}

/** phArchetypeDamp::GetTypeName @ 0x822C9600 | size: 0xC | slot 2 */
const char* phArchetypeDamp::GetTypeName() {
    return "DAMP";
}

/** phArchetypeDamp::Reset @ 0x822CA3D8 | size: 0x5C | slot 3 */
void phArchetypeDamp::Reset() {
    phArchetypePhys::Reset();
    memset(m_damping, 0, sizeof m_damping);
    memset(m_dampingEnabled, 0, sizeof m_dampingEnabled);
}

/** phArchetypeDamp::LoadData @ 0x822CA438 | size: 0x244 | slot 4 */
void phArchetypeDamp::LoadData(void* tokenizer, void* bound) {
    static const char* const kNames[kDampingTypeCount] = {
        "linearC:", "linearV:", "linearV2:", "angularC:", "angularV:", "angularV2:",
    };

    phArchetypePhys::LoadData(tokenizer, bound);
    if (!fiAsciiTokenizer_CheckToken(tokenizer, "damping", true)) {
        return;
    }
    phTokenizer_SkipToken(tokenizer, "{");
    for (int type = 0; type < kDampingTypeCount; type++) {
        if (fiAsciiTokenizer_CheckToken(tokenizer, kNames[type], true)) {
            float value[4];  // the original leaves w unset too
            phTokenizer_GetVector3(tokenizer, value);
            m_dampingEnabled[type] = 1;
            memcpy(m_damping[type], value, sizeof value);
        }
    }
    phTokenizer_SkipToken(tokenizer, "}");
}

/** phArchetypeDamp::CopyFrom @ 0x822CA680 | size: 0x7C | slot 5 — `source` has the same type */
void phArchetypeDamp::CopyFrom(const phArchetype* source) {
    phArchetypePhys::CopyFrom(source);
    const phArchetypeDamp* other = static_cast<const phArchetypeDamp*>(source);
    for (int type = 0; type < kDampingTypeCount; type++) {
        memcpy(m_damping[type], other->m_damping[type], sizeof m_damping[type]);
        m_dampingEnabled[type] = other->m_dampingEnabled[type] != 0;
    }
}

/** phArchetypeDamp::IsDampingEnabled @ 0x8224E1B0 | size: 0x20 */
bool phArchetypeDamp::IsDampingEnabled(int type) const {
    return m_dampingEnabled[type] != 0;
}

} // namespace rage

// =============================================================================
// Shared helpers
// =============================================================================

/** The original has this switch inline in three functions. */
rage::phArchetype* phArchetype_CreateByType(int type) {
    static const uint32_t kSizes[] = { sizeof(rage::phArchetype), sizeof(rage::phArchetypePhys),
                                       sizeof(rage::phArchetypeDamp) };
    if (static_cast<uint32_t>(type) > rage::PH_ARCHETYPE_DAMP) {
        return nullptr;
    }
    void* memory = rage_Alloc(kSizes[type]);
    if (memory == nullptr) {
        return nullptr;
    }
    switch (type) {
    case rage::PH_ARCHETYPE_BASE:
        return rage::phArchetype::Construct(memory);
    case rage::PH_ARCHETYPE_PHYS:
        return rage::phArchetypePhys::Construct(memory);
    default:
        return rage::phArchetypeDamp::Construct(memory);
    }
}

/** Bound slot 9: angular inertia for a given mass, returned through `out`. */
const float* phBound_CalcInertia(const void* bound, float mass, float* out) {
    typedef const float* (*Method)(float*, const void*, float);
    const uint32_t* vtable = phGuestPtr<const uint32_t>(*static_cast<const uint32_t*>(bound));
    return reinterpret_cast<Method>(static_cast<uintptr_t>(vtable[9]))(out, bound, mass);
}
