/**
 * pong_audio_filters.cpp — equaliser effects: CShelvingFilterEffect and CBiquadFilterEffect
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Both run second-order sections in transposed direct form II and follow the usual
 * "audio EQ cookbook" formulas at 48 kHz.
 *
 * SetParameter takes the spin lock of the audio library and, as in the original, keeps it
 * when it refuses a value.
 */

#include "pong_audio_effects.hpp"
#include "rage/math/rounded_product.hpp"

#include <math.h>
#include <new>

namespace {

constexpr float kRadiansPerSample = 0.000130899702f;  // @ 0x82079CC8  2 pi / 48000
constexpr float kNyquistFraction  = 2.08333331e-05f;  // @ 0x82079E80  1 / 48000
constexpr float kPi               = 3.14159274f;      // @ 0x82079B30

/** 10 to the power of an exponent, computed in double precision as in the original */
inline float Pow10(double exponent) {
    return static_cast<float>(pow(10.0, exponent));
}

inline bool IsOutside(float value, float low, float high) {
    return value > high || value < low;
}

inline void WriteFloat(audEffectParam* out, float value) {
    audEffectParam result;
    result.m_bits = 0;
    result.m_float = value;
    *out = result;
}

/** One sample through a second-order section */
inline float RunSection(const audBiquadCoefficients& section, float& state1, float& state2, float input) {
    const float output = section.m_b0 * input + state1;
    state1 = (input * section.m_b1 - section.m_a1 * output) + state2;
    state2 = section.m_b2 * input - section.m_a2 * output;
    return output;
}

} // namespace

// =============================================================================
// CShelvingFilterEffect
// =============================================================================

/** @ 0x821B26A8 | size: 0x14 — shared with the compressor, the delay and the biquad filter */
uint32_t CShelvingFilterEffect::AddRef() {
    return ++m_refCount;
}

/** @ 0x821AE618 | size: 0x14 — shared with the compressor and the biquad filter */
uint32_t CShelvingFilterEffect::Release() {
    return --m_refCount;
}

/** @ 0x821AE198 | size: 0x1C — shared with the biquad filter */
int32_t CShelvingFilterEffect::GetInfo(audEffectInfo* info) {
    info->m_reservedAtStart = 1;
    info->m_reservedInMiddle = 0;
    info->m_reservedAtEnd = 0;
    return kEffectOk;
}

/** @ 0x821AE4E0 | size: 0x10 — shared with the compressor, the delay and the biquad filter */
int32_t CShelvingFilterEffect::GetContext(uint32_t* context) {
    *context = m_context;
    return kEffectOk;
}

CShelvingFilterEffect::CShelvingFilterEffect(uint32_t context)
    : m_context(context), m_refCount(1), m_low(), m_high(), m_mode(kModeBoth), m_gainDb(0.0f), m_gain(1.0f),
      m_lowCutFrequency(1500.0f), m_highCutFrequency(4000.0f), m_lowGainDb(0.0f), m_highGainDb(0.0f),
      m_slope(1.0f) {
    ClearState();
}

void CShelvingFilterEffect::ClearState() {
    for (uint32_t channel = 0; channel < kEffectMaxChannels; channel++) {
        m_lowState1[channel] = 0.0f;
        m_lowState2[channel] = 0.0f;
        m_highState1[channel] = 0.0f;
        m_highState2[channel] = 0.0f;
    }
}

/** CShelvingFilterEffect::Init @ 0x821ADDC8 | size: 0x5C */
int32_t CShelvingFilterEffect::Init(const audEffectFormat*, audEffectAllocator*) {
    UpdateCoefficients();
    ClearState();
    return kEffectOk;
}

