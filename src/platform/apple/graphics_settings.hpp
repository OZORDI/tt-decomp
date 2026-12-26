/**
 * graphics_settings.hpp — what the player chooses on the pages Graphics Settings and Visual Settings
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The menu (graphics_page.cpp) writes the settings, the renderer reads them at any time and
 * from any thread. They are in a file of their own next to the saved games, so the save file of the game stays as it is.
 */
#pragma once

namespace graphics {

/** In the order of the menu. A page has place for ten of them, so there are two. */
enum Setting {
    kResolution,         // Resolution
    kAspectRatio,        // AspectRatio
    kVSync,              // 0 or 1
    kAntiAliasing,       // AntiAliasing
    kUpscaling,          // Upscaling, only with MetalFX
    kFrameGeneration,    // 0 or 1
    kShadows,            // Shadows
    kAmbientOcclusion,   // 0 or 1
    kReflections,        // Reflections

    kFirstEffect,        // the second page
    kMotionBlur = kFirstEffect,    // Effect
    kDepthOfField,       // Effect
    kBloom,              // Effect
    kEyeAdaptation,      // 0 or 1
    kAutoHdr,            // 0 or 1
    kSepia,              // 0 or 1
    kRadialBlur,         // 0 or 1
    kSettingCount
};

/** Lines of the picture; the width follows from the aspect ratio. Automatic: the pixels of the window. */
enum Resolution {
    kResolutionAuto, kResolution720, kResolution900, kResolution1080, kResolution1440, kResolution2160, kResolutionCount
};
enum AspectRatio { kAspectAuto, kAspect16To9, kAspect16To10, kAspect21To9, kAspect4To3, kAspectCount };
enum AntiAliasing { kAntiAliasingOff, kAntiAliasingTemporal, kAntiAliasingMetalFx, kAntiAliasingCount };
enum Upscaling { kUpscalingNative, kUpscalingQuality, kUpscalingBalanced, kUpscalingPerformance, kUpscalingCount };
enum Effect { kEffectOff, kEffectOriginal, kEffectModern, kEffectCount };
enum Shadows { kShadowsOriginal, kShadowsSoftLow, kShadowsSoftMedium, kShadowsSoftHigh, kShadowsCount };
/** Of the floor and the table: the mirrored scene of the game, the picture itself, or surroundings drawn around the table. */
enum Reflections { kReflectionsOriginal, kReflectionsScreen, kReflectionsCube, kReflectionsCount };

/** What this system has. Settings without support are not on the page and count as switched off. */
bool SupportsMetalFx();
bool SupportsFrameGeneration();
bool SupportsHdr();

/** With what the system supports taken into account. The first call reads the file. */
int  Get(Setting setting);
/** Takes effect with the next picture. */
void Set(Setting setting, int value);
int  GetDefault(Setting setting);
int  GetValueCount(Setting setting);
/** Writes the file if something is new. */
void Save();

}  // namespace graphics
