/**
 * cal_movie_device.cpp — Graphics-device helpers reached from the movie player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * These are graphics-library functions that the symbol map files under
 * CCalMoviePlayer. The player itself calls AddRef, the two ownership functions
 * and Clear; the other two are called only from other graphics code. They work
 * on the raw device structure, so its fields stay as offsets.
 */

#include "cal_movie_player.hpp"

#include <cstring>

extern "C" {
void* GetCurrentThreadId(void);                        // @ 0x82566B78 (was _crt_tls_fiber_setup) - returns the current thread id
void* D3D_MakeRingSpace(void* device);                 // @ 0x8235A980 (was rage_A980) - makes room, returns the new write pointer
void* D3D_AllocCommandMemory(void* device, uint32_t dwordCount, uint32_t alignment);  // @ 0x8235A088 (was grc_A088) - command memory
void D3D_SetSurfaceClip(void* device, int32_t x, int32_t y, int32_t width, int32_t height);  // @ 0x823537B0 (was game_37B0)
void D3D_ClearF(void* device, uint32_t flags, const void* rect, const float* color,
                float depth, uint32_t stencil);          // @ 0x8235CFD8 - clears one rectangle
}

namespace {

const uint32_t kDeviceRefCount = 0x0C;
const uint32_t kDeviceWriteLimit = 0x08;
const uint32_t kDeviceDirtyFlags = 0x30;               // 64-bit
const uint32_t kDeviceOwnerThread = 0x2888;
const uint32_t kDeviceDepthFormat = 0x2CC8;            // bit 0: 20e4 float depth
const uint32_t kDeviceViewportPos = 0x2D04;            // two signed 15-bit fields
const uint32_t kDeviceViewportSize = 0x2D08;
const uint32_t kDeviceStencilState = 0x2D80;
const uint32_t kDeviceStencilByte = 0x2D82;
const uint32_t kDeviceHalfPixelFlags = 0x2E00;         // bit 0: no half-pixel offset
const uint32_t kDeviceHiZClear = 0x2E68;
const uint32_t kDeviceDepthClear = 0x2E6C;

template <typename T>
T& DeviceField(void* device, uint32_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(device) + offset);
}

// Sign-extended 15-bit fields of a packed pair.
int32_t LowField(uint32_t packed) { return static_cast<int32_t>(packed << 17) >> 17; }
int32_t HighField(uint32_t packed) { return static_cast<int32_t>(packed << 1) >> 17; }

// PowerPC slw/srw: the shift count is taken modulo 64 and 32..63 gives zero.
uint32_t ShiftLeft(uint32_t value, uint32_t count) { return (count & 32) ? 0 : value << (count & 31); }
uint32_t ShiftRight(uint32_t value, uint32_t count) { return (count & 32) ? 0 : value >> (count & 31); }

// Depth in [0, 2) to the 24-bit floating format with a 4-bit exponent.
uint32_t PackFloat24(float depth) {
    uint32_t bits;
    std::memcpy(&bits, &depth, sizeof(bits));
    if (bits & 0x80000000) {
        return 0;
    }
    const uint32_t exponent = bits >> 23;
    if (exponent >= 113) {
        return ((bits & 0x07800000) | (bits + 4)) >> 3;
    }
    const uint32_t shift = 113 - exponent;
    const uint32_t rounding = ShiftLeft(1, shift - 1);
    return ShiftRight((rounding + (bits & 0x007FFFFF)) | 0x00800000, shift);
}

}  // namespace

/** grcDevice_AddRef @ 0x8235EAC0 | size: 0x14 — returns the new count; not atomic. */
uint32_t grcDevice_AddRef(void* device) {
    return ++DeviceField<uint32_t>(device, kDeviceRefCount);
}

/**
 * grcDevice_AcquireThreadOwnership @ 0x8235EB30 | size: 0x40
 *
 * Records the calling thread as the device's owner. When there already is an
 * owner the original also fetches the thread id once and discards it.
 */
void grcDevice_AcquireThreadOwnership(void* device) {
    uint32_t& owner = DeviceField<uint32_t>(device, kDeviceOwnerThread);
    if (owner != 0) {
        GetCurrentThreadId();
    }
    owner = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GetCurrentThreadId()));
}

/** grcDevice_ReleaseThreadOwnership @ 0x8235EB70 | size: 0x10 — the original issues eieio first. */
void grcDevice_ReleaseThreadOwnership(void* device) {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    DeviceField<uint32_t>(device, kDeviceOwnerThread) = 0;
}

/**
 * grcDevice_EmitCornerRect @ 0x8235CD88 | size: 0x19C
 *
 * Emits three vertices of seven floats covering an 8x8 square at the origin,
 * and the commands that draw them, then reapplies the viewport. Does nothing
 * beyond committing the write pointer if there is no command memory.
 */
