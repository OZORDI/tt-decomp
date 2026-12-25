/**
 * pong_net_averager.hpp — running averages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * FloatAverager and FrameTimeEstimate are names from the RTTI. Both only have a
 * destructor in their vtable and it does nothing.
 */
#pragma once

#include <cstdint>

/**
 * Average of the last `Capacity` samples.
 *
 * The sum is updated with every sample and made again from the samples after
 * `ResumInterval` of them, which removes the rounding errors.
 *
 * Instances in the original: 10 (vtable 0x82070D78, destructor 0x823CD538),
 * 20 (0x8203A91C, destructor 0x821A7AE8), 60 (0x8207166C, destructor 0x823D3EE8) and 120 samples (0x8203A910,
 * destructor 0x821A7AA0), all with interval 1000.
 */
template <int Capacity, int ResumInterval = 1000>
class FloatAverager {
public:
    FloatAverager();
    virtual ~FloatAverager() {}     // [0] the only one, see the addresses above

    void  Reset();                  // 20 samples: @ 0x821A76E8, 10: @ 0x823CD290
    void  AddSample(float sample);  // 20 samples: @ 0x821A77A8, 60: @ 0x823D3CD0,
                                    // 120: @ 0x821A72B0, 10: @ 0x823CD338
    int   GetCount() const;         // 20 samples: @ 0x821A7A48
    bool  IsEmpty() const { return m_newest == -1 && m_oldest == -1; }

    int16_t  m_newest = -1;              // +0x04  index of the last sample, -1 if there is none
    int16_t  m_oldest = -1;              // +0x06
    uint16_t m_samplesSinceResum = 0;    // +0x08
    float    m_sum = 0.0f;               // +0x0C
    float    m_average = 0.0f;           // +0x10
    float    m_inverseAverage = 0.0f;    // +0x14  0 if the average is 0
    float    m_samples[Capacity];        // +0x18
    int32_t  m_sampleArrayCount = Capacity;
    float    m_weights[Capacity];        // used by TimeDifferenceHistory only
    int32_t  m_weightArrayCount = Capacity;
    float    m_defaultWeight = 1.0f / Capacity;

private:
    static int NextIndex(int index) { return (index + 1) % Capacity; }
    float CalculateAverage() const;      // 60 samples: @ 0x823D3F30, 120: @ 0x821A7B30, 10: @ 0x823CD580,
                                         // 20: inlined
};

static_assert(sizeof(void*) != 4 || sizeof(FloatAverager<20>) == 0xC4, "FloatAverager layout");
static_assert(sizeof(void*) != 4 || sizeof(FloatAverager<60>) == 0x204, "FloatAverager layout");

/**
 * The 20-sample averager of LogicNetworkClient, which holds clock differences.
 * It has its own constructor and functions but no vtable of its own, so it
 * contains the averager, and the name of this class is made up.
 */
class TimeDifferenceHistory {
public:
    TimeDifferenceHistory();                           // @ 0x823D2E88

    void  Reset();                                     // @ 0x823D2F28
    void  AddSample(float sample) { m_differences.AddSample(sample); }
    float GetWeightedAverage() const;                  // @ 0x823D3088

private:
    static constexpr int kCapacity = 20;

    void SetWeights(const float (&weights)[kCapacity]);        // @ 0x823D2FC0
    static void NormalizeWeights(uint32_t count, float* weights);   // @ 0x823D3320

    FloatAverager<kCapacity> m_differences;            // +0x00
};

/** FrameTimeEstimate — vtable @ 0x82071660, 0x218 bytes */
class FrameTimeEstimate {
public:
    FrameTimeEstimate() = default;         // @ 0x823D3998
    virtual ~FrameTimeEstimate() = default;   // [0] @ 0x823D39F8

    void Update(float frameTime);          // @ 0x823D3A50

    FloatAverager<60> m_frameTimes;             // +0x004
    float             m_frameTime = 0.0f;       // +0x208  average, in seconds
    float             m_frameRate = 0.0f;       // +0x20C  frames per second
    float             m_frameTimeRatio = 1.0f;  // +0x210  average frame time / (1/60 s)
    float             m_frameRateRatio = 1.0f;  // +0x214  the inverse
};
