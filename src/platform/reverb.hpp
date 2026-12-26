/**
 * reverb.hpp — the reverb that the driver of the sound sends the arenas through
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game: replaces the reverb of XAudio (0x824631C0, its settings 0x8246DD10). The network, the
 * lengths of its lines and its factors are those of the original.
 */
#pragma once

#include <cstdint>

#include "rage/audio/xact2_types.hpp"

namespace rage {

/** A ring of samples. */
template <uint32_t kSize>
class DelayLine {
public:
    static_assert((kSize & (kSize - 1)) == 0);
    float Get(uint32_t delay) const { return m_samples[(m_next - delay) & (kSize - 1)]; }
    void  Put(float sample) { m_samples[m_next++ & (kSize - 1)] = sample; }

private:
    uint32_t m_next = 0;
    float    m_samples[kSize] = {};
};

// Each part of the network gives out what it calculated for the sample before.

template <uint32_t kSize>
class AllPass {
public:
    float GetOutput() const { return m_output; }
    float Process(float input) {
        const float output = m_output;
        const float delayed = m_line.Get(m_delay);
        const float sum = input + m_gain * delayed;
        m_line.Put(sum);
        m_output = delayed - m_gain * sum;
        return output;
    }

    uint32_t m_delay = 1;
    float    m_gain = 0.0f;

private:
    float            m_output = 0.0f;
    DelayLine<kSize> m_line;
};

/** Several points of one line, each with its own output. */
template <uint32_t kSize, uint32_t kTaps>
class TappedDelay {
public:
    float GetOutput(uint32_t tap) const { return m_taps[tap].m_output; }
    void  Process(float input) {
        for (Tap& tap : m_taps) {
            tap.m_output = m_line.Get(tap.m_delay) * tap.m_gain;
        }
        m_line.Put(input);
    }
    void SetTap(uint32_t tap, uint32_t delay, float gain) {
        m_taps[tap].m_delay = delay;
        m_taps[tap].m_gain = gain;
    }

private:
    struct Tap {
        uint32_t m_delay = 1;
        float    m_gain = 0.0f;
        float    m_output = 0.0f;
    };
    Tap              m_taps[kTaps];
    DelayLine<kSize> m_line;
};

/** A filter of the first order on every second sample. */
class TwoSampleFilter {
public:
    float GetOutput() const { return m_output; }
    void  Process(float input) {
        const float sum = input + m_feedback * m_state[1];
        m_output = m_direct * sum + m_delayed * m_state[1];
        m_state[1] = m_state[0];
        m_state[0] = sum;
    }

    float m_direct = 1.0f;
    float m_delayed = 0.0f;
    float m_feedback = 0.0f;

private:
    float m_output = 0.0f;
    float m_state[2] = {};
};

class Reverb {
public:
    static constexpr uint32_t kChannels = 2;

    Reverb();
    void SetSettings(const xaudReverbSettings& settings);
    void Process(float* left, float* right, uint32_t count);

private:
    /** Moves to a new delay by fading over from the old one. */
    class InputDelay {
    public:
        void  SetDelay(uint32_t delay);
        float Process(float input);

    private:
        static constexpr uint32_t kFirstDelay = 40;
        uint32_t          m_delay = kFirstDelay;
        uint32_t          m_oldDelay = kFirstDelay;
        uint32_t          m_nextDelay = kFirstDelay;
        uint32_t          m_fadeLeft = 0;    // samples
        float             m_output = 0.0f;
        DelayLine<0x4000> m_line;
    };

    /** Two low passes, one after the other. */
    class RoomFilter {
    public:
        void  Set(float decibels, float highDecibels, float frequency);
        float Process(float input);

    private:
        float m_gain = 1.0f;
        float m_pole = 0.0f;
        float m_state[2] = {};
    };

    /** What the first echoes of one channel give to the other parts. */
    struct EarlyOutput {
        float m_direct;
        float m_first;
        float m_second;
        float m_toDelay;        // these three to the loop
        float m_toDiffusion;
        float m_toLattice;
    };

    /** The first echoes of one channel. */
    struct EarlyChannel {
        EarlyOutput Process(float input);

        InputDelay           m_delay;
        RoomFilter           m_filter;
        TappedDelay<512, 3>  m_firstEchoes;
        AllPass<128>         m_firstDiffusion;
        TappedDelay<2048, 3> m_secondEchoes;
        AllPass<256>         m_secondDiffusion;
        AllPass<512>         m_thirdDiffusion;
        TappedDelay<1024, 2> m_toLoop;
    };

    /** The four arms form a loop, in which the sound dies away. These two also change its tone. */
    struct ToneArm {
        void Process(float input, float toDelay);

        AllPass<512>         m_firstDiffusion;
        AllPass<512>         m_secondDiffusion;
        TwoSampleFilter      m_lowZero;
        TwoSampleFilter      m_shelf;
        TwoSampleFilter      m_highPole;
        TappedDelay<4096, 2> m_delay;    // back into the loop, to the output
        TwoSampleFilter      m_decay;
    };

    struct LongArm {
        void Process(float input, float toLattice, float toDiffusion, float toDelay);

        AllPass<2048>        m_firstDiffusion;
        AllPass<2048>        m_lattice;
        AllPass<2048>        m_secondDiffusion;
        AllPass<1024>        m_thirdDiffusion;
        TappedDelay<4096, 2> m_delay;    // back into the loop, to the output
        TwoSampleFilter      m_decay;
    };

    float        m_earlyGain = 0.0f;
    EarlyChannel m_early[kChannels];
    ToneArm      m_toneArms[kChannels];
    LongArm      m_longArms[kChannels];
    AllPass<512> m_exitDiffusion[kChannels][2];
};

}  // namespace rage