void grcDevice_EmitCornerRect(void* device) {
    uint32_t write = DeviceField<uint32_t>(device, 0);
    if (write > DeviceField<uint32_t>(device, kDeviceWriteLimit)) {
        write = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(D3D_MakeRingSpace(device)));
    }

    float* vertices = static_cast<float*>(D3D_AllocCommandMemory(device, 21, 4));
    if (vertices == nullptr) {
        DeviceField<uint32_t>(device, 0) = write;
        return;
    }

    const float offset = (DeviceField<uint32_t>(device, kDeviceHalfPixelFlags) & 1) ? 0.0f : 0.5f;
    const float nearEdge = -offset;
    const float farEdge = 8.0f - offset;
    std::memset(vertices, 0, 21 * sizeof(float));
    vertices[0] = nearEdge;    // vertex 0
    vertices[1] = nearEdge;
    vertices[7] = farEdge;     // vertex 1
    vertices[8] = nearEdge;
    vertices[14] = farEdge;    // vertex 2
    vertices[15] = farEdge;

    // CPU address to GPU physical address, tagged as a vertex fetch constant.
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(vertices));
    const uint32_t gpuAddress = (((address >> 20) + 0x200) & 0x1000) + (address & 0x1FFFFFFF);

    const uint32_t commands[13] = {
        0x00054800, gpuAddress | 3, 0x10000056, 0, 0, 0, 0, 0x00025000, 0, 0, 0, 0xC0003600, 0x00030088,
    };
    // The write pointer addresses the last word written, not the next free one.
    uint32_t* out = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(write));
    std::memcpy(out + 1, commands, sizeof(commands));
    DeviceField<uint32_t>(device, 0) = write + sizeof(commands);

    const uint32_t position = DeviceField<uint32_t>(device, kDeviceViewportPos);
    const uint32_t size = DeviceField<uint32_t>(device, kDeviceViewportSize);
    D3D_SetSurfaceClip(device, LowField(position), HighField(position), LowField(size), HighField(size));
}

/**
 * grcDevice_Clear @ 0x8235CF28 | size: 0xB0
 *
 * Clears the whole target, or each of rectCount 16-byte rectangles. The packed
 * ARGB colour becomes four floats in R, G, B, A order, each byte divided by 255.
 */
void grcDevice_Clear(void* device, uint32_t rectCount, const void* rects, uint32_t flags,
                     uint32_t color, float depth, uint32_t stencil, uint32_t /*unused*/) {
    const float kByteToUnit = 32896.50390625f / 8388608.0f;    // vector constant @ 0x82065DD0
    const float unpacked[4] = {
        static_cast<float>((color >> 16) & 0xFF) * kByteToUnit,
        static_cast<float>((color >> 8) & 0xFF) * kByteToUnit,
        static_cast<float>(color & 0xFF) * kByteToUnit,
        static_cast<float>(color >> 24) * kByteToUnit,
    };

    if (rects == nullptr) {
        D3D_ClearF(device, flags, nullptr, unpacked, depth, stencil);
        return;
    }
    const uint8_t* rect = static_cast<const uint8_t*>(rects);
    for (uint32_t i = 0; i < rectCount; ++i) {
        D3D_ClearF(device, flags, rect + i * 16, unpacked, depth, stencil);
    }
}

/**
 * grcDevice_SetClearDepthStencil @ 0x8235D700 | size: 0x104
 *
 * Writes the depth/stencil clear value in the format of the bound depth buffer
 * and the matching coarse-depth clear value, and marks both registers dirty.
 */
void grcDevice_SetClearDepthStencil(void* device, uint32_t /*unused*/, float depth, uint32_t stencil) {
    uint32_t depthStencil;
    uint32_t coarseDepth;
    if ((DeviceField<uint16_t>(device, kDeviceDepthFormat) & 1) == 0) {
        const uint32_t depth24 = static_cast<uint32_t>(static_cast<int64_t>(depth * 16777215.0f));
        depthStencil = (depth24 << 8) | stencil;
        coarseDepth = static_cast<uint32_t>(static_cast<int64_t>(depth * 2047.0f));
    } else {
        depthStencil = (PackFloat24(depth) << 8) | (stencil & 0xFF);
        coarseDepth = depthStencil >> 21;
    }
    DeviceField<uint32_t>(device, kDeviceDepthClear) = depthStencil;

    // Bit 11 is set when the clear stencil differs from the current reference
    // byte, then inverted if bit 5 of the stencil state is clear.
    const bool stencilDiffers = stencil != DeviceField<uint8_t>(device, kDeviceStencilByte);
    const bool stateBitClear = (DeviceField<uint32_t>(device, kDeviceStencilState) & 0x20) == 0;
    const uint32_t flag = (stencilDiffers != stateBitClear) ? 0x800 : 0;
    DeviceField<uint32_t>(device, kDeviceHiZClear) = flag | coarseDepth;

    DeviceField<uint64_t>(device, kDeviceDirtyFlags) |= 3ULL << 34;
}
