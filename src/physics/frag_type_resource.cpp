/**
 * frag_type_resource.cpp — rage::fragType, the description of a breakable or
 * articulated object, when it is loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_type_child.hpp"

#include "ph_archetype.hpp"
#include "ph_resource.hpp"

extern uint8_t g_phBoundRefCounting;  // @ 0x826064E1
extern "C" void nop_8240E6D0(const char* format, ...);

int   phBound_Release(void* bound, int destroyAtZero);                  // @ 0x8228CEE0
void  phBoundComposite_CalculateCentreOfGravity(void* self);            // @ 0x8228F098
void  phBoundComposite_CalculateCentroid(void* self);                   // @ 0x8228F250
void  util_E888(phBoundCompositeLayout* composite);                     // @ 0x8228E888  the box and what follows from it
float util_ECB0(const phBoundCompositeLayout* composite, const phMat44* matrices, const phVec4* centre);  // @ 0x8228ECB0
void  phBoundComposite_SumInertia(phVec4* outInertia, const void* self, float density, const float* masses,
                                  const phVec4* inertias);              // @ 0x8228EF10

/** Constructs an archetype in a resource, depending on its type. The map is not used. @ 0x822CA700 */
void phArchetype_ResourceConstruct(const grcResourceMap* map, rage::phArchetype* archetype);
/** Places a pointer to an AnimSkeleton and the skeleton, or makes it null. @ 0x8211CB18 */
void AnimSkeletonPointer_ResourceConstruct(uint32_t* pointer);

