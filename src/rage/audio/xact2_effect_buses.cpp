/**
 * xact2_effect_buses.cpp — submix voices for the effects listed in $/audio/effects.list
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The file holds, each value after a label:
 *   - whether there is a mastering effect (0 or 1)
 *   - the name of the global effect, or "none"
 *   - the number of DSP effects, and the name of each
 */
#include "xact2_effect_buses.hpp"

#include <cstring>

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"

/** Stack of folder names. */
struct fiAssetManager {
    char    m_folders[12][0x80];
    int32_t m_folderDepth;  // +0x600
};
extern fiAssetManager g_assetManager;                                                // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);  // @ 0x822E2E60
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);                                  // @ 0x822E3040

extern "C" void rage_DebugLog(const char* format, ...);                       // @ 0x8240E6D0, empty in this build
extern "C" int  _snprintf(char* text, std::size_t size, const char* format, ...);  // @ 0x820C0B40
extern "C" int  _stricmp(const char* a, const char* b);                       // @ 0x82433A40

namespace rage {

int32_t         g_xact2NumEffects = 0;
xact2Effect     g_aXact2Effects[kXact2MaxEffects];
xact2Effect     g_xact2GlobalEffect;
xaudEffectChain g_xact2MasteringChain;
bool            g_xact2HasMasteringEffect = false;

static constexpr uint8_t kNumEffectMapEntries = 6;
static constexpr int     kLabelSize = 64;
static constexpr int     kNameSize = 16;

static const char* const kMasteringEffectName = "ShelvingEQ";

static char              s_aGlobalEffectName[16];      // @ 0x825EE240
static const xaudEffect* s_pMasteringEffect = nullptr;  // @ 0x82606468

// The shelving filter under the number that xact2Init registers it with.
static const xaudEffect s_shelvingEffect = {4, nullptr};  // @ 0x8202D980

// ── Setup ────────────────────────────────────────────────────────────────────────────────────────────────────────────

static void OpenTokenizer(fiAsciiTokenizer* pTokenizer, fiStreamBuf* pStream) {
    pTokenizer->m_objectFlags = static_cast<uint32_t>(reinterpret_cast<uintptr_t>("effects.list"));
    pTokenizer->m_lineNumber = 1;
    pTokenizer->m_pStream = pStream;
    pTokenizer->m_currentChar = ' ';
    pTokenizer->m_lineState = fiAsciiTokenizer::kLineStart;
}

static void SkipLabel(fiAsciiTokenizer* pTokenizer) {
    char aLabel[kLabelSize];
    aLabel[0] = '\0';
    pTokenizer->fiAsciiTokenizer::GetToken(aLabel, sizeof(aLabel));
}

/** xact2InitMasteringEffect @ 0x821AC0B0 | size: 0x178 — finds out whether there is a mastering effect. */
void xact2InitMasteringEffect() {
    rage_DebugLog("[xact2System] Setting up mastering effect(s)...");
    fiAssetManager_PushFolder(&g_assetManager, "$/audio");
    auto* pStream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, "effects", "list", 0, 1));
    if (pStream != nullptr) {
        fiAsciiTokenizer tokenizer;
        OpenTokenizer(&tokenizer, pStream);
        SkipLabel(&tokenizer);
        g_xact2HasMasteringEffect = tokenizer.GetInt() != 0;
        fiStreamBuf_Close(pStream);
    }

    if (g_xact2HasMasteringEffect) {
        const int32_t index = g_audEffectManager->FindEffect(kMasteringEffectName);
        rage_DebugLog("[xact2System] Configuring mastering effect '%s' (managerIndex %d)...", kMasteringEffectName,
                      index);
        s_pMasteringEffect = &s_shelvingEffect;
    }
    g_xact2MasteringChain.m_count = g_xact2HasMasteringEffect ? 1 : 0;
    g_xact2MasteringChain.m_ppEffects = &s_pMasteringEffect;
    --g_assetManager.m_folderDepth;
    rage_DebugLog("[xact2System] Done.");
}

