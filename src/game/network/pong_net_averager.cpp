/**
 * pong_net_averager.cpp — running averages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_averager.hpp"
#include "rage/time_manager.hpp"

#include <algorithm>
#include <cmath>

// ─────────────────────────────────────────────────────────────────────────────
// FloatAverager
// ─────────────────────────────────────────────────────────────────────────────

/** Constructor: 10 samples @ 0x823CD080, 20 @ 0x821A74C8, 60 @ 0x823D3AB0, 120 @ 0x821A7090. */
template <int Capacity, int ResumInterval>
FloatAverager<Capacity, ResumInterval>::FloatAverager() {
    std::fill_n(m_samples, Capacity, 0.0f);
    std::fill_n(m_weights, Capacity, m_defaultWeight);
}

template <int Capacity, int ResumInterval>
void FloatAverager<Capacity, ResumInterval>::Reset() {
    m_newest = -1;
    m_oldest = -1;
    m_samplesSinceResum = 0;
    m_sum = 0.0f;
    m_average = 0.0f;
    m_inverseAverage = 0.0f;
    std::fill_n(m_samples, Capacity, 0.0f);
    std::fill_n(m_weights, Capacity, m_defaultWeight);
}

template <int Capacity, int ResumInterval>
int FloatAverager<Capacity, ResumInterval>::GetCount() const {
    if (IsEmpty()) {
        return 0;
    }
    const int distance = m_newest - m_oldest;
    return (distance >= 0 ? distance : distance + Capacity) + 1;
}

template <int Capacity, int ResumInterval>
float FloatAverager<Capacity, ResumInterval>::CalculateAverage() const {
    const bool isFull = NextIndex(m_newest) == m_oldest;
    return isFull ? m_defaultWeight * m_sum : m_sum / static_cast<float>(GetCount());
}

template <int Capacity, int ResumInterval>
void FloatAverager<Capacity, ResumInterval>::AddSample(float sample) {
    if (IsEmpty()) {
        m_oldest = 0;
        m_newest = 0;
        m_samples[0] = sample;
        m_sum = sample;
        m_average = sample;
    } else {
        const int index = NextIndex(m_newest);
        if (index == m_oldest) {
            m_sum -= m_samples[m_oldest];
            m_oldest = static_cast<int16_t>(NextIndex(m_oldest));
        }
        m_newest = static_cast<int16_t>(index);
        m_samples[index] = sample;
        m_sum += sample;

        if (++m_samplesSinceResum >= ResumInterval) {
            m_samplesSinceResum = 0;
            m_sum = 0.0f;
            for (float value : m_samples) {
                m_sum += value;
            }
        }
        m_average = CalculateAverage();
    }
    m_inverseAverage = m_average != 0.0f ? 1.0f / m_average : 0.0f;
}

template class FloatAverager<10>;
template class FloatAverager<20>;
template class FloatAverager<60>;
template class FloatAverager<120>;     // only its constructor @ 0x821A7090, AddSample @ 0x821A72B0 and average @ 0x821A7B30

// ─────────────────────────────────────────────────────────────────────────────
// TimeDifferenceHistory
// ─────────────────────────────────────────────────────────────────────────────

namespace {

/** The four newest samples count four times as much as the others. */
constexpr float kDefaultWeights[] = {
    0.125f,   0.125f,   0.125f,   0.125f,   0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f,
    0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f, 0.03125f,
};

} // namespace

/** TimeDifferenceHistory::TimeDifferenceHistory @ 0x823D2E88 | size: 0xA0 */
TimeDifferenceHistory::TimeDifferenceHistory() {
    SetWeights(kDefaultWeights);
}

/**
 * TimeDifferenceHistory::NormalizeWeights @ 0x823D3320 | size: 0x160
 *
 * Makes the sum of the first `count` weights 1. All 20 are scaled.
 */
void TimeDifferenceHistory::NormalizeWeights(uint32_t count, float* weights) {
    if (count <= 1) {
        return;
    }
    float sum = 0.0f;
    for (uint32_t i = 0; i < count; ++i) {
        sum += weights[i];
    }
    const float scale = 1.0f / sum;
    for (int i = 0; i < kCapacity; ++i) {
        weights[i] *= scale;
    }
}

/** TimeDifferenceHistory::SetWeights @ 0x823D2FC0 | size: 0xC8 */
void TimeDifferenceHistory::SetWeights(const float (&weights)[kCapacity]) {
    float normalized[kCapacity];
    std::copy_n(weights, kCapacity, normalized);
    NormalizeWeights(kCapacity, normalized);
    std::copy_n(normalized, kCapacity, m_differences.m_weights);
}

/** TimeDifferenceHistory::Reset @ 0x823D2F28 | size: 0x98 */
void TimeDifferenceHistory::Reset() {
    m_differences.Reset();
    SetWeights(kDefaultWeights);
}

/** TimeDifferenceHistory::GetWeightedAverage @ 0x823D3088 | size: 0x294 */
float TimeDifferenceHistory::GetWeightedAverage() const {
    const int count = m_differences.GetCount();
    if (count == 1) {
        return m_differences.m_samples[m_differences.m_oldest];
    }
    if (count < 1) {
        return 0.0f;
    }

    float weights[kCapacity] = {};
    std::copy_n(m_differences.m_weights, count, weights);
    if (count != kCapacity) {
        NormalizeWeights(static_cast<uint32_t>(count), weights);
    }

    // Newest sample first; the original uses fused multiply-add as well.
    float average = 0.0f;
    for (int i = 0; i < count; ++i) {
        average = std::fma(m_differences.m_samples[(m_differences.m_newest + kCapacity - i) % kCapacity], weights[i],
                           average);
    }
    return average;
}

// ─────────────────────────────────────────────────────────────────────────────
// FrameTimeEstimate
// ─────────────────────────────────────────────────────────────────────────────

/** FrameTimeEstimate::Update @ 0x823D3A50 | size: 0x60 */
void FrameTimeEstimate::Update(float frameTime) {
    m_frameTimes.AddSample(frameTime);
    m_frameRate = m_frameTimes.m_inverseAverage;
    m_frameTime = m_frameTimes.m_average;
    m_frameTimeRatio = m_frameTime / g_timeManager.m_realFrameTime;
    m_frameRateRatio = g_timeManager.m_realFrameTime / m_frameTime;
}
