/**
 * parMemberArray.cpp — rage::parMemberArray — array fields
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_par_internal.hpp"

using namespace rage_par_internal;

namespace {

constexpr std::uint32_t kParMemberVtable = 0x82065A38;
constexpr std::uint32_t kParMemberArrayVtable = 0x82065BD0;
// "atFixedArray is currently broken ..."
constexpr Address32 kParArrayLegacyProbeString = 0x82065B48;
constexpr std::uint32_t kParArrayLargeStorageOffset = 0x10000;

struct parArrayTypeInfo32 {
    std::uint8_t m_pad00[10];
    std::uint8_t m_valueType;
};
static_assert(offsetof(parArrayTypeInfo32, m_valueType) == 10, "parArrayTypeInfo32 layout mismatch");

struct parArrayResizeContext32 {
    Address32 m_pad00;
    Address32 m_pad04;
    Address32 m_pad08;
    Address32 m_pResizeFn;
};
static_assert(sizeof(parArrayResizeContext32) == 0x10, "parArrayResizeContext32 layout mismatch");

struct parMemberDescriptor32 {
    Address32 m_pOwner;
    Address32 m_pMemberBase;
    std::uint16_t m_flags;
    std::uint8_t m_valueType;
    std::uint8_t m_storageMode;
    std::uint32_t m_elementStride;
    std::uint32_t m_elementCapacity;
    Address32 m_pArrayTypeInfo;
    parArrayResizeContext32 m_resizeContext;
};
static_assert(offsetof(parMemberDescriptor32, m_storageMode) == 11, "parMemberDescriptor32 storage mode offset mismatch");
static_assert(offsetof(parMemberDescriptor32, m_elementStride) == 12, "parMemberDescriptor32 stride offset mismatch");
static_assert(offsetof(parMemberDescriptor32, m_elementCapacity) == 16, "parMemberDescriptor32 capacity offset mismatch");
static_assert(offsetof(parMemberDescriptor32, m_pArrayTypeInfo) == 20, "parMemberDescriptor32 type info offset mismatch");
static_assert(offsetof(parMemberDescriptor32, m_resizeContext) == 24, "parMemberDescriptor32 resize context offset mismatch");

struct cmOperatorArrayNode32 {
    std::uint8_t m_pad00[24];
    Address32 m_pNext;
};
static_assert(offsetof(cmOperatorArrayNode32, m_pNext) == 24, "cmOperatorArrayNode32 next offset mismatch");

parMemberDescriptor32* GetArrayDescriptor(rage::parMemberArray* self) {
    return static_cast<parMemberDescriptor32*>(self->m_pMemberDesc);
}

Address32 GetArrayOwnerAddress(rage::parMemberArray* self) {
    using Fn = Address32 (*)(rage::parMemberArray*);
    return GetParMemberVirtual<Fn>(self, 1)(self);
}

Address32 GetArrayMemberBaseAddress(rage::parMemberArray* self) {
    using Fn = Address32 (*)(rage::parMemberArray*);
    return GetParMemberVirtual<Fn>(self, 2)(self);
}

std::uint8_t GetArrayValueType(rage::parMemberArray* self) {
    return ResolveAddress<parArrayTypeInfo32>(GetArrayDescriptor(self)->m_pArrayTypeInfo)->m_valueType;
}

void SelectElementSerializerEntry(void* pSerializer, std::uint32_t offsetBytes) {
    using Fn = void* (*)(void* self, std::uint32_t offsetBytes);
    GetVirtualSlot<Fn>(pSerializer, 3)(pSerializer, offsetBytes);
}

rage::cmOperator* ExportSerializedElement(void* pSerializer, Address32 memberDataAddress) {
    using Fn = rage::cmOperator* (*)(void* self, Address32 memberDataAddress);
    return GetVirtualSlot<Fn>(pSerializer, 6)(pSerializer, memberDataAddress);
}

void ImportElementFromNode(void* pSerializer, const rage::cmOperator* pNode, Address32 memberDataAddress) {
    using Fn = void (*)(void* self, const rage::cmOperator* pNode, Address32 memberDataAddress);
    GetVirtualSlot<Fn>(pSerializer, 7)(pSerializer, pNode, memberDataAddress);
}

void RestoreSerializerDefault(void* pSerializer, Address32 memberDataAddress) {
    using Fn = void (*)(void* self, Address32 memberDataAddress);
    GetVirtualSlot<Fn>(pSerializer, 8)(pSerializer, memberDataAddress);
}

/** Name the original gives to arrays stored as one block; null for the others. */
const char* GetArrayTypeLabel(std::uint8_t valueType) {
    switch (valueType) {
        case 1:
        case 2:
            return "char_array";
        case 3:
        case 4:
            return "short_array";
        case 5:
        case 6:
            return "int_array";
        case 7:
            return "float_array";
        case 8:
            return "vector2_array";
        case 9:
            return "vector3_array";
        case 10:
            return "vector4_array";
        default:
            return nullptr;
    }
}

