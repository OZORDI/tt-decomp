/**
 * ph_xaudio_voice.cpp — XAudio source voice (see ph_xaudio_voice.hpp).
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_xaudio_voice.hpp"

#include "ph_audio_list.hpp"
#include "ph_audio_lock.hpp"
#include "ph_field_access.hpp"
#include "ph_inst.hpp"

#include <math.h>
#include <string.h>

extern "C" {
void RtlEnterCriticalSection(void* criticalSection);
void RtlLeaveCriticalSection(void* criticalSection);
extern "C" void XMemFree(void* memory, uint32_t allocationTag);          // rage free @ 0x820C02D0 (was _locale_register)
}

// XMA decoder of a voice (the pointer at +0xB4). Not decompiled.
extern int32_t XmaDecoder_IsRunning(void* decoder);         // @ 0x8246AEF8 (was ph_AEF8)
extern void XmaDecoder_ReleaseContexts(void* decoder);      // @ 0x8246AE80 (was aud_AE80)
extern int32_t XmaDecoder_CreateContexts(void* decoder);    // @ 0x8246B638 (was aud_B638)
extern void XmaDecoder_DisableContexts(void* decoder);      // @ 0x8246B708 (was ph_B708)
extern void ke_B7A0(void* decoder);                         // @ 0x8246B7A0
extern void XmaDecoder_ResetContext(void* decoder, uint32_t index); // @ 0x8246B408 (was phInst_B408_p39)

extern uint8_t g_audioAllocator[];           // @ 0x825E7888
extern const uint32_t g_audioSampleSizes[];  // @ 0x82005C78

namespace rage {

namespace {

const int32_t kErrorUnexpected = static_cast<int32_t>(0x8000FFFF);
const int32_t kErrorAbort = static_cast<int32_t>(0x80004004);
const int32_t kErrorOutOfMemory = static_cast<int32_t>(0x8007000E);
const int32_t kErrorInvalidArgument = static_cast<int32_t>(0x80070057);

const uint32_t kPacketWords = 22;
const uint32_t kFormatWords = 14;
const uint32_t kLoopForever = 0xFFFFFFFF;
const uint16_t kStopDelay = 10;  // @ 0x82005A58, stored at +0x9A

// Bits of the state byte at +0x98 of the base object. Bits 1 and 4 are only
// tested here, as a pair.
const uint8_t kStateRunning = 0x01;
const uint8_t kStateDecoder = 0x02;
const uint8_t kStateStopping = 0x04;
const uint8_t kStateUnknown12 = 0x12;

phAudioList& ActivePackets(void* base) {
    return FieldAt<phAudioList>(base, 0x04);
}

phAudioList& FreePackets(void* base) {
    return FieldAt<phAudioList>(base, 0x10);
}

// Slot 17 of the base object: reports an event and the state bits that go with it.
void Notify(void* base, uint32_t event, uint32_t state) {
    typedef void (*Method)(void*, uint32_t, uint32_t);
    VirtualSlot<Method>(base, 17)(base, event, state);
}

uint8_t StateOf(const void* base) {
    return FieldAt<uint8_t>(base, 0x98);
}

int32_t StartBase(void* base) {
    phAudioLockScope lock(g_audioLock);
    if (!(StateOf(base) & kStateRunning)) {
        Notify(base, 3, 3);
    } else if (StateOf(base) & kStateStopping) {
        Notify(base, 6, 2);
    }
    return 0;
}

int32_t StopBase(void* base, uint32_t flags) {
    phAudioLockScope lock(g_audioLock);
    const uint8_t state = StateOf(base);
    if (state & kStateRunning) {
        if ((flags & 1) || (state & kStateUnknown12)) {
            Notify(base, 0x57, 0);
        } else if (!(state & kStateStopping)) {
            Notify(base, 4, 4);
            FieldAt<uint16_t>(base, 0x9A) = kStopDelay;
        }
    }
    return 0;
}

} // namespace

// =============================================================================
// Base object
// =============================================================================

/**
 * XAudioVoice_SubmitPacket @ 0x82466378 (was ph_vt57D8_2_6378) | size: 0x26C
 *
 * SubmitPacket: takes a node from the free list, appends it to the active list
 * and copies the 22-word packet into it. The words at +0x04, +0x0C and +0x10 of
 * the packet are converted from bytes to samples; a zero length becomes the rest
 * of the packet. Bit 0 of `flags` is reported as event state 8. Returns
 * 0x8007000E when no node is free.
 */
