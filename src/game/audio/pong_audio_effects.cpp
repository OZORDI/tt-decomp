/**
 * pong_audio_effects.cpp — CPeakMeterEffect, CCompEffect and CDelayEffect
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * SetParameter takes the spin lock of the audio library and, as in the original, keeps it
 * when it refuses a value.
 */

#include "pong_audio_effects.hpp"

#include "platform/platform.h"
#include "xam/audio.h"
#include "rage/math/rounded_product.hpp"

#include <math.h>
#include <new>
#include <string.h>

namespace {

constexpr float kSampleRate         = 48000.0f;
constexpr float kMinusSampleSeconds = -4.58333343e-05f;  // @ 0x82079E8C  -2.2 / 48000

/** 10 to the power of an exponent, computed in double precision as in the original */
inline float Pow10(double exponent) {
    return static_cast<float>(pow(10.0, exponent));
}

inline float ToDecibels(float linear) {
    return static_cast<float>(log10(linear) * 20.0);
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

} // namespace

// =============================================================================
// CPeakMeterEffect
// =============================================================================

/** The other two history arrays and +0x28 stay unset until Init, as in the original. */
CPeakMeterEffect::CPeakMeterEffect() {
    m_refCount = 1;
    m_allocator = nullptr;
    m_writeIndex = 0;
    m_clipCounts = nullptr;
    m_historyFull = 0;
    m_format = audEffectFormat();
}

/** CPeakMeterEffect::Init @ 0x821AD6B0 | size: 0xD4 */
int32_t CPeakMeterEffect::Init(const audEffectFormat* format, audEffectAllocator* allocator) {
    m_format = *format;
    m_allocator = allocator;

    const uint32_t size = m_format.m_historyLength * m_format.m_channelCount * sizeof(float);
    m_clipCounts = static_cast<float*>(allocator->Alloc(size));
    memset(m_clipCounts, 0, size);
    m_peaks = static_cast<float*>(allocator->Alloc(size));
    memset(m_peaks, 0, size);
    m_rmsLevels = static_cast<float*>(allocator->Alloc(size));
    memset(m_rmsLevels, 0, size);
    return kEffectOk;
}

/**
 * CPeakMeterEffect::Process @ 0x821AD788 | size: 0x24C
 *
 * Measures the block and leaves the samples alone.
 */
int32_t CPeakMeterEffect::Process(void* frameBuffer) {
    audEffectBlock block;
    xaudGetEffectBlock(frameBuffer, &block);

    const uint32_t channelCount = m_format.m_channelCount;
    const uint32_t filled = block.m_channelCount < channelCount ? block.m_channelCount : channelCount;
    const uint32_t row = (m_writeIndex % m_format.m_historyLength) * channelCount;

    const float* sample = block.m_samples;
    for (uint8_t channel = 0; channel < channelCount; channel++) {
        float peak = 0.0f;
        float clipCount = 0.0f;
        float power = 0.0f;
        float rms = 0.0f;
        if (channel < filled) {
            for (uint32_t i = 0; i < kEffectBlockSamples; i++, sample++) {
                const float magnitude = fabsf(*sample);
                power = *sample * *sample + power;
                if (!(peak > magnitude)) {
                    peak = magnitude;
                }
                if (magnitude > 2.0f) {
                    clipCount += 1.0f;
                }
            }
            rms = static_cast<float>(sqrt(power * (1.0f / kEffectBlockSamples)));
        }
        m_rmsLevels[row + channel] = rms;
        m_clipCounts[row + channel] = clipCount;
        m_peaks[row + channel] = peak;
    }

    if (channelCount == 8 && filled == 6) {
        DownmixToStereo(block.m_samples);
    }

    m_writeIndex++;
    if (m_writeIndex == channelCount) {  // the original compares with the channel count, not the history
        m_historyFull = 1;
    }
    return kEffectOk;
}

/** Part of Process: stores a stereo mix of 5.1 sound as channels 6 and 7, always in the first history row. */
void CPeakMeterEffect::DownmixToStereo(const float* samples) {
    const float* left = samples;
    const float* right = samples + kEffectBlockSamples;
    const float* center = samples + 2 * kEffectBlockSamples;
    const float* leftRear = samples + 4 * kEffectBlockSamples;
    const float* rightRear = samples + 5 * kEffectBlockSamples;

    float peak[2] = {0.0f, 0.0f};
    float clipCount[2] = {0.0f, 0.0f};
    for (uint32_t i = 0; i < kEffectBlockSamples; i++) {
        const float middle = rage::RoundedProduct(center[i], 0.75f);
        const float mix[2] = {
            (leftRear[i] * 0.5f + left[i]) + middle,
            (rightRear[i] * 0.5f + right[i]) + middle,
        };
        for (uint32_t side = 0; side < 2; side++) {
            const float magnitude = fabsf(mix[side]);
            if (!(peak[side] > magnitude)) {
                peak[side] = magnitude;
            }
            if (magnitude > 2.0f) {
                clipCount[side] += 1.0f;
            }
        }
    }
    for (uint32_t side = 0; side < 2; side++) {
        m_clipCounts[6 + side] = clipCount[side];
        m_peaks[6 + side] = peak[side];
    }
}

/** CPeakMeterEffect::GetInfo @ 0x821AD9D8 | size: 0x1C — shared with the compressor */
int32_t CPeakMeterEffect::GetInfo(audEffectInfo* info) {
    info->m_reservedAtStart = 1;
    info->m_reservedInMiddle = 1;
    info->m_reservedAtEnd = 0;
    return kEffectOk;
}

/** CPeakMeterEffect::GetParameter @ 0x821AD9F8 | size: 0x248 — value points to an audPeakMeterReading */
int32_t CPeakMeterEffect::GetParameter(uint8_t index, uint32_t, audEffectParam* value) {
    int32_t status = kEffectOk;

    xaudLock(kAudLockSpinEnter);
    if (index != 0) {
        status = kEffectFail;
    } else {
        audPeakMeterReading* reading = static_cast<audPeakMeterReading*>(value->m_pointer);
        reading->m_writeIndex = m_writeIndex;

        const uint32_t historyLength = m_format.m_historyLength;
        const uint32_t channelCount = m_format.m_channelCount;
        for (uint32_t channel = 0; channel < channelCount; channel++) {
            float clipCount = 0.0f;
            float peak = 0.0f;
            float rms = 0.0f;
            for (uint32_t row = 0; row < historyLength; row++) {
                const uint32_t entry = row * channelCount + channel;
                clipCount += m_clipCounts[entry];
                if (!(peak > m_peaks[entry])) {
                    peak = m_peaks[entry];
                }
                if (!(rms > m_rmsLevels[entry])) {
                    rms = m_rmsLevels[entry];
                }
            }
            reading->m_clipRatio[channel] =
                clipCount / static_cast<float>(historyLength) * (1.0f / kEffectBlockSamples);
            reading->m_peak[channel] = peak;
            reading->m_rms[channel] = rms;
        }
        reading->m_historyFull = m_historyFull;
    }
    xaudLock(kAudLockSpinLeave);
    return status;
}

/** CPeakMeterEffect::SetParameter @ 0x821ADC40 | size: 0x6C — nothing can be set */
int32_t CPeakMeterEffect::SetParameter(uint8_t index, uint32_t, const audEffectParam*) {
    xaudLock(kAudLockSpinEnter);
    if (index != 0) {
        return kEffectFail;
    }
    xaudLock(kAudLockSpinLeave);
    return kEffectOk;
}

/** Library code shared @ 0x82468980 */
int32_t CPeakMeterEffect::GetContext(uint32_t* context) {
    *context = m_format.m_context;
    return kEffectOk;
}

/** CPeakMeterEffect_GetSize @ 0x821ADCB0 | size: 0x2C — the object is 0x34 bytes in the original */
int32_t CPeakMeterEffect_GetSize(const audEffectFormat* format, uint32_t* size) {
    *size = format->m_historyLength * format->m_channelCount * 3 * sizeof(float) + sizeof(CPeakMeterEffect);
    return kEffectOk;
}

/** CPeakMeterEffect_Create @ 0x821ADCE0 | size: 0xA8 — a failed allocation is not handled */
int32_t CPeakMeterEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator,
                                IXAudioEffect** effect) {
    void* memory = allocator->Alloc(sizeof(CPeakMeterEffect));
    CPeakMeterEffect* meter = memory != nullptr ? new (memory) CPeakMeterEffect() : nullptr;
    meter->Init(format, allocator);
    *effect = meter;
    return kEffectOk;
}