/** CShelvingFilterEffect::GetParameter @ 0x821AE1B8 | size: 0x110 */
int32_t CShelvingFilterEffect::GetParameter(uint8_t index, uint32_t, audEffectParam* value) {
    float   result = 0.0f;
    int32_t status = kEffectOk;

    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0:  result = static_cast<float>(m_mode); break;
    case 1:  result = m_gainDb; break;
    case 2:  result = m_lowCutFrequency; break;
    case 3:  result = m_highCutFrequency; break;
    case 4:  result = m_lowGainDb; break;
    case 5:  result = m_highGainDb; break;
    case 6:  result = m_slope; break;
    default: status = kEffectFail; break;
    }
    WriteFloat(value, result);
    xaudLock(kAudLockSpinLeave);
    return status;
}

/** CShelvingFilterEffect::SetParameter @ 0x821AE2C8 | size: 0x214 */
int32_t CShelvingFilterEffect::SetParameter(uint8_t index, uint32_t, const audEffectParam* value) {
    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0: {
        const float mode = value->m_float;
        if (IsOutside(mode, 0.0f, 3.0f)) {  // upper limit @ 0x825C2EA0, a writable global in the original
            return kEffectFail;
        }
        m_mode = static_cast<int32_t>(mode);
        break;
    }
    case 1: {
        const float decibels = value->m_float;
        if (IsOutside(decibels, -18.0f, 18.0f)) {
            return kEffectFail;
        }
        m_gainDb = decibels;
        m_gain = Pow10(decibels * 0.05f);
        break;
    }
    case 2:
        if (IsOutside(value->m_float, 50.0f, 5000.0f)) {
            return kEffectFail;
        }
        m_lowCutFrequency = value->m_float;
        UpdateCoefficients();
        break;
    case 3:
        if (IsOutside(value->m_float, 2000.0f, 15000.0f)) {
            return kEffectFail;
        }
        m_highCutFrequency = value->m_float;
        UpdateCoefficients();
        break;
    case 4:
        if (IsOutside(value->m_float, -18.0f, 18.0f)) {
            return kEffectFail;
        }
        m_lowGainDb = value->m_float;
        UpdateCoefficients();
        break;
    case 5:
        if (IsOutside(value->m_float, -18.0f, 18.0f)) {
            return kEffectFail;
        }
        m_highGainDb = value->m_float;
        UpdateCoefficients();
        break;
    case 6:
        if (IsOutside(value->m_float, 0.1f, 1.0f)) {
            return kEffectFail;
        }
        m_slope = value->m_float;
        UpdateCoefficients();
        break;
    default:
        return kEffectFail;
    }
    xaudLock(kAudLockSpinLeave);
    return kEffectOk;
}

/** CShelvingFilterEffect_GetSize @ 0x821AE4F0 | size: 0x10 — 0xB4 in the original */
int32_t CShelvingFilterEffect_GetSize(const audEffectFormat*, uint32_t* size) {
    *size = sizeof(CShelvingFilterEffect);
    return kEffectOk;
}

/** CShelvingFilterEffect_Create @ 0x821AE500 | size: 0x118 — a failed allocation is not handled */
int32_t CShelvingFilterEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator,
                                     IXAudioEffect** effect) {
    void* memory = allocator->Alloc(sizeof(CShelvingFilterEffect));
    CShelvingFilterEffect* filter =
        memory != nullptr ? new (memory) CShelvingFilterEffect(format->m_context) : nullptr;
    filter->Init(format, allocator);
    *effect = filter;
    return kEffectOk;
}

/** CShelvingFilterEffect::Process @ 0x821ADE28 | size: 0x36C */
int32_t CShelvingFilterEffect::Process(void* frameBuffer) {
    audEffectBlock block;
    xaudGetEffectBlock(frameBuffer, &block);

    float* sample = block.m_samples;
    for (int32_t channel = 0; channel < block.m_channelCount; channel++) {
        for (uint32_t i = 0; i < kEffectBlockSamples; i++, sample++) {
            float output = *sample;
            if (m_mode == kModeLow || m_mode == kModeBoth) {
                output = RunSection(m_low, m_lowState1[channel], m_lowState2[channel], output);
            }
            if (m_mode == kModeHigh || m_mode == kModeBoth) {
                output = RunSection(m_high, m_highState1[channel], m_highState2[channel], output);
            }
            *sample = m_gain * output;
        }
    }
    return kEffectOk;
}

