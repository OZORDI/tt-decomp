/**
 * rage_par_internal.hpp — Declarations shared by the par serialization sources
 *
 * Used by rage_par.cpp, parMember*.cpp and cmOperatorTree.cpp only.
 */

#pragma once

#include "rage_par.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

extern "C" {
void rage_AssertMainThread(void);
void* atSingleton_CAD0_g(void* self);
void rage_atStringCopy(const char* src, char* dest, int maxSize);
int MultiByteToWideChar(
    std::uint32_t codePage,
    std::uint32_t flags,
    const char* source,
    int sourceLength,
    char16_t* dest,
    int destChars
);
extern std::uint32_t* g_sda_base;

void* cmOperator_CreateString(void* pOwner, const char* pText, int flags);
void fiAsciiTokenizer_SetString(void* pStringValue, const char* pBegin, const char* pEnd);
void datString_Set(void* pStringValue, const char* pText);
void* rage_Alloc(std::uint32_t size);
extern "C" void rage_free(void* ptr);
void nop_8240E6D0(const char* fmt, ...);  // @ 0x8240E6D0, empty in the shipped game
void* atHashMap_Find(void* pHashBucketSet, const char* pLookupName);
void* cmOperator_FindChild(const void* pOperator, const char* pNodeName);
void cmOperator_SetName(void* pOperator, void* pOwner, std::uint32_t duplicateOwner);
void cmOperator_SetData(void* pOperator, const void* pValueData, std::uint32_t valueSize);
void datNode_ChangeParent(void* pNode, void* pRootNode);
void parStruct_SerializeMembers(void* pStructType, void* pStructInstance, void* pOperator);
std::uint8_t parMemberArray_IsFixedSize(void* pMemberArray);
void parMember_Destructor();
void* cmOperator_CreateFloat(void* pName, float value);
void* cmOperator_CreateInt(void* pName, int value, int flags);
extern "C" void* rage_Alloc(std::uint32_t byteCount);  // @ 0x820DEC88 (was xe_EC88) — operator new
float cmOperator_GetFloat(void* pOperator);
bool cmOperator_GetBool(void* pOperator);
extern "C" void* rage_strDuplicate(void* pSource);

// Attributes of a node (cmOperatorAttributes.cpp)
void cmOperator_SetPrimaryName(void* pAttribute, const char* pName, int copyName);
void cmOperator_SetSecondaryName(void* pAttribute, const char* pText, std::uint32_t copyText);
void cmOperator_ClearName(void* pAttribute);
void cmOperator_SetBool(void* pOperator, const char* pName, std::uint8_t value, std::uint32_t copyName = 0);
void cmOperator_SetInt(void* pOperator, const char* pName, int value, std::uint32_t copyName = 0);
void cmOperator_SetFloat(void* pOperator, const char* pName, float value, std::uint32_t copyName = 0);
void* atFreeList_Alloc(void* pArray, int growBy);

// Vector nodes (cmOperatorTree.cpp)
void* cmOperator_CreateVector2(void* pName, const float* value);
void* cmOperator_CreateVector3(void* pName, const float* value);
void* cmOperator_CreateVector4(void* pName, const float* value);
}

// C++ linkage on purpose: src/rage/animation/cm_shims.cpp still defines an
// empty function under the C name.
void cmOperator_SetLabel(void* pOperator, const char* pName, const char* pText,
                         std::uint32_t copyName, std::uint32_t copyText);

namespace rage_par_internal {

class MainThreadHeapAllocator {
public:
    virtual ~MainThreadHeapAllocator() = default;
    virtual void* Allocate(std::uint32_t sizeBytes, std::uint32_t alignment) = 0;
};

inline MainThreadHeapAllocator* GetMainThreadHeapAllocator() {
    if (g_sda_base == nullptr || g_sda_base[0] == 0u) {
        return nullptr;
    }

    auto* allocatorState = reinterpret_cast<std::uint32_t*>(
        static_cast<std::uintptr_t>(g_sda_base[0])
    );
    if (allocatorState[1] == 0u) {
        return nullptr;
    }

    return reinterpret_cast<MainThreadHeapAllocator*>(
        static_cast<std::uintptr_t>(allocatorState[1])
    );
}

using Address32 = std::uint32_t;

template <typename T = void>
inline T* ResolveAddress(Address32 address) {
    return reinterpret_cast<T*>(static_cast<std::uintptr_t>(address));
}

template <typename FnType, typename SelfType>
inline FnType GetParMemberVirtual(SelfType* self, std::size_t slot) {
    return reinterpret_cast<FnType>(self->m_pVtable[slot]);
}

struct cmOperatorArrayPayload32 {
    Address32 m_pOwner;
    std::uint8_t m_flags;
    std::uint8_t m_pad05[3];
    Address32 m_pInlineData;
    std::uint16_t m_pad0C;
    std::uint16_t m_pad0E;
    std::uint32_t m_runtimeToken;
    Address32 m_pad14;
    Address32 m_pad18;
    Address32 m_pFirstChild;
    Address32 m_pValueBuffer;
    std::uint32_t m_valueSize;
    std::uint8_t m_hasInlineValue;
    std::uint8_t m_pad29[3];
};
static_assert(offsetof(cmOperatorArrayPayload32, m_pFirstChild) == 28, "cmOperatorArrayPayload32 list offset mismatch");
static_assert(offsetof(cmOperatorArrayPayload32, m_pValueBuffer) == 32, "cmOperatorArrayPayload32 payload offset mismatch");
static_assert(offsetof(cmOperatorArrayPayload32, m_valueSize) == 36, "cmOperatorArrayPayload32 size offset mismatch");
static_assert(offsetof(cmOperatorArrayPayload32, m_hasInlineValue) == 40, "cmOperatorArrayPayload32 flag offset mismatch");
static_assert(sizeof(cmOperatorArrayPayload32) == 44, "cmOperatorArrayPayload32 size mismatch");

template <typename FnType>
inline FnType GetVirtualSlot(void* object, std::size_t slot) {
    return reinterpret_cast<FnType>((*reinterpret_cast<void***>(object))[slot]);
}

inline void InitializeArrayOperator(cmOperatorArrayPayload32* pOperator) {
    if (pOperator == nullptr) {
        return;
    }

    pOperator->m_pOwner = 0u;
    pOperator->m_flags = 0u;
    pOperator->m_pInlineData = 0u;
    pOperator->m_pad0C = 0u;
    pOperator->m_pad0E = 0u;
    auto* rawOperator = reinterpret_cast<std::uint8_t*>(pOperator);
    pOperator->m_runtimeToken = *reinterpret_cast<std::uint16_t*>(rawOperator + 18u);
    *reinterpret_cast<std::uint16_t*>(rawOperator + 18u) = 0u;
    pOperator->m_pad14 = 0u;
    pOperator->m_pad18 = 0u;
    pOperator->m_pFirstChild = 0u;
    pOperator->m_pValueBuffer = 0u;
    pOperator->m_valueSize = 0u;
    pOperator->m_hasInlineValue = 0u;
}

}  // namespace rage_par_internal