/** CPeakMeterEffect::AddRef @ 0x821ADD88 | size: 0x14 */
uint32_t CPeakMeterEffect::AddRef() {
    return ++m_refCount;
}

/** CPeakMeterEffect::Release @ 0x821ADDA0 | size: 0x28 — the memory belongs to the voice */
uint32_t CPeakMeterEffect::Release() {
    m_refCount--;
    if (m_refCount == 0) {
        m_clipCounts = nullptr;
        m_peaks = nullptr;
    }
    return m_refCount;
}

// =============================================================================
// CCompEffect
// =============================================================================

/** Shared code @ 0x821B26A8 */
uint32_t CCompEffect::AddRef() {
    return ++m_refCount;
}

/** Shared code @ 0x821AE618 */
uint32_t CCompEffect::Release() {
    return --m_refCount;
}

/** Shared code @ 0x821AD9D8 */
int32_t CCompEffect::GetInfo(audEffectInfo* info) {
    info->m_reservedAtStart = 1;
    info->m_reservedInMiddle = 1;
    info->m_reservedAtEnd = 0;
    return kEffectOk;
}

/** Shared code @ 0x821AE4E0 */
int32_t CCompEffect::GetContext(uint32_t* context) {
    *context = m_context;
    return kEffectOk;
}

/** CCompEffect::CCompEffect @ 0x821B0DE0 | size: 0x1F4 */
CCompEffect::CCompEffect(uint32_t context) {
    m_context = context;
    m_refCount = 1;
    m_linkFront = 0;
    m_threshold = 0.5f;
    m_thresholdDb = -6.0f;
    m_gainDb = 0.0f;
    m_gain = 1.0f;
    m_ratio = 2.0f;
    m_attack = 0.005f;
    m_release = 0.12f;
    m_average = 0.06f;
    for (uint32_t detector = 0; detector < 2; detector++) {
        m_level[detector] = 0.0f;
        m_targetGain[detector] = 0.0f;
        m_smoothedGain[detector] = 0.0f;
    }

    m_attackRate = 1.0f - static_cast<float>(exp(kMinusSampleSeconds / m_attack));
    m_releaseRate = 1.0f - static_cast<float>(exp(kMinusSampleSeconds / m_release));
    const float averagedSamples = m_average * kSampleRate;
    m_averageKeep = averagedSamples - 1.0f;
    m_reductionSlope = 1.0f - 1.0f / m_ratio;
    m_averageScale = 1.0f / averagedSamples;

    for (int32_t decibels = 0; decibels < static_cast<int32_t>(kGainRows); decibels++) {
        for (uint32_t quarter = 0; quarter < 4; quarter++) {
            const float reduction = static_cast<float>(decibels) + static_cast<float>(quarter) * 0.25f;
            m_gainTable[decibels][quarter] = Pow10(reduction * -0.05f);
        }
    }

    uint32_t speakerConfig;
    XAudioGetSpeakerConfig(&speakerConfig);
    if ((speakerConfig & 0x10000) != 0) {
        m_linkFront = 1;
    }
}