int32_t XAudioVoice_SubmitPacket(void* base, const uint32_t* packet, uint32_t flags) {
    phAudioLockScope lock(g_audioLock);

    void* node = FreePackets(base).FirstNode();
    if (node == nullptr) {
        return kErrorOutOfMemory;
    }
    FreePackets(base).Remove(node);
    ActivePackets(base).Append(node);

    uint32_t* words = static_cast<uint32_t*>(SubObject(node, 8));
    for (uint32_t i = 0; i < kPacketWords; i++) {
        words[i] = packet[i];
    }

    const uint16_t bytesPerSample = FieldAt<uint16_t>(base, 0x58);
    words[1] /= bytesPerSample;
    words[3] /= bytesPerSample;
    words[4] /= bytesPerSample;
    if (words[4] == 0) {
        words[4] = words[1] - words[3];
    }

    Notify(base, 0x18, (flags & 1) ? 8 : 0);
    if (FreePackets(base).FirstNode() == nullptr) {
        Notify(base, 0x20, 0);
    }
    return 0;
}

/**
 * XAudioVoice_Flush @ 0x824661E0 (was ph_vt57D8_3_61E0) | size: 0xA4
 *
 * Flush: aborts the submitted packets of a stopped voice, calling slot 19 until it
 * returns zero. Fails with 0x8000FFFF while the voice is running.
 */
int32_t XAudioVoice_Flush(void* base) {
    typedef int32_t (*Method)(void*, uint32_t, int32_t);
    if (StateOf(base) & kStateRunning) {
        return kErrorUnexpected;
    }
    while (VirtualSlot<Method>(base, 19)(base, 0, kErrorAbort) != 0) {
    }
    Notify(base, 0x18, 0);
    FieldAt<uint32_t>(base, 0x94) = 0;
    return 0;
}

/**
 * XAudioVoice_SetFormat @ 0x824662F8 (was ph_vt57D8_12_62F8) | size: 0x7C
 *
 * SetFormat: stores the 14-word format of a stopped voice without packets and
 * resets the pitch (slot 16) to zero. Fails with 0x8000FFFF otherwise.
 */
int32_t XAudioVoice_SetFormat(void* base, const uint32_t* format, uint8_t value) {
    if ((StateOf(base) & kStateRunning) || ActivePackets(base).FirstNode() != nullptr) {
        return kErrorUnexpected;
    }

    uint32_t* storedFormat = &FieldAt<uint32_t>(base, 0x20);
    for (uint32_t i = 0; i < kFormatWords; i++) {
        storedFormat[i] = format[i];
    }
    FieldAt<uint8_t>(base, 0x99) = value;

    typedef int32_t (*Method)(void*, float);
    return VirtualSlot<Method>(base, 16)(base, 0.0f);
}

/**
 * XAudioVoice_GetParameter @ 0x8245FD08 (was ph_vt57D8_28_FD08) | size: 0xC8
 *
 * GetParameter: forwards to the getter for the parameter in the object at +0xC.
 * Parameter (2,3) is the format, optionally followed by one byte.
 */
int32_t XAudioVoice_GetParameter(void* base, uint8_t group, uint8_t parameter, void* data) {
    typedef int32_t (*GetFormat)(void*, void*, void*);
    typedef int32_t (*GetValue)(void*, void*);

    void* target = SubObject(base, 0xC);
    if (group == 2 && parameter == 3) {
        const phAudioParameter* block = static_cast<const phAudioParameter*>(data);
        void* format = PointerAt(block, 0);
        if (block->m_size == 0x38) {
            return VirtualSlot<GetFormat>(target, 11)(target, format, nullptr);
        }
        if (block->m_size == 0x3C) {
            return VirtualSlot<GetFormat>(target, 11)(target, format, SubObject(format, 0x38));
        }
    } else if (group == 0 && parameter == 1) {
        return VirtualSlot<GetValue>(target, 13)(target, data);
    } else if (group == 1 && parameter == 1) {
        return VirtualSlot<GetValue>(target, 15)(target, data);
    }
    return kErrorInvalidArgument;
}

