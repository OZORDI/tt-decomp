/**
 * ph_instances.cpp — functions labelled phInst / phInstStatic in the symbol map.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The label is a guess made by the symbol generator and several of these
 * functions clearly belong elsewhere: the ones at 0x82461xxx-0x82469xxx operate
 * on the XAudio objects also handled in ph_vtable_thunks.cpp, and the ones at
 * 0x82482xxx-0x82494xxx sit among the CCal* movie classes. The names are kept so
 * existing declarations stay valid; the behaviour comes from the disassembly.
 */

#include "ph_field_access.hpp"
#include "ph_physics.hpp"
#include "rage/audio/xaudio_api.hpp"

#include <string.h>

extern "C" {
extern "C" void XMemFree(void* memory, uint32_t allocationTag); // rage free @ 0x820C02D0 (was _locale_register)
}

int32_t msgMsgSink_B538_w(void* owner, void* source, uint32_t kind, void** outObject);  // @ 0x8256B538
extern void util_C788(void* object);                                                             // @ 0x8256C788
extern "C" void D3D_UnlockResource(rage::phInst* inst, uint32_t alignedA, uint32_t alignedB);         // @ 0x82352CC8 (was grc_2CC8)
extern int phInst_AB00(void* object, void* param, void** outObject);                             // @ 0x8246AB00
extern void D3D_Lock2DSurface(void* a, uint32_t zero, void* b, void* c, void* d, void* e);       // @ 0x82358F10 (was phInst_8F10_p42)
extern void ke_9F58(void* audioEngine);                                                          // @ 0x82469F58

extern "C" void* g_phGlobalState;       // @ 0x825E788C, object created by phInst_AB00
extern "C" uint32_t g_mmioStoredValue;  // @ 0x825E7890

uint32_t IntrusiveList_GetNext(void* list, uint32_t currentOffset, int useNextLink);

namespace {

const int32_t kErrorNotImplemented = static_cast<int32_t>(0x80004001);
const int32_t kErrorOutOfMemory = static_cast<int32_t>(0x8007000E);

} // namespace

// =============================================================================
// Field accessors
// =============================================================================

