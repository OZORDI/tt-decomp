/**
 * xact_effect_parameter.cpp — XACT: the parameters of the reverb
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. The settings file holds the start values,
 * curves change them later (xact_rpc_curve.cpp).
 */

#include "xdk/xact/xact_voice.hpp"

namespace xact {
namespace {

constexpr uint32_t kSlotSettingsGetHeader = 0x2C;

const GlobalSettingsHeader* GetSettingsHeader(GlobalSettings* settings) {
    return CallSlot<const GlobalSettingsHeader*>(settings, kSlotSettingsGetHeader);
}

uint32_t ToInteger(float value) {
    return static_cast<uint32_t>(static_cast<int64_t>(value));
}

}  // namespace

/**
 * GlobalSettings::CreateReverb @ 0x8244B950 | size: 0x150
 * Makes the reverb with the values of the settings file, or removes it when the file has none.
 */
Result GlobalSettings::CreateReverb() {
    void* const renderer = m_pEngine->m_pRenderer;
    if (GetSettingsHeader(this)->m_dspPresetCount == 0) {
        if (m_pEffect != nullptr) {
            CallSlot(renderer, kRendererDeleteReverb, m_pEffect.Get());
            m_pEffect = nullptr;
        }
        return kOk;
    }
    if (m_pEffect != nullptr) {
        return kOk;
    }
    const Result result = CallSlot<Result>(renderer, kRendererCreateReverb, &m_pEffect);
    if (result < 0) {
        return result;
    }
    const uint32_t offset = GetSettingsHeader(this)->m_dspParametersOffset;
    const auto* const parameters =
        reinterpret_cast<const DspParameter*>(reinterpret_cast<const uint8_t*>(m_pHeader.Get()) + offset);
    for (uint16_t i = 0; i < GetSettingsHeader(this)->m_dspParameterCount; ++i) {
        StoreReverbParameter(i, parameters[i].m_value);
    }
    return CallSlot<Result>(m_pEffect, kSubmixSetParameters, &m_reverbParameters);
}

/** GlobalSettings::StoreReverbParameter @ 0x8244C790 | size: 0x194 — the numbers are those of the settings file. */
void GlobalSettings::StoreReverbParameter(uint16_t index, float value) {
    ReverbParameters& reverb = m_reverbParameters;
    switch (index) {
        case 0:  reverb.m_reflectionsDelay = ToInteger(value); break;
        case 1:  reverb.m_reverbDelay = ToInteger(value); break;
        case 2:  reverb.m_positionLeft = ToInteger(value); break;
        case 3:  reverb.m_positionRight = ToInteger(value); break;
        case 4:  reverb.m_positionMatrixLeft = ToInteger(value); break;
        case 5:  reverb.m_positionMatrixRight = ToInteger(value); break;
        case 6:  reverb.m_earlyDiffusion = ToInteger(value); break;
        case 7:  reverb.m_lateDiffusion = ToInteger(value); break;
        case 8:  reverb.m_lowEqGain = ToInteger(value); break;
        case 9:  reverb.m_lowEqCutoff = ToInteger(value); break;
        case 10: reverb.m_highEqGain = ToInteger(value); break;
        case 11: reverb.m_highEqCutoff = ToInteger(value); break;
        case 12: reverb.m_rearDelay = ToInteger(value); break;
        case 13: reverb.m_roomFilterFrequency = value; break;
        case 14: reverb.m_roomFilterMain = value; break;
        case 15: reverb.m_roomFilterHighFrequency = value; break;
        case 16: reverb.m_reflectionsGain = value; break;
        case 17: reverb.m_reverbGain = value; break;
        case 18: reverb.m_decayTime = value; break;
        case 19: reverb.m_density = value; break;
        case 20: reverb.m_roomSize = value; break;
        case 21: reverb.m_wetDryMix = value; break;
        default: break;
    }
}

/** GlobalSettings::SetReverbParameter @ 0x8244C928 | size: 0x58 — does nothing without a reverb. */
Result GlobalSettings::SetReverbParameter(uint16_t index, float value) {
    if (m_pEffect == nullptr) {
        return kOk;
    }
    StoreReverbParameter(index, value);
    return CallSlot<Result>(m_pEffect, kSubmixSetParameters, &m_reverbParameters);
}

}  // namespace xact
