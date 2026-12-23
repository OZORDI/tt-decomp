/**
 * cm_operators.cpp — Small functions the symbol list files under "cmOperatorCtor"
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cm_operators.hpp"


extern "C" void* g_pGrcTextureFactory;      // @ 0x82606404  the texture factory
extern "C" uint8_t lbl_8260660D;            // @ 0x8260660D
extern "C" void* g_pNoneTexture;            // @ 0x825EBA20  used where a texture is missing

// Sets a texture and marks it as changed when it differs from the one in use. @ 0x820F76F8
extern "C" void grcState_SetTexture(int group, int stage, void* texture);

namespace {

template <typename Method>
Method VirtualFunction(void* object, int slot) {
    return reinterpret_cast<Method>((*static_cast<void***>(object))[slot]);
}

}  // namespace

/** cmOperatorCtor_C220_2hr @ 0x822EC220 | size: 0x74 */
void* textureFactory_CallSlot2(void* argument) {
    void* const result = VirtualFunction<void* (*)(void*, void*)>(g_pGrcTextureFactory, 2)(g_pGrcTextureFactory, argument);
    if (lbl_8260660D != 0) {
        VirtualFunction<void (*)(void*, int, int)>(result, 13)(result, 1, 1);
    }
    return result;
}

/** cmOperatorCtor_C298_2h @ 0x822EC298 | size: 0x20 */
void SetFirstTexture(void* texture) {
    grcState_SetTexture(0, 0, texture != nullptr ? texture : g_pNoneTexture);
}

/** cmOperatorCtor_C3F0_2h @ 0x822EC3F0 | size: 0x28 */
void textureFactory_CallSlot10(void* argument1, void* argument2) {
    VirtualFunction<void (*)(void*, void*, void*, int)>(g_pGrcTextureFactory, 10)(g_pGrcTextureFactory, argument1, argument2, 1);
}
