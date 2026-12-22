/**
 * parMemberStruct.cpp — rage::parMemberStruct — nested structure fields
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_par_internal.hpp"

using namespace rage_par_internal;

namespace {

constexpr std::uintptr_t kParStructRegistryGlobalAddr = 0x8271A374;

constexpr std::uint16_t kParStructFlagIndirectStorage = 0x0008;
constexpr std::uint16_t kParStructFlagFactoryCreate = 0x0010;
constexpr std::uint16_t kParStructFlagDirectType = 0x0020;
constexpr std::uint16_t kParStructFlagNullSentinel = 0x0080;

struct parMemberStructDescriptor32 {
    Address32 m_pOwner;
    Address32 m_pMemberBase;
    std::uint16_t m_flags;
    std::uint8_t m_valueType;
    std::uint8_t m_storageMode;
    Address32 m_pStructName;
    Address32 m_pDirectStructType;
    Address32 m_pResolveTypeByNameFn;
    Address32 m_pGetTypeNameFn;
    Address32 m_pCreateFromOperatorFn;
};
static_assert(offsetof(parMemberStructDescriptor32, m_pStructName) == 12, "parMemberStructDescriptor32 name offset mismatch");
static_assert(offsetof(parMemberStructDescriptor32, m_pDirectStructType) == 16, "parMemberStructDescriptor32 type offset mismatch");
static_assert(offsetof(parMemberStructDescriptor32, m_pResolveTypeByNameFn) == 20, "parMemberStructDescriptor32 resolve fn offset mismatch");
static_assert(offsetof(parMemberStructDescriptor32, m_pGetTypeNameFn) == 24, "parMemberStructDescriptor32 type-name fn offset mismatch");
static_assert(offsetof(parMemberStructDescriptor32, m_pCreateFromOperatorFn) == 28, "parMemberStructDescriptor32 create fn offset mismatch");

Address32 GetParStructRegistry() {
    return *ResolveAddress<Address32>(kParStructRegistryGlobalAddr);
}

parMemberStructDescriptor32* GetStructDescriptor(rage::parMemberStruct* self) {
    return static_cast<parMemberStructDescriptor32*>(self->m_pMemberDesc);
}

Address32 GetStructOwnerAddress(rage::parMemberStruct* self) {
    using Fn = Address32 (*)(rage::parMemberStruct*);
    return GetParMemberVirtual<Fn>(self, 1)(self);
}

Address32 GetStructMemberBaseAddress(rage::parMemberStruct* self) {
    using Fn = Address32 (*)(rage::parMemberStruct*);
    return GetParMemberVirtual<Fn>(self, 2)(self);
}

std::uint16_t GetStructFlags(rage::parMemberStruct* self) {
    using Fn = std::uint32_t (*)(rage::parMemberStruct*);
    return static_cast<std::uint16_t>(GetParMemberVirtual<Fn>(self, 4)(self));
}

std::uint8_t GetStructStorageMode(rage::parMemberStruct* self) {
    using Fn = std::uint32_t (*)(rage::parMemberStruct*);
    return static_cast<std::uint8_t>(GetParMemberVirtual<Fn>(self, 10)(self));
}

bool HasStructFlag(rage::parMemberStruct* self, std::uint16_t flagMask) {
    return (GetStructFlags(self) & flagMask) != 0u;
}

bool IsNullTypeName(Address32 nameAddress) {
    return std::strcmp(ResolveAddress<const char>(nameAddress), "NULL") == 0;
}

/**
 * Callback record embedded in a struct type (at +0x1C "create" and +0x2C
 * "get type"); the function is at +0x0C and receives the record itself.
 */
template <typename Fn>
Fn GetContextFunction(Address32 contextAddress) {
    return reinterpret_cast<Fn>(
        static_cast<std::uintptr_t>(*ResolveAddress<Address32>(contextAddress + 12u)));
}