/**
 * XAudioVoice_SetParameter @ 0x8245FDD0 (was ph_vt57D8_29_FDD0) | size: 0xC8
 *
 * SetParameter: counterpart of the function above.
 */
int32_t XAudioVoice_SetParameter(void* base, uint8_t group, uint8_t parameter, void* data) {
    typedef int32_t (*SetFormat)(void*, void*, uint32_t);
    typedef int32_t (*SetValue)(void*, float);

    void* target = SubObject(base, 0xC);
    if (group == 2 && parameter == 3) {
        const phAudioParameter* block = static_cast<const phAudioParameter*>(data);
        void* format = PointerAt(block, 0);
        if (block->m_size == 0x38) {
            return VirtualSlot<SetFormat>(target, 12)(target, format, 0);
        }
        if (block->m_size == 0x3C) {
            return VirtualSlot<SetFormat>(target, 12)(target, format, FieldAt<uint8_t>(format, 0x38));
        }
    } else if (group == 0 && parameter == 1) {
        return VirtualSlot<SetValue>(target, 14)(target, *static_cast<const float*>(data));
    } else if (group == 1 && parameter == 1) {
        return VirtualSlot<SetValue>(target, 16)(target, *static_cast<const float*>(data));
    }
    return kErrorInvalidArgument;
}

/** XAudioAllocator_Free @ 0x824667D0 (was phDemoWorld_67D0_g) | size: 0xC — Free method of the allocator at 0x825E7888 */
extern "C" void XAudioAllocator_Free(void* /*allocator*/, void* memory, uint32_t allocationTag) {
    XMemFree(memory, allocationTag);
}

/**
 * ph_vt57D8_20_0718 @ 0x82460718 | size: 0x84
 *
 * Deleting destructor of the class with vtable 0x82005828; the base object is
 * at +0xC here.
 */
void* ph_vt57D8_20_0718(void* object, uint32_t flags) {
    FieldAt<uint32_t>(object, 0x0) = 0x82005828;
    FieldAt<uint32_t>(object, 0xC) = 0x820057D8;
    phInst_6158_p39(SubObject(object, 0xC));
    FieldAt<uint32_t>(object, 0x0) = 0x82003DB0;
    if (flags & 1) {
        XAudioAllocator_Free(g_audioAllocator, object, 0x61820000);
    }
    return object;
}

// =============================================================================
// Voices: parts shared by the classes below
// =============================================================================

namespace {

// Slot 18 of the base object: finds the packet being played.
int32_t CurrentPacket(void* voice, uint32_t*& packet) {
    typedef int32_t (*Method)(void*, uint32_t*);
    void* base = SubObject(voice, 0x10);
    uint32_t address;
    const int32_t result = VirtualSlot<Method>(base, 18)(base, &address);
    if (result >= 0) {
        packet = reinterpret_cast<uint32_t*>(static_cast<uintptr_t>(address));
    }
    return result;
}

} // namespace

/** XAudioXmaVoice_GetLoopCount @ 0x824668D8 (was ph_vt5A68_63_68D8) | size: 0x54 — reads the loop count of the current packet */
int32_t XAudioXmaVoice_GetLoopCount(void* voice, uint32_t* loopCount) {
    uint32_t* packet;
    const int32_t result = CurrentPacket(voice, packet);
    if (result >= 0) {
        *loopCount = FieldAt<uint32_t>(packet, 0x10);
    }
    return result;
}