/** Part of Process: the gain for an input level above the threshold, interpolated in the table */
float CCompEffect::ReductionGain(float level) const {
    constexpr float kLog10Of2 = 0.301f;  // @ 0x8202D1A0
    constexpr float kMaxReduction = 96.0f;

    // The original uses the processor's estimate of the base-2 logarithm.
    float reduction = (log2f(level) * kLog10Of2 * 20.0f - m_thresholdDb) * m_reductionSlope;
    if (!(reduction >= 0.0f)) {
        reduction = 0.0f;
    }
    if (reduction >= kMaxReduction) {
        reduction = kMaxReduction;
    }

    const int32_t decibels = static_cast<int32_t>(reduction);
    float         fraction = reduction - static_cast<float>(decibels);
    int32_t       quarter = 0;
    if (fraction >= 0.75f) {
        quarter = 3;
        fraction -= 0.75f;
    } else if (fraction >= 0.5f) {
        quarter = 2;
        fraction -= 0.5f;
    } else if (fraction >= 0.25f) {
        quarter = 1;
        fraction -= 0.25f;
    }

    const float* entry = &m_gainTable[decibels][quarter];
    return (entry[1] - entry[0]) * (fraction * 4.0f) + entry[0];
}

/** CCompEffect::Process @ 0x821B0FD8 | size: 0x288 — channel 3, the subwoofer, is left alone */
int32_t CCompEffect::Process(void* frameBuffer) {
    constexpr int32_t kSubwoofer = 3;

    audEffectBlock block;
    xaudGetEffectBlock(frameBuffer, &block);

    for (int32_t channel = 0; channel < block.m_channelCount; channel++) {
        if (channel == kSubwoofer) {
            continue;
        }
        const bool     isFront = channel <= 2;
        const uint32_t detector = m_linkFront != 0 && !isFront ? 1 : 0;

        float* samples = block.m_samples + channel * kEffectBlockSamples;
        for (uint32_t i = 0; i < kEffectBlockSamples; i++) {
            float level = (m_averageKeep * m_level[detector] + fabsf(samples[i])) * m_averageScale;
            m_level[detector] = level;
            if (level == 0.0f) {
                level = 9.99999982e-15f;  // keeps the logarithm finite
            }

            const float gain = level > m_threshold ? ReductionGain(level) : 1.0f;
            const float rate = gain > m_targetGain[detector] ? m_attackRate : m_releaseRate;
            const float smoothed =
                (gain - m_smoothedGain[detector]) * rate + m_smoothedGain[detector];
            samples[i] = m_gain * smoothed * samples[i];
            m_targetGain[detector] = gain;
            m_smoothedGain[detector] = smoothed;
        }
    }
    return kEffectOk;
}