namespace rage {

/** The drawable with the shaders; the others have a constructor that takes those of this one. @ 0x82125358 */
void* fragDrawable_ResourceConstruct(void* drawable, const grcResourceMap* map);

namespace {

constexpr uint32_t kVtableFragType = 0x82032CA4;
constexpr uint8_t  kKeepsCentreOfFirstChild = 1 << 1;  // in fragTypeLayout::m_flags

/**
 * Stands in for m_pChildMatrices. The rows have three numbers here, although the code that uses the pointer
 * expects four, and the original table does not start at a multiple of 16, so its vector instructions read from
 * eight bytes before it. @ 0x825C93D8
 */
struct PackedMatrix {
    float m_rows[4][3];
};
#define PACKED_IDENTITY {{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 0.0f, 0.0f}}}
#define PACKED_IDENTITIES(line) line, line, line, line, line
PackedMatrix g_fragIdentityMatrices[26] = {
    PACKED_IDENTITIES(PACKED_IDENTITY), PACKED_IDENTITIES(PACKED_IDENTITY), PACKED_IDENTITIES(PACKED_IDENTITY),
    PACKED_IDENTITIES(PACKED_IDENTITY), PACKED_IDENTITIES(PACKED_IDENTITY), PACKED_IDENTITY,
};
#undef PACKED_IDENTITIES
#undef PACKED_IDENTITY

/** Constructor of a pointer in the resource that is being loaded now. Anywhere else it becomes null. */
void PlacePointer(uint32_t* pointer) {
    if (phResource_IsLoading(pointer)) {
        phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    } else {
        *pointer = 0;
    }
}

/** Constructor of a counted pointer to an archetype. @ 0x823D8498 | size: 0x120 (was ke_8498) */
void phArchetypePointer_ResourceConstruct(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    phArchetype_ResourceConstruct(grcResourceMap::GetCurrent(), phGuestPtr<phArchetype>(*pointer));
}

fragTypeChildLayout* GetChild(const fragTypeLayout* type, int index) {
    return phGuestPtr<fragTypeChildLayout>(phGuestPtr<const uint32_t>(type->m_pChildren)[index]);
}

/** The composite bound counts the reference and gives up the one that it had. */
void SetPart(phBoundCompositeLayout* composite, int index, uint32_t bound) {
    if (bound != 0 && g_phBoundRefCounting != 0) {
        phGuestPtr<phBoundLayout>(bound)->m_refCount++;
    }
    const uint32_t oldBound = phGuestPtr<const uint32_t>(composite->m_pChildren)[index];
    if (oldBound != 0) {
        phBound_Release(phGuestPtr<void>(oldBound), 1);
    }
    phGuestPtr<uint32_t>(composite->m_pChildren)[index] = bound;
}

/**
 * Places the drawables of the type and its children. If the drawable of the child without a group is the common one,
 * all children use it, with the events of that child.
 */
void PlaceDrawables(fragTypeLayout* type, const grcResourceMap* map) {
    phResource_Fixup(&type->m_pUnkChild, map);
    fragTypeChildLayout* const commonChild = phGuestPtr<fragTypeChildLayout>(type->m_pUnkChild);
    const bool isShared = commonChild != nullptr && commonChild->m_pDrawable == type->m_pCommonDrawable;
    if (isShared) {
        commonChild->m_pDrawable = 0;
    }

    // The bound of the drawable is placed, but not constructed.
    phResource_Fixup(&type->m_pCommonDrawable, map);
    fragDrawableLayout* const drawable = phGuestPtr<fragDrawableLayout>(type->m_pCommonDrawable);
    uint32_t bound = drawable->m_pBound;
    drawable->m_pBound = 0;
    fragDrawable_ResourceConstruct(drawable, map);
    if (bound != 0) {
        phResource_Fixup(&bound, map);
        drawable->m_pBound = bound;
    }
    if (commonChild != nullptr) {
        fragTypeChild_ResourceConstruct(commonChild, map, phGuestPtr<void>(drawable->m_pShaders));
    }
    if (isShared) {
        commonChild->m_pDrawable = type->m_pCommonDrawable;
    }

    if (type->m_pGroups != 0) {
        phResource_Fixup(&type->m_pGroups, map);
        for (int i = 0; i < type->m_groupCount; ++i) {
            PlacePointer(phGuestPtr<uint32_t>(type->m_pGroups) + i);
        }
    }
    phResource_Fixup(&type->m_unk0AC, map);
    for (int i = 0; i < type->m_groupCount; ++i) {
        phResource_Fixup(phGuestPtr<uint32_t>(type->m_unk0AC) + i, map);
    }
    phResource_Fixup(&type->m_pName, map);

    phResource_Fixup(&type->m_pChildren, map);
    for (int i = 0; i < type->m_childCount; ++i) {
        phResource_Fixup(phGuestPtr<uint32_t>(type->m_pChildren) + i, map);
        fragTypeChildLayout* const child = GetChild(type, i);
        if (isShared) {
            child->m_pDrawable = 0;
            child->m_pContinuousEvents = 0;
            child->m_pCollisionEvents = 0;
            child->m_pBreakEvents = 0;
        }
        fragTypeChild_ResourceConstruct(child, map, phGuestPtr<void>(drawable->m_pShaders));
        if (isShared) {
            child->m_pDrawable = type->m_pCommonDrawable;
            child->m_pContinuousEvents = commonChild->m_pContinuousEvents;
            child->m_pCollisionEvents = commonChild->m_pCollisionEvents;
            child->m_pBreakEvents = commonChild->m_pBreakEvents;
        }
    }
}

/** Puts the bounds of the children into the bound of the type. Returns the mass of the children. */
float CollectParts(fragTypeLayout* type) {
    phBoundCompositeLayout* const composite = phGuestPtr<phBoundCompositeLayout>(type->m_pBound);
    float mass = 0.0f;
    bool isWarned = false;
    for (int i = 0; i < type->m_childCount; ++i) {
        const fragTypeChildLayout* const child = GetChild(type, i);
        const uint32_t bound = phGuestPtr<const fragDrawableLayout>(child->m_pDrawable)->m_pBound;
        if (bound != 0) {
            if (!isWarned && phGuestPtr<const phBoundLayout>(bound)->m_type == PH_BOUND_COMPOSITE) {
                isWarned = true;
                nop_8240E6D0(
                    "Fragment type '%s' has nested composite bounds!  Objects of this type will not behave properly "
                    "when breaking!",
                    phGuestPtr<const char>(type->m_pName));
            }
            SetPart(composite, i, bound);
        }
        mass += child->m_pristineMass;
    }
    return mass;
}

/** The centre of gravity of the bound: that of the first part, or the one of all parts. */
void SetCentreOfGravity(fragTypeLayout* type) {
    phBoundCompositeLayout* const composite = phGuestPtr<phBoundCompositeLayout>(type->m_pBound);
    if ((type->m_flags & kKeepsCentreOfFirstChild) == 0) {
        phBoundComposite_CalculateCentreOfGravity(composite);
        return;
    }
    phVec4 centre = phGuestPtr<const phBoundLayout>(phGuestPtr<const uint32_t>(composite->m_pChildren)[0])->m_cgOffset;
    if (type->m_pChildMatrices != 0) {
        centre = phTransformPoint(*phGuestPtr<const phMat44>(type->m_pChildMatrices), centre);
    }
    composite->m_cgOffset = centre;
    composite->m_hasCGOffset = 1;
    type->m_rootCGOffset = centre;
    type->m_unk030 = centre;
}

/** Everything about the object in one piece that follows from the children. */
void FinishBound(fragTypeLayout* type, const grcResourceMap* map) {
    if (type->m_pChildMatrices == 0) {
        type->m_pChildMatrices = phGuestAddress(g_fragIdentityMatrices);
    } else {
        phResource_Fixup(&type->m_pChildMatrices, map);
    }
    const float mass = CollectParts(type);
    phResource_Fixup(&type->m_pPristineInertias, map);
    phResource_Fixup(&type->m_pDamagedInertias, map);
    SetCentreOfGravity(type);

    phBoundCompositeLayout* const composite = phGuestPtr<phBoundCompositeLayout>(type->m_pBound);
    phBoundComposite_CalculateCentroid(composite);
    util_E888(composite);
    composite->m_radiusAboutCentroid =
        util_ECB0(composite, phGuestPtr<const phMat44>(composite->m_pChildMatrices), &composite->m_centroidOffset);

    phArchetypePhys* const archetype = phGuestPtr<phArchetypePhys>(type->m_pArchetype);
    archetype->m_mass = mass;
    if (mass != 0.0f) {
        archetype->m_invMass = 1.0f / mass;
    }
    alignas(16) phVec4 inertia;
    phBoundComposite_SumInertia(&inertia, phGuestPtr<void>(archetype->m_pBound), 0.0f, nullptr,
                                phGuestPtr<const phVec4>(type->m_pPristineInertias));
    phGuestVCall<14>(archetype, &inertia);  // phArchetypePhys::SetAngInertia
}

}  // namespace

/** fragType::fragType @ 0x8211BD60 | size: 0x7A4 (was ke_BD60) */
fragTypeLayout* fragType_ResourceConstruct(fragTypeLayout* type, const grcResourceMap* map) {
    type->m_pVtable = kVtableFragType;
    phArchetypePointer_ResourceConstruct(&type->m_pArchetype);
    phArchetypePointer_ResourceConstruct(&type->m_pDamagedArchetype);
    PlacePointer(&type->m_pBound);
    evtSetPointer_ResourceConstruct(&type->m_pCollisionEvents);
    evtPlayer_ResourceConstruct(&type->m_collisionPlayer, map);
    AnimSkeletonPointer_ResourceConstruct(&type->m_pSkeletons[0]);
    AnimSkeletonPointer_ResourceConstruct(&type->m_pSkeletons[1]);
    evtPlayer_SetEventSet(&type->m_collisionPlayer, phGuestPtr<evtSetLayout>(type->m_pCollisionEvents));

    PlaceDrawables(type, map);
    if (type->m_childCount != 0) {
        FinishBound(type, map);
    }
    phResource_Fixup(&type->m_pSelfCollisionA, map);
    phResource_Fixup(&type->m_pSelfCollisionB, map);
    return type;
}

}  // namespace rage
