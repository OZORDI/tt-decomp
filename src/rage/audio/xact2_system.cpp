/**
 * xact2_system.cpp — the mixer behind the commands of aud_driver.hpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "xact2_system.hpp"

#include <cstring>

#include "game/audio/pong_audio_effects.hpp"
#include "rage/fiStreamBuf.h"
#include "xact2_effect_buses.hpp"
#include "xact2_sound.hpp"

struct fiAssetManager;
extern fiAssetManager g_assetManager;                 // @ 0x825D0080
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);   // @ 0x822E3040
extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build

// Effects that are part of XAudio. Number 3 is the reverb.
int32_t xaudEffect0_GetSize(const audEffectFormat*, uint32_t*);                               // @ 0x8245FEA8
int32_t xaudEffect0_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**);     // @ 0x8245FED0
int32_t xaudEffect1_GetSize(const audEffectFormat*, uint32_t*);                               // @ 0x82465938
int32_t xaudEffect1_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**);     // @ 0x82465980
int32_t xaudEffect2_GetSize(const audEffectFormat*, uint32_t*);                               // @ 0x82461488
int32_t xaudEffect2_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**);     // @ 0x82461540
int32_t xaudReverb_GetSize(const audEffectFormat*, uint32_t*);                                // @ 0x824631A0
int32_t xaudReverb_Create(const audEffectFormat*, audEffectAllocator*, IXAudioEffect**);      // @ 0x82464BF0

namespace rage {

bool       g_xact2IsInitialized = false;
xaudVoice* g_pXact2MainSubmix = nullptr;
xaudVoice* g_pXact2MasteringVoice = nullptr;

static audDriverStatus* s_pStatus = nullptr;  // @ 0x8260645C  the block that the current call fills in

// Contents of the global settings file (.xgs).
static int32_t s_settingsSize = 0;         // @ 0x8260644C
static void*   s_pSettingsData = nullptr;  // @ 0x82606454

// A voice that plays silence without end. Why it is needed is not known.
static xaudVoice*  s_pSilentVoice = nullptr;    // @ 0x82606474
static const void* s_pSilence = nullptr;        // @ 0x82606444
static uint8_t     s_aSilence[1024];            // @ 0x8271A3B0

static constexpr int32_t kReverbEffect = 3;
static constexpr int32_t kReverbSettingsParam = 1;
static constexpr int32_t kNumMainMapEntries = 10;

static xaudEffectRegistration s_aEffectTypes[] = {  // @ 0x8202D938
    {0, xaudEffect0_GetSize, xaudEffect0_Create},
    {1, xaudEffect1_GetSize, xaudEffect1_Create},
    {2, xaudEffect2_GetSize, xaudEffect2_Create},
    {kReverbEffect, xaudReverb_GetSize, xaudReverb_Create},
    {4, CShelvingFilterEffect_GetSize, CShelvingFilterEffect_Create},
    {5, CPeakMeterEffect_GetSize, CPeakMeterEffect_Create},
};

static const xaudEffect        s_reverbEffect = {kReverbEffect, nullptr};  // @ 0x8202D928
static const xaudEffect* const s_pReverbEffect = &s_reverbEffect;          // @ 0x825C7FDC
static const xaudEffectChain   s_reverbChain = {1, &s_pReverbEffect};      // @ 0x8202D930

// Both channels to every speaker but the low frequency one.
static const xaudChannelMapEntry s_aMainMapEntries[kNumMainMapEntries] = {  // @ 0x825C7FE0
    {0, 0, 1.0f}, {1, 0, 1.0f}, {0, 1, 1.0f}, {1, 1, 1.0f}, {0, 2, 1.0f},
    {1, 2, 1.0f}, {0, 4, 1.0f}, {1, 4, 1.0f}, {0, 5, 1.0f}, {1, 5, 1.0f},
};
static xaudChannelMap  s_mainChannelMap;  // @ 0x825EE250
static xaudVoiceOutput s_mainOutput;      // @ 0x825EE238

/** Reverb settings after the I3DL2 standard. */
struct xaudReverbSettings {
    int32_t m_room;               // +0x00  hundredths of a decibel
    int32_t m_roomHf;             // +0x04
    float   m_roomRolloff;        // +0x08
    float   m_decayTime;          // +0x0C  seconds
    float   m_decayHfRatio;       // +0x10
    int32_t m_reflections;        // +0x14
    float   m_reflectionsDelay;   // +0x18
    int32_t m_reverb;             // +0x1C
    float   m_reverbDelay;        // +0x20
    float   m_diffusion;          // +0x24  percent
    float   m_density;            // +0x28
    float   m_hfReference;        // +0x2C  hertz
};

