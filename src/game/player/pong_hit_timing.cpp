/**
 * pong_hit_timing.cpp — How long hits take to get to the other machine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_hit_timing.hpp"

#include <cfloat>

void pongHitTiming::Estimates::Reset() {
    m_average.Reset();
    m_maximum = -FLT_MAX;
    m_minimum = FLT_MAX;
}

/** pongHitTiming::pongHitTiming @ 0x821A6D70 | size: 0xCC (was game_6D70) */
pongHitTiming::pongHitTiming() {
    m_estimates.m_maximum = -FLT_MAX;
    m_estimates.m_minimum = FLT_MAX;
    m_correctedEstimates.m_maximum = -FLT_MAX;
    m_correctedEstimates.m_minimum = FLT_MAX;
    m_errors.m_minimum = 0.0f;
    m_errors.m_maximum = 0.0f;
    m_correctedErrors.m_minimum = 0.0f;
    m_correctedErrors.m_maximum = 0.0f;
    m_receivedEstimates.m_maximum = -FLT_MAX;
    m_receivedEstimates.m_minimum = FLT_MAX;
    m_expectedHitTime = -1.0f;
}

/** pongHitTiming::ResetReceived @ 0x821A7038 | size: 0x54 (was pongPlayer_7038) */
void pongHitTiming::ResetReceived() {
    m_receivedEstimates.Reset();
    m_expectedHitTime = -1.0f;
}

/**
 * pongHitTiming::OnHit @ 0x821A6F40 | size: 0xF4 (was pongPlayer_6F40_g)
 *
 * Compares the estimates for a hit with the time at which it came. As in the
 * original, m_correctedErrors.m_minimum is never set: the code writes it to
 * m_errors instead.
 */
void pongHitTiming::OnHit(float hitTime) {
    if (m_estimates.m_average.GetCount() == 0) {
        return;
    }
    const float error = hitTime - m_estimates.m_average.m_average;
    m_errors.m_average.AddSample(error);
    if (error > m_errors.m_maximum) {
        m_errors.m_maximum = error;
    }
    if (error < m_errors.m_minimum) {
        m_errors.m_minimum = error;
    }

    const float correctedError = hitTime - m_correctedEstimates.m_average.m_average;
    m_correctedErrors.m_average.AddSample(correctedError);
    if (correctedError > m_correctedErrors.m_maximum) {
        m_correctedErrors.m_maximum = correctedError;
    }
    if (m_correctedErrors.m_minimum < m_errors.m_minimum) {
        m_errors.m_minimum = m_correctedErrors.m_minimum;
    }
    m_estimates.Reset();
    m_correctedEstimates.Reset();
}
