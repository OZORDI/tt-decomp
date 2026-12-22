/**
 * cm_animation_factories.cpp — Factories of the camera machine operators that read animations
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The operators themselves (rage::cmAnim*) are not decompiled, so these functions build the memory of the original
 * 32-bit objects: vtable, two words, the ports (two words each) and the number of ports.
 */

#include "cm_factory_support.hpp"

extern "C" {
extern const void* rage_cmAnimCamOrientation_vtable;    // @ 0x820381C4
extern const void* rage_cmAnimCamFov_vtable;            // @ 0x8203821C
extern const void* rage_cmAnimBonePosition_vtable;      // @ 0x82038324
extern const void* rage_cmAnimBoneOrientation_vtable;   // @ 0x8203837C
extern const void* rage_cmAnimDuration_vtable;          // @ 0x820382CC
extern const void* rage_cmAnimCamFStop_vtable;          // @ 0x82038274
}

// Expanded inline in every factory of the original.
static void* CreateAnimationOperator(uint32_t numPorts, const void* vtable) {
    const uint32_t numWords = 2 * numPorts + 4;
    auto* const words = static_cast<uint32_t*>(cmOperatorCtor_Allocate(numWords * sizeof(uint32_t)));
    if (words == nullptr) {
        return nullptr;
    }
    for (uint32_t i = 1; i < numWords - 1; i++) {
        words[i] = 0;
    }
    words[numWords - 1] = numPorts;
    words[0] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(vtable));
    return words;
}

/** cmOperatorCtor_vfn_0_5AD0_1 @ 0x82185AD0 | size: 0x94 */
void* cmOperatorCtor_cmAnimCamOrientation() {
    return CreateAnimationOperator(2, &rage_cmAnimCamOrientation_vtable);
}

/** cmOperatorCtor_vfn_0_5B68_1 @ 0x82185B68 | size: 0x94 */
void* cmOperatorCtor_cmAnimCamFov() {
    return CreateAnimationOperator(2, &rage_cmAnimCamFov_vtable);
}

/** cmOperatorCtor_vfn_0_5C00_1 @ 0x82185C00 | size: 0x9c */
void* cmOperatorCtor_cmAnimBonePosition() {
    return CreateAnimationOperator(3, &rage_cmAnimBonePosition_vtable);
}

/** cmOperatorCtor_vfn_0_5CA0_1 @ 0x82185CA0 | size: 0x9c */
void* cmOperatorCtor_cmAnimBoneOrientation() {
    return CreateAnimationOperator(3, &rage_cmAnimBoneOrientation_vtable);
}

/** cmOperatorCtor_vfn_0_5D40_1 @ 0x82185D40 | size: 0x8c */
void* cmOperatorCtor_cmAnimDuration() {
    return CreateAnimationOperator(1, &rage_cmAnimDuration_vtable);
}

/** cmOperatorCtor_vfn_0_5DD0_1 @ 0x82185DD0 | size: 0x94 */
void* cmOperatorCtor_cmAnimCamFStop() {
    return CreateAnimationOperator(2, &rage_cmAnimCamFStop_vtable);
}
