/**
 * msg_msg_sink.cpp — functions left under the name of msgMsgSink
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol table gives the prefix "msgMsgSink" to about 200 functions,
 * because the vtable of that small base class shares a slot with many others.
 * Nearly all of them belong to the XACT audio engine and now live in the
 * msg_xact_*.cpp files. What remains here are msgMsgSink itself and helpers of
 * other libraries. dialogManager, which derives from it, is in
 * game/dialog/dialog_manager.cpp.
 *
 * The objects live in guest memory, so vtables are written as guest addresses.
 */

#include <cstdint>
#include <cstring>

extern "C" void rage_free(void* memory);                                // @ 0x820C00C0
extern "C" void D3D_UnlockResource(void* resource, uint32_t start, uint32_t end);  // @ 0x82352CC8 (was grc_2CC8)

extern uint32_t       g_msgSinkBitfield;     // @ 0x825B0C30

namespace {

constexpr uint32_t kVtableMsgMsgSink         = 0x82027B34;

template <typename T>
T& FieldAt(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

}  // namespace

/** msgMsgSink deleting destructor @ 0x822808A0 | size: 0x48 */
void* msgMsgSink_vfn_0(void* self, uint32_t flags) {
    FieldAt<uint32_t>(self, 0) = kVtableMsgMsgSink;
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

// ── helpers of other libraries ──────────────────────────────────────────────

/**
 * msgMsgSink_32A0_h @ 0x824332A0 | size: 0x20
 * Replaces the bits in `mask` and returns the old value. This looks like
 * _set_abort_behavior of the C runtime: its only caller is the pure virtual
 * call handler (0x82430180), with (0, 1), just before it aborts.
 */
uint32_t msgMsgSink_32A0_h(uint32_t value, uint32_t mask) {
    const uint32_t previous = g_msgSinkBitfield;
    g_msgSinkBitfield = (previous & ~mask) | (value & mask);
    return previous;
}

/**
 * D3DDevice_GetDisplayMode @ 0x8235EF60 (was msgMsgSink_EF60_wrh) | size: 0x28
 * Reads the display mode of a Direct3D device: the caller treats the first two
 * values as width and height. The other two were not identified, and the
 * second parameter is not read.
 */
void D3DDevice_GetDisplayMode(void* device, uint32_t /*unused*/, uint32_t* mode) {
    mode[0] = FieldAt<uint32_t>(device, 0x35A8);
    mode[1] = FieldAt<uint32_t>(device, 0x35AC);
    mode[2] = FieldAt<uint32_t>(device, 0x35D8);
    mode[3] = FieldAt<uint32_t>(device, 0x35B0);
}

/**
 * D3DIndexBuffer_Unlock @ 0x82353258 (was msgMsgSink_3258_wrh) | size: 0x10
 * Called after an index buffer has been filled in.
 */
void D3DIndexBuffer_Unlock(void* resource) {
    D3D_UnlockResource(resource, FieldAt<uint32_t>(resource, 0x0C), 0);
}

/** msgMsgSink_DA10_p46 @ 0x8256DA10 | size: 0x10 */
void msgMsgSink_DA10_p46(void* holder) {
    void* object = reinterpret_cast<void*>(static_cast<uintptr_t>(FieldAt<uint32_t>(holder, 0)));
    FieldAt<uint32_t>(object, 0x444) = 0;
}

/**
 * msgMsgSink_vfn_118 @ 0x8246BC00 | size: 0x54
 * Drops a reference. The last one calls slot 0x0C, which should destroy the
 * object. Returns the number of references left.
 */
int32_t msgMsgSink_vfn_118(void* object) {
    const int32_t references = --FieldAt<int32_t>(object, 4);
    if (references == 0) {
        const uint32_t vtable = FieldAt<uint32_t>(object, 0);
        const uint32_t target = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(vtable) + 0x0C);
        reinterpret_cast<void (*)(void*)>(static_cast<uintptr_t>(target))(object);
    }
    return references;
}

/**
 * msgMsgSink_vfn_59 @ 0x821EFD10 | size: 0x10
 * Calls virtual slot 0. Other arguments pass through in the original; none of
 * the places that take its address were checked for them.
 */
void msgMsgSink_vfn_59(void* object) {
    const uint32_t vtable = FieldAt<uint32_t>(object, 0);
    const uint32_t target = *reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(vtable));
    reinterpret_cast<void (*)(void*)>(static_cast<uintptr_t>(target))(object);
}
