/**
 * resource_fixup.cpp - finishes animation data after a resource is loaded
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "resource_fixup.hpp"

namespace {

void RelocateIfSet(uint32_t& address, const uint32_t* relocation) {
    if (address) {
        address = RelocateAddress(address, relocation);
    }
}

}  // namespace

/** LocomotionStateAnim_51A8_p46 @ 0x823851A8 | size: 0x6C */
void LocomotionStateAnim_51A8_p46(uint32_t* words, const uint32_t* relocation) {
    RelocateIfSet(words[0], relocation);
    RelocateIfSet(words[3], relocation);
}

/** LocomotionStateAnim_5340_p46 @ 0x82385340 | size: 0xA0 */
void LocomotionStateAnim_5340_p46(void* words, void* relocation) {
    uint32_t* block = static_cast<uint32_t*>(words);
    for (int i = 1; i <= 3; i++) {
        RelocateIfSet(block[i], static_cast<const uint32_t*>(relocation));
    }
}