// The values are those of the I3DL2 presets.
static const xaudReverbSettings s_aReverbPresets[] = {  // @ 0x8202D388
    {-10000, 0, 0.0f, 1.0f, 0.5f, -10000, 0.02f, -10000, 0.04f, 100.0f, 100.0f, 5000.0f},  // default
    {-1000, -100, 0.0f, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100.0f, 100.0f, 5000.0f},  // generic
    {-1000, -6000, 0.0f, 0.17f, 0.1f, -1204, 0.001f, 207, 0.002f, 100.0f, 100.0f, 5000.0f},  // padded cell
    {-1000, -454, 0.0f, 0.4f, 0.83f, -1646, 0.002f, 53, 0.003f, 100.0f, 100.0f, 5000.0f},  // room
    {-1000, -1200, 0.0f, 1.49f, 0.54f, -370, 0.007f, 1030, 0.011f, 100.0f, 60.0f, 5000.0f},  // bathroom
    {-1000, -6000, 0.0f, 0.5f, 0.1f, -1376, 0.003f, -1104, 0.004f, 100.0f, 100.0f, 5000.0f},  // living room
    {-1000, -300, 0.0f, 2.31f, 0.64f, -711, 0.012f, 83, 0.017f, 100.0f, 100.0f, 5000.0f},  // stone room
    {-1000, -476, 0.0f, 4.32f, 0.59f, -789, 0.02f, -289, 0.03f, 100.0f, 100.0f, 5000.0f},  // auditorium
    {-1000, -500, 0.0f, 3.92f, 0.7f, -1230, 0.02f, -2, 0.029f, 100.0f, 100.0f, 5000.0f},  // concert hall
    {-1000, 0, 0.0f, 2.91f, 1.3f, -602, 0.015f, -302, 0.022f, 100.0f, 100.0f, 5000.0f},  // cave
    {-1000, -698, 0.0f, 7.24f, 0.33f, -1166, 0.02f, 16, 0.03f, 100.0f, 100.0f, 5000.0f},  // arena
    {-1000, -1000, 0.0f, 10.05f, 0.23f, -602, 0.02f, 198, 0.03f, 100.0f, 100.0f, 5000.0f},  // hangar
    {-1000, -4000, 0.0f, 0.3f, 0.1f, -1831, 0.002f, -1630, 0.03f, 100.0f, 100.0f, 5000.0f},  // carpeted hallway
    {-1000, -300, 0.0f, 1.49f, 0.59f, -1219, 0.007f, 441, 0.011f, 100.0f, 100.0f, 5000.0f},  // hallway
    {-1000, -237, 0.0f, 2.7f, 0.79f, -1214, 0.013f, 395, 0.02f, 100.0f, 100.0f, 5000.0f},  // stone corridor
    {-1000, -270, 0.0f, 1.49f, 0.86f, -1204, 0.007f, -4, 0.011f, 100.0f, 100.0f, 5000.0f},  // alley
    {-1000, -3300, 0.0f, 1.49f, 0.54f, -2560, 0.162f, -613, 0.088f, 79.0f, 100.0f, 5000.0f},  // forest
    {-1000, -800, 0.0f, 1.49f, 0.67f, -2273, 0.007f, -2217, 0.011f, 50.0f, 100.0f, 5000.0f},  // city
    {-1000, -2500, 0.0f, 1.49f, 0.21f, -2780, 0.3f, -2014, 0.1f, 27.0f, 100.0f, 5000.0f},  // mountains
    {-1000, -1000, 0.0f, 1.49f, 0.83f, -10000, 0.061f, 500, 0.025f, 100.0f, 100.0f, 5000.0f},  // quarry
    {-1000, -2000, 0.0f, 1.49f, 0.5f, -2466, 0.179f, -2514, 0.1f, 21.0f, 100.0f, 5000.0f},  // plain
    {-1000, 0, 0.0f, 1.65f, 1.5f, -1363, 0.008f, -1153, 0.012f, 100.0f, 100.0f, 5000.0f},  // parking lot
    {-1000, -1000, 0.0f, 2.81f, 0.14f, 429, 0.014f, 648, 0.021f, 80.0f, 60.0f, 5000.0f},  // sewer pipe
    {-1000, -4000, 0.0f, 1.49f, 0.1f, -449, 0.007f, 1700, 0.011f, 100.0f, 100.0f, 5000.0f},  // underwater
    {-1000, -600, 0.0f, 1.1f, 0.83f, -400, 0.005f, 500, 0.01f, 100.0f, 100.0f, 5000.0f},  // small room
    {-1000, -600, 0.0f, 1.3f, 0.83f, -1000, 0.01f, -200, 0.02f, 100.0f, 100.0f, 5000.0f},  // medium room
    {-1000, -600, 0.0f, 1.5f, 0.83f, -1600, 0.02f, -1000, 0.04f, 100.0f, 100.0f, 5000.0f},  // large room
    {-1000, -600, 0.0f, 1.8f, 0.7f, -1300, 0.015f, -800, 0.03f, 100.0f, 100.0f, 5000.0f},  // medium hall
    {-1000, -600, 0.0f, 1.8f, 0.7f, -2000, 0.03f, -1400, 0.06f, 100.0f, 100.0f, 5000.0f},  // large hall
    {-1000, -200, 0.0f, 1.3f, 0.9f, 0, 0.002f, 0, 0.01f, 100.0f, 75.0f, 5000.0f},  // plate
};

