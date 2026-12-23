/**
 * memory.cpp — physical-memory wrappers and small accessors
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of the original memory.cpp is now split by subject into
 *   memory/dat_containers.cpp, memory/unidentified_routines.cpp,
 *   data/asset_loading.cpp,
 *   data/game_data_object.cpp and network/session_lookup.cpp.
 */

#include "memory/memory_internal.hpp"

extern "C" void XMemFree(void* memory, uint32_t attributes);                   // @ 0x820C02D0
extern "C" int32_t VirtualFree(void* address, uint32_t size, uint32_t type);  // @ 0x82568948
extern void datBase_InitDefaults(atSingleton* obj);

namespace {

// Attributes shared by the physical allocator's allocate and free calls below.
constexpr uint32_t PHYSICAL_ATTRIBUTES = 0x248C8001;

}  // namespace

extern uint32_t g_singleton_array[];  // @ 0x825C4960 — {pointer, unknown} pairs

/** rage_AllocPhysicalBlock @ 0x824ADC30 | size: 0x10 — allocates physical memory. */
void* rage_AllocPhysicalBlock(uint32_t size) {
    return XMemAlloc(size, PHYSICAL_ATTRIBUTES);
}

/**
 * rage_FreePhysicalBlock @ 0x824ADC40 | size: 0x10
 *
 * Frees a block from rage_AllocPhysicalBlock.
 */
void rage_FreePhysicalBlock(void* ptr) {
    XMemFree(ptr, PHYSICAL_ATTRIBUTES);
}

/** rage_FreePhysicalMemory @ 0x82566B58 | size: 0x10 — kernel physical free. */
void rage_FreePhysicalMemory(void* address) {
    MmFreePhysicalMemory(0, address);
}

/** datBase_ClearVtable @ 0x82553BD8 | size: 0x10 — zeroes the first word. */
void datBase_ClearVtable(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0;
}

/** datBase_SetByteAtIndex @ 0x824F6508 | size: 0x10 */
void datBase_SetByteAtIndex(uint8_t* base, uint32_t index, uint8_t value) {
    base[index + 11] = value;
}

/** CCalChannel_ForwardCall @ 0x82486438 | size: 0x10 */
void CCalChannel_ForwardCall(atSingleton* obj, uint32_t param) {
    CCalChannel_60A8_p46(GuestPointer(Field<uint32_t>(obj, 0x260)), param);
}

/** datBase_SetVtable @ 0x824522D0 | size: 0x10 */
void datBase_SetVtable(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0x82003DC8;
}

/** datBase_SetVtable_054B8 @ 0x8245A828 | size: 0x10 */
void datBase_SetVtable_054B8(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0x820054B8;
}

/** datBase_InitChain_057A4 @ 0x8245FA08 | size: 0x10 — destructor chain step. */
void datBase_InitChain_057A4(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0x820057A4;
    datBase_SetVtable(obj);
}

/** datBase_InitChain_05624 @ 0x8245DB50 | size: 0x10 — destructor chain step. */
void datBase_InitChain_05624(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0x82005624;
    datBase_InitChain_057A4(obj);
}

/** datBase_GetFloatSum @ 0x82454148 | size: 0x10 */
float datBase_GetFloatSum(atSingleton* obj) {
    return Field<float>(obj, 0x78) + Field<float>(obj, 0x5C);
}

/** rage_CallIndirect @ 0x824E6108 | size: 0x18 — calls {argument, function}. */
void rage_CallIndirect(void* obj) {
    using Function = void (*)(void*);
    const auto function = reinterpret_cast<Function>(static_cast<uintptr_t>(Field<uint32_t>(obj, 4)));
    function(GuestPointer(Field<uint32_t>(obj, 0)));
}

/** math_Abs @ 0x82569980 | size: 0x10 */
int32_t math_Abs(int32_t value) {
    return value >= 0 ? value : static_cast<int32_t>(0u - static_cast<uint32_t>(value));
}

/**
 * math_ModPositive @ 0x824F7D58 | size: 0x18
 *
 * Remainder by repeated subtraction, for value1 >= 0 and value2 > 0. It always
 * subtracts once, so a small negative value1 is returned unchanged.
 */
int32_t math_ModPositive(int32_t value1, int32_t value2) {
    do {
        value1 -= value2;
    } while (value1 >= 0);
    return value1 + value2;
}

/** nt_ReleaseVirtualMemory @ 0x824EAA30 | size: 0x10 | releases all of a reservation; 0 if that fails */
int32_t nt_ReleaseVirtualMemory(void* address) {
    constexpr uint32_t kRelease = 0x8000;
    return VirtualFree(address, 0, kRelease);
}

/** rage_LookupByIndex @ 0x8225FE80 | size: 0x18 — the index is 16-bit, from 1. */
void* rage_LookupByIndex(uint32_t index) {
    return GuestPointer(g_singleton_array[static_cast<int32_t>(index & 0xFFFFu) * 2 - 2]);
}

/** datBase_CallVtableSlot22 @ 0x82454300 | size: 0x18 */
void datBase_CallVtableSlot22(atSingleton* obj) {
    void* target = GuestPointer(Field<uint32_t>(obj, 0x30));
    using Function = void (*)(void* self, atSingleton* owner);
    GuestVirtual<Function>(target, 22)(target, obj);
}

/** datBase_InitFields14552 @ 0x8255F918 | size: 0x18 */
void datBase_InitFields14552(atSingleton* obj) {
    Field<uint32_t>(obj, 14552) = 1;
    Field<uint32_t>(obj, 14556) = 0;
    Field<uint32_t>(obj, 14560) = 1;
    datBase_InitDefaults(obj);
}
