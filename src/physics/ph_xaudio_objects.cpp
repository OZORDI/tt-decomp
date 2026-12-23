/**
 * ph_xaudio_objects.cpp — destructors and shutdown code of the XAudio objects
 * whose names in the symbol map start with "ph_". Not physics code.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * What the individual classes are is not known; they are identified by the
 * address of their vtable. 0x82003DB0 is the vtable every destructor leaves
 * behind.
 */

#include "ph_audio_list.hpp"
#include "ph_audio_lock.hpp"
#include "ph_field_access.hpp"
#include "ph_inst.hpp"
#include "ph_xaudio_voice.hpp"
#include "rage/audio/xact2_types.hpp"

extern "C" {
void RtlEnterCriticalSection(void* criticalSection);
void RtlLeaveCriticalSection(void* criticalSection);
extern "C" void* XMemAlloc(uint32_t size, uint32_t allocationTag);       // rage allocate @ 0x820C01B8 (was rage_01B8)
extern "C" void XMemFree(void* memory, uint32_t allocationTag);          // rage free @ 0x820C02D0 (was _locale_register)
}

extern "C" void rage_free(void* memory);            // @ 0x820C00C0, through the jump at 0x820C0120
extern "C" int32_t XAudioUnregisterRenderDriverClient(void* client);
extern int32_t ph_vt5CD8_15_D080(void* object, uint32_t flags, uint32_t operationSet);  // @ 0x8246D080
extern "C" void XAudioAllocator_Free(void* allocator, void* memory, uint32_t allocationTag);  // @ 0x824667D0 (was phDemoWorld_67D0_g)
extern void  XmaDecoder_ReleaseContexts(void* decoder);  // @ 0x8246AE80 (was aud_AE80)
extern "C" void* g_phGlobalState;                       // @ 0x825E788C
extern uint8_t g_audioCriticalSection[];            // @ 0x825B2320  vtable, then the critical section
extern uint8_t g_audioAllocator[];                  // @ 0x825E7888

int32_t ph_vt5D38_15_0160(void* object, uint32_t flags, uint32_t operationSet);

namespace {

const uint32_t kVtableReleased = 0x82003DB0;
const uint32_t kVtableOwnerBase = 0x82005C84;

typedef void (*Method)(void*);
typedef void (*DeletingDestructor)(void*, uint32_t);

void DeleteObject(void* object) {
    VirtualSlot<DeletingDestructor>(object, 0)(object, 1);
}

/** Calls slot 1 of the object stored at `offset`, if any, and clears the pointer. */
void ReleaseField(void* object, uint32_t offset) {
    if (void* child = PointerAt(object, offset)) {
        VirtualSlot<Method>(child, 1)(child);
        FieldAt<uint32_t>(object, offset) = 0;
    }
}

/** Frees the block whose address is stored at `offset`, if any, and clears the pointer. */
void FreeField(void* object, uint32_t offset, uint32_t allocationTag) {
    if (void* block = PointerAt(object, offset)) {
        XMemFree(block, allocationTag);
        FieldAt<uint32_t>(object, offset) = 0;
    }
}

/** Calls slot 3 of the first object until the list is empty; the lock is free during the calls. */
void ReleaseAllObjects(const phAudioList* list) {
    g_audioLock.Lock();
    while (void* object = list->FirstNode()) {
        g_audioLock.Unlock();
        VirtualSlot<Method>(object, 3)(object);
        g_audioLock.Lock();
    }
    g_audioLock.Unlock();
}

} // namespace

// =============================================================================
// Sound sources, vtables 0x82005CD8, 0x82005D38 and 0x82006E40
//
// Byte +0x3D holds the state: bit 0 = playing, bit 2 = stop requested.
// =============================================================================

/**
 * ph_vt5D38_15_0160 @ 0x82480160 | size: 0x428
 *
 * Stop. With bit 0 of `flags` the source stops now through slot 19, and without
 * an operation set the call waits while the global state is working on this
 * source (+0x54 or +0x58). Otherwise only the request is recorded.
 */