// ── Life cycle ───────────────────────────────────────────────────────────────────────────────────────────────────────

static void LoadSettings() {
    if (g_audDriverSettingsName == nullptr) {
        rage_DebugLog("xact2System: No global settings file specified!");
        return;
    }
    auto* pStream =
        static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, g_audDriverSettingsName, "xgs", 0, 1));
    if (pStream == nullptr) {
        rage_DebugLog("xact2System: Unable to find global settings file '%s'", g_audDriverSettingsName);
        return;
    }
    s_settingsSize = pStream->m_pDevice->m_pDispatch->m_getSize(pStream->m_pDevice, pStream->m_handle);
    s_pSettingsData = audSampleAlloc(s_settingsSize, kNoAlignment, nullptr);
    fiStreamBuf_Read(pStream, s_pSettingsData, s_settingsSize);
    fiStreamBuf_Close(pStream);
}

static void CreateMainSubmix() {
    s_mainChannelMap = {kNumMainMapEntries, s_aMainMapEntries};
    s_mainOutput = {g_xact2GlobalEffect.m_pVoice, &s_mainChannelMap};
    const xaudVoiceOutputs outputs = {1, &s_mainOutput};

    xaudSubmixDesc desc = {};
    desc.m_channels = 2;
    desc.m_numMapEntries = kNumMainMapEntries;
    desc.m_unk0A = 1;
    desc.m_pEffects = &s_reverbChain;
    desc.m_pOutputs = &outputs;
    xaudCreateSubmixVoice(&desc, &g_pXact2MainSubmix);
}

static void StartSilentVoice() {
    const xaudVoiceOutput output = {g_pXact2MainSubmix, &s_mainChannelMap};
    const xaudVoiceOutputs outputs = {1, &output};

    xaudSourceDesc desc = {};
    desc.m_unk00 = 1;
    desc.m_unk04 = 2;
    desc.m_sampleRate = 48000;
    desc.m_unk39 = 1;
    desc.m_numMapEntries = s_mainChannelMap.m_count;
    desc.m_unk3B = 1;
    desc.m_pOutputs = &outputs;
    xaudCreateSourceVoice(&desc, &s_pSilentVoice);

    s_pSilence = s_aSilence;
    xaudPacket packet = {};
    packet.m_pData = s_aSilence;
    packet.m_size = sizeof(s_aSilence);
    packet.m_loopCount = -1;
    packet.m_loopLength = sizeof(s_aSilence);
    xaudSetVoiceVolume(s_pSilentVoice, 1.0f);
    xaudSubmitPacket(s_pSilentVoice, &packet, 1);
    xaudStartVoice(s_pSilentVoice, 0);
}

/**
 * xact2Init @ 0x821ABC00 | size: 0x4B0
 *
 * The main submix voice is created before the effects are loaded, so its output goes to the mastering voice and not to
 * the global effect.
 */