namespace rage {

/** phInst::GetBoundPtr @ 0x824834D0 | size: 0x8 */
void* phInst::GetBoundPtr() {
    return PointerAt(this, 0x38);
}

/** phInst::GetField14 @ 0x82491790 | size: 0x8 — phInst_14; reads +0x34 */
void* phInst::GetField14() {
    return PointerAt(this, 0x34);
}

/** phInst::SetField9 @ 0x82488820 | size: 0x8 — phInst_9; writes +0x2C */
void phInst::SetField9(void* value) {
    FieldAt<uint32_t>(this, 0x2C) = AddressOf(value);
}

/** phInst::SetField11 @ 0x82488830 | size: 0x8 — phInst_11; writes +0x34 */
void phInst::SetField11(void* value) {
    FieldAt<uint32_t>(this, 0x34) = AddressOf(value);
}

/** phInst::SetUnk11C @ 0x8248B8C8 | size: 0x8  [vtable slot 16] */
void phInst::SetUnk11C(uint32_t value) {
    FieldAt<uint32_t>(this, 0x11C) = value;
}

/** phInst::GetUnk11C @ 0x8248B8D0 | size: 0x8  [vtable slot 19] */
uint32_t phInst::GetUnk11C() {
    return FieldAt<uint32_t>(this, 0x11C);
}

/** phInst::SetUnk1BC @ 0x8248D808 | size: 0x8  [vtable slot 38] */
void phInst::SetUnk1BC(uint32_t value) {
    FieldAt<uint32_t>(this, 0x1BC) = value;
}

/** phInst::GetUnk1BC @ 0x8248D810 | size: 0x8  [vtable slot 44] */
uint32_t phInst::GetUnk1BC() {
    return FieldAt<uint32_t>(this, 0x1BC);
}

/** phInst::SetUnk1C0 @ 0x8248D818 | size: 0x8  [vtable slot 39] */
void phInst::SetUnk1C0(uint32_t value) {
    FieldAt<uint32_t>(this, 0x1C0) = value;
}

/** phInst::GetUnk1C0 @ 0x8248D820 | size: 0x8  [vtable slot 45] */
uint32_t phInst::GetUnk1C0() {
    return FieldAt<uint32_t>(this, 0x1C0);
}

/** phInst::GetUnk40 @ 0x82488480 | size: 0x8  [vtable slot 71] — a 64-bit field */
uint64_t phInst::GetUnk40() {
    return FieldAt<uint64_t>(this, 0x40);
}

/** phInst::GetUnkCC @ 0x8248D8A0 | size: 0x8  [vtable slot 18] — object embedded at +0xCC */
void* phInst::GetUnkCC() {
    return SubObject(this, 0xCC);
}

/** phInst::GetErrorCode @ 0x8247E2D0 | size: 0xC  [vtable slot 48] — always "not implemented" */
uint32_t phInst::GetErrorCode() {
    return static_cast<uint32_t>(kErrorNotImplemented);
}

/**
 * phInst::GetPhysicsLayer @ 0x823592E8 | size: 0x10
 * Returns bits 6-9 of the word at +0x20, plus one.
 */
int phInst::GetPhysicsLayer() {
    return static_cast<int>((FieldAt<uint32_t>(this, 0x20) >> 6) & 0xF) + 1;
}

// =============================================================================
// Virtual-call forwarders
// =============================================================================

/** phInst::ForwardSlot23 @ 0x82482B48 | size: 0x10 */
void phInst::ForwardSlot23(void* arg) {
    typedef void (*Method)(void*, void*);
    VirtualSlot<Method>(this, 23)(this, arg);
}

/**
 * phInst::ForwardSlot12 @ 0x82482A28 | size: 0x14
 * Calls slot 12 with the object repeated as the last argument.
 */
void phInst::ForwardSlot12(void* a, void* b) {
    typedef void (*Method)(void*, void*, void*, void*);
    VirtualSlot<Method>(this, 12)(this, a, b, this);
}

// Entry points reached through the interface embedded at +8. The null check is
// the compiler's usual one for a base-to-derived conversion.
static void* OwnerOfInterface8(void* interfacePtr) {
    return interfacePtr ? SubObject(interfacePtr, -8) : nullptr;
}

/** phInst::AdjustorSlot1 @ 0x82465D40 | size: 0x20 */
void phInst::AdjustorSlot1() {
    typedef void (*Method)(void*);
    void* owner = OwnerOfInterface8(this);
    VirtualSlot<Method>(owner, 1)(owner);
}

/** phInst::AdjustorSlot2 @ 0x82465D60 | size: 0x20 */
void phInst::AdjustorSlot2(void* arg) {
    typedef void (*Method)(void*, void*);
    void* owner = OwnerOfInterface8(this);
    VirtualSlot<Method>(owner, 2)(owner, arg);
}

/** phInst::AdjustorSlot5 @ 0x8246BB20 | size: 0x20 */
void phInst::AdjustorSlot5() {
    typedef void (*Method)(void*);
    void* owner = OwnerOfInterface8(this);
    VirtualSlot<Method>(owner, 5)(owner);
}

/** phInst::AdjustorSlot6 @ 0x8246BB40 | size: 0x20 */
void phInst::AdjustorSlot6(void* arg) {
    typedef void (*Method)(void*, void*);
    void* owner = OwnerOfInterface8(this);
    VirtualSlot<Method>(owner, 6)(owner, arg);
}

/**
 * Slots 14, 15 and 34 pass one of three 40-byte blocks to slot 13, which copies
 * between the block and the caller's buffer.
 */
static void ForwardBlockToSlot13(void* self, void* buffer, uint32_t bufferSize, uint32_t blockOffset) {
    typedef void (*Method)(void*, void*, uint32_t, uint32_t, void*);
    VirtualSlot<Method>(self, 13)(self, buffer, bufferSize, 40, SubObject(self, static_cast<int32_t>(blockOffset)));
}

/** phInst::DispatchTransformA @ 0x8248D828 | size: 0x18  [vtable slot 14] */
void phInst::DispatchTransformA(void* buffer, uint32_t bufferSize) {
    ForwardBlockToSlot13(this, buffer, bufferSize, 0x7C);
}

/** phInst::CopyCurrentTransform @ 0x8248D888 | size: 0x18  [vtable slot 15] */
void phInst::CopyCurrentTransform(void* buffer, uint32_t bufferSize) {
    ForwardBlockToSlot13(this, buffer, bufferSize, 0xCC);
}

/** phInst::CopyLastTransform @ 0x8248D868 | size: 0x18  [vtable slot 34] */
void phInst::CopyLastTransform(void* buffer, uint32_t bufferSize) {
    ForwardBlockToSlot13(this, buffer, bufferSize, 0x11C);
}

/**
 * phInst::CallVfn12ThenInit @ 0x8248D7C8 | size: 0x40  [vtable slot 9]
 * Calls slot 12 twice; the second call goes through a separate forwarder
 * (0x82494130) in the original.
 */
void phInst::CallVfn12ThenInit() {
    typedef void (*Method)(void*);
    VirtualSlot<Method>(this, 12)(this);
    VirtualSlot<Method>(this, 12)(this);
}

// =============================================================================
// Resetters and setters
// =============================================================================

/** phInstStatic::ClearMotionState @ 0x82488808 | size: 0x14 */
void phInstStatic::ClearMotionState() {
    FieldAt<uint32_t>(this, 0x2C) = 0;
    FieldAt<uint32_t>(this, 0x30) = 0;
    FieldAt<uint32_t>(this, 0x34) = 0;
}

/** phInstStatic::ClearAllMotion @ 0x8248B9B8 | size: 0x20 */
void phInstStatic::ClearAllMotion() {
    ClearMotionState();
    FieldAt<uint32_t>(this, 0x70) = 0;
    FieldAt<uint32_t>(this, 0x74) = 0;
    FieldAt<uint32_t>(this, 0x78) = 0;
}

/**
 * phInst::ZeroFieldRange @ 0x8248B888 | size: 0x3C  [vtable slot 12]
 * Clears two of the 80-byte blocks and the word at +0x11C.
 */
void phInst::ZeroFieldRange() {
    memset(SubObject(this, 0xCC), 0, 80);
    memset(SubObject(this, 0x7C), 0, 80);
    FieldAt<uint32_t>(this, 0x11C) = 0;
}

/**
 * phInst::ZeroFieldRanges @ 0x8248D758 | size: 0x70  [vtable slot 32]
 * Clears all four 80-byte blocks and the words at +0x1BC and +0x1C0.
 */
void phInst::ZeroFieldRanges() {
    memset(SubObject(this, 0x7C), 0, 80);
    memset(SubObject(this, 0x11C), 0, 80);
    memset(SubObject(this, 0x16C), 0, 80);
    memset(SubObject(this, 0xCC), 0, 80);
    FieldAt<uint32_t>(this, 0x1BC) = 0;
    FieldAt<uint32_t>(this, 0x1C0) = 0;
}

/**
 * phInst::ConditionalStore @ 0x82483620 | size: 0x1C
 * Stores the two values at +0x30 and +0x34 when `selector` is 1.
 */
int phInst::ConditionalStore(int selector, uint32_t valueA, uint32_t valueB) {
    if (selector == 1) {
        FieldAt<uint32_t>(this, 0x30) = valueA;
        FieldAt<uint32_t>(this, 0x34) = valueB;
    }
    return 0;
}

// Marks the current entry of the array at +0x08 and mirrors the mark at +0x18.
// The index at +0x0C is relative to the fifth element.
static void SetCurrentEntryFlag(void* self, uint32_t flag) {
    uint32_t* entries = static_cast<uint32_t*>(PointerAt(self, 0x08));
    entries[FieldAt<uint32_t>(self, 0x0C) + 4] = flag;
    FieldAt<uint32_t>(self, 0x18) = flag;
}

/** phInst::SetIndexedFlag @ 0x8256BA10 | size: 0x28 */
int phInst::SetIndexedFlag() {
    SetCurrentEntryFlag(this, 1);
    return 0;
}

/** phInst::ClearIndexedFlag @ 0x8256BA38 | size: 0x28 */
int phInst::ClearIndexedFlag() {
    uint32_t* entries = static_cast<uint32_t*>(PointerAt(this, 0x08));
    const uint32_t index = FieldAt<uint32_t>(this, 0x0C);
    FieldAt<uint32_t>(this, 0x18) = 0;
    entries[index + 4] = 0;
    return 0;
}

/**
 * phInst::ClearSubStatePtr @ 0x8256AB68 | size: 0x14
 * Clears the word reached through two pointers, starting at +4.
 */
void phInst::ClearSubStatePtr() {
    FieldAt<uint32_t>(PointerAt(PointerAt(this, 4), 0), 0) = 0;
}

/**
 * phInst::InitVtableAndCleanup @ 0x824887F8 | size: 0x10
 * Destructor body: restores the class vtable and clears the reference count.
 */
void phInst::InitVtableAndCleanup() {
    FieldAt<uint32_t>(this, 0x00) = 0x82008DF0;
    FieldAt<uint32_t>(this, 0x0C) = 0;
}

/**
 * phInst::InitWithParam @ 0x82461508 | size: 0x38
 * Constructor: one reference, the word at +4 of `param`, and two vtables.
 */
void phInst::InitWithParam(void* param) {
    FieldAt<uint32_t>(this, 0x08) = 1;
    FieldAt<uint32_t>(this, 0x0C) = FieldAt<uint32_t>(param, 4);
    FieldAt<uint32_t>(this, 0x00) = 0x8200586C;
    FieldAt<uint32_t>(this, 0x04) = 0x82005850;
}

// =============================================================================
// Reference counting
// =============================================================================

/**
 * phInst::Release @ 0x824837B0 | size: 0x40
 * Atomically decrements the counter at +0x5C0 of the object at +4, then calls
 * that object's callback (+0x30) with its argument (+0x34) if one is set. The
 * callback runs on every release, not only on the last one.
 */
void phInst::Release() {
    void* owner = PointerAt(this, 4);
    __sync_fetch_and_sub(&FieldAt<int32_t>(owner, 0x5C0), 1);

    typedef void (*Callback)(void*);
    if (Callback callback = reinterpret_cast<Callback>(PointerAt(owner, 0x30))) {
        callback(PointerAt(owner, 0x34));
    }
}

/**
 * phInst::AtomicDecrementAndCallback @ 0x82483FD8 | size: 0x3C  [vtable slot 23]
 * Same pattern with the counter, callback and argument in this object.
 */
void phInst::AtomicDecrementAndCallback() {
    __sync_fetch_and_sub(&FieldAt<int32_t>(this, 0x170), 1);

    typedef void (*Callback)(void*);
    if (Callback callback = reinterpret_cast<Callback>(PointerAt(this, 0x110))) {
        callback(PointerAt(this, 0x11C));
    }
}

// =============================================================================
// Miscellaneous
// =============================================================================

/**
 * phInst::GetU16Delta @ 0x8256A698 | size: 0x10
 * Comparison callback for unsigned 16-bit keys.
 */
int phInst::GetU16Delta(const uint16_t* a, const uint16_t* b) {
    return static_cast<int>(*a) - static_cast<int>(*b);
}

/**
 * phInst::LoadGlobalAndCall @ 0x8247E2C0 | size: 0xC
 * Runs one pass of the global audio engine.
 */
void phInst::LoadGlobalAndCall() {
    ke_9F58(g_phGlobalState);
}

/**
 * phInst::GetDescriptorStorageSize @ 0x8246C1A0 | size: 0x3C
 */
int phInst::GetDescriptorStorageSize(uint32_t* outSize) {
    *outSize = phInst_BFB8_2hr(this) + 24;
    return 0;
}

/** phInst_B610_p42 @ 0x8256B610 | size: 0x14 — msgMsgSink_B538_w with `kind` cut to a byte */
int32_t phInst_B610_p42(void* owner, void* source, uint32_t kind, void** outObject) {
    return msgMsgSink_B538_w(owner, source, kind & 0xFF, outObject);
}

} // namespace rage

