/**
 * random.cpp — the random number generator of the engine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/math/random.hpp"

#include <cmath>

rage::mthRandom g_motionRandom;  // @ 0x825CA2B8
rage::mthRandom g_random;        // @ 0x825CA2C8

namespace rage {

/** mthRandom::GetRanged @ 0x820C0BF0 | size: 0x58 */
float mthRandom::GetRanged(float minimum, float maximum) {
    return std::fma((maximum - minimum) * GetSteps(), kStep, minimum);
}

} // namespace rage