int32_t ph_vt5D38_15_0160(void* object, uint32_t flags, uint32_t operationSet) {
    uint8_t& state = FieldAt<uint8_t>(object, 0x3D);

    g_audioLock.Lock();
    if (flags & 1) {
        if (operationSet == 0) {
            while (PointerAt(g_phGlobalState, 0x54) == object || PointerAt(g_phGlobalState, 0x58) == object) {
                g_audioLock.Unlock();
                g_audioLock.Lock();
            }
        }
        if (state & 1) {
            {
                phAudioLockScope nested(g_audioLock);
                state &= 0xBA;
            }
            VirtualSlot<Method>(object, 19)(object);
        }
        g_audioLock.Unlock();
        return 0;
    }

    const bool playing = (state & 1) != 0;
    if (playing) {
        phAudioLockScope nested(g_audioLock);
        state |= 4;
    }
    g_audioLock.Unlock();
    if (playing) {
        FieldAt<uint16_t>(object, 0x40) = FieldAt<uint16_t>(object, 0x3E);
    }
    return 0;
}

/** util_F8E8 @ 0x8247F8E8 | size: 0xC8 — destructor of the common base, vtable 0x82006F40 */
void util_F8E8(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82006F40;
    for (uint8_t i = 0; i < FieldAt<uint8_t>(object, 0x3C); i++) {
        ReleaseField(PointerAt(object, 0x24), i * 8u);
    }
    if (void* child = PointerAt(object, 0x20)) {
        static_cast<rage::phInst*>(child)->AdjustorSlot2(nullptr);
        FieldAt<uint32_t>(object, 0x20) = 0;
    }
    FieldAt<uint32_t>(object, 0) = kVtableOwnerBase;
    ReleaseField(object, 0x8);
    FieldAt<uint32_t>(object, 0) = kVtableReleased;
}

/** ph_E1E8 @ 0x8247E1E8 | size: 0x74 — destructor, vtable 0x82006E40 */
void ph_E1E8(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82006E40;
    ph_vt5D38_15_0160(object, 1, 0);
    if (void* child = PointerAt(object, 0x44)) {
        DeleteObject(SubObject(child, 4));
        FieldAt<uint32_t>(object, 0x44) = 0;
    }
    util_F8E8(object);
}

/** phInst_F1D0_p33 @ 0x8247F1D0 | size: 0x60 — calls slot 2 of the first +0x45 entries of +0x48 */
void phInst_F1D0_p33(void* object) {
    for (uint32_t i = 0; i < FieldAt<uint8_t>(object, 0x45); i++) {
        void* child = PointerAt(PointerAt(object, 0x48), i * 0xC);
        VirtualSlot<Method>(child, 2)(child);
    }
    FieldAt<uint8_t>(object, 0x45) = 0;
}

/** ke_F2B8 @ 0x8247F2B8 | size: 0xA0 — destructor, vtable 0x82006EE8 */
void ke_F2B8(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82006EE8;
    ph_vt5D38_15_0160(object, 1, 0);
    phInst_F1D0_p33(object);
    for (uint32_t i = 0; i < FieldAt<uint8_t>(object, 0x44); i++) {
        ReleaseField(PointerAt(object, 0x48), i * 0xC + 4);
    }
    util_F8E8(object);
}

/** ke_C750 @ 0x8246C750 | size: 0x154 — destructor, vtable 0x82005CD8 */
void ke_C750(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82005CD8;
    if (ph_vt5CD8_15_D080(object, 1, 0) >= 0) {
        if (void* child = PointerAt(object, 0x4C)) {
            VirtualSlot<Method>(child, 8)(child);
        }
    }
    {
        phAudioLockScope lock(g_audioLock);
        FieldAt<phAudioList>(g_phGlobalState, 0x28).Remove(object);
    }
    ReleaseField(object, 0x4C);
    ke_F2B8(object);
}

