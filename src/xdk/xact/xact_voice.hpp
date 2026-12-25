/**
 * xact_voice.hpp — XACT: the renderer, which creates the voices, and the voices
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from. Everything that XACT does with XAudio goes
 * through these three classes. Their functions are called through the function tables, with CallSlot and the slots here.
 */
#pragma once

#include "game/network/msg_xact_bank.hpp"

namespace rage {
struct xaudVoice;
}

namespace xact {

// ── Voice: plays the packets of one wave. Table at 0x82004A50 ───────────────────────────────────────────────────────

enum VoiceSlot : uint32_t {
    kVoiceGetState         = 0x00,  // Result (int32_t* isStopped)                     @ 0x824534A8
    kVoiceSetVolume        = 0x04,  // Result (float volume), a factor                 @ 0x824533A0
    kVoiceSetPitch         = 0x08,  // Result (float pitch)                            @ 0x824533A8
    kVoiceSubmitBuffer     = 0x0C,  // Result (WaveBuffer* buffer, int32_t isXma)      @ 0x824534F8
    kVoiceStart            = 0x10,  // Result ()                                       @ 0x824533B0
    kVoiceStop             = 0x14,  // Result (int32_t immediate)                      @ 0x824533C0
    kVoiceEndStream        = 0x18,  // Result ()                                       @ 0x824533E0
    kVoiceSetChannelMatrix = 0x1C,  // Result (ChannelMatrix* matrix)                  @ 0x82453620
    kVoiceSetChannelMap    = 0x20,  // Result (ChannelVolumes* map)                    @ 0x82453590
    kVoiceUpdateChannelMatrix = 0x24,  // Result (ChannelMatrix* matrix)               @ 0x82453628
    kVoiceSetChannelVolumes = 0x28,  // Result (ChannelVolumes* volumes)               @ 0x824535D8
    kVoiceSetReverbSend    = 0x2C,  // Result (const float* volumes, int32_t count)    @ 0x82453630
    kVoiceExitLoop         = 0x30,  // Result ()                                       @ 0x824533E8
    kVoiceDelete           = 0x34,  // Voice* (uint32_t flags)                         @ 0x824536A0
};

struct Voice {
    uint32_t                  m_vtable;  // +0x00
    GuestPtr<rage::xaudVoice> m_pVoice;  // +0x04
};
static_assert(sizeof(Voice) == 8, "Voice is overlaid on guest memory");

// ── SubmixVoice: the reverb. Table at 0x82004A88 ───────────────────────────────────────────────────────────────────

enum SubmixVoiceSlot : uint32_t {
    kSubmixSetParameters = 0x00,  // Result (const uint32_t* parameters), those of GlobalSettings  @ 0x82453878
    kSubmixGetVoice      = 0x04,  // rage::xaudVoice* ()                               @ 0x823ED410
    kSubmixDelete        = 0x08,  // SubmixVoice* (uint32_t flags)                     @ 0x82453998
};

struct SubmixVoice {
    uint32_t                  m_vtable;  // +0x00
    GuestPtr<rage::xaudVoice> m_pVoice;  // +0x04
};
static_assert(sizeof(SubmixVoice) == 8, "SubmixVoice is overlaid on guest memory");

// ── Renderer. Table at 0x82003EA0 ───────────────────────────────────────────────────────────────────────────────────

enum RendererSlot : uint32_t {
    kRendererDestroy       = 0x00,  // Result ()                                       @ 0x8244BEA8
    // Result (const uint32_t* format, uint8_t packetCount, int32_t isMusic, SubmixVoice* const* reverbs,
    //         const float* reverbSends, int32_t reverbCount, GuestPtr<Voice>* voice)
    kRendererCreateVoice   = 0x04,  //                                                 @ 0x8244C3A8
    kRendererCreateReverb  = 0x08,  // Result (GuestPtr<SubmixVoice>* reverb)          @ 0x8244C568
    kRendererDeleteVoice   = 0x0C,  // void (Voice* voice)                             @ 0x8244C018
    kRendererDeleteReverb  = 0x10,  // void (SubmixVoice* reverb)                      @ 0x8244C0B8
    kRendererDelete        = 0x14,  // Renderer* (uint32_t flags)                      @ 0x8244C680
};

struct Renderer {
    uint32_t         m_vtable;    // +0x00
    GuestPtr<Engine> m_pEngine;   // +0x04
    uint32_t         m_callback;  // +0x08  registration with XAudio of the function that calls the engine
    ObserverList     m_voices;    // +0x0C  Voice
    ObserverList     m_reverbs;   // +0xE4  SubmixVoice

    Renderer* Construct();
};
Result CreateRenderer(uint32_t reserved, Engine* engine, int32_t hasReverb, GuestPtr<Renderer>* result);  // @ 0x8244C630
static_assert(sizeof(Renderer) == 0x1BC, "Renderer is overlaid on guest memory");

}  // namespace xact