/** XAudioXmaVoice_SetLoopCount @ 0x82466930 (was ph_vt5A6C_63_6930) | size: 0x50 — sets the loop count of the current packet */
int32_t XAudioXmaVoice_SetLoopCount(void* voice, uint32_t loopCount) {
    uint32_t* packet;
    const int32_t result = CurrentPacket(voice, packet);
    if (result >= 0) {
        FieldAt<uint32_t>(packet, 0x10) = loopCount;
    }
    return result;
}

/** ph_vt5A70_63_6980 @ 0x82466980 | size: 0x54 — reads the last word of the current packet */
int32_t ph_vt5A70_63_6980(void* voice, uint32_t* value) {
    uint32_t* packet;
    const int32_t result = CurrentPacket(voice, packet);
    if (result >= 0) {
        *value = FieldAt<uint32_t>(packet, 0x5C);
    }
    return result;
}

/** XAudioXmaVoice_GetFormat @ 0x824669D8 (was ph_vt5A88_63_69D8) | size: 0x48 — GetFormat; both outputs are optional */
int32_t XAudioXmaVoice_GetFormat(void* voice, uint32_t* format, uint8_t* value) {
    void* base = SubObject(voice, 0x10);
    if (format != nullptr) {
        const uint32_t* storedFormat = &FieldAt<uint32_t>(base, 0x20);
        for (uint32_t i = 0; i < kFormatWords; i++) {
            format[i] = storedFormat[i];
        }
    }
    if (value != nullptr) {
        *value = FieldAt<uint8_t>(base, 0x99);
    }
    return 0;
}

/** CPeakMeterEffect_vfn_5 @ 0x82468980 | size: 0x10 — reads the word at +0xC */
int32_t CPeakMeterEffect_vfn_5(void* object, uint32_t* value) {
    *value = FieldAt<uint32_t>(object, 0xC);
    return 0;
}

// =============================================================================
// Voice with an XMA decoder
// =============================================================================

/**
 * XAudioXmaVoice_SubmitPacket @ 0x82466858 (was ph_vt5A60_57_6858) | size: 0x68
 *
 * SubmitPacket: loop counts above 255 become "forever".
 */
int32_t XAudioXmaVoice_SubmitPacket(void* voice, const uint32_t* packet, uint32_t flags) {
    uint32_t copy[kPacketWords];
    if (packet[2] > 0xFF && packet[2] != kLoopForever) {
        for (uint32_t i = 0; i < kPacketWords; i++) {
            copy[i] = packet[i];
        }
        copy[2] = kLoopForever;
        packet = copy;
    }
    return XAudioVoice_SubmitPacket(SubObject(voice, 0x10), packet, flags);
}

/**
 * XAudioXmaVoice_Flush @ 0x82466EE8 (was ph_vt5A60_58_6EE8) | size: 0xFC
 *
 * Flush: resets the decoder contexts, then flushes the base object.
 */
int32_t XAudioXmaVoice_Flush(void* voice) {
    {
        phAudioLockScope lock(FieldAt<phAudioLock>(voice, 0x108));
        if (XmaDecoder_IsRunning(PointerAt(voice, 0xB4)) != 0) {
            XmaDecoder_DisableContexts(PointerAt(voice, 0xB4));
            ke_B7A0(PointerAt(voice, 0xB4));
            for (uint8_t i = 0; i < FieldAt<uint8_t>(voice, 0x34); i++) {
                XmaDecoder_ResetContext(PointerAt(voice, 0xB4), i);
            }
        }
    }
    return XAudioVoice_Flush(SubObject(voice, 0x10));
}

/** XAudioXmaVoice_Start @ 0x82467870 (was ph_vt5A60_60_7870) | size: 0x1C4 — Start */
int32_t XAudioXmaVoice_Start(void* voice) {
    if (FieldAt<uint8_t>(voice, 0xF8) & kStateDecoder) {
        phAudioLock& decoderLock = FieldAt<phAudioLock>(voice, 0x108);
        decoderLock.Lock();
        const int32_t result = XmaDecoder_CreateContexts(PointerAt(voice, 0xB4));
        decoderLock.Unlock();
        if (result < 0) {
            return result;
        }
    }
    return StartBase(SubObject(voice, 0x10));
}

