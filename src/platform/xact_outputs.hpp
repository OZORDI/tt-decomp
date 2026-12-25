/**
 * xact_outputs.hpp — the outputs of a voice as XACT passes them on
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. XACT calls them a matrix and never looks at the addresses in it. For XAudio, and so for the
 * host's mixer, an entry is a voice and the map of the channels to it.
 */
#pragma once

#include "xdk/xact/xact_voice.hpp"

namespace xact {

struct ChannelMapEntry {
    uint8_t m_source;       // +0x00
    uint8_t m_destination;  // +0x01
    float   m_volume;       // +0x04
};
static_assert(sizeof(ChannelMapEntry) == sizeof(ChannelVolumeEntry), "XACT copies one as the other");

struct ChannelMap {
    uint8_t                   m_count;     // +0x00
    GuestPtr<ChannelMapEntry> m_pEntries;  // +0x04
};

struct VoiceOutput {
    GuestPtr<rage::xaudVoice> m_pVoice;  // +0x00  null: the mastering voice
    GuestPtr<ChannelMap>      m_pMap;    // +0x04
};
static_assert(sizeof(VoiceOutput) == sizeof(ChannelMatrixEntry), "XACT copies one as the other");

struct VoiceOutputs {
    uint8_t               m_count;     // +0x00
    GuestPtr<VoiceOutput> m_pOutputs;  // +0x04
};

}  // namespace xact
