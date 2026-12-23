/**
 * net_io_dynamic_cast.cpp — dynamic_cast on objects with Xbox 360 RTTI
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The compiler's run-time support for dynamic_cast (__RTDynamicCast and its
 * two helpers in the Microsoft C runtime). All structures are read from guest
 * memory through 32-bit addresses.
 */
#include <cstdint>
#include <cstring>

namespace {

using GuestAddress = uint32_t;

template <typename T>
const T* FromGuest(GuestAddress address) {
    return reinterpret_cast<const T*>(static_cast<uintptr_t>(address));
}

struct TypeDescriptor {
    uint32_t m_pVtable;  // +0x00
    uint32_t m_spare;    // +0x04
    char     m_name[4];  // +0x08, variable length
};

struct BaseClassDescriptor {
    uint32_t m_pType;             // +0x00  TypeDescriptor*
    uint32_t m_containedBases;    // +0x04  number of entries that follow and belong to this one
    int32_t  m_memberOffset;      // +0x08
    int32_t  m_vbtableOffset;     // +0x0C  -1 when no virtual base is involved
    int32_t  m_vbtableEntry;      // +0x10
    uint32_t m_attributes;        // +0x14

    static constexpr uint32_t kNotVisible = 1;
    static constexpr uint32_t kAmbiguous = 2;
};

struct ClassHierarchy {
    uint32_t m_signature;      // +0x00
    uint32_t m_attributes;     // +0x04
    uint32_t m_baseCount;      // +0x08
    uint32_t m_pBaseClasses;   // +0x0C  BaseClassDescriptor*[]

    static constexpr uint32_t kMultipleInheritance = 1;
    static constexpr uint32_t kVirtualInheritance = 2;

    const BaseClassDescriptor* GetBase(uint32_t index) const {
        return FromGuest<BaseClassDescriptor>(FromGuest<uint32_t>(m_pBaseClasses)[index]);
    }
};

struct ObjectLocator {
    uint32_t m_signature;          // +0x00
    uint32_t m_vtableOffset;       // +0x04  offset of this vtable in the complete object
    uint32_t m_constructorOffset;  // +0x08  offset of the constructor displacement, 0 if none
    uint32_t m_pType;              // +0x0C
    uint32_t m_pHierarchy;         // +0x10  ClassHierarchy*
};

bool IsType(const BaseClassDescriptor* base, GuestAddress type) {
    return base->m_pType == type ||
           std::strcmp(FromGuest<TypeDescriptor>(base->m_pType)->m_name,
                       FromGuest<TypeDescriptor>(type)->m_name) == 0;
}

// Offset of a base class part from the start of the complete object.
int32_t GetBaseOffset(GuestAddress completeObject, const BaseClassDescriptor* base) {
    int32_t virtualOffset = 0;
    if (base->m_vbtableOffset >= 0) {
        const GuestAddress vbtable = *FromGuest<uint32_t>(
            completeObject + static_cast<uint32_t>(base->m_vbtableOffset));
        virtualOffset = base->m_vbtableOffset +
                        *FromGuest<int32_t>(vbtable + static_cast<uint32_t>(base->m_vbtableEntry));
    }
    return base->m_memberOffset + virtualOffset;
}

const BaseClassDescriptor* FindSingleInheritance(const ClassHierarchy* hierarchy,
                                                 GuestAddress targetType) {
    for (uint32_t i = 0; i < hierarchy->m_baseCount; ++i) {
        const BaseClassDescriptor* base = hierarchy->GetBase(i);
        if (IsType(base, targetType) &&
            (base->m_attributes & BaseClassDescriptor::kNotVisible) == 0) {
            return base;
        }
    }
    return nullptr;
}

// Last resort of both functions below: any accessible, unambiguous base.
const BaseClassDescriptor* FindCrossCast(const ClassHierarchy* hierarchy, GuestAddress targetType) {
    constexpr uint32_t kUnusable =
        BaseClassDescriptor::kNotVisible | BaseClassDescriptor::kAmbiguous;
    for (uint32_t i = 0; i < hierarchy->m_baseCount; ++i) {
        const BaseClassDescriptor* base = hierarchy->GetBase(i);
        if (IsType(base, targetType) && (base->m_attributes & kUnusable) == 0) {
            return base;
        }
    }
    return nullptr;
}

/**
 * FindMultipleInheritance @ 0x824305D0 | size: 0x194
 *
 * Prefers the target part that contains the source part.
 */
const BaseClassDescriptor* FindMultipleInheritance(GuestAddress completeObject,
                                                   const ClassHierarchy* hierarchy,
                                                   GuestAddress sourceType, int32_t sourceOffset,
                                                   GuestAddress targetType) {
    for (uint32_t i = 0; i < hierarchy->m_baseCount; ++i) {
        const BaseClassDescriptor* target = hierarchy->GetBase(i);
        if (!IsType(target, targetType)) {
            continue;
        }
        for (uint32_t j = 1; j <= target->m_containedBases; ++j) {
            const BaseClassDescriptor* contained = hierarchy->GetBase(i + j);
            if (IsType(contained, sourceType) &&
                GetBaseOffset(completeObject, contained) == sourceOffset) {
                return target;
            }
        }
    }
    return FindCrossCast(hierarchy, targetType);
}

/**
 * FindVirtualInheritance @ 0x82430768 | size: 0x204
 *
 * As above, but the cast fails when two different target parts contain the
 * source part.
 */
const BaseClassDescriptor* FindVirtualInheritance(GuestAddress completeObject,
                                                  const ClassHierarchy* hierarchy,
                                                  GuestAddress sourceType, int32_t sourceOffset,
                                                  GuestAddress targetType) {
    const BaseClassDescriptor* found = nullptr;
    for (uint32_t i = 0; i < hierarchy->m_baseCount; ++i) {
        const BaseClassDescriptor* target = hierarchy->GetBase(i);
        if (!IsType(target, targetType)) {
            continue;
        }
        for (uint32_t j = 1; j <= target->m_containedBases; ++j) {
            const BaseClassDescriptor* contained = hierarchy->GetBase(i + j);
            if (!IsType(contained, sourceType) ||
                GetBaseOffset(completeObject, contained) != sourceOffset) {
                continue;
            }
            if (found != nullptr && GetBaseOffset(completeObject, found) !=
                                        GetBaseOffset(completeObject, target)) {
                return nullptr;
            }
            found = target;
        }
    }
    return found != nullptr ? found : FindCrossCast(hierarchy, targetType);
}

} // namespace

