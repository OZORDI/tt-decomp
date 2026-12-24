/**
 * msg_msg_sink.cpp — small helpers of other libraries
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol table gives the prefix "msgMsgSink" to about 200 functions. Nearly
 * all of them belong to the XACT audio engine, see the msg_xact_*.cpp files.
 */

#include <cstdint>

extern "C" void D3D_UnlockResource(void* resource, uint32_t start, uint32_t end);  // @ 0x82352CC8 (was grc_2CC8)

extern uint32_t       g_msgSinkBitfield;     // @ 0x825B0C30

namespace {

template <typename T>
T& FieldAt(void* object, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

}  // namespace

/**
 * crt_set_abort_behavior @ 0x824332A0 | size: 0x20 (was msgMsgSink_32A0_h)
 * Replaces the bits in `mask` and returns the old value. This looks like
 * _set_abort_behavior of the C runtime: its only caller is the pure virtual
 * call handler (0x82430180), with (0, 1), just before it aborts.
 */
uint32_t crt_set_abort_behavior(uint32_t value, uint32_t mask) {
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