/** xact2LoadEffects @ 0x821AC228 | size: 0x400 — creates the voices for all effects in the file. */
void xact2LoadEffects() {
    fiAssetManager_PushFolder(&g_assetManager, "$/audio");
    auto* pStream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, "effects", "list", 0, 1));
    if (pStream != nullptr) {
        fiAsciiTokenizer tokenizer;
        OpenTokenizer(&tokenizer, pStream);
        SkipLabel(&tokenizer);
        tokenizer.GetInt();  // read by xact2InitMasteringEffect

        char aName[kNameSize];
        SkipLabel(&tokenizer);
        tokenizer.GetToken(aName, sizeof(aName));
        xact2CreateGlobalEffect(aName);

        SkipLabel(&tokenizer);
        g_xact2NumEffects = tokenizer.GetInt();
        for (int32_t i = 0; i < g_xact2NumEffects; ++i) {
            SkipLabel(&tokenizer);
            tokenizer.GetToken(aName, sizeof(aName));
            const int32_t managerIndex = g_audEffectManager->FindEffect(aName);
            rage_DebugLog("[xact2System] Creating DSP effect '%s' at index %d (managerIndex %d)...", aName, i,
                          managerIndex);
            g_audEffectManager->RegisterEffect(managerIndex, true);

            xact2Effect& effect = g_aXact2Effects[i];
            effect.m_managerIndex = managerIndex;

            // The two channels of the voice go to the front speakers. The other pairs are there for later changes.
            static const xaudChannelMapEntry kMapEntries[kNumEffectMapEntries] = {
                {0, 0, 1.0f}, {1, 1, 1.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {1, 5, 0.0f},
            };
            for (int32_t j = 0; j < kNumEffectMapEntries; ++j) {
                effect.m_aMapEntries[j].m_source = kMapEntries[j].m_source;
                effect.m_aMapEntries[j].m_destination = kMapEntries[j].m_destination;
                effect.m_aMapEntries[j].m_volume = kMapEntries[j].m_volume;
            }
            effect.m_channelMap = {kNumEffectMapEntries, effect.m_aMapEntries};
            effect.m_aOutputs[0] = {g_xact2GlobalEffect.m_pVoice, &effect.m_channelMap};
            effect.m_aOutputs[1] = {g_pXact2MainSubmix, &effect.m_channelMap};
            const xaudVoiceOutputs outputs = {2, effect.m_aOutputs};

            const audEffectDefinition* pDefinition = g_audEffectManager->m_apEffects[managerIndex];
            if (pDefinition->m_isRegistered) {
                effect.m_effect = {static_cast<uint8_t>(pDefinition->m_id), nullptr};
            }
            effect.m_pEffect = &effect.m_effect;
            effect.m_chain = {1, &effect.m_pEffect};

            xaudSubmixDesc desc = {};
            desc.m_channels = 2;
            desc.m_unk08 = 2;
            desc.m_numMapEntries = kNumEffectMapEntries;
            desc.m_unk0A = 0;
            desc.m_pEffects = &effect.m_chain;
            desc.m_pOutputs = &outputs;
            xaudCreateSubmixVoice(&desc, &effect.m_pVoice);
            g_audEffectManager->m_apEffects[managerIndex]->m_isUsed = 1;
            xaudEnableEffect(effect.m_pVoice, 0, true);

            for (int32_t j = 0; j < kSpeakerChannels; ++j) {
                effect.m_aVolumes[j].m_channel = static_cast<uint8_t>(j);
                effect.m_aVolumes[j].m_volume = 1.0f;
            }
            effect.m_volumes = {kSpeakerChannels, effect.m_aVolumes};
            effect.m_level = 0.0f;
            effect.m_reverbLevel = 0.0f;
            xact2SetEffectVolumes(i, effect.m_volumes);
        }
        fiStreamBuf_Close(pStream);
        rage_DebugLog("[xact2System] Loaded.");
    } else {
        rage_DebugLog("[xact2System] No '$/audio/effects.list' file found!");
    }
    --g_assetManager.m_folderDepth;
}

/**
 * xact2CreateGlobalEffect @ 0x821AC628 | size: 0x298
 *
 * Creates the voice between the sounds and the mastering voice. With the name "none" the voice only passes the
 * sound on.
 */
void xact2CreateGlobalEffect(const char* pName) {
    xact2Effect& effect = g_xact2GlobalEffect;
    std::memset(&effect, 0, sizeof(effect));

    const bool hasEffect = _stricmp(pName, "none") != 0;
    int32_t managerIndex = -1;
    _snprintf(s_aGlobalEffectName, sizeof(s_aGlobalEffectName), "%s", pName);
    if (hasEffect) {
        managerIndex = g_audEffectManager->FindEffect(pName);
        rage_DebugLog("[xact2System] Creating global effect bus with '%s' (managerIndex %d)...", pName, managerIndex);
        g_audEffectManager->RegisterEffect(managerIndex, true);
        effect.m_managerIndex = managerIndex;
    } else {
        rage_DebugLog("[xact2System] No global effect specified.  Creating pass-through voice...");
    }

    for (int32_t i = 0; i < kSpeakerChannels; ++i) {
        effect.m_aMapEntries[i].m_source = static_cast<uint8_t>(i);
        effect.m_aMapEntries[i].m_destination = static_cast<uint8_t>(i);
        effect.m_aMapEntries[i].m_volume = 1.0f;
    }
    effect.m_channelMap = {kSpeakerChannels, effect.m_aMapEntries};
    effect.m_aOutputs[0] = {nullptr, &effect.m_channelMap};
    const xaudVoiceOutputs outputs = {1, effect.m_aOutputs};

    if (hasEffect) {
        const audEffectDefinition* pDefinition = g_audEffectManager->m_apEffects[managerIndex];
        if (pDefinition->m_isRegistered) {
            effect.m_effect = {static_cast<uint8_t>(pDefinition->m_id), nullptr};
        }
    }
    effect.m_pEffect = &effect.m_effect;
    effect.m_chain = {static_cast<uint8_t>(hasEffect ? 1 : 0), &effect.m_pEffect};

    xaudSubmixDesc desc = {};
    desc.m_channels = kSpeakerChannels;
    desc.m_unk08 = 1;
    desc.m_numMapEntries = kSpeakerChannels;
    desc.m_unk0A = 2;
    desc.m_pEffects = &effect.m_chain;
    desc.m_pOutputs = &outputs;
    xaudCreateSubmixVoice(&desc, &effect.m_pVoice);
    if (hasEffect) {
        xaudEnableEffect(effect.m_pVoice, 0, false);
    }

    for (int32_t i = 0; i < kSpeakerChannels; ++i) {
        effect.m_aVolumes[i].m_channel = static_cast<uint8_t>(i);
        effect.m_aVolumes[i].m_volume = 1.0f;
    }
    effect.m_volumes = {kSpeakerChannels, effect.m_aVolumes};
}