/**
 * rage_DynamicCast @ 0x82430978 (was rlEvent_Init) | size: 0x1CC
 *
 * This is __RTDynamicCast of the C++ runtime. Returns null when `src` is null or
 * the cast fails. The last argument asks for a bad_cast exception when a cast
 * to a reference type fails; that and the exception for an object without RTTI
 * are not implemented.
 *
 * @param src           Object pointer, may point at a base class part
 * @param sourceOffset  Offset of the vtable pointer within the source type
 * @param sourceType    Type descriptor of the static type
 * @param targetType    Type descriptor of the type to cast to
 */
void* rage_DynamicCast(void* src, int sourceOffset, void* sourceType, void* targetType,
                       int /*isReference*/) {
    if (src == nullptr) {
        return nullptr;
    }
    const auto source = static_cast<GuestAddress>(reinterpret_cast<uintptr_t>(src));
    const auto sourceTypeAddress =
        static_cast<GuestAddress>(reinterpret_cast<uintptr_t>(sourceType));
    const auto targetTypeAddress =
        static_cast<GuestAddress>(reinterpret_cast<uintptr_t>(targetType));

    const GuestAddress vtable = *FromGuest<uint32_t>(source);
    const auto* locator = FromGuest<ObjectLocator>(*FromGuest<uint32_t>(vtable - 4));
    GuestAddress completeObject = source - locator->m_vtableOffset;
    if (locator->m_constructorOffset != 0) {
        completeObject += *FromGuest<uint32_t>(source - locator->m_constructorOffset);
    }
    const auto offsetInObject =
        static_cast<int32_t>(source - static_cast<uint32_t>(sourceOffset) - completeObject);

    const auto* hierarchy = FromGuest<ClassHierarchy>(locator->m_pHierarchy);
    const BaseClassDescriptor* target;
    if ((hierarchy->m_attributes & ClassHierarchy::kMultipleInheritance) == 0) {
        target = FindSingleInheritance(hierarchy, targetTypeAddress);
    } else if ((hierarchy->m_attributes & ClassHierarchy::kVirtualInheritance) == 0) {
        target = FindMultipleInheritance(completeObject, hierarchy, sourceTypeAddress,
                                         offsetInObject, targetTypeAddress);
    } else {
        target = FindVirtualInheritance(completeObject, hierarchy, sourceTypeAddress,
                                        offsetInObject, targetTypeAddress);
    }
    if (target == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<void*>(static_cast<uintptr_t>(
        completeObject + static_cast<uint32_t>(GetBaseOffset(completeObject, target))));
}