void xact2Init() {
    if (!g_xact2IsInitialized) {
        xact2CreateSounds();
        g_xact2Listener.m_position = {0.0f, 0.0f, 0.0f};
        g_xact2Listener.m_front = {0.0f, 0.0f, 1.0f};
        g_xact2Listener.m_top = {0.0f, 1.0f, 0.0f};
        g_xact2Listener.m_velocity = {0.0f, 0.0f, 0.0f};

        LoadSettings();
        g_audEffectManager = new audEffectManager;
        xact2InitMasteringEffect();

        const xaudEffectRegistrations effectTypes = {sizeof(s_aEffectTypes) / sizeof(s_aEffectTypes[0]),
                                                     s_aEffectTypes};
        xaudMasteringDesc mastering = {};
        mastering.m_pEffects = g_xact2MasteringChain.m_count != 0 ? &g_xact2MasteringChain : nullptr;
        xaudInitParams params = {};
        params.m_unk01 = 3;
        params.m_pEffectTypes = &effectTypes;
        params.m_pMastering = &mastering;
        xaudInitialize(&params);
        xaudGetMasteringVoice(&g_pXact2MasteringVoice);
        if (g_xact2HasMasteringEffect) {
            xaudEnableEffect(g_pXact2MasteringVoice, 0, false);
        }

        CreateMainSubmix();

        xactInitParams xactParams = {};
        xactParams.m_pSettings = s_pSettingsData;
        xactParams.m_settingsSize = s_settingsSize;
        xactParams.m_fileCallbacks = {xact2ReadFile, xact2GetOverlappedResult};
        g_xact2IsInitialized = xactInitialize(&xactParams) >= 0;

        xact2LoadEffects();
        constexpr uint32_t kAllSpeakers = 0x3F;
        constexpr float kSpeedOfSound = 340.29f;
        x3dInitialize(kAllSpeakers, kSpeedOfSound);
        StartSilentVoice();
    }
    s_pStatus->m_error = kAudDriverStarted;
}

/** xact2Shutdown @ 0x821ACDA0 | size: 0x110 — loaded banks are only marked, later updates release them. */
void xact2Shutdown() {
    if (!g_xact2IsInitialized) {
        return;
    }

    xact2DestroySounds();
    for (uint16_t i = 0; i < kXact2NumBanks; ++i) {
        const int8_t state = g_aXact2Banks[i].m_state;
        if (state == kAudBankLoading) {
            rage_DebugLog("[xact2System] Trying to unload bank (%d) which is still pending!", i);
        } else if (state == kAudBankUnloading) {
            rage_DebugLog("[xact2System] Trying to unload bank (%d) which is still unloading!", i);
        } else if (state == kAudBankLoaded) {
            g_aXact2Banks[i].m_state = kAudBankUnloading;
        }
    }

    xaudStopVoice(s_pSilentVoice, 1);
    if (s_pSilentVoice != nullptr) {
        xaudReleaseVoice(s_pSilentVoice);
        s_pSilentVoice = nullptr;
    }
    if (g_pXact2MainSubmix != nullptr) {
        xaudReleaseVoice(g_pXact2MainSubmix);
        g_pXact2MainSubmix = nullptr;
    }
    xactShutDown();
    audSampleFree(s_pSettingsData);
    g_xact2IsInitialized = false;
    s_pStatus->m_error = kAudDriverStopped;
}

// ── Commands ─────────────────────────────────────────────────────────────────────────────────────────────────────────

static float ToFloat(uint32_t param) {
    float value;
    std::memcpy(&value, &param, sizeof(value));
    return value;
}

static void AllocStreamBuffer(const uint32_t* pParams) {
    xact2StreamBuffer& buffer = g_aXact2StreamBuffers[pParams[0]];
    constexpr int32_t kSectorSize = 2048;
    const int32_t size = pParams[1];
    buffer.m_pData = audSampleAlloc(size, kSectorSize, &buffer.m_pMemory);
    if (buffer.m_pData != nullptr) {
        buffer.m_size = size;
    }
}

static void FreeStreamBuffer(const uint32_t* pParams) {
    xact2StreamBuffer& buffer = g_aXact2StreamBuffers[pParams[0]];
    if (buffer.m_pMemory != nullptr) {
        audSampleFree(buffer.m_pMemory);
    }
    buffer.m_pMemory = nullptr;
    buffer.m_pData = nullptr;
    buffer.m_size = 0;
    buffer.m_isUsed = false;
}