/** CCompEffect::GetParameter @ 0x821B1260 | size: 0x140 */
int32_t CCompEffect::GetParameter(uint8_t index, uint32_t, audEffectParam* value) {
    float   result = 0.0f;
    int32_t status = kEffectOk;

    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0:
        result = m_threshold;
        m_thresholdDb = ToDecibels(m_threshold);
        break;
    case 1:
        result = m_thresholdDb;
        m_threshold = Pow10(m_thresholdDb * 0.05);
        break;
    case 2:  result = m_ratio; break;
    case 3:  result = m_attack; break;
    case 4:  result = m_release; break;
    case 5:  result = m_gain; break;
    case 6:  result = m_gainDb; break;
    case 7:  result = m_average; break;
    default: status = kEffectFail; break;
    }
    WriteFloat(value, result);
    xaudLock(kAudLockSpinLeave);
    return status;
}

/** CCompEffect::SetParameter @ 0x821B13A0 | size: 0x2F4 — the threshold in decibels (1) is read-only */
int32_t CCompEffect::SetParameter(uint8_t index, uint32_t, const audEffectParam* value) {
    constexpr float kMinus96Decibels = 1.58489311e-05f;

    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0:
        if (IsOutside(value->m_float, kMinus96Decibels, 1.0f)) {
            return kEffectFail;
        }
        m_threshold = value->m_float;
        m_thresholdDb = ToDecibels(m_threshold);
        break;
    case 2: {
        const float ratio = value->m_float;
        if (IsOutside(ratio, 0.001f, 1000.0f)) {
            return kEffectFail;
        }
        m_ratio = ratio;
        m_reductionSlope = 1.0f - 1.0f / ratio;
        break;
    }
    case 3: {
        const float seconds = value->m_float;
        if (IsOutside(seconds, 0.001f, 1.0f)) {
            return kEffectFail;
        }
        m_attack = seconds;
        m_attackRate = 1.0f - static_cast<float>(exp(kMinusSampleSeconds / seconds));
        break;
    }
    case 4: {
        const float seconds = value->m_float;
        if (IsOutside(seconds, 0.001f, 2.0f)) {
            return kEffectFail;
        }
        m_release = seconds;
        m_releaseRate = 1.0f - static_cast<float>(exp(kMinusSampleSeconds / seconds));
        break;
    }
    case 5:
        if (IsOutside(value->m_float, kMinus96Decibels, 100.0f)) {
            return kEffectFail;
        }
        m_gain = value->m_float;
        m_gainDb = ToDecibels(m_gain);
        break;
    case 6:
        if (IsOutside(value->m_float, -96.0f, 40.0f)) {
            return kEffectFail;
        }
        m_gainDb = value->m_float;
        m_gain = Pow10(m_gainDb * 0.05);
        break;
    case 7: {
        const float seconds = value->m_float;
        if (IsOutside(seconds, 9.99999975e-06f, 1.0f)) {
            return kEffectFail;
        }
        m_average = seconds;
        const float averagedSamples = rage::RoundedProduct(seconds, kSampleRate);
        m_averageKeep = averagedSamples - 1.0f;
        m_averageScale = 1.0f / averagedSamples;
        break;
    }
    default:
        return kEffectFail;
    }
    xaudLock(kAudLockSpinLeave);
    return kEffectOk;
}