// ── Use ──────────────────────────────────────────────────────────────────────────────────────────────────────────────

static xaudVoice* GetEffectVoice(int32_t effect) {
    if (effect >= 0) {
        return g_aXact2Effects[effect].m_pVoice;
    }
    return effect == kXact2MasteringEffect ? g_pXact2MasteringVoice : g_xact2GlobalEffect.m_pVoice;
}

/** xact2EnableEffect @ 0x821AC8C0 | size: 0x60 — effect is an index or one of xact2EffectIndex. */
void xact2EnableEffect(int32_t effect, bool enable) {
    xaudEnableEffect(GetEffectVoice(effect), 0, enable);
}

/**
 * xact2SetEffectVolumes @ 0x821AC920 | size: 0x2F8
 *
 * Sets the volume of each speaker for the output to the global effect. The output to the main submix has one volume for
 * all speakers.
 */
void xact2SetEffectVolumes(int32_t effect, xaudChannelVolumes volumes) {
    xact2Effect& target = g_aXact2Effects[effect];

    xaudChannelVolume aDirect[kSpeakerChannels];
    for (int32_t i = 0; i < volumes.m_count; ++i) {
        aDirect[i].m_channel = static_cast<uint8_t>(i);
        aDirect[i].m_volume = target.m_level * volumes.m_pEntries[i].m_volume;
    }
    const xaudChannelVolumes direct = {volumes.m_count, aDirect};

    xaudChannelVolume aReverb[kSpeakerChannels];
    for (int32_t i = 0; i < volumes.m_count; ++i) {
        aReverb[i].m_channel = static_cast<uint8_t>(i);
        aReverb[i].m_volume = target.m_reverbLevel;
    }
    const xaudChannelVolumes reverb = {kSpeakerChannels, aReverb};

    const xaudOutputVolumes aOutputs[2] = {{0, &direct}, {1, &reverb}};
    const xaudOutputVolumeList outputs = {2, aOutputs};
    xaudSetOutputVolumes(target.m_pVoice, &outputs);

    for (int32_t i = 0; i < volumes.m_count; ++i) {
        target.m_aVolumes[i].m_channel = volumes.m_pEntries[i].m_channel;
        target.m_aVolumes[i].m_volume = volumes.m_pEntries[i].m_volume;
    }
}

/**
 * xact2SetEffectParameter @ 0x821ACC18 | size: 0x188
 *
 * paramName is an index into g_audEffectParamNames; the effect must have a parameter of that name. The value is limited
 * to the range of the parameter.
 */
void xact2SetEffectParameter(int32_t effect, int32_t paramName, float value) {
    int32_t managerIndex;
    if (effect >= 0) {
        managerIndex = g_aXact2Effects[effect].m_managerIndex;
    } else {
        managerIndex = g_audEffectManager->FindEffect(effect == kXact2MasteringEffect ? kMasteringEffectName
                                                                                      : s_aGlobalEffectName);
    }

    audEffectDefinition* const* ppDefinition = &g_audEffectManager->m_apEffects[managerIndex];
    const char* pName = g_audEffectParamNames[paramName];
    int32_t param = -1;
    for (int32_t i = 0; i < (*ppDefinition)->m_numParams; ++i) {
        if (_stricmp((*ppDefinition)->m_apParams[i]->m_name, pName) == 0) {
            param = i;
            break;
        }
    }

    const audEffectParamDefinition* pParam = g_audEffectManager->m_apEffects[managerIndex]->m_apParams[param];
    if (value > pParam->m_max) {
        value = pParam->m_max;
    }
    if (value < pParam->m_min) {
        value = pParam->m_min;
    }
    xaudParamValue paramValue = {};
    paramValue.m_float = value;
    xaudSetEffectParam(GetEffectVoice(effect), 0, pParam->m_index, kXaudParamFloat, &paramValue);
}

}  // namespace rage