/** CShelvingFilterEffect::UpdateCoefficients @ 0x821AE630 | size: 0x24C */
void CShelvingFilterEffect::UpdateCoefficients() {
    constexpr float kHalfDecibel = 0.025f;  // @ 0x825C8144, a writable global in the original

    {
        const float amplitude = Pow10(m_lowGainDb * kHalfDecibel);
        const float angle = m_lowCutFrequency * kRadiansPerSample;
        const float cosine = static_cast<float>(cos(angle));
        const float sine = static_cast<float>(sin(angle));
        const float more = amplitude + 1.0f;
        const float less = amplitude - 1.0f;
        const float beta = static_cast<float>(
            sqrt((static_cast<float>(pow(amplitude, 2.0)) + 1.0f) / m_slope - static_cast<float>(pow(less, 2.0))));
        const float betaSine = rage::RoundedProduct(sine, beta);

        const float scale = 1.0f / ((less * cosine + more) + betaSine);
        m_low.m_b0 = ((more - less * cosine) + betaSine) * amplitude * scale;
        m_low.m_b1 = (less - more * cosine) * amplitude * 2.0f * scale;
        m_low.m_b2 = ((more - less * cosine) - betaSine) * amplitude * scale;
        m_low.m_a1 = (more * cosine + less) * -2.0f * scale;
        m_low.m_a2 = ((less * cosine + more) - betaSine) * scale;
    }
    {
        const float amplitude = Pow10(m_highGainDb * kHalfDecibel);
        const float angle = m_highCutFrequency * kRadiansPerSample;
        const float cosine = static_cast<float>(cos(angle));
        const float sine = static_cast<float>(sin(angle));
        const float more = amplitude + 1.0f;
        const float less = amplitude - 1.0f;
        const float beta = static_cast<float>(
            sqrt((static_cast<float>(pow(amplitude, 2.0)) + 1.0f) / m_slope - static_cast<float>(pow(less, 2.0))));
        const float betaSine = rage::RoundedProduct(sine, beta);

        const float scale = 1.0f / ((more - less * cosine) + betaSine);
        m_high.m_b0 = ((less * cosine + more) + betaSine) * amplitude * scale;
        m_high.m_b1 = (more * cosine + less) * amplitude * -2.0f * scale;
        m_high.m_b2 = ((less * cosine + more) - betaSine) * amplitude * scale;
        m_high.m_a1 = (less - more * cosine) * 2.0f * scale;
        m_high.m_a2 = ((more - less * cosine) - betaSine) * scale;
    }
}

// =============================================================================
// CBiquadFilterEffect
// =============================================================================

/** Shared code @ 0x821B26A8 */
uint32_t CBiquadFilterEffect::AddRef() {
    return ++m_refCount;
}

/** Shared code @ 0x821AE618 */
uint32_t CBiquadFilterEffect::Release() {
    return --m_refCount;
}

/** Shared code @ 0x821AE198 */
int32_t CBiquadFilterEffect::GetInfo(audEffectInfo* info) {
    info->m_reservedAtStart = 1;
    info->m_reservedInMiddle = 0;
    info->m_reservedAtEnd = 0;
    return kEffectOk;
}

/** Shared code @ 0x821AE4E0 */
int32_t CBiquadFilterEffect::GetContext(uint32_t* context) {
    *context = m_context;
    return kEffectOk;
}

/**
 * CBiquadFilterEffect::CBiquadFilterEffect @ 0x821B1E58 | size: 0xE8
 *
 * The bandwidth stays unset, as in the original; the low pass default does not use it.
 */
CBiquadFilterEffect::CBiquadFilterEffect(uint32_t context) {
    m_cutoffFrequency = 10000.0f;
    m_context = context;
    m_refCount = 1;
    m_resonance = Pow10(-0.1505000017657876);  // -3.01 dB
    m_gain = Pow10(0.0);
    m_coefficients = audBiquadCoefficients();
    m_mode = kLowPass2Pole;
    ClearState();
}

