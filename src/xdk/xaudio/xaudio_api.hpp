/**
 * xaudio_api.hpp — entry points of XAudio besides those in xact2_types.hpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/audio/pong_audio_effects.hpp"
#include "rage/audio/xact2_types.hpp"

// Effects that are part of the library. The numbers are those the game registers them under.
int32_t xaudEffect0_GetSize(const audEffectFormat* format, uint32_t* size);                               // @ 0x8245FEA8
int32_t xaudEffect0_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);  // TODO @ 0x8245FED0
int32_t xaudEffect1_GetSize(const audEffectFormat* format, uint32_t* size);                               // @ 0x82465938
int32_t xaudEffect1_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);  // @ 0x82465980
int32_t xaudEffect2_GetSize(const audEffectFormat* format, uint32_t* size);                               // @ 0x82461488
int32_t xaudEffect2_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);  // @ 0x82461540
int32_t xaudReverb_GetSize(const audEffectFormat* format, uint32_t* size);                                // @ 0x824631A0
int32_t xaudReverb_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);   // TODO @ 0x82464BF0

namespace rage {

int32_t xaudAddRefVoice(xaudVoice* voice);                                   // @ 0x82460850
int32_t xaudInitializeEx(const xaudInitParams* params, void* allocator);     // @ 0x82460F10

}  // namespace rage
