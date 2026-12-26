/**
 * graphics_settings.mm — the graphics settings and their file
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The file has a line "name=value" for each setting. For checks, the variable TT_GRAPHICS
 * sets some of them for one run: "vsync=1,dof=2". They are not saved then.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/graphics_settings.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include "platform/apple/metal_effects.hpp"
#include "platform/host_files.h"

namespace graphics {

namespace {

struct Description {
    const char* m_pName;
    int         m_count;
    int         m_default;
};
static_assert(kFirstEffect <= 10 && kSettingCount - kFirstEffect <= 10, "a page of the menu shows no more lines");
constexpr Description kDescriptions[kSettingCount] = {
    {"resolution", kResolutionCount, kResolutionAuto},
    {"aspect", kAspectCount, kAspectAuto},
    {"vsync", 2, 1},
    {"antialiasing", kAntiAliasingCount, kAntiAliasingMetalFx},
    {"upscaling", kUpscalingCount, kUpscalingNative},
    {"framegen", 2, 0},
    {"pcss", kShadowsCount, kShadowsSoftMedium},
    {"gtao", 2, 1},
    {"reflections", kReflectionsCount, kReflectionsScreen},
    {"motionblur", kEffectCount, kEffectModern},
    {"dof", kEffectCount, kEffectModern},
    {"bloom", kEffectCount, kEffectModern},
    {"adaptation", 2, 0},
    {"hdr", kHdrCount, kHdrOff},
    {"peak", kHdrPeakCount, kHdrPeakAuto},
    {"sepia", 2, 0},
    {"radialblur", 2, 0},
    {"aberration", 2, 0},
};

std::atomic<int>  s_values[kSettingCount];
std::atomic<bool> s_isNew{false};
bool              s_isForOneRun = false;
std::once_flag    s_isLoaded;

std::string GetPath() {
    return std::string(hostFiles_GetSavedDataFolder()) + "/graphics.txt";
}

/** "name=value" */
void Read(const char* pText) {
    // The name from the time before FXAA and SMAA, with the numbers of that time.
    constexpr int kOldAntiAliasing[] = {kAntiAliasingOff, kAntiAliasingTemporal, kAntiAliasingMetalFx};
    if (std::strncmp(pText, "aa=", 3) == 0 && pText[3] >= '0' && pText[3] <= '2') {
        s_values[kAntiAliasing] = kOldAntiAliasing[pText[3] - '0'];
        return;
    }
    for (int i = 0; i < kSettingCount; ++i) {
        const size_t length = std::strlen(kDescriptions[i].m_pName);
        if (std::strncmp(pText, kDescriptions[i].m_pName, length) == 0 && pText[length] == '=') {
            const int value = std::atoi(pText + length + 1);
            if (value >= 0 && value < kDescriptions[i].m_count) {
                s_values[i] = value;
            }
        }
    }
}

void Load() {
    for (int i = 0; i < kSettingCount; ++i) {
        s_values[i] = kDescriptions[i].m_default;
    }
    if (std::FILE* const pFile = std::fopen(GetPath().c_str(), "r")) {
        char line[64];
        while (std::fgets(line, sizeof(line), pFile) != nullptr) {
            Read(line);
        }
        std::fclose(pFile);
    }
    if (const char* pText = std::getenv("TT_GRAPHICS")) {
        s_isForOneRun = true;
        while (pText != nullptr) {
            Read(pText);
            pText = std::strchr(pText, ',');
            pText = pText != nullptr ? pText + 1 : nullptr;
        }
    }
}

}  // namespace

bool SupportsMetalFx() {
    static const bool s_isSupported = metal::effects::SupportsScaler();
    return s_isSupported;
}

bool SupportsHdr() {
    return metal::effects::SupportsHdr();
}

int Get(Setting setting) {
    std::call_once(s_isLoaded, Load);
    const int value = s_values[setting];
    switch (setting) {
    case kAntiAliasing:    return value == kAntiAliasingMetalFx && !SupportsMetalFx() ? kAntiAliasingTemporal : value;
    case kHdr:             return SupportsHdr() ? value : static_cast<int>(kHdrOff);
    default:               return value;
    }
}

void Set(Setting setting, int value) {
    std::call_once(s_isLoaded, Load);
    if (value >= 0 && value < kDescriptions[setting].m_count && s_values[setting].exchange(value) != value) {
        s_isNew = true;
    }
}

int GetDefault(Setting setting) {
    return setting == kAntiAliasing && !SupportsMetalFx() ? static_cast<int>(kAntiAliasingTemporal)
                                                          : kDescriptions[setting].m_default;
}

int GetValueCount(Setting setting) {
    // What a system does not have is the last value: MetalFX, and on iOS 2160 lines, for which a telephone lacks the memory.
    const bool lacksLast = (setting == kAntiAliasing && !SupportsMetalFx()) || (setting == kResolution && TT_PLATFORM_IOS);
    return kDescriptions[setting].m_count - (lacksLast ? 1 : 0);
}

void Save() {
    if (!s_isNew.exchange(false) || s_isForOneRun) {
        return;
    }
    std::FILE* const pFile = std::fopen(GetPath().c_str(), "w");
    if (pFile == nullptr) {
        std::fprintf(stderr, "[host] the graphics settings cannot be saved in %s\n", GetPath().c_str());
        return;
    }
    for (int i = 0; i < kSettingCount; ++i) {
        std::fprintf(pFile, "%s=%d\n", kDescriptions[i].m_pName, s_values[i].load());
    }
    std::fclose(pFile);
}

}  // namespace graphics

#endif  // TT_PLATFORM_APPLE