/**
 * Size of the block for a CCompEffect. The console's program asks for 0x66C bytes, 16 less than its constructor fills:
 * the last row of the gain table lies outside. On the other platforms the whole object is counted.
 */
#if TT_PLATFORM_XBOX360
static constexpr uint32_t kCompEffectBytes = sizeof(CCompEffect) - sizeof(CCompEffect::m_gainTable[0]);
#else
static constexpr uint32_t kCompEffectBytes = sizeof(CCompEffect);
#endif

/** CCompEffect_GetSize @ 0x821B1698 | size: 0x10 */
int32_t CCompEffect_GetSize(const audEffectFormat*, uint32_t* size) {
    *size = kCompEffectBytes;
    return kEffectOk;
}

/** CCompEffect_Create @ 0x821B16A8 | size: 0x70 */
int32_t CCompEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect) {
    void* memory = allocator->Alloc(kCompEffectBytes);
    *effect = memory != nullptr ? new (memory) CCompEffect(format->m_context) : nullptr;
    return kEffectOk;
}

// =============================================================================
// CDelayEffect
// =============================================================================

namespace {

constexpr uint32_t kDelayLineBytes = 0x54600;  // six channels of 300 ms

/** Length of a channel's ring in the delay line @ 0x825CB088, a variable never written in the original */
constexpr int32_t kDelayRingSamples = 14400;

} // namespace

/** Shared code @ 0x821B26A8 */
uint32_t CDelayEffect::AddRef() {
    return ++m_refCount;
}

/** Shared code @ 0x821AE4E0 */
int32_t CDelayEffect::GetContext(uint32_t* context) {
    *context = m_context;
    return kEffectOk;
}

