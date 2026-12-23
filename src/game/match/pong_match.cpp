/**
 * pong_match.cpp — the ball prediction of a match is cleared
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>

#include "game/pong_lerp_queue.hpp"

namespace {

template <typename T>
T& FieldAt(void* object, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(object) + offset);
}

}  // namespace

/**
 * game_3860 @ 0x821D3860 | size: 0x84
 *
 * Clears the ball prediction kept at +0x14 of the object at 0x8271A2F8. It then
 * stores a member function pointer in it: this object and the empty function.
 */
void game_3860(void* gameState, int, const char* caller) {
    struct Callback {
        uint32_t m_object;
        uint32_t m_function;
        uint32_t m_adjustment;
        uint32_t m_size;
    };
    void (*const doNothing)() = [] {};              // @ 0x8240E6D0

    static_cast<gdBallPredictData*>(FieldAt<void*>(gameState, 0x14))->Reset(caller);
    FieldAt<Callback>(FieldAt<void*>(gameState, 0x14), 0x27E8) = {
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(gameState)),
        static_cast<uint32_t>(reinterpret_cast<uintptr_t>(doNothing)), 0, 4
    };
}