/**
 * XAudioXmaVoice_Stop @ 0x82467A38 (was ph_vt5A60_61_7A38) | size: 0x1DC
 *
 * Stop: at once when bit 0 of `flags` is set, otherwise after the delay at
 * +0x9A of the base object.
 */
int32_t XAudioXmaVoice_Stop(void* voice, uint32_t flags) {
    if ((flags & 1) && (FieldAt<uint8_t>(voice, 0xF8) & kStateDecoder)) {
        phAudioLockScope lock(FieldAt<phAudioLock>(voice, 0x108));
        XmaDecoder_ReleaseContexts(PointerAt(voice, 0xB4));
    }
    return StopBase(SubObject(voice, 0x10), flags);
}

/**
 * XAudioXmaVoice_Discontinuity @ 0x82468F80 (was ph_vt5A60_62_8F80) | size: 0xEC
 *
 * Discontinuity: reports the end of the stream when packets are queued.
 */
int32_t XAudioXmaVoice_Discontinuity(void* voice) {
    void* base = SubObject(voice, 0x10);
    phAudioLockScope lock(g_audioLock);
    if (ActivePackets(base).FirstNode() != nullptr) {
        Notify(base, 8, 8);
    }
    return 0;
}

/**
 * XAudioXmaVoice_SetVolume @ 0x82466A98 (was ph_vt5A7C_63_6A98) | size: 0xF4
 *
 * SetVolume: stores the value and copies it to every channel.
 */
int32_t XAudioXmaVoice_SetVolume(void* voice, float volume) {
    phAudioLockScope lock(g_audioLock);
    FieldAt<float>(voice, 0x6C) = volume;
    for (uint8_t i = 0; i < FieldAt<uint8_t>(voice, 0x34); i++) {
        FieldAt<float>(PointerAt(voice, 0xB8), i * 0x58u + 0x28) = FieldAt<float>(voice, 0x6C);
    }
    return 0;
}

/**
 * XAudioXmaVoice_SetPitch @ 0x82466B90 (was ph_vt5A84_63_6B90) | size: 0x150
 *
 * SetPitch, in octaves: stores the value and recomputes the sample rate of every
 * channel as its base rate times 2^pitch.
 */
int32_t XAudioXmaVoice_SetPitch(void* voice, float pitch) {
    phAudioLockScope lock(g_audioLock);
    FieldAt<float>(voice, 0x70) = pitch;
    for (uint8_t i = 0; i < FieldAt<uint8_t>(voice, 0x34); i++) {
        void* channel = SubObject(PointerAt(voice, 0xB8), i * 0x58);
        const uint32_t baseRate = FieldAt<uint32_t>(voice, i * 8u + 0x38);
        FieldAt<uint8_t>(channel, 0xC) = 1;
        FieldAt<uint8_t>(channel, 0xD) = FieldAt<uint8_t>(voice, i * 8u + 0x3C);
        FieldAt<uint32_t>(channel, 0x50) |= 1;
        FieldAt<int32_t>(channel, 0x10) =
            static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(baseRate) * pow(2.0, FieldAt<float>(voice, 0x70))));
    }
    return 0;
}

/**
 * XAudioXmaVoice_SetFormat @ 0x82466A50 (was ph_vt5A8C_63_6A50) | size: 0x44
 *
 * SetFormat: on success sets the two halfwords at +0x68 (bytes per sample and
 * its neighbour) to one.
 */
int32_t XAudioXmaVoice_SetFormat(void* voice, const uint32_t* format, uint8_t value) {
    const int32_t result = XAudioVoice_SetFormat(SubObject(voice, 0x10), format, value);
    if (result >= 0) {
        FieldAt<uint16_t>(voice, 0x68) = 1;
        FieldAt<uint16_t>(voice, 0x6A) = 1;
    }
    return result;
}

// =============================================================================
// Voice without a decoder
// =============================================================================

/** XAudioPcmVoice_Start @ 0x82468D50 (was ph_vt5B98_40_8D50) | size: 0x100 — Start */
int32_t XAudioPcmVoice_Start(void* voice) {
    return StartBase(SubObject(voice, 0x10));
}