static void LoadBank(const uint32_t* pParams) {
    const char* pName = reinterpret_cast<const char*>(&pParams[5]);
    const uint16_t index = static_cast<uint16_t>(pParams[0]);
    xact2Bank& bank = g_aXact2Banks[index];
    if (bank.m_state == kAudBankLoading) {
        rage_DebugLog("[xact2System] Trying to load bank %s but slot %d is still loading!", pName, index);
        return;
    }
    if (bank.m_state == kAudBankUnloading) {
        rage_DebugLog("[xact2System] Trying to load bank %s but slot %d is still unloading!", pName, index);
        return;
    }
    if (bank.m_state == kAudBankLoaded) {
        bank.m_state = kAudBankUnloading;  // without effect, Load sets the state again
    }
    bank.m_isStreaming = pParams[1] == 1;
    bank.m_packetBlocks = static_cast<uint16_t>(pParams[2] / 2048);
    bank.Load(pName, pParams[3] != 0, pParams[4]);
}

static void UnloadBank(const uint32_t* pParams) {
    const uint16_t index = static_cast<uint16_t>(pParams[0]);
    xact2Bank& bank = g_aXact2Banks[index];
    if (bank.m_state == kAudBankLoading) {
        rage_DebugLog("[xact2System] Trying to unload bank (%d) which is still pending!", index);
    } else if (bank.m_state == kAudBankUnloading) {
        rage_DebugLog("[xact2System] Trying to unload bank (%d) which is still unloading!", index);
    } else if (bank.m_state == kAudBankLoaded) {
        bank.m_state = kAudBankUnloading;
    }
}

static void SetReverb(const void* pSettings) {
    xaudParamValue value;
    value.m_pData = pSettings;
    value.m_size = sizeof(xaudReverbSettings);
    xaudSetEffectParam(g_pXact2MainSubmix, 0, kReverbSettingsParam, kXaudParamData, &value);
}

static void SetReverbOutputVolume(int32_t level) {
    xaudChannelVolume aVolumes[kNumMainMapEntries];
    const float volume = audLevelFromDriver(level);
    for (int32_t i = 0; i < kNumMainMapEntries; ++i) {
        aVolumes[i].m_channel = static_cast<uint8_t>(i);
        aVolumes[i].m_volume = volume;
    }
    const xaudChannelVolumes volumes = {kNumMainMapEntries, aVolumes};
    const xaudOutputVolumes output = {0, &volumes};
    const xaudOutputVolumeList outputs = {1, &output};
    xaudSetOutputVolumes(g_pXact2MainSubmix, &outputs);
}

// There is one listener. The game's z axis points the other way.
static void SetListener(const uint32_t* pParams) {
    if (pParams[0] == 0) {
        g_xact2Listener.m_position = {ToFloat(pParams[1]), ToFloat(pParams[2]), -ToFloat(pParams[3])};
        g_xact2Listener.m_front = {-ToFloat(pParams[4]), -ToFloat(pParams[5]), ToFloat(pParams[6])};
        g_xact2Listener.m_top = {ToFloat(pParams[7]), ToFloat(pParams[8]), -ToFloat(pParams[9])};
    }
}

static void SetCategoryVolume(const uint32_t* pParams) {
    const char* pName = reinterpret_cast<const char*>(&pParams[1]);
    const int32_t level = pParams[0];
    const uint16_t category = xactGetCategory(pName);
    if (category != kXactInvalidIndex) {
        xactSetCategoryVolume(category, static_cast<float>(level) * 0.0002f + 1.0f);
    } else {
        rage_DebugLog("[xact2System::SetCategoryVolume] Cannot get category '%s'", pName);
    }
}

static void PauseCategory(const uint32_t* pParams) {
    const char* pName = reinterpret_cast<const char*>(&pParams[1]);
    const bool pause = pParams[0] != 0;
    const uint16_t category = xactGetCategory(pName);
    if (category != kXactInvalidIndex) {
        xactPauseCategory(category, pause);
    } else {
        rage_DebugLog("[xact2System::PauseCategory] Cannot get category '%s'", pName);
    }
}

static void SetEffectLevels(const uint32_t* pParams) {
    const int32_t index = pParams[0];
    xact2Effect& effect = g_aXact2Effects[index];
    effect.m_reverbLevel = static_cast<float>(pParams[2] + 5000) * 0.0002f;
    effect.m_level = static_cast<float>(pParams[1] + 5000) * 0.0002f;
    xact2SetEffectVolumes(index, effect.m_volumes);
}

/**
 * xact2ExecuteSystemCommand @ 0x821AB6A8 | size: 0x558
 *
 * The commands in the list before the default are accepted and ignored.
 */