/** Part of the constructor and of SetParameter: first-order high cut and low cut filters */
void CDelayEffect::UpdateCoefficients() {
    constexpr float kTwoPi = 6.28318548f;
    constexpr float kTwiceSampleRate = 96000.0f;

    const float highCut = rage::RoundedProduct(m_highCutFrequency, kTwoPi);
    const float highCutScale = 1.0f / (highCut + kTwiceSampleRate);
    m_highCutB0 = highCutScale * highCut;
    m_highCutB1 = highCutScale * highCut;
    m_highCutA1 = (kTwiceSampleRate - highCut) * highCutScale;

    const float lowCut = rage::RoundedProduct(m_lowCutFrequency, kTwoPi);
    const float lowCutScale = 1.0f / (lowCut + kTwiceSampleRate);
    m_lowCutB0 = lowCutScale * kTwiceSampleRate;
    m_lowCutB1 = -(lowCutScale * kTwiceSampleRate);
    m_lowCutA1 = (kTwiceSampleRate - lowCut) * lowCutScale;
}

/** CDelayEffect::CDelayEffect @ 0x821B1718 | size: 0xF0 */
CDelayEffect::CDelayEffect(uint32_t context) {
    m_context = context;
    m_refCount = 1;
    m_position = 0;
    m_delayTime = 100.0f;
    m_delaySamples = 4800;
    m_gain = 0.5f;
    m_feedback = 0.75f;
    m_highCutFrequency = 2000.0f;
    m_lowCutFrequency = 200.0f;
    for (uint32_t channel = 0; channel < kEffectMaxChannels; channel++) {
        m_highCutInput[channel] = 0.0f;
        m_highCutOutput[channel] = 0.0f;
        m_lowCutInput[channel] = 0.0f;
        m_lowCutOutput[channel] = 0.0f;
    }
    UpdateCoefficients();
}

/** CDelayEffect::Init @ 0x821B1808 | size: 0x5C */
int32_t CDelayEffect::Init(const audEffectFormat*, audEffectAllocator* allocator) {
    m_delayLine = static_cast<float*>(allocator->Alloc(kDelayLineBytes));
    memset(m_delayLine, 0, kDelayLineBytes);
    return kEffectOk;
}

/** Part of Process: what is fed back into the delay line */
float CDelayEffect::FilterEcho(uint32_t channel, float input) {
    const float warm = m_highCutB1 * m_highCutInput[channel] +
                       (m_highCutB0 * input + m_highCutA1 * m_highCutOutput[channel]);
    m_highCutInput[channel] = input;
    m_highCutOutput[channel] = warm;

    const float echo = m_lowCutA1 * m_lowCutOutput[channel] +
                       (m_lowCutB1 * m_lowCutInput[channel] + m_lowCutB0 * warm);
    m_lowCutInput[channel] = warm;
    m_lowCutOutput[channel] = echo;
    return echo;
}

/**
 * CDelayEffect::Process @ 0x821B1868 | size: 0x1C4
 *
 * The second write to the delay line wraps the channel's offset as well, so every channel
 * writes to the first ring, over the attenuated value of channel 0. That is what the
 * original does.
 */
int32_t CDelayEffect::Process(void* frameBuffer) {
    constexpr uint32_t kRing = kDelayRingSamples;

    audEffectBlock block;
    xaudGetEffectBlock(frameBuffer, &block);

    float echo = 0.0f;
    for (int32_t channel = 0; channel < block.m_channelCount; channel++) {
        const uint32_t ringStart = channel * kRing;
        float*         samples = block.m_samples + channel * kEffectBlockSamples;
        for (uint32_t i = 0; i < kEffectBlockSamples; i++) {
            const uint32_t writeIndex = kRing + m_position + i;
            const float    input = samples[i];
            if (m_delaySamples != 0) {
                const float delayed = m_delayLine[ringStart + (writeIndex - m_delaySamples) % kRing];
                const float output = delayed * m_gain + input;
                samples[i] = output;
                echo = FilterEcho(channel, output);
                m_delayLine[ringStart + writeIndex % kRing] = m_feedback * echo;
            } else {
                samples[i] = (m_gain + 1.0f) * input;
            }
            m_delayLine[(ringStart + i + m_position) % kRing] = echo;
        }
    }
    m_position = static_cast<int32_t>(m_position + kEffectBlockSamples) % kDelayRingSamples;
    return kEffectOk;
}