void CBiquadFilterEffect::ClearState() {
    for (uint32_t channel = 0; channel < kEffectMaxChannels; channel++) {
        m_firstState1[channel] = 0.0f;
        m_firstState2[channel] = 0.0f;
        m_secondState1[channel] = 0.0f;
        m_secondState2[channel] = 0.0f;
    }
}

/** CBiquadFilterEffect::Init @ 0x821B1F40 | size: 0x60 */
int32_t CBiquadFilterEffect::Init(const audEffectFormat*, audEffectAllocator*) {
    UpdateCoefficients();
    ClearState();
    return kEffectOk;
}

bool CBiquadFilterEffect::HasTwoStages() const {
    return m_mode == kLowPass4Pole || m_mode == kHighPass4Pole || m_mode == kBandPass4Pole || m_mode == kBandStop4Pole;
}

/** CBiquadFilterEffect::Process @ 0x821B1FA0 | size: 0x34C */
int32_t CBiquadFilterEffect::Process(void* frameBuffer) {
    audEffectBlock block;
    xaudGetEffectBlock(frameBuffer, &block);

    for (int32_t channel = 0; channel < block.m_channelCount; channel++) {
        float* samples = block.m_samples + channel * kEffectBlockSamples;
        for (uint32_t i = 0; i < kEffectBlockSamples; i++) {
            float output = RunSection(m_coefficients, m_firstState1[channel], m_firstState2[channel], samples[i]);
            if (HasTwoStages()) {
                output = RunSection(m_coefficients, m_secondState1[channel], m_secondState2[channel], output);
            }
            samples[i] = m_gain * output;
        }
    }
    return kEffectOk;
}

/** CBiquadFilterEffect::GetParameter @ 0x821B22F0 | size: 0x118 */
int32_t CBiquadFilterEffect::GetParameter(uint8_t index, uint32_t, audEffectParam* value) {
    float   result = 0.0f;
    int32_t status = kEffectOk;

    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0:
        result = static_cast<float>(m_mode);
        break;
    case 1:
        result = m_cutoffFrequency;
        break;
    case 2:
        result = static_cast<float>(log10(m_resonance)) * 20.0f + 3.00999999f;
        break;
    case 3:
        result = m_bandwidth;
        break;
    case 4:
        result = static_cast<float>(log10(m_gain)) * 20.0f;
        break;
    default:
        status = kEffectFail;
        break;
    }
    WriteFloat(value, result);
    xaudLock(kAudLockSpinLeave);
    return status;
}

/** CBiquadFilterEffect::SetParameter @ 0x821B2408 | size: 0x218 */
int32_t CBiquadFilterEffect::SetParameter(uint8_t index, uint32_t, const audEffectParam* value) {
    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0:
        if (IsOutside(value->m_float, 0.0f, 7.0f)) {  // upper limit @ 0x825C7598, writable in the original
            return kEffectFail;
        }
        m_mode = static_cast<int32_t>(value->m_float);
        UpdateCoefficients();
        break;
    case 1:
        if (IsOutside(value->m_float, 50.0f, 20000.0f)) {
            return kEffectFail;
        }
        m_cutoffFrequency = value->m_float;
        UpdateCoefficients();
        break;
    case 2:
        if (IsOutside(value->m_float, 0.0f, 24.0f)) {
            return kEffectFail;
        }
        m_resonance = Pow10((value->m_float - 3.00999999f) * 0.05f);
        UpdateCoefficients();
        break;
    case 3:
        if (IsOutside(value->m_float, 1.0f, 10000.0f)) {
            return kEffectFail;
        }
        m_bandwidth = value->m_float;
        UpdateCoefficients();
        break;
    case 4:
        if (IsOutside(value->m_float, -40.0f, 24.0f)) {
            return kEffectFail;
        }
        m_gain = Pow10(value->m_float * 0.05f);
        break;
    default:
        return kEffectFail;
    }
    xaudLock(kAudLockSpinLeave);
    return kEffectOk;
}