/** XAudioPcmVoice_Stop @ 0x82468E50 (was ph_vt5B98_41_8E50) | size: 0x12C — Stop */
int32_t XAudioPcmVoice_Stop(void* voice, uint32_t flags) {
    return StopBase(SubObject(voice, 0x10), flags);
}

/**
 * XAudioPcmVoice_SetVolume @ 0x82468B00 (was ph_vt5B98_50_8B00) | size: 0xC0
 *
 * SetVolume: stores the value here and in the single channel record at +0xB4.
 */
int32_t XAudioPcmVoice_SetVolume(void* voice, float volume) {
    phAudioLockScope lock(g_audioLock);
    FieldAt<float>(voice, 0x6C) = volume;
    FieldAt<float>(voice, 0xB4 + 0x28) = volume;
    return 0;
}

/**
 * XAudioPcmVoice_SetPitch @ 0x82468BC0 (was ph_vt5B98_52_8BC0) | size: 0x110
 *
 * SetPitch, in octaves, for the single channel record at +0xB4.
 */
int32_t XAudioPcmVoice_SetPitch(void* voice, float pitch) {
    phAudioLockScope lock(g_audioLock);
    void* channel = SubObject(voice, 0xB4);
    const uint32_t baseRate = FieldAt<uint32_t>(voice, 0x38);
    FieldAt<float>(voice, 0x70) = pitch;
    FieldAt<uint8_t>(channel, 0xD) = FieldAt<uint8_t>(voice, 0x34);
    FieldAt<uint8_t>(channel, 0xC) = FieldAt<uint8_t>(voice, 0x30);
    FieldAt<int32_t>(channel, 0x10) = static_cast<int32_t>(static_cast<int64_t>(static_cast<double>(baseRate) * pow(2.0, pitch)));
    FieldAt<uint32_t>(channel, 0x50) |= 1;
    return 0;
}

/**
 * XAudioPcmVoice_SetFormat @ 0x82468AA0 (was ph_vt5B98_54_8AA0) | size: 0x60
 *
 * SetFormat: on success the size of one frame at +0x68 becomes the sample size
 * for the sample type at +0xC0 times the channel count at +0xC1.
 */
int32_t XAudioPcmVoice_SetFormat(void* voice, const uint32_t* format, uint8_t value) {
    const int32_t result = XAudioVoice_SetFormat(SubObject(voice, 0x10), format, value);
    if (result >= 0) {
        const uint32_t sampleSize = g_audioSampleSizes[FieldAt<uint8_t>(voice, 0xC0)];
        FieldAt<uint16_t>(voice, 0x6A) = 1;
        FieldAt<uint16_t>(voice, 0x68) = static_cast<uint16_t>(sampleSize * FieldAt<uint8_t>(voice, 0xC1));
    }
    return result;
}

// =============================================================================
// Reference count guarded by a critical section
// =============================================================================

/** ph_vt3DB0_12_8DB8 @ 0x82448DB8 | size: 0x58 — AddRef; returns the new count */
int32_t ph_vt3DB0_12_8DB8(void* object) {
    void* criticalSection = SubObject(object, 0x90);
    RtlEnterCriticalSection(criticalSection);
    const int32_t count = ++FieldAt<int32_t>(object, 8);
    RtlLeaveCriticalSection(criticalSection);
    return count;
}

/**
 * ph_vt3DB0_13_8E10 @ 0x82448E10 | size: 0x78
 *
 * Release: calls slot 3 of the interface at +4 when the count reaches zero, and
 * then leaves the critical section of the same object.
 */
int32_t ph_vt3DB0_13_8E10(void* object) {
    void* criticalSection = SubObject(object, 0x90);
    RtlEnterCriticalSection(criticalSection);
    const int32_t count = --FieldAt<int32_t>(object, 8);
    if (count == 0) {
        typedef void (*Method)(void*);
        void* interface4 = SubObject(object, 4);
        VirtualSlot<Method>(interface4, 3)(interface4);
    }
    RtlLeaveCriticalSection(criticalSection);
    return count;
}

} // namespace rage