/**
 * phInst_D020_w @ 0x8256D020 | size: 0x74
 *
 * Frees a two-pointer container: the block at +4, the object at +0 and then the
 * container itself. The second argument of the free is an allocation tag.
 */
void phInst_D020_w(void* container) {
    if (container == nullptr) {
        return;
    }

    if (void* block = PointerAt(container, 4)) {
        XMemFree(block, 0x618A0003);
        FieldAt<uint32_t>(container, 4) = 0;
    }

    util_C788(PointerAt(container, 0));
    FieldAt<uint32_t>(container, 0) = 0;
    XMemFree(container, 0x618A8013);
}

/**
 * phInst_5910_p39 @ 0x82465910 | size: 0x28
 *
 * Destructor body: leaves the class vtable at +0 and the base class vtable at +4.
 */
void phInst_5910_p39(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82005918;
    FieldAt<uint32_t>(object, 4) = 0x82003DB0;
}

/**
 * xaudEffect1_GetSize @ 0x82465938 | size: 0x48
 *
 * Reports the storage size for an object with N 12-byte entries and a 28-byte
 * header, where N is the larger of the byte at +8 and the count the pointer at
 * +0xC refers to.
 */
int32_t xaudEffect1_GetSize(const audEffectFormat* object, uint32_t* outSize) {
    uint8_t entryCount = FieldAt<uint8_t>(object, 8);
    if (const uint8_t* otherCount = static_cast<const uint8_t*>(PointerAt(object, 0xC))) {
        if (entryCount <= *otherCount) {
            entryCount = *otherCount;
        }
    }

    *outSize = entryCount * 12u + 28u;
    return 0;
}

