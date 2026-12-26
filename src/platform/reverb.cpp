/**
 * reverb.cpp — the reverb that the driver of the sound sends the arenas through
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game, see reverb.hpp. What the game never sets has the value here that XAudio takes for it:
 * a room of full size, the listener in the middle, no dry sound. The two channels for the speakers behind are left out,
 * because the game sends only the first two on.
 */
#include "platform/reverb.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <new>

#include "game/audio/pong_audio_effects.hpp"
#include "xdk/xaudio/xaudio_api.hpp"

namespace rage {
namespace {

constexpr float    kSampleRate = 48000.0f;
constexpr float    kSamplesPerMillisecond = 48.0f;
constexpr uint32_t kFadeSamples = 5000;
constexpr float    kGoldenRatio = 0.618f;
constexpr float    kToneGain = 8.0f;    // what the filters of a tone arm take away

float ToGain(float decibels) { return std::pow(10.0f, decibels * 0.05f); }

/** The prime number at or next to a length, so that no two lines repeat together. */
uint32_t ToPrime(float length) {
    static const auto s_primes = [] {
        std::array<uint16_t, 1230> primes = {1};
        uint32_t count = 1;
        for (uint16_t number = 2; count < primes.size(); ++number) {
            const bool isPrime = std::none_of(primes.begin() + 1, primes.begin() + count,
                                              [number](uint16_t prime) { return number % prime == 0; });
            if (isPrime) {
                primes[count++] = number;
            }
        }
        return primes;
    }();
    const auto wanted = static_cast<uint32_t>(length);
    if (wanted <= 1) {
        return 1;
    }
    int32_t low = 0;
    int32_t high = static_cast<int32_t>(s_primes.size()) - 1;
    int32_t middle = 1;
    for (int32_t last = -1; middle != last;) {
        last = middle;
        middle = (low + high) / 2;
        if (s_primes[middle] == wanted) {
            break;
        }
        if (s_primes[middle] > wanted) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return s_primes[middle];
}

}  // namespace

// ── Parts ────────────────────────────────────────────────────────────────────────────────────────────────────────────

void Reverb::InputDelay::SetDelay(uint32_t delay) {
    m_nextDelay = delay;
    if (m_oldDelay == m_delay) {
        m_delay = delay;
        m_fadeLeft = kFadeSamples;
    }
}

float Reverb::InputDelay::Process(float input) {
    const float output = m_output;
    const float fade = static_cast<float>(m_fadeLeft) / kFadeSamples;
    m_output = m_line.Get(m_delay) * (1.0f - fade) + m_line.Get(m_oldDelay) * fade;
    m_line.Put(input);
    if (m_fadeLeft != 0 && --m_fadeLeft == 0) {
        m_oldDelay = m_delay;
        if (m_nextDelay != m_delay) {
            m_delay = m_nextDelay;
            m_fadeLeft = kFadeSamples;
        }
    }
    return output;
}

/** Both low passes together have the gain at 0 Hz, and at the frequency the high one in addition. */
void Reverb::RoomFilter::Set(float decibels, float highDecibels, float frequency) {
    constexpr float kNoFilter = 0.995f;
    m_gain = std::sqrt(ToGain(decibels));
    m_pole = 0.0f;
    const float ratio = ToGain(highDecibels);
    if (ratio < kNoFilter) {
        const float cosine = std::cos(2.0f * static_cast<float>(M_PI) * frequency / kSampleRate);
        const float root = std::sqrt(2.0f * ratio * (1.0f - cosine) - ratio * ratio * (1.0f - cosine * cosine));
        m_pole = (1.0f - ratio * cosine - root) / (1.0f - ratio);
    }
}

float Reverb::RoomFilter::Process(float input) {
    const float output = m_state[1];
    const float gain = m_gain * (1.0f - m_pole);
    m_state[1] = m_pole * m_state[1] + gain * m_state[0];
    m_state[0] = m_pole * m_state[0] + gain * input;
    return output;
}

Reverb::EarlyOutput Reverb::EarlyChannel::Process(float input) {
    EarlyOutput output;
    const float sound = m_filter.Process(m_delay.Process(input));
    const float first = m_firstEchoes.GetOutput(0) + m_firstEchoes.GetOutput(1);
    output.m_direct = m_firstEchoes.GetOutput(2);
    m_firstEchoes.Process(sound);
    output.m_first = m_firstDiffusion.Process(first);
    const float second = m_secondEchoes.GetOutput(0) + m_secondEchoes.GetOutput(1);
    output.m_toDelay = m_secondEchoes.GetOutput(2);
    m_secondEchoes.Process(output.m_first);
    output.m_second = m_secondDiffusion.Process(second);
    const float third = m_thirdDiffusion.Process(output.m_second);
    output.m_toDiffusion = m_toLoop.GetOutput(0);
    output.m_toLattice = m_toLoop.GetOutput(1);
    m_toLoop.Process(third);
    return output;
}

// From the end to the start: each part takes what the one before it calculated for the last sample.

void Reverb::ToneArm::Process(float input, float toDelay) {
    m_decay.Process(m_delay.GetOutput(0));
    m_delay.Process(kToneGain * m_highPole.GetOutput());
    m_highPole.Process(m_shelf.GetOutput());
    m_shelf.Process(m_lowZero.GetOutput());
    m_lowZero.Process(toDelay + m_secondDiffusion.GetOutput());
    m_secondDiffusion.Process(m_firstDiffusion.GetOutput());
    m_firstDiffusion.Process(input);
}

void Reverb::LongArm::Process(float input, float toLattice, float toDiffusion, float toDelay) {
    m_decay.Process(m_delay.GetOutput(0));
    m_delay.Process(toDelay + m_thirdDiffusion.GetOutput());
    m_thirdDiffusion.Process(toDiffusion + m_secondDiffusion.GetOutput());
    m_secondDiffusion.Process(-m_lattice.GetOutput());
    m_lattice.Process(toLattice + m_firstDiffusion.GetOutput());
    m_firstDiffusion.Process(input);
}

// ── The network ──────────────────────────────────────────────────────────────────────────────────────────────────────

Reverb::Reverb() {
    constexpr uint32_t kFirstDiffusion[kChannels] = {83, 97};
    constexpr uint32_t kSecondDiffusion[kChannels] = {211, 223};
    constexpr uint32_t kThirdDiffusion[kChannels] = {311, 293};
    constexpr uint32_t kExitDiffusion[kChannels][2] = {{131, 113}, {107, 127}};
    for (uint32_t channel = 0; channel < kChannels; ++channel) {
        m_early[channel].m_firstDiffusion.m_delay = kFirstDiffusion[channel];
        m_early[channel].m_secondDiffusion.m_delay = kSecondDiffusion[channel];
        m_early[channel].m_thirdDiffusion.m_delay = kThirdDiffusion[channel];
        for (uint32_t i = 0; i < 2; ++i) {
            m_exitDiffusion[channel][i].m_delay = kExitDiffusion[channel][i];
        }
        LongArm& arm = m_longArms[channel];
        arm.m_firstDiffusion.m_gain = kGoldenRatio;
        arm.m_lattice.m_gain = kGoldenRatio;
        arm.m_secondDiffusion.m_gain = kGoldenRatio;
    }
}

void Reverb::SetSettings(const xaudReverbSettings& settings) {
    const auto toMilliseconds = [](float seconds, float limit) {
        return std::floor(std::clamp(seconds * 1000.0f, 0.0f, limit - 1.0f));
    };
    const float reflectionsDelay = std::max(toMilliseconds(settings.m_reflectionsDelay, 300.0f), 1.0f);
    const float reverbDelay = toMilliseconds(settings.m_reverbDelay, 85.0f);

    // A room of low density has short lines, down to a single sample: first in the tone arms, last in the long ones.
    const auto getShare = [&settings](float start) { return std::clamp((settings.m_density - start) * 0.04f, 0.0f, 1.0f); };
    const float shares[4] = {getShare(75.0f), getShare(50.0f), getShare(0.0f), 1.0f};
    const float longShare = getShare(25.0f);
    uint32_t total = 0;
    const auto takePrime = [&total](float length, uint32_t less = 0) {
        const uint32_t delay = ToPrime(length) - less;
        total += delay;
        return delay;
    };
    ToneArm& toneLeft = m_toneArms[0];
    ToneArm& toneRight = m_toneArms[1];
    LongArm& longLeft = m_longArms[0];
    LongArm& longRight = m_longArms[1];
    toneLeft.m_firstDiffusion.m_delay = takePrime(409.0f * shares[0]);
    toneLeft.m_secondDiffusion.m_delay = takePrime(257.0f);
    toneRight.m_firstDiffusion.m_delay = takePrime(383.0f * shares[0]);
    toneRight.m_secondDiffusion.m_delay = takePrime(233.0f);
    longLeft.m_firstDiffusion.m_delay = takePrime(1511.0f * longShare);
    longLeft.m_lattice.m_delay = takePrime(1061.0f * shares[1], 1);
    longLeft.m_secondDiffusion.m_delay = takePrime(853.0f);
    longLeft.m_thirdDiffusion.m_delay = takePrime(541.0f * shares[0]);
    longRight.m_firstDiffusion.m_delay = takePrime(1657.0f * longShare);
    longRight.m_lattice.m_delay = takePrime(1103.0f * shares[1]);
    longRight.m_secondDiffusion.m_delay = takePrime(887.0f * shares[0]);
    longRight.m_thirdDiffusion.m_delay = takePrime(491.0f * shares[0]);
    const uint32_t loopDelays[4] = {takePrime(3432.0f * shares[0]), takePrime(3820.0f * shares[1]),
                                    takePrime(1510.0f * shares[2]), takePrime(1438.0f * shares[3])};

    // How the tone changes while the sound dies away: high tones faster, or low ones.
    constexpr uint32_t kLevels = 9;
    constexpr float    kLowZero[kLevels] = {-0.969909668f, -0.964935303f, -0.959960938f, -0.957427979f, -0.954956055f,
                                            -0.952941895f, -0.951934814f, -0.950927734f, -0.949951172f};
    constexpr float    kLowPole = 0.949951172f;
    constexpr float    kHighDirect = 0.396087646f;
    constexpr float    kHighDelayed[kLevels] = {0.0641479492f,  0.0124206496f,  0.167755127f,   0.04150391f,  -0.0682983398f,
                                                -0.134155273f, -0.189483643f, -0.217712402f, -0.23260498f};
    constexpr float    kHighGain[kLevels] = {0.107574463f, 0.121185303f, 0.0877990723f, 0.113128662f, 0.151062012f,
                                             0.189025879f, 0.239654541f, 0.277618408f,  0.302886963f};
    constexpr float    kHighPole = 0.603881836f;
    const float   hfRatio = settings.m_decayHfRatio;
    const int32_t cut = static_cast<int32_t>(4.0f * std::fabs(std::log10(std::max(hfRatio, 0.001f))));
    const int32_t level = static_cast<int32_t>(kLevels) - 1 - std::min<int32_t>(cut, kLevels - 1);
    const int32_t lowLevel = hfRatio >= 1.0f ? level : kLevels - 1;
    const int32_t highLevel = hfRatio >= 1.0f ? kLevels - 1 : level;

    // The four arms together take the sound down by 60 dB in the time of the decay.
    const float decayTime = settings.m_decayTime * std::max(hfRatio, 1.0f);
    const float loopTime = static_cast<float>(total / 2) / kSampleRate;
    const float decayGain = std::sqrt(0.5f * std::pow(10.0f, -3.0f * loopTime / decayTime));
    const float loopInput = 0.9f - 0.63f * decayGain;

    constexpr float kLateLevel = 0.84375f;
    constexpr float kLateInput = 0.65f;
    constexpr float kLongLevel = -0.85f;
    constexpr float kLongInput = -0.125f;
    constexpr uint32_t kLongestTap = 4095;
    const float    reverbGain = ToGain(static_cast<float>(settings.m_reverb) * 0.01f);
    const uint32_t reverbTap = std::min(ToPrime(reverbDelay * kSamplesPerMillisecond), kLongestTap);
    const auto     setLoop = [&](auto& arm, uint32_t delay, float gain) {
        arm.m_delay.SetTap(0, delay, 1.0f);
        arm.m_delay.SetTap(1, reverbTap, reverbGain * gain);
    };

    constexpr uint32_t kSecondEchoes[kChannels] = {2039, 1297};
    const uint32_t     loopEntry = reverbDelay == 0.0f ? 1020 : 9;
    const auto toDiffusion = [](float percent) { return static_cast<uint32_t>(std::clamp(percent * 0.15f, 0.0f, 15.0f)); };
    constexpr float kDiffusion[16] = {0.0f,       0.015625f,  0.03125f,   0.046875f, 0.0703125f, 0.09375f, 0.125f, 0.15625f,
                                      0.1953125f, 0.234375f,  0.2734375f, 0.3125f,   0.375f,     0.4375f,  0.5f,   0.625f};
    const float     diffusion = kDiffusion[toDiffusion(settings.m_diffusion)];
    const auto toDecibels = [](int32_t hundredths) { return static_cast<float>(hundredths) * 0.01f; };

    m_earlyGain = ToGain(toDecibels(settings.m_reflections));
    for (uint32_t channel = 0; channel < kChannels; ++channel) {
        EarlyChannel& early = m_early[channel];
        early.m_delay.SetDelay(static_cast<uint32_t>(reflectionsDelay * kSamplesPerMillisecond));
        early.m_filter.Set(toDecibels(settings.m_room), toDecibels(settings.m_roomHf), settings.m_hfReference);
        early.m_firstEchoes.SetTap(0, 509, 0.2f);
        early.m_firstEchoes.SetTap(1, 508, 0.4f);
        early.m_firstEchoes.SetTap(2, 1, -0.24f);
        early.m_firstDiffusion.m_gain = diffusion;
        early.m_secondEchoes.SetTap(0, kSecondEchoes[channel], 0.2f);
        early.m_secondEchoes.SetTap(1, kSecondEchoes[channel] - 1, 0.6f);
        early.m_secondEchoes.SetTap(2, 600, kLateLevel * kLongInput);
        early.m_secondDiffusion.m_gain = diffusion;
        early.m_thirdDiffusion.m_gain = diffusion;
        early.m_toLoop.SetTap(0, ToPrime(static_cast<float>(loopEntry)), kLateInput * loopInput);
        early.m_toLoop.SetTap(1, 1, kLongLevel * loopInput);

        ToneArm& tone = m_toneArms[channel];
        tone.m_firstDiffusion.m_gain = diffusion;
        tone.m_secondDiffusion.m_gain = diffusion;
        tone.m_lowZero.m_delayed = kLowZero[lowLevel];
        tone.m_shelf.m_direct = kHighDirect;
        tone.m_shelf.m_delayed = kHighDelayed[highLevel];
        tone.m_shelf.m_feedback = kLowPole;
        tone.m_highPole.m_direct = kHighGain[highLevel];
        tone.m_highPole.m_feedback = kHighPole;
        tone.m_decay.m_direct = 0.0f;
        tone.m_decay.m_delayed = decayGain;
        setLoop(tone, loopDelays[channel], kLateLevel);

        LongArm& longArm = m_longArms[channel];
        longArm.m_thirdDiffusion.m_gain = diffusion;
        const float gain = (channel == 0 ? 0.5f : -0.5f) * decayGain;
        longArm.m_decay.m_direct = gain;
        longArm.m_decay.m_delayed = gain;
        setLoop(longArm, loopDelays[2 + channel], kLongLevel * loopInput * kLongInput);

        for (AllPass<512>& exit : m_exitDiffusion[channel]) {
            exit.m_gain = 0.6f * diffusion;
        }
    }
}

void Reverb::Process(float* left, float* right, uint32_t count) {
    constexpr float kOtherChannel = -0.3f;
    constexpr float kSameChannel = -0.12f;
    ToneArm& toneLeft = m_toneArms[0];
    ToneArm& toneRight = m_toneArms[1];
    LongArm& longLeft = m_longArms[0];
    LongArm& longRight = m_longArms[1];
    for (uint32_t i = 0; i < count; ++i) {
        const EarlyOutput fromLeft = m_early[0].Process(left[i]);
        const EarlyOutput fromRight = m_early[1].Process(right[i]);

        const float earlyLeft = fromLeft.m_direct + kSameChannel * fromLeft.m_second + kOtherChannel * fromRight.m_first;
        const float earlyRight = fromRight.m_direct + kSameChannel * fromRight.m_second + kOtherChannel * fromLeft.m_first;
        const float outLeft = m_earlyGain * earlyLeft + toneLeft.m_delay.GetOutput(1) + longRight.m_delay.GetOutput(1);
        const float outRight = m_earlyGain * earlyRight + toneRight.m_delay.GetOutput(1) + longLeft.m_delay.GetOutput(1);

        const float fromToneLeft = toneLeft.m_decay.GetOutput();
        const float fromToneRight = toneRight.m_decay.GetOutput();
        const float fromLongLeft = longLeft.m_decay.GetOutput();
        const float fromLongRight = longRight.m_decay.GetOutput();
        toneLeft.Process(fromLeft.m_toDiffusion + fromLongRight + fromLongLeft, fromLeft.m_toDelay);
        toneRight.Process(fromRight.m_toDiffusion + fromLongRight - fromLongLeft, fromRight.m_toDelay);
        longLeft.Process(fromRight.m_toLattice + fromToneRight + fromToneLeft, fromLeft.m_toLattice,
                         fromLeft.m_toLattice, fromLeft.m_toDelay);
        longRight.Process(fromLeft.m_toLattice + fromToneRight - fromToneLeft, fromRight.m_toLattice,
                          fromRight.m_toLattice, fromRight.m_toDelay);

        left[i] = m_exitDiffusion[0][1].Process(m_exitDiffusion[0][0].Process(2.0f * outLeft));
        right[i] = m_exitDiffusion[1][1].Process(m_exitDiffusion[1][0].Process(2.0f * outRight));
    }
}

// ── As an effect of XAudio ───────────────────────────────────────────────────────────────────────────────────────────

namespace {

struct ReverbEffect final : IXAudioEffect {
    static constexpr uint8_t kSettings = 1;

