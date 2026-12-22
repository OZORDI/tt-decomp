/**
 * pong_message_sink.cpp — audMsgSink
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_message_sink.hpp"

#include "pong_audio_data.hpp"
#include "pong_audio_tuning.hpp"

/** A random value between two limits from the tuning. Inlined in the original. */
static float GetRandomInterval(const float (&limits)[2], float scale) {
    const float minimum = limits[0] * scale;
    return (limits[1] * scale - minimum) * static_cast<float>(NextRandom() & 0x7FFFFF) * 1.1920929e-07f + minimum;
}

/** audMsgSink::audMsgSink @ 0x821BE828 | size: 0x26C */
audMsgSink::audMsgSink() {
    constexpr uint32_t kSelector = 0xF7F;
    constexpr float kSecondsPerMinute = 60.0f;  // @ 0x825C4948

    RegisterMessageSink(this, kSelector);
    const pongAudioTuning& tuning = *g_pAudioTuning;
    m_unk40 = GetRandomInterval(tuning.m_unk12C, 1.0f);
    m_unk3C = GetRandomInterval(tuning.m_unk0E0, 1.0f);
    m_unk44 = GetRandomInterval(tuning.m_unk134, kSecondsPerMinute);
    m_unk48 = GetRandomInterval(tuning.m_unk13C, kSecondsPerMinute);
}
