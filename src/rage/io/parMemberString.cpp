/**
 * parMemberString.cpp — rage::parMemberString — string fields
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_par_internal.hpp"

using namespace rage_par_internal;

namespace {

Address32 GetOwnerAddress(rage::parMemberString* self) {
    using Fn = Address32 (*)(rage::parMemberString*);
    return GetParMemberVirtual<Fn>(self, 1)(self);
}

Address32 GetMemberBaseAddress(rage::parMemberString* self) {
    using Fn = Address32 (*)(rage::parMemberString*);
    return GetParMemberVirtual<Fn>(self, 2)(self);
}

std::uint32_t GetMemberFlags(rage::parMemberString* self) {
    using Fn = std::uint32_t (*)(rage::parMemberString*);
    return GetParMemberVirtual<Fn>(self, 4)(self);
}

std::uint8_t GetStringStorageMode(rage::parMemberString* self) {
    using Fn = std::uint32_t (*)(rage::parMemberString*);
    return static_cast<std::uint8_t>(GetParMemberVirtual<Fn>(self, 10)(self));
}

constexpr std::uint32_t kFlagIndirectStorage = 0x8u;

struct parPackedStringValue32 {
    Address32 m_pHeapText;          // +0x00
    std::uint8_t m_pad04[12];       // +0x04
    Address32 m_pTextBuffer;        // +0x10
    Address32 m_pStorageMarker;     // +0x14
};
static_assert(sizeof(parPackedStringValue32) == 0x18, "parPackedStringValue32 must match PPC layout");

struct cmOperatorStringPayload32 {
    std::uint8_t m_pad00[32];       // +0x00
    Address32 m_pText;              // +0x20
    std::uint32_t m_textLength;     // +0x24
};
static_assert(sizeof(cmOperatorStringPayload32) == 0x28, "cmOperatorStringPayload32 must match PPC layout");

} // namespace

namespace rage {

/**
 * parMemberString::vfn_6 @ 0x8234F408 | size: 0x138
 *
 * Returns a new node named after the member and holding its text by reference.
 */
cmOperator* parMemberString::CreateOperator(std::uint32_t memberOffset) {
    Address32 text = 0;

    switch (GetStringStorageMode(this)) {
        case 0:
            if ((GetMemberFlags(this) & kFlagIndirectStorage) != 0u) {
                text = *ResolveAddress<Address32>(GetMemberBaseAddress(this) + memberOffset);
            } else {
                text = GetMemberBaseAddress(this) + memberOffset;
            }
            break;
        case 1: {
            // Terminate the text, which is either in the object itself or in
            // a separate buffer.
            const Address32 member = GetMemberBaseAddress(this) + memberOffset;
            const auto* packedString = ResolveAddress<parPackedStringValue32>(member);
            *ResolveAddress<char>(packedString->m_pTextBuffer) = '\0';
            text = packedString->m_pStorageMarker == member + 16u ? member : packedString->m_pHeapText;
            break;
        }
        case 2:
            text = *ResolveAddress<Address32>(GetMemberBaseAddress(this) + memberOffset);
            break;
        default:
            break;
    }

    return static_cast<cmOperator*>(cmOperator_CreateString(
        ResolveAddress<void>(GetOwnerAddress(this)), ResolveAddress<const char>(text), 0));
}

/**
 * parMemberString::vfn_7 @ 0x8234F540 | size: 0x150
 *
 * Stores a node's text in the member. For plain character storage the length
 * is not checked against the size of the member.
 */
void parMemberString::ApplyOperator(const cmOperator* pValueOperator, std::uint32_t memberOffset) {
    const auto* payload = reinterpret_cast<const cmOperatorStringPayload32*>(pValueOperator);

    switch (GetStringStorageMode(this)) {
        case 0:
            if ((GetMemberFlags(this) & kFlagIndirectStorage) != 0u) {
                auto* pointer = ResolveAddress<Address32>(GetMemberBaseAddress(this) + memberOffset);
                *pointer = static_cast<Address32>(
                    reinterpret_cast<std::uintptr_t>(rage_Alloc(payload->m_textLength + 1u)));
                std::memcpy(ResolveAddress<void>(*pointer), ResolveAddress<const void>(payload->m_pText),
                            payload->m_textLength);
                *ResolveAddress<char>(*pointer + payload->m_textLength) = '\0';
            } else {
                char* text = ResolveAddress<char>(GetMemberBaseAddress(this) + memberOffset);
                std::memcpy(text, ResolveAddress<const void>(payload->m_pText), payload->m_textLength);
                text[payload->m_textLength] = '\0';
            }
            break;
        case 1: {
            void* packedString = ResolveAddress<void>(GetMemberBaseAddress(this) + memberOffset);
            fiAsciiTokenizer_SetString(packedString, ResolveAddress<const char>(payload->m_pText),
                                       ResolveAddress<const char>(payload->m_pText + payload->m_textLength));
            break;
        }
        case 2: {
            const Address32 text = payload->m_pText;
            datString_Set(ResolveAddress<void>(GetMemberBaseAddress(this) + memberOffset),
                          ResolveAddress<const char>(text));
            break;
        }
        default:
            break;
    }
}

/**
 * parMemberString::vfn_8 @ 0x8234F360 | size: 0xA8
 *
 * Empties plain character storage or nulls the pointer. The string-object
 * storage modes (1 and 2) are left as they are.
 */
void parMemberString::ResetToDefault(std::uint32_t memberOffset) {
    if (GetStringStorageMode(this) != 0u) {
        return;
    }
    if ((GetMemberFlags(this) & kFlagIndirectStorage) != 0u) {
        *ResolveAddress<Address32>(GetMemberBaseAddress(this) + memberOffset) = 0u;
    } else {
        *ResolveAddress<char>(GetMemberBaseAddress(this) + memberOffset) = '\0';
    }
}

} // namespace rage
