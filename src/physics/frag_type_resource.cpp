/**
 * frag_type_resource.cpp — rage::fragType, the description of a breakable or
 * articulated object, when it is loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_type_child.hpp"

#include "frag_cache_internal.hpp"
#include "ph_archetype.hpp"
#include "ph_resource.hpp"

#include <new>

extern "C" void nop_8240E6D0(const char* format, ...);

void  phBoundComposite_CalculateCentreOfGravity(void* self);            // @ 0x8228F098
void  phBoundComposite_CalculateCentroid(void* self);                   // @ 0x8228F250
void  phBoundComposite_CalculateExtents(phBoundCompositeLayout* composite);  // @ 0x8228E888 (was util_E888)  the box and what follows from it
float phBoundComposite_CalcRadius(const phBoundCompositeLayout* composite, const phMat44* matrices, const phVec4* centre);  // @ 0x8228ECB0 (was util_ECB0)
void  phBoundComposite_SumInertia(phVec4* outInertia, const void* self, float density, const float* masses,
                                  const phVec4* inertias);              // @ 0x8228EF10

namespace rage {

/** Constructor of a counted pointer to an archetype. @ 0x823D8498 | size: 0x120 (was ke_8498) */
void phArchetypePointer_ResourceConstruct(uint32_t* pointer) {
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    phArchetype_ResourceConstruct(*reinterpret_cast<const ResourceMap*>(grcResourceMap::GetCurrent()), phGuestPtr<phArchetype>(*pointer));
}

namespace {

constexpr uint32_t kVtableFragType = 0x82032CA4;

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

fragTypeChildLayout* ChildAt(const fragTypeLayout* type, int index) {
    return const_cast<fragTypeChildLayout*>(GetChild(type, index));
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
    fragDrawable* const drawable = phGuestPtr<fragDrawable>(type->m_pCommonDrawable);
    phBoundLayout* bound = drawable->m_pBound;
    drawable->m_pBound = nullptr;
    new (drawable) fragDrawable(*map);
    if (bound != nullptr) {
        map->Fixup(bound);
        drawable->m_pBound = bound;
    }
    if (commonChild != nullptr) {
        fragTypeChild_ResourceConstruct(commonChild, map, drawable->m_pShaders);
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
    phResource_Fixup(&type->m_pGroupNames, map);
    for (int i = 0; i < type->m_groupCount; ++i) {
        phResource_Fixup(phGuestPtr<uint32_t>(type->m_pGroupNames) + i, map);
    }
    phResource_Fixup(&type->m_pName, map);

    phResource_Fixup(&type->m_pChildren, map);
    for (int i = 0; i < type->m_childCount; ++i) {
        phResource_Fixup(phGuestPtr<uint32_t>(type->m_pChildren) + i, map);
        fragTypeChildLayout* const child = ChildAt(type, i);
        if (isShared) {
            child->m_pDrawable = 0;
            child->m_pContinuousEvents = 0;
            child->m_pCollisionEvents = 0;
            child->m_pBreakEvents = 0;
        }
        fragTypeChild_ResourceConstruct(child, map, drawable->m_pShaders);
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
        phBoundLayout* const bound = phGuestPtr<const fragDrawable>(child->m_pDrawable)->m_pBound;
        if (bound != nullptr) {
            if (!isWarned && bound->m_type == PH_BOUND_COMPOSITE) {
                isWarned = true;
                nop_8240E6D0(
                    "Fragment type '%s' has nested composite bounds!  Objects of this type will not behave properly "
                    "when breaking!",
                    phGuestPtr<const char>(type->m_pName));
            }
            SetChildBound(composite, i, phGuestAddress(bound));
        }
        mass += child->m_pristineMass;
    }
    return mass;
}

/** The centre of gravity of the bound: that of the first part, or the one of all parts. */
void SetCentreOfGravity(fragTypeLayout* type) {
    phBoundCompositeLayout* const composite = phGuestPtr<phBoundCompositeLayout>(type->m_pBound);
    if ((type->m_flags & fragTypeLayout::kHasTurningChildren) == 0) {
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
    phBoundComposite_CalculateExtents(composite);
    composite->m_radiusAboutCentroid =
        phBoundComposite_CalcRadius(composite, phGuestPtr<const phMat44>(composite->m_pChildMatrices), &composite->m_centroidOffset);

    phArchetypePhys* const archetype = phGuestPtr<phArchetypePhys>(type->m_pArchetype);
    archetype->m_mass = mass;
    if (mass != 0.0f) {
        archetype->m_invMass = 1.0f / mass;
    }
    alignas(16) phVec4 inertia;
    phBoundComposite_SumInertia(&inertia, phGuestPtr<void>(archetype->m_pBound), 0.0f, nullptr,
                                phGuestPtr<const phVec4>(type->m_pPristineInertias));
    archetype->SetAngInertia(&inertia.x);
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

/** For the table of functions at 0x825CA268. fragType_Place @ 0x82126138 | size: 0x10 */
void fragType_Place(fragTypeLayout* type, const grcResourceMap* map) {
    if (type != nullptr) {
        fragType_ResourceConstruct(type, map);
    }
}

}  // namespace rage
