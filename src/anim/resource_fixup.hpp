/**
 * resource_fixup.hpp - finishes animation data after a resource is loaded
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A loaded resource still holds the 32-bit addresses it was built with. These
 * functions work on the words of the loaded image, so the structures here
 * have the exact original layout. See RelocateAddress for the table format.
 */
#pragma once

#include <cstdint>

/**
 * Moves an address inside a loaded resource to where its block ended up.
 *
 * The table holds the original start address in word 1, one displacement per
 * block from word 2, and the block size in word 19 (+0x4C).
 */
inline uint32_t RelocateAddress(uint32_t address, const uint32_t* relocation) {
    const uint32_t block = (address - relocation[1]) / relocation[19];
    return address + relocation[block + 2];
}

/** Relocates words 0 and 3 of a block. @ 0x823851A8 */
void LocomotionStateAnim_51A8_p46(uint32_t* words, const uint32_t* relocation);

/** Relocates words 1, 2 and 3 of a block. @ 0x82385340 */
void LocomotionStateAnim_5340_p46(void* words, void* relocation);