/** Selects array element `index` as the target of the element serializer. */
void SelectElement(rage::parMemberArray* array, std::uint32_t index) {
    SelectElementSerializerEntry(array->m_pElementSerializer,
                                 GetArrayDescriptor(array)->m_elementStride * index);
}

/** Resets elements from `first` up to the fixed capacity to their default. */
void FillWithDefaults(rage::parMemberArray* array, std::uint32_t first, Address32 data) {
    for (std::int32_t i = static_cast<std::int32_t>(first);
         i < static_cast<std::int32_t>(GetArrayDescriptor(array)->m_elementCapacity); ++i) {
        SelectElement(array, static_cast<std::uint32_t>(i));
        RestoreSerializerDefault(array->m_pElementSerializer, data);
    }
}

} // namespace

namespace rage {

/**
 * parMemberArray::vfn_0 @ 0x8234E088 | size: 0x50
 *
 * Scalar destructor wrapper that tears down array serializer state and
 * optionally frees this instance when the low bit in `freeSelf` is set.
 */
void* parMemberArray::Destroy(std::uint32_t freeSelf) {
    E0D8_h();

    if ((freeSelf & 0x1u) != 0u) {
        rage_free(this);
    }

    return this;
}

/**
 * parMemberArray::E0D8_h @ 0x8234E0D8 | size: 0x60
 *
 * Drops the owned element serializer object and restores the base
 * rage::parMember vtable pointer.
 */
void parMemberArray::E0D8_h() {
    m_pVtable = reinterpret_cast<void**>(static_cast<std::uintptr_t>(kParMemberArrayVtable));

    if (m_pElementSerializer != nullptr) {
        using ScalarDtorFn = void (*)(void* self, std::uint32_t freeSelf);
        GetVirtualSlot<ScalarDtorFn>(m_pElementSerializer, 0)(m_pElementSerializer, 1u);
    }

    m_pVtable = reinterpret_cast<void**>(static_cast<std::uintptr_t>(kParMemberVtable));
}

/**
 * parMemberArray::E138 @ 0x8234E138 | size: 0x238
 *
 * Finds an array member's elements and their number. Both results are zero
 * for an empty array and for storage modes above 7.
 */
void parMemberArray::E138(
    std::uint32_t memberOffset,
    std::uint32_t* outDataAddress,
    std::uint32_t* outElementCount
) {
    const parMemberDescriptor32* descriptor = GetArrayDescriptor(this);
    Address32 data = 0u;
    std::uint32_t count = 0u;

    switch (descriptor->m_storageMode) {
        case 0: {  // {data, u16 count}
            const Address32 header = GetArrayMemberBaseAddress(this) + memberOffset;
            count = *ResolveAddress<std::uint16_t>(header + 4u);
            data = count != 0u ? *ResolveAddress<Address32>(header) : 0u;
            break;
        }

        case 1: {  // inline elements with the count 64 KiB further on
            nop_8240E6D0(ResolveAddress<const char>(kParArrayLegacyProbeString));
            data = GetArrayMemberBaseAddress(this) + memberOffset;
            count = *ResolveAddress<std::uint32_t>(data + kParArrayLargeStorageOffset);
            break;
        }

        case 2:  // inline elements, fixed count
            data = GetArrayMemberBaseAddress(this) + memberOffset;
            count = GetArrayDescriptor(this)->m_elementCapacity;
            break;

        case 3:  // pointer to elements, fixed count
            data = *ResolveAddress<Address32>(GetArrayMemberBaseAddress(this) + memberOffset);
            count = GetArrayDescriptor(this)->m_elementCapacity;
            break;

        case 4:  // as 2, reading the member's offset directly
            data = descriptor->m_pMemberBase + memberOffset;
            count = descriptor->m_elementCapacity;
            break;

        case 5: {  // {begin, end}
            const Address32 range = GetArrayMemberBaseAddress(this) + memberOffset;
            const Address32 begin = *ResolveAddress<Address32>(range);
            const Address32 end = *ResolveAddress<Address32>(range + 4u);
            count = (end - begin) / GetArrayDescriptor(this)->m_elementStride;
            data = count != 0u ? begin : 0u;
            break;
        }

        case 6: {  // {data, u8 count}
            const Address32 header = GetArrayMemberBaseAddress(this) + memberOffset;
            count = *ResolveAddress<std::uint8_t>(header + 4u);
            data = count != 0u ? *ResolveAddress<Address32>(header) : 0u;
            break;
        }

        case 7: {  // {data, u32 count}
            const Address32 header = GetArrayMemberBaseAddress(this) + memberOffset;
            count = *ResolveAddress<std::uint32_t>(header + 4u);
            data = count != 0u ? *ResolveAddress<Address32>(header) : 0u;
            break;
        }

        default:
            break;
    }

    *outDataAddress = data;
    *outElementCount = count;
}

/**
 * parMemberArray::vfn_6 @ 0x8234E370 | size: 0x398
 *
 * Returns a new node named after the member. Numeric arrays are stored as one
 * block, labelled with their element type; other arrays get one child node
 * per element, in order.
 */
cmOperator* parMemberArray::CreateOperator(std::uint32_t memberOffset) {
    auto* node = static_cast<cmOperatorArrayPayload32*>(rage_Alloc(sizeof(cmOperatorArrayPayload32)));
    InitializeArrayOperator(node);
    cmOperator_SetName(node, ResolveAddress<void>(GetArrayOwnerAddress(this)), 0u);

    std::uint32_t data = 0u;
    std::uint32_t count = 0u;
    E138(memberOffset, &data, &count);

    const std::uint8_t valueType = GetArrayValueType(this);
    if (const char* label = GetArrayTypeLabel(valueType)) {
        cmOperator_SetLabel(node, "content", label, 1u, 1u);
        cmOperator_SetData(node, ResolveAddress<const void>(data),
                           GetArrayDescriptor(this)->m_elementStride * count);
    } else if (valueType <= 13u) {
        // Each child is linked in front of the previous one.
        for (std::int32_t i = static_cast<std::int32_t>(count) - 1; i >= 0; --i) {
            SelectElement(this, static_cast<std::uint32_t>(i));
            datNode_ChangeParent(ExportSerializedElement(m_pElementSerializer, data), node);
        }
    }
    return reinterpret_cast<cmOperator*>(node);
}

/**
 * parMemberArray::vfn_7 @ 0x8234E708 | size: 0x380
 *
 * Loads an array from a node holding either one block of data or one child
 * per element. Resizable storage is resized first through the descriptor's
 * callback; the unused tail of fixed-size storage gets default values.
 */
void parMemberArray::ApplyOperator(const cmOperator* pValueOperator, std::uint32_t memberOffset) {
    const auto* source = reinterpret_cast<const cmOperatorArrayPayload32*>(pValueOperator);
    parMemberDescriptor32* descriptor = GetArrayDescriptor(this);
    const bool isBlock = source->m_hasInlineValue != 0u && source->m_pFirstChild == 0u;

    std::uint32_t incomingCount = 0u;
    if (GetArrayTypeLabel(GetArrayValueType(this)) != nullptr && isBlock) {
        incomingCount = source->m_valueSize / descriptor->m_elementStride;
    } else {
        for (Address32 child = source->m_pFirstChild; child != 0u;
             child = ResolveAddress<cmOperatorArrayNode32>(child)->m_pNext) {
            ++incomingCount;
        }
    }

    switch (descriptor->m_storageMode) {
        case 0:
        case 3:
        case 5:
        case 6:
        case 7: {
            using ResizeFn = void (*)(parArrayResizeContext32* self, Address32 member, std::uint32_t count);
            const Address32 member = GetArrayMemberBaseAddress(this) + memberOffset;
            parArrayResizeContext32* context = &GetArrayDescriptor(this)->m_resizeContext;
            reinterpret_cast<ResizeFn>(static_cast<std::uintptr_t>(context->m_pResizeFn))(
                context, member, incomingCount);
            break;
        }
        default:
            break;
    }

    std::uint32_t data = 0u;
    std::uint32_t count = 0u;
    E138(memberOffset, &data, &count);

    const std::uint8_t valueType = GetArrayValueType(this);
    if (valueType > 13u) {
        return;
    }
    descriptor = GetArrayDescriptor(this);

    if (GetArrayTypeLabel(valueType) != nullptr && isBlock) {
        const std::uint32_t capacity = descriptor->m_elementStride * count;
        std::memcpy(ResolveAddress<void>(data), ResolveAddress<const void>(source->m_pValueBuffer),
                    std::min(source->m_valueSize, capacity));
        if (parMemberArray_IsFixedSize(this) != 0u && source->m_valueSize < capacity) {
            FillWithDefaults(this, source->m_valueSize / GetArrayDescriptor(this)->m_elementStride, data);
        }
        return;
    }

    std::uint32_t index = 0u;
    for (Address32 child = source->m_pFirstChild; child != 0u;
         child = ResolveAddress<cmOperatorArrayNode32>(child)->m_pNext) {
        SelectElement(this, index);
        RestoreSerializerDefault(m_pElementSerializer, data);
        ImportElementFromNode(m_pElementSerializer, ResolveAddress<const cmOperator>(child), data);
        ++index;
        if (parMemberArray_IsFixedSize(this) != 0u &&
            index == GetArrayDescriptor(this)->m_elementCapacity) {
            break;
        }
    }
    if (parMemberArray_IsFixedSize(this) != 0u) {
        FillWithDefaults(this, index, data);
    }
}

} // namespace rage

/**
 * parMemberArray_IsFixedSize @ 0x8234E058 | size: 0x30
 *
 * Returns 1 if the array member uses a fixed-capacity storage mode
 * (2 = fixed inline, 3 = fixed indirect, 4 = descriptor-based).
 */
extern "C" std::uint8_t parMemberArray_IsFixedSize(void* pMemberArray) {
    auto* memberDesc = *reinterpret_cast<void**>(
        static_cast<std::uint8_t*>(pMemberArray) + 4
    );
    std::uint8_t storageMode = *(static_cast<std::uint8_t*>(memberDesc) + 11);
    if (storageMode == 4 || storageMode == 2 || storageMode == 3) {
        return 1;
    }
    return 0;
}