/** CBiquadFilterEffect_GetSize @ 0x821B2620 | size: 0x10 — 0x94 in the original */
int32_t CBiquadFilterEffect_GetSize(const audEffectFormat*, uint32_t* size) {
    *size = sizeof(CBiquadFilterEffect);
    return kEffectOk;
}

/** CBiquadFilterEffect_Create @ 0x821B2630 | size: 0x78 — a failed allocation is not handled */
int32_t CBiquadFilterEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator,
                                   IXAudioEffect** effect) {
    void* memory = allocator->Alloc(sizeof(CBiquadFilterEffect));
    CBiquadFilterEffect* filter = memory != nullptr ? new (memory) CBiquadFilterEffect(format->m_context) : nullptr;
    filter->Init(format, allocator);
    *effect = filter;
    return kEffectOk;
}

/** CBiquadFilterEffect::UpdateCoefficients @ 0x821B26C0 | size: 0x2D8 */
void CBiquadFilterEffect::UpdateCoefficients() {
    audBiquadCoefficients& c = m_coefficients;
    const float angle = m_cutoffFrequency * kRadiansPerSample;
    float cosine = static_cast<float>(cos(angle));
    const float sine = static_cast<float>(sin(angle));

    switch (m_mode) {
    case kLowPass2Pole:
    case kLowPass4Pole: {
        const float resonance = m_resonance * (m_mode == kLowPass4Pole ? 0.5f : 1.0f);
        const float alpha = rage::RoundedProduct(static_cast<float>(sinh(1.0f / (resonance * 2.0f))), sine);
        const float scale = 1.0f / (alpha + 1.0f);
        c.m_b0 = scale * ((1.0f - cosine) * 0.5f);
        c.m_b1 = scale * (1.0f - cosine);
        c.m_b2 = scale * ((1.0f - cosine) * 0.5f);
        c.m_a1 = cosine * -2.0f * scale;
        c.m_a2 = (1.0f - alpha) * scale;
        break;
    }
    case kHighPass2Pole:
    case kHighPass4Pole: {
        const float resonance = m_resonance * (m_mode == kHighPass4Pole ? 0.5f : 1.0f);
        const float alpha = rage::RoundedProduct(static_cast<float>(sinh(1.0f / (resonance * 2.0f))), sine);
        const float scale = 1.0f / (alpha + 1.0f);
        c.m_b0 = scale * ((cosine + 1.0f) * 0.5f);
        c.m_b1 = (-1.0f - cosine) * scale;
        c.m_b2 = scale * ((cosine + 1.0f) * 0.5f);
        c.m_a1 = cosine * -2.0f * scale;
        c.m_a2 = (1.0f - alpha) * scale;
        break;
    }
    case kBandPass2Pole:
    case kBandPass4Pole: {
        const float cotangent = 1.0f / static_cast<float>(tan(m_bandwidth * kNyquistFraction * kPi));
        const float scale = 1.0f / (cotangent + 1.0f);
        cosine = static_cast<float>(cos(angle));  // computed a second time in the original
        c.m_b0 = scale;
        c.m_b1 = 0.0f;
        c.m_b2 = -scale;
        c.m_a1 = -(cosine * 2.0f * scale * cotangent);
        c.m_a2 = (cotangent - 1.0f) * scale;
        break;
    }
    case kBandStop2Pole:
    case kBandStop4Pole: {
        const float tangent = static_cast<float>(tan(m_bandwidth * kNyquistFraction * kPi));
        const float scale = 1.0f / (tangent + 1.0f);
        cosine = static_cast<float>(cos(angle));
        const float middle = -(cosine * 2.0f * scale);
        c.m_b0 = scale;
        c.m_b1 = middle;
        c.m_b2 = scale;
        c.m_a1 = middle;
        c.m_a2 = (1.0f - tangent) * scale;
        break;
    }
    }
}
