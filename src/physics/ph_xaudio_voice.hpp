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
int32_t ph_vt57D8_2_6378(void* base, const uint32_t* packet, uint32_t flags);
int32_t ph_vt57D8_3_61E0(void* base);
int32_t ph_vt57D8_12_62F8(void* base, const uint32_t* format, uint8_t value);
int32_t ph_vt57D8_28_FD08(void* base, uint8_t group, uint8_t parameter, void* data);
int32_t ph_vt57D8_29_FDD0(void* base, uint8_t group, uint8_t parameter, void* data);
void* ph_vt57D8_20_0718(void* object, uint32_t flags);

// Whole voice
int32_t ph_vt5A60_57_6858(void* voice, const uint32_t* packet, uint32_t flags);
int32_t ph_vt5A60_58_6EE8(void* voice);
int32_t ph_vt5A60_60_7870(void* voice);
int32_t ph_vt5A60_61_7A38(void* voice, uint32_t flags);
int32_t ph_vt5A60_62_8F80(void* voice);
int32_t ph_vt5A7C_63_6A98(void* voice, float volume);
int32_t ph_vt5A84_63_6B90(void* voice, float pitch);
int32_t ph_vt5A8C_63_6A50(void* voice, const uint32_t* format, uint8_t value);
int32_t ph_vt5B98_40_8D50(void* voice);
int32_t ph_vt5B98_41_8E50(void* voice, uint32_t flags);

int32_t ph_vt5A68_63_68D8(void* voice, uint32_t* loopCount);
int32_t ph_vt5A6C_63_6930(void* voice, uint32_t loopCount);
int32_t ph_vt5A70_63_6980(void* voice, uint32_t* value);
int32_t ph_vt5A88_63_69D8(void* voice, uint32_t* format, uint8_t* value);
int32_t ph_vt5B98_50_8B00(void* voice, float volume);
int32_t ph_vt5B98_52_8BC0(void* voice, float pitch);
int32_t ph_vt5B98_54_8AA0(void* voice, const uint32_t* format, uint8_t value);
int32_t CPeakMeterEffect_vfn_5(void* object, uint32_t* value);

// Reference count of the class with vtable 0x82003DB0
int32_t ph_vt3DB0_12_8DB8(void* object);
int32_t ph_vt3DB0_13_8E10(void* object);

} // namespace rage
