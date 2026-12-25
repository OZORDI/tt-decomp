/**
 * graphics_settings.hpp — what the player chooses on the page Graphics Settings
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The menu (graphics_page.cpp) writes the settings, the renderer reads them at any time and
 * from any thread. They are in a file of their own next to the saved games, so the save file of the game stays as it is.
 */
#pragma once

namespace graphics {

enum Setting {
    kAspectRatio,        // AspectRatio
    kVSync,              // 0 or 1
    kAntiAliasing,       // AntiAliasing
    kUpscaling,          // Upscaling, only with MetalFX
    kFrameGeneration,    // 0 or 1
    kMotionBlur,         // Effect
    kDepthOfField,       // Effect
    kBloom,              // Effect
    kShadows,            // Shadows
    kShadowSoftness,     // 0 to 2, only with soft shadows
    kSettingCount
};

enum AspectRatio { kAspectAuto, kAspect16To9, kAspect16To10, kAspect21To9, kAspect4To3, kAspectCount };
enum AntiAliasing { kAntiAliasingOff, kAntiAliasingTemporal, kAntiAliasingMetalFx, kAntiAliasingCount };
enum Upscaling { kUpscalingNative, kUpscalingQuality, kUpscalingBalanced, kUpscalingPerformance, kUpscalingCount };
enum Effect { kEffectOff, kEffectOriginal, kEffectModern, kEffectCount };
enum Shadows { kShadowsOriginal, kShadowsSoft, kShadowsCount };

/** What this system has. Settings without support are not on the page and count as switched off. */
bool SupportsMetalFx();
bool SupportsFrameGeneration();

/** With what the system supports taken into account. The first call reads the file. */
int  Get(Setting setting);
/** Takes effect with the next picture. */
void Set(Setting setting, int value);
int  GetDefault(Setting setting);
int  GetValueCount(Setting setting);
/** Writes the file if something is new. */
void Save();

}  // namespace graphics