    uint32_t AddRef() override { return ++m_refCount; }
    uint32_t Release() override { return --m_refCount; }    // the memory belongs to the allocator
    int32_t  GetInfo(audEffectInfo* info) override {
        *info = {};
        return kEffectOk;
    }
    int32_t GetParameter(uint8_t, uint32_t, audEffectParam*) override { return kEffectFail; }
    int32_t SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) override {
        if (index != kSettings || type != kXaudParamData) {
            return kEffectFail;
        }
        m_reverb.SetSettings(*static_cast<const xaudReverbSettings*>(value->m_pointer));
        return kEffectOk;
    }
    int32_t GetContext(uint32_t* context) override {
        *context = 0;
        return kEffectOk;
    }
    int32_t Process(void* frameBuffer) override {
        audEffectBlock block;
        xaudGetEffectBlock(frameBuffer, &block);
        m_reverb.Process(block.m_samples, block.m_samples + kEffectBlockSamples, kEffectBlockSamples);
        return kEffectOk;
    }

    uint32_t m_refCount = 1;
    Reverb   m_reverb;
};

}  // namespace
}  // namespace rage

int32_t xaudReverb_GetSize(const audEffectFormat* format, uint32_t* size) {
    if (format->m_channelCount != rage::Reverb::kChannels) {
        return kEffectFail;
    }
    *size = sizeof(rage::ReverbEffect);
    return kEffectOk;
}

int32_t xaudReverb_Create(const audEffectFormat*, audEffectAllocator* allocator, IXAudioEffect** effect) {
    void* const pMemory = allocator->Alloc(sizeof(rage::ReverbEffect));
    if (pMemory == nullptr) {
        return kEffectFail;
    }
    *effect = new (pMemory) rage::ReverbEffect;
    return kEffectOk;
}