/**
 * xaudEffect1_Create @ 0x82465980 | size: 0xD4
 *
 * Creates an instance of the class with vtable 0x82005918: allocates 28 bytes
 * from `allocator` (slot 5), constructs the object and runs its initializer
 * (slot 13). On failure the object is released through its second interface.
 */
int32_t xaudEffect1_Create(const audEffectFormat* params, audEffectAllocator* allocator, IXAudioEffect** outObject) {
    typedef void* (*AllocateMethod)(void*, uint32_t);
    void* object = VirtualSlot<AllocateMethod>(allocator, 5)(allocator, 28);
    if (object == nullptr) {
        return kErrorOutOfMemory;
    }

    void* interface4 = SubObject(object, 4);
    FieldAt<uint32_t>(object, 0x0) = 0x82005918;
    FieldAt<uint32_t>(object, 0x4) = 0x820058FC;
    FieldAt<uint32_t>(object, 0x8) = 1; // reference count
    FieldAt<uint32_t>(object, 0xC) = FieldAt<uint32_t>(params, 4);

    typedef int32_t (*InitializeMethod)(void*, const audEffectFormat*, audEffectAllocator*);
    const int32_t result = VirtualSlot<InitializeMethod>(object, 13)(object, params, allocator);
    if (result >= 0) {
        *outObject = static_cast<IXAudioEffect*>(object);
        return result;
    }

    typedef void (*ReleaseMethod)(void*);
    VirtualSlot<ReleaseMethod>(interface4, 3)(interface4);
    return result;
}

