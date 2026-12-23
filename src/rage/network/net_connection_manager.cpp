/**
 * net_connection_manager.cpp — connections to other consoles over UDP
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/net_connection_manager.hpp"

#include "xam/xapi.h"

extern "C" void* _crt_tls_fiber_setup();   // GetCurrentThreadId @ 0x82566B78

namespace rage {

namespace {

/** Its first value is its own address. @ 0x825E62F0 */
uint32_t g_nonceSeed = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&g_nonceSeed));

uint32_t SwapHalves(uint32_t value) {
    return value << 16 | value >> 16;
}

} // namespace

bool netAddress::IsLocalHost() const {
    return m_ip == kLocalHost;
}

uint64_t CreateNonce() {
    constexpr uint32_t kMultiplier = 0x5CDCFAA7;

    uint8_t bytes[8];
    const uint32_t time = GetTickCount();
    const auto thread = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(_crt_tls_fiber_setup()));
    const auto stack = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(bytes));
    g_nonceSeed ^= SwapHalves(time) ^ SwapHalves(stack) ^ thread;

    // The random numbers of the engine: the carry is a part of the state.
    uint32_t state = g_nonceSeed != 0 ? g_nonceSeed : 1;
    uint32_t carry = SwapHalves(g_nonceSeed) ^ g_nonceSeed;
    uint64_t nonce = 0;
    for (int i = 0; i < 8; ++i) {
        const uint64_t product = static_cast<uint64_t>(state) * kMultiplier + carry;
        state = static_cast<uint32_t>(product);
        carry = static_cast<uint32_t>(product >> 32);
        nonce = nonce << 8 | (state & 0xFF);
    }
    return nonce;
}

} // namespace rage