/** ke_D440 @ 0x8246D440 | size: 0x11C — destructor, vtable 0x82005D38 */
void ke_D440(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82005D38;
    ph_vt5D38_15_0160(object, 1, 0);
    phAudioList& list = static_cast<phAudioList*>(PointerAt(g_phGlobalState, 0x40))[FieldAt<uint8_t>(object, 0x4C) * 2];
    {
        phAudioLockScope lock(g_audioLock);
        list.Remove(object);
    }
    ke_F2B8(object);
}

// =============================================================================
// Global state, vtable 0x82005C98
// =============================================================================

/**
 * ke_A428 @ 0x8246A428 | size: 0x410
 *
 * Destructor of the object at 0x825E788C: releases the sources in its lists, then
 * the objects it owns, and clears the global pointer.
 */
void ke_A428(void* object) {
    FieldAt<uint32_t>(object, 0) = 0x82005C98;
    if (void* child = PointerAt(object, 0x18)) {
        typedef void (*SetPointer)(void*, uint32_t);
        void* target = PointerAt(child, 0x44);
        VirtualSlot<SetPointer>(target, 7)(target, 0);
    }

    ReleaseAllObjects(&FieldAt<phAudioList>(object, 0x28));
    for (uint32_t i = 0; i < FieldAt<uint8_t>(object, 0x44); i++) {
        ReleaseAllObjects(static_cast<const phAudioList*>(PointerAt(object, 0x40)) + i * 2);
    }

    if (void* child = PointerAt(object, 0x18)) {
        VirtualSlot<Method>(child, 3)(child);
        FieldAt<uint32_t>(object, 0x18) = 0;
    }
    g_phGlobalState = nullptr;

    static const uint8_t kOwnedOffsets[] = { 0x14, 0x0C, 0x10 };
    for (uint8_t offset : kOwnedOffsets) {
        if (void* child = PointerAt(object, offset)) {
            static_cast<rage::phInst*>(child)->AdjustorSlot2(nullptr);
            FieldAt<uint32_t>(object, offset) = 0;
        }
    }
    IntrusiveList_Clear(SubObject(object, 0x34));
    IntrusiveList_Clear(SubObject(object, 0x28));
    IntrusiveList_Clear(SubObject(object, 0x1C));

    FieldAt<uint32_t>(object, 0) = kVtableOwnerBase;
    ReleaseField(object, 0x8);
    FieldAt<uint32_t>(object, 0) = kVtableReleased;
}

// =============================================================================
// Class with vtable 0x825C25B0
// =============================================================================

/** util_C788 @ 0x8256C788 | size: 0x84 — frees two owned blocks and the object */
void util_C788(void* object) {
    if (object == nullptr) {
        return;
    }
    FreeField(object, 0x0, 0x608A2002);
    FreeField(object, 0x4, 0x618A0009);
    XMemFree(object, 0x618A8006);
}

/** phInst_B120_w @ 0x8256B120 | size: 0x98 — slot 1: destroys the object */
void phInst_B120_w(void* object) {
    if (object == nullptr) {
        return;
    }
    if (FieldAt<uint32_t>(object, 0x24) == 1) {
        if (void* child = PointerAt(object, 0x3C)) {
            rage::xaudReleaseVoice(static_cast<rage::xaudVoice*>(child));
            FieldAt<uint32_t>(object, 0x3C) = 0;
        }
        phInst_D020_w(PointerAt(object, 0x44));
    }
    FreeField(object, 0x28, 0x618A0003);
    util_C788(PointerAt(object, 0x10));
    XMemFree(object, 0x618A8011);
}

/**
 * msgMsgSink_B538_w @ 0x8256B538 | size: 0xD4
 *
 * Creates an object of this class. For kind 1 its slot 8 is called with
 * `source`+0x44 if that is set; other kinds mark byte +0x3C with 0xFF. Returns
 * E_OUTOFMEMORY, with a null object, if an allocation fails.
 */