/**
 * phInst_6158_p39 @ 0x82466158 | size: 0x18
 *
 * Destructor body for the class with vtable 0x82005A60: unlinks everything in
 * the two lists embedded at +4.
 */
void phInst_6158_p39(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82005A60;
    IntrusiveList_ClearPair(SubObject(object, 4));
}

/**
 * IntrusiveList_ClearPair @ 0x8246FC68 (was ph_FC68_h) | size: 0x38
 *
 * Empties two adjacent intrusive lists, the second one first.
 */
void IntrusiveList_ClearPair(void* listPair) {
    IntrusiveList_Clear(SubObject(listPair, 0xC));
    IntrusiveList_Clear(listPair);
}

/**
 * phInst_9070_p42 @ 0x82469070 | size: 0x18
 *
 * Reports the storage size for the 100-byte entries counted by the byte at
 * +0x44, plus a 268-byte header.
 */
int phInst_9070_p42(const void* object, uint32_t* outSize) {
    *outSize = FieldAt<uint8_t>(object, 0x44) * 100u + 268u;
    return 0;
}

/**
 * D3DTexture_LockRect @ 0x823592F8 (was phInst_92F8_p42) | size: 0x18
 *
 * Calls D3D_Lock2DSurface with a zero inserted as the second argument.
 */
