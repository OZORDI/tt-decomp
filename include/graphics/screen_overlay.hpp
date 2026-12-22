/**
 * screen_overlay.hpp — Recovered swipe draw-call contract.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

extern "C" {
extern void* g_renderContext; // @ 0x826063D4; native object, not a guest address
}

/**
 * hudFlashBase_0420_g @ 0x82140420 | size: 0x1D4
 *
 * Original call: r3=renderObject, r4=offset pair, r5=size pair, f1=rotationRadians,
 * r7=useLiveImage byte, r8=pointer to a packed 0xAARRGGBB word. The floating
 * parameter occupies the intervening argument position. Both float pairs and
 * the color word are consumed synchronously; pointers may refer to caller locals.
 * The incoming floating parameter is overwritten without being read in this build.
 *
 * This is an unresolved native implementation, not the legacy five-argument
 * hudFlashBase_DrawFlashOverlay no-op. No success-returning replacement is
 * provided. End-to-end drawing requires reconstruction of the callee's native
 * object/resource dispatch. The name is retained from the binary symbol index;
 * the object is opaque because a compatible native class has not been established.
 */
void hudFlashBase_0420_g(void* renderObject, const float* offset, const float* size,
                       float rotationRadians, std::uint8_t useLiveImage, const std::uint32_t* color);

/**
 * util_03C0 @ 0x821403C0 | size: 0x5C
 *
 * Existing full-frame draw contract: r3 is the native render object and r4
 * points to a caller-local packed color. The original consumes the word during
 * the call. The legacy definition in pong_render.cpp remains a no-op; a tested
 * caller does not establish backend functionality. Its signature is centralized
 * here so declarations cannot drift between transition implementations.
 */
void util_03C0(void* renderObject, std::uint32_t* color);