void xact2ExecuteSystemCommand(uint16_t commandId, const uint32_t* pParams) {
    switch (commandId) {
        case kAudSystemInit:
            xact2Init();
            break;
        case kAudSystemShutdown:
            xact2Shutdown();
            break;
        case kAudSystemAllocStreamBuffer:
            AllocStreamBuffer(pParams);
            break;
        case kAudSystemFreeStreamBuffer:
            FreeStreamBuffer(pParams);
            break;
        case kAudSystemLoadBank:
            LoadBank(pParams);
            break;
        case kAudSystemUnloadBank:
            UnloadBank(pParams);
            break;
        case kAudSystemSetReverbPreset:
            SetReverb(&s_aReverbPresets[static_cast<uint16_t>(pParams[0])]);
            break;
        case kAudSystemSetReverb:
            SetReverb(pParams);
            break;
        case kAudSystemSetReverbVolume:
            SetReverbOutputVolume(pParams[0]);
            break;
        case kAudSystemSetCategoryVolume:
            SetCategoryVolume(pParams);
            break;
        case kAudSystemPauseCategory:
            PauseCategory(pParams);
            break;
        case kAudSystemSetListener:
            SetListener(pParams);
            break;
        case kAudSystemEnableEffect:
            xact2EnableEffect(pParams[0], pParams[1] != 0);
            break;
        case kAudSystemSetEffectLevels:
            SetEffectLevels(pParams);
            break;
        case kAudSystemSetEffectParameter:
            xact2SetEffectParameter(pParams[0], pParams[1], ToFloat(pParams[2]));
            break;

        case 0x1002:
        case 0x1004:
        case 0x1005:
        case 0x100B:
        case 0x100C:
        case 0x1010:
        case 0x1013:
        case 0x1014:
            break;
        default:
            if (pParams[0] != 0) {
                rage_DebugLog("RageAud: xact2System: Not a xact2System command: command = 0x%04X, data = %d", commandId,
                              pParams[0]);
            }
            break;
    }
}

/**
 * xact2Execute @ 0x821AB4C0 | size: 0x1E8
 *
 * Runs the commands, updates every sound and bank, and fills in the status block. The last parameter is not used. The
 * original reads the command buffer from the globals of aud_driver.cpp, which hold what the caller passes.
 */
void xact2Execute(const uint32_t* pCommands, int32_t numWords, audDriverStatus* pStatus, bool) {
    s_pStatus = pStatus;

    const auto* pCommand = reinterpret_cast<const audCommandHeader*>(pCommands);
    while (pCommand->m_class != 0 && numWords != 0) {
        const auto* pParams = reinterpret_cast<const uint32_t*>(pCommand) + 1;
        if (pCommand->m_class == kAudCommandSystem) {
            xact2ExecuteSystemCommand(pCommand->m_id, pParams);
        } else if (pCommand->m_class == kAudCommandSfx || pCommand->m_class == kAudCommandStream) {
            xact2ExecuteSoundCommand(pCommand->m_id, pParams);
        } else {
            rage_DebugLog("Invalid RAGE audio command %d", pCommand->m_class);
        }
        pCommand += pCommand->m_numWords;
    }

    if (!g_xact2IsInitialized) {
        pStatus->m_result = -1;
        return;
    }

    pStatus->m_sampleMemoryUsed = g_audSampleMemoryUsed;
    pStatus->m_sampleMemoryAvailable = g_pAudSampleHeap->GetMemoryAvailable();
    pStatus->m_unk00C = 0;
    for (int32_t i = 0; i < kXact2NumSfx; ++i) {
        g_apXact2Sfx[i]->Update();
        pStatus->m_aSfxStates[i] = g_apXact2Sfx[i]->m_state;
        pStatus->m_aSfxCueStates[i] = g_apXact2Sfx[i]->m_pCue != nullptr ? 3 : 0;
    }
    for (int32_t i = 0; i < kXact2NumStreams; ++i) {
        g_apXact2Streams[i]->Update();
        pStatus->m_aStreamStates[i] = g_apXact2Streams[i]->m_state;
    }
    for (int32_t i = 0; i < kXact2NumBanks; ++i) {
        xact2Bank& bank = g_aXact2Banks[i];
        if (bank.m_state == kAudBankLoading) {
            bank.FinishLoading();
        } else if (bank.m_state == kAudBankUnloading) {
            bank.UpdateUnloading();
        }
        pStatus->m_aBankStates[i] = bank.m_state;
    }
    xact2UpdateStoppingCues();
    xactDoWork();
    pStatus->m_result = 1;
}

}  // namespace rage