void D3DTexture_LockRect(void* a, void* b, void* c, void* d, void* e) {
    D3D_Lock2DSurface(a, 0, b, c, d, e);
}

/**
 * D3DTexture_UnlockRect @ 0x82359310 (was phInst_9310_p42) | size: 0x14
 *
 * Passes the page addresses held at +0x14 and +0x24 to D3D_UnlockResource; their low 12
 * bits are flags.
 */
void D3DTexture_UnlockRect(rage::phInst* inst) {
    const uint32_t kPageMask = 0xFFFFF000;
    D3D_UnlockResource(inst, FieldAt<uint32_t>(inst, 0x14) & kPageMask, FieldAt<uint32_t>(inst, 0x24) & kPageMask);
}

/**
 * phInst_AC00_2hr @ 0x8246AC00 | size: 0x18
 *
 * Reads the little-endian hardware register at 0x7FEA1800 and stores it at
 * 0x825E7890. The register sits in the XMA decoder's range.
 */
void phInst_AC00_2hr() {
    const volatile uint32_t* hardwareRegister =
        reinterpret_cast<const volatile uint32_t*>(static_cast<uintptr_t>(0x7FEA1800));
    g_mmioStoredValue = __builtin_bswap32(*hardwareRegister);
}

/**
 * phInst_0800_2h @ 0x82460800 | size: 0x4C
 *
 * Samples the hardware register and creates the global audio engine.
 */
int phInst_0800_2h(void* /*unused*/, void* /*unused*/, void* params, void* allocator) {
    phInst_AC00_2hr();
    return phInst_AB00(params, allocator, &g_phGlobalState);
}

/**
 * IntrusiveList_Clear @ 0x8246A3A0 (was phInst_A3A0_p33) | size: 0x84
 *
 * Unlinks every node of an intrusive list, leaving each one linked to itself.
 */
void IntrusiveList_Clear(void* list) {
    const uint32_t storageBase = FieldAt<uint32_t>(list, 8);

    uint32_t nodeOffset = IntrusiveList_GetNext(list, 0, 1);
    while (nodeOffset != 0) {
        const uint32_t nodeAddress = storageBase + nodeOffset;
        auto* node = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(nodeAddress));
        const uint32_t nextAddress = node[0];
        if (nextAddress != nodeAddress) {
            const uint32_t previousAddress = node[1];
            auto* next = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(nextAddress));
            auto* previous = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(previousAddress));

            next[1] = previousAddress;
            previous[0] = nextAddress;
            node[1] = nodeAddress;
            node[0] = nodeAddress;
        }

        nodeOffset = IntrusiveList_GetNext(list, 0, 1);
    }
}

/**
 * phInst_BFB8_2hr @ 0x8246BFB8 | size: 0x60
 *
 * Returns 8 bytes for every level used by a descriptor: the highest first byte
 * among its 12-byte entries, plus one.
 */
extern "C" uint32_t phInst_BFB8_2hr(void* object) {
    if (object == nullptr) {
        return 0;
    }
    const void* descriptor = PointerAt(object, 0);
    if (descriptor == nullptr) {
        return 0;
    }

    uint32_t levelCount = 0;
    const uint32_t entryCount = FieldAt<uint8_t>(descriptor, 0);
    if (entryCount != 0) {
        const uint8_t* entry = static_cast<const uint8_t*>(PointerAt(descriptor, 4));
        for (uint32_t i = 0; i < entryCount; i++, entry += 12) {
            const uint32_t level = entry[0] + 1u;
            if (level > levelCount) {
                levelCount = level;
            }
        }
    }
    return levelCount * 8;
}