/** CDelayEffect::GetInfo @ 0x821B1A30 | size: 0x20 */
int32_t CDelayEffect::GetInfo(audEffectInfo* info) {
    info->m_reservedAtStart = 1;
    info->m_reservedInMiddle = 0x400;
    info->m_reservedAtEnd = 0;
    return kEffectOk;
}

/** CDelayEffect::GetParameter @ 0x821B1A50 | size: 0xD8 */
int32_t CDelayEffect::GetParameter(uint8_t index, uint32_t, audEffectParam* value) {
    float   result = 0.0f;
    int32_t status = kEffectOk;

    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0:  result = m_delayTime; break;
    case 1:  result = m_gain; break;
    case 2:  result = m_feedback; break;
    case 3:  result = m_highCutFrequency; break;
    case 4:  result = m_lowCutFrequency; break;
    default: status = kEffectFail; break;
    }
    WriteFloat(value, result);
    xaudLock(kAudLockSpinLeave);
    return status;
}

/** CDelayEffect::SetParameter @ 0x821B1B28 | size: 0x278 */
int32_t CDelayEffect::SetParameter(uint8_t index, uint32_t, const audEffectParam* value) {
    constexpr float kSamplesPerMillisecond = 48.0f;

    xaudLock(kAudLockSpinEnter);
    switch (index) {
    case 0: {
        const float milliseconds = value->m_float;
        if (IsOutside(milliseconds, 0.0f, 300.0f)) {
            return kEffectFail;
        }
        m_delayTime = milliseconds;
        m_delaySamples = static_cast<int32_t>(milliseconds * kSamplesPerMillisecond);
        break;
    }
    case 1:
        if (IsOutside(value->m_float, 0.0f, 1.0f)) {
            return kEffectFail;
        }
        m_gain = value->m_float;
        break;
    case 2:
        if (IsOutside(value->m_float, 0.0f, 1.0f)) {
            return kEffectFail;
        }
        m_feedback = value->m_float;
        break;
    case 3:
        if (IsOutside(value->m_float, 20.0f, 16000.0f)) {
            return kEffectFail;
        }
        m_highCutFrequency = value->m_float;
        UpdateCoefficients();
        break;
    case 4:
        if (IsOutside(value->m_float, 20.0f, 10000.0f)) {
            return kEffectFail;
        }
        m_lowCutFrequency = value->m_float;
        UpdateCoefficients();
        break;
    default:
        return kEffectFail;
    }
    xaudLock(kAudLockSpinLeave);
    return kEffectOk;
}

/** CDelayEffect_GetSize @ 0x821B1DA0 | size: 0x14 — 0x546A4 in the original */
int32_t CDelayEffect_GetSize(const audEffectFormat*, uint32_t* size) {
    *size = sizeof(CDelayEffect) + kDelayLineBytes;
    return kEffectOk;
}

/** CDelayEffect_Create @ 0x821B1DB8 | size: 0x78 — a failed allocation is not handled */
int32_t CDelayEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect) {
    void* memory = allocator->Alloc(sizeof(CDelayEffect));
    CDelayEffect* delay = memory != nullptr ? new (memory) CDelayEffect(format->m_context) : nullptr;
    delay->Init(format, allocator);
    *effect = delay;
    return kEffectOk;
}

/** CDelayEffect::Release @ 0x821B1E30 | size: 0x24 — the memory belongs to the voice */
uint32_t CDelayEffect::Release() {
    m_refCount--;
    if (m_refCount == 0) {
        m_delayLine = nullptr;
    }
    return m_refCount;
}