int32_t msgMsgSink_B538_w(void* owner, void* source, uint32_t kind, void** outObject) {
    const uint32_t kEntryCount = 10;
    int32_t result = 0;

    void* object = XMemAlloc(0x48, 0x618A8011);
    if (object != nullptr) {
        FieldAt<uint32_t>(object, 0x00) = 0x825C25B0;
        FieldAt<uint32_t>(object, 0x04) = AddressOf(source);
        FieldAt<uint32_t>(object, 0x14) = kEntryCount;
        FieldAt<uint32_t>(object, 0x1C) = 2;
        FieldAt<uint32_t>(object, 0x20) = AddressOf(owner);
        FieldAt<uint32_t>(object, 0x24) = kind;
        if (kind == 1) {
            if (void* child = PointerAt(source, 0x44)) {
                typedef void (*SetChild)(void*, void*);
                VirtualSlot<SetChild>(object, 8)(object, child);
            }
        } else {
            FieldAt<uint8_t>(object, 0x3C) = 0xFF;
        }
        void* entries = XMemAlloc(FieldAt<uint32_t>(object, 0x14) * 8, 0x618A0003);
        FieldAt<uint32_t>(object, 0x28) = AddressOf(entries);
        if (entries != nullptr) {
            *outObject = object;
            return result;
        }
    }

    result = static_cast<int32_t>(0x8007000E);
    phInst_B120_w(object);
    *outObject = nullptr;
    return result;
}

// =============================================================================
// Voices (see ph_xaudio_voice.cpp)
// =============================================================================

/** atSingleton_0148_p39 @ 0x82460148 | size: 0x54 — destructor, vtable 0x82005828 */
void atSingleton_0148_p39(void* object) {
    FieldAt<uint32_t>(object, 0x0) = 0x82005828;
    FieldAt<uint32_t>(object, 0xC) = 0x820057D8;
    phInst_6158_p39(SubObject(object, 0xC));
    FieldAt<uint32_t>(object, 0x0) = kVtableReleased;
}

/** XmaDecoder_Destroy @ 0x8246AE30 (was aud_AE30) | size: 0x50 — destroys an XMA decoder */
int32_t XmaDecoder_Destroy(void* decoder) {
    XmaDecoder_ReleaseContexts(decoder);
    if (decoder != nullptr) {
        XAudioAllocator_Free(g_audioAllocator, decoder, 0xA7820007);
    }
    return 0;
}

/** XAudioXmaVoice_Destructor @ 0x824667E0 (was aud_67E0) | size: 0x78 — destructor of the voice with a decoder */
extern "C" void XAudioXmaVoice_Destructor(void* voice) {
    FieldAt<uint32_t>(voice, 0x00) = 0x82005B28;
    FieldAt<uint32_t>(voice, 0x04) = 0x82005B00;
    FieldAt<uint32_t>(voice, 0x10) = 0x82005AB0;
    if (void* decoder = PointerAt(voice, 0xB4)) {
        XmaDecoder_Destroy(decoder);
        FieldAt<uint32_t>(voice, 0xB4) = 0;
    }
    atSingleton_0148_p39(SubObject(voice, 4));
}

/** aud_6A20_wrap_6A20 @ 0x82466A20 | size: 0x2C — the same as a deleting destructor that does not free the object */
void aud_6A20_wrap_6A20(void* voice) {
    XAudioXmaVoice_Destructor(voice);
}

/** aud_1498 @ 0x82461498 | size: 0x6C — destructor of the object that registers with the audio hardware */
void aud_1498(void* object) {
    void* client = PointerAt(object, 0x10);
    FieldAt<uint32_t>(object, 0x0) = 0x8200586C;
    FieldAt<uint32_t>(object, 0x4) = 0x82005850;
    if (client != nullptr && XAudioUnregisterRenderDriverClient(client) >= 0) {
        FieldAt<uint32_t>(object, 0x10) = 0;
    }
    FieldAt<uint32_t>(object, 0x4) = kVtableReleased;
}