Address32 GetTypeOfInstance(Address32 contextAddress, Address32 instance) {
    using Fn = Address32 (*)(Address32 context, Address32 instance);
    return GetContextFunction<Fn>(contextAddress)(contextAddress, instance);
}

/** Loads `pNode` into an instance through the struct type's virtual slot 1. */
void DeserializeStruct(Address32 structTypeAddress, const rage::cmOperator* pNode, Address32 instance) {
    void* structType = ResolveAddress<void>(structTypeAddress);
    using Fn = void (*)(void* self, const rage::cmOperator* pNode, Address32 instance);
    GetVirtualSlot<Fn>(structType, 1)(structType, pNode, instance);
}

/** String value of an attribute (+0x04), see cmOperatorAttributes.cpp. */
Address32 GetAttributeString(const void* attribute) {
    return *reinterpret_cast<const Address32*>(static_cast<const std::uint8_t*>(attribute) + 4);
}

}  // namespace

namespace rage {

/**
 * parMemberStruct_BBC0 @ 0x8234BBC0 | size: 0x70
 *
 * Looks up a struct type by name in the parser's registry. A leading "__" is
 * not part of the registered name. Returns 0 if the type is unknown.
 */
std::uint32_t parMemberStruct::BBC0(std::uint32_t structRegistryAddress, const char* pTypeName) {
    if (pTypeName[0] == '_' && pTypeName[1] == '_') {
        pTypeName += 2;
    }

    const void* slot = atHashMap_Find(ResolveAddress<void>(structRegistryAddress + 16u), pTypeName);
    if (slot == nullptr) {
        return 0u;
    }
    const Address32 entry = *static_cast<const Address32*>(slot);
    return entry != 0u ? *ResolveAddress<Address32>(entry) : 0u;
}

/**
 * parMemberStruct_D620 @ 0x8234D620 | size: 0x60
 *
 * Resets every member of a struct instance to its default.
 */
void parMemberStruct::D620(std::uint32_t structTypeAddress, std::uint32_t structInstanceAddress) {
    const auto* memberArray = ResolveAddress<Address32>(structTypeAddress + 16u);
    const auto* memberCount = ResolveAddress<std::uint16_t>(structTypeAddress + 20u);

    for (std::int32_t i = 0; i < *memberCount; ++i) {
        void* member = ResolveAddress<void>(*ResolveAddress<Address32>(*memberArray + i * 4));
        using Fn = void (*)(void* self, Address32 instance);
        GetVirtualSlot<Fn>(member, 8)(member, structInstanceAddress);
    }
}

/**
 * parMemberStruct_EA88 @ 0x8234EA88 | size: 0x88
 *
 * Returns the member's declared struct type, from the descriptor if it holds
 * the type directly and otherwise by name from the registry.
 */
std::uint32_t parMemberStruct::EA88() {
    if (HasStructFlag(this, kParStructFlagDirectType)) {
        return GetStructDescriptor(this)->m_pDirectStructType;
    }
    return BBC0(GetParStructRegistry(), ResolveAddress<const char>(GetStructDescriptor(this)->m_pStructName));
}

/**
 * parMemberStruct_EB10 @ 0x8234EB10 | size: 0xBC
 *
 * Resolves the runtime struct type for a member slot. Pointer-backed members
 * route through the type's context resolver callback.
 */
std::uint32_t parMemberStruct::EB10(std::uint32_t memberOffset) {
    const Address32 structTypeAddress = EA88();
    if (!HasStructFlag(this, kParStructFlagIndirectStorage)) {
        return structTypeAddress;
    }

    const Address32 memberSlotAddress = GetStructMemberBaseAddress(this) + memberOffset;
    const Address32 structInstanceAddress = *ResolveAddress<Address32>(memberSlotAddress);
    if (structInstanceAddress == 0u || structTypeAddress == 0u) {
        return 0u;
    }

    const Address32 resolvedTypeAddress = GetTypeOfInstance(structTypeAddress + 44u, structInstanceAddress);
    (void)GetStructFlags(this);
    return resolvedTypeAddress;
}

/**
 * parMemberStruct::vfn_6 @ 0x8234EBD0 | size: 0x340
 *
 * Returns a new node named after the member. A pointer member with storage
 * mode 1 is an external reference and only stores its name ("ref"). Other
 * pointer members store the pointee's type name ("type"), or "NULL".
 */
cmOperator* parMemberStruct::CreateOperator(std::uint32_t memberOffset) {
    auto* node = static_cast<cmOperatorArrayPayload32*>(rage_Alloc(sizeof(cmOperatorArrayPayload32)));
    InitializeArrayOperator(node);
    cmOperator_SetName(node, ResolveAddress<void>(GetStructOwnerAddress(this)), 0u);

    Address32 instance;
    if (HasStructFlag(this, kParStructFlagIndirectStorage)) {
        instance = *ResolveAddress<Address32>(GetStructMemberBaseAddress(this) + memberOffset);
    } else {
        instance = GetStructMemberBaseAddress(this) + memberOffset;
    }

    if (HasStructFlag(this, kParStructFlagIndirectStorage)) {
        if (GetStructStorageMode(this) == 1u) {
            if (instance == 0u && !HasStructFlag(this, kParStructFlagNullSentinel)) {
                cmOperator_SetLabel(node, "ref", "NULL", 0u, 0u);
            } else {
                using GetNameFn = const char* (*)(Address32 instance);
                const auto getName = reinterpret_cast<GetNameFn>(
                    static_cast<std::uintptr_t>(GetStructDescriptor(this)->m_pGetTypeNameFn));
                cmOperator_SetLabel(node, "ref", getName(instance), 0u, 1u);
            }
            return reinterpret_cast<cmOperator*>(node);
        }
        if (instance == 0u) {
            cmOperator_SetLabel(node, "type", "NULL", 0u, 0u);
            return reinterpret_cast<cmOperator*>(node);
        }
    }

    // Copy the type's version word (+0x18) to +0x10 of the node. The original
    // masks and stores its two halves separately.
    const Address32 structType = EB10(memberOffset);
    auto* nodeBytes = reinterpret_cast<std::uint8_t*>(node);
    const std::uint32_t version = *ResolveAddress<std::uint32_t>(structType + 24u);
    *reinterpret_cast<std::uint32_t*>(nodeBytes + 16) =
        (version & 0xFFFF0000u) | *reinterpret_cast<std::uint16_t*>(nodeBytes + 18);
    *reinterpret_cast<std::uint16_t*>(nodeBytes + 18) = static_cast<std::uint16_t>(version);

    if (HasStructFlag(this, kParStructFlagIndirectStorage) &&
        GetStructStorageMode(this) != 1u && instance != 0u) {
        cmOperator_SetLabel(node, "type",
                            ResolveAddress<const char>(*ResolveAddress<Address32>(structType + 4u)), 1u, 1u);
    }

    // The original queries the flags again here (twice for an inline struct)
    // and ignores the result.
    if (!HasStructFlag(this, kParStructFlagIndirectStorage)) {
        (void)GetStructFlags(this);
    }
    parStruct_SerializeMembers(ResolveAddress<void>(structType), ResolveAddress<void>(instance), node);
    return reinterpret_cast<cmOperator*>(node);
}

/**
 * parMemberStruct::vfn_7 @ 0x8234EF10 | size: 0x1E0
 *
 * Loads the member from a node, the reverse of CreateOperator. A null pointer
 * member is given a new instance first.
 */
void parMemberStruct::ApplyOperator(const cmOperator* pValueOperator, std::uint32_t memberOffset) {
    if (!HasStructFlag(this, kParStructFlagIndirectStorage)) {
        const Address32 structType = EA88();
        DeserializeStruct(structType, pValueOperator, GetStructMemberBaseAddress(this) + memberOffset);
        return;
    }

    auto* pointer = ResolveAddress<Address32>(GetStructMemberBaseAddress(this) + memberOffset);
    if (GetStructStorageMode(this) == 1u) {
        const void* reference = cmOperator_FindChild(pValueOperator, "ref");
        if (reference != nullptr && (HasStructFlag(this, kParStructFlagNullSentinel) ||
                                     !IsNullTypeName(GetAttributeString(reference)))) {
            using ResolveFn = Address32 (*)(Address32 name);
            const auto resolve = reinterpret_cast<ResolveFn>(
                static_cast<std::uintptr_t>(GetStructDescriptor(this)->m_pResolveTypeByNameFn));
            *pointer = resolve(GetAttributeString(reference));
        } else {
            *pointer = 0u;
        }
        return;
    }

    if (*pointer == 0u) {
        // Virtual slot 9 is CompareAndApply.
        using CreateFn = Address32 (*)(parMemberStruct*, const cmOperator*, std::uint32_t);
        *pointer = GetParMemberVirtual<CreateFn>(this, 9)(this, pValueOperator, memberOffset);
        if (*pointer == 0u) {
            return;
        }
    }
    DeserializeStruct(EB10(memberOffset), pValueOperator, *pointer);
}

/**
 * parMemberStruct::vfn_8 @ 0x8234F0F0 | size: 0x98
 *
 * Nulls a pointer member; resets every member of an inline struct.
 */
void parMemberStruct::ResetToDefault(std::uint32_t memberOffset) {
    if (HasStructFlag(this, kParStructFlagIndirectStorage)) {
        *ResolveAddress<Address32>(GetStructMemberBaseAddress(this) + memberOffset) = 0u;
        return;
    }

    const Address32 instance = GetStructMemberBaseAddress(this) + memberOffset;
    D620(EA88(), instance);
}

/**
 * parMemberStruct::vfn_9 @ 0x8234F188 | size: 0x1D8
 *
 * Returns the instance a node should be loaded into. For a pointer member
 * this creates one of the type named by the node's "type" attribute, stores
 * it in the member and resets it to defaults; "NULL" gives 0. The attribute
 * must exist. If the type is not registered the descriptor may supply a
 * function that creates the object from the node.
 */
std::uint32_t parMemberStruct::CompareAndApply(const cmOperator* pValueOperator, std::uint32_t memberOffset) {
    if (!HasStructFlag(this, kParStructFlagIndirectStorage)) {
        return GetStructMemberBaseAddress(this) + memberOffset;
    }

    const void* typeAttribute = cmOperator_FindChild(pValueOperator, "type");
    if (IsNullTypeName(GetAttributeString(typeAttribute))) {
        return 0u;
    }

    // Both results are ignored by the original.
    (void)EA88();
    (void)GetStructFlags(this);

    const Address32 structType =
        BBC0(GetParStructRegistry(), ResolveAddress<const char>(GetAttributeString(typeAttribute)));

    const parMemberStructDescriptor32* descriptor = GetStructDescriptor(this);
    Address32 instance;
    if ((descriptor->m_flags & kParStructFlagFactoryCreate) != 0u && structType == 0u &&
        descriptor->m_pCreateFromOperatorFn != 0u) {
        using CreateFromNodeFn = Address32 (*)(const cmOperator* pNode);
        instance = reinterpret_cast<CreateFromNodeFn>(
            static_cast<std::uintptr_t>(descriptor->m_pCreateFromOperatorFn))(pValueOperator);
    } else {
        // Not checked for an unknown type (structType == 0).
        using CreateFn = Address32 (*)(Address32 context);
        const Address32 createContext = structType + 28u;
        instance = GetContextFunction<CreateFn>(createContext)(createContext);
        D620(structType, instance);
    }

    *ResolveAddress<Address32>(GetStructMemberBaseAddress(this) + memberOffset) = instance;
    return *ResolveAddress<Address32>(GetStructMemberBaseAddress(this) + memberOffset);
}

}  // namespace rage
