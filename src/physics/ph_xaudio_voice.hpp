/**
 * ph_xaudio_voice.hpp — XAudio source voice functions that the symbol map files
 * under "ph_vt...". Private to src/physics.
 *
 * Two voice classes share one base: vtable 0x82005A60 (with an XMA decoder) and
 * 0x82005B98 (without). In both the base object is embedded at +0x10. The order
 * of the methods matches the IXAudioSourceVoice interface of the Xbox 360 XDK,
 * which is where the names in the comments come from.
 */
#pragma once

#include <stdint.h>

struct phAudioParameter {
    uint32_t m_pData;  // +0x0 — 32-bit address
    uint32_t m_size;   // +0x4
};

namespace rage {

// Base object
int32_t XAudioVoice_SubmitPacket(void* base, const uint32_t* packet, uint32_t flags);
int32_t XAudioVoice_Flush(void* base);
int32_t XAudioVoice_SetFormat(void* base, const uint32_t* format, uint8_t value);
int32_t XAudioVoice_GetParameter(void* base, uint8_t group, uint8_t parameter, void* data);
int32_t XAudioVoice_SetParameter(void* base, uint8_t group, uint8_t parameter, void* data);
void* ph_vt57D8_20_0718(void* object, uint32_t flags);

// Whole voice
int32_t XAudioXmaVoice_SubmitPacket(void* voice, const uint32_t* packet, uint32_t flags);
int32_t XAudioXmaVoice_Flush(void* voice);
int32_t XAudioXmaVoice_Start(void* voice);
int32_t XAudioXmaVoice_Stop(void* voice, uint32_t flags);
int32_t XAudioXmaVoice_Discontinuity(void* voice);
int32_t XAudioXmaVoice_SetVolume(void* voice, float volume);
int32_t XAudioXmaVoice_SetPitch(void* voice, float pitch);
int32_t XAudioXmaVoice_SetFormat(void* voice, const uint32_t* format, uint8_t value);
int32_t XAudioPcmVoice_Start(void* voice);
int32_t XAudioPcmVoice_Stop(void* voice, uint32_t flags);

int32_t XAudioXmaVoice_GetLoopCount(void* voice, uint32_t* loopCount);
int32_t XAudioXmaVoice_SetLoopCount(void* voice, uint32_t loopCount);
int32_t ph_vt5A70_63_6980(void* voice, uint32_t* value);
int32_t XAudioXmaVoice_GetFormat(void* voice, uint32_t* format, uint8_t* value);
int32_t XAudioPcmVoice_SetVolume(void* voice, float volume);
int32_t XAudioPcmVoice_SetPitch(void* voice, float pitch);
int32_t XAudioPcmVoice_SetFormat(void* voice, const uint32_t* format, uint8_t value);
int32_t CPeakMeterEffect_vfn_5(void* object, uint32_t* value);

// Reference count of the class with vtable 0x82003DB0
int32_t ph_vt3DB0_12_8DB8(void* object);
int32_t ph_vt3DB0_13_8E10(void* object);

} // namespace rage
