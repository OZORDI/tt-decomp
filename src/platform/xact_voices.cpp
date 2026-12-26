/**
 * xact_voices.cpp — the voices of XACT, played by the host's mixer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. In the original these three classes give their work to XAudio; here they give it to
 * host_mixer.hpp. Everything above them is the game's own library in src/xdk/xact.
 */
#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360

#include <algorithm>

#include "platform/host_log.h"
#include "platform/host_mixer.hpp"
#include "platform/xact_functions.hpp"
#include "platform/xact_outputs.hpp"
#include "xdk/xact/xact_volumes.hpp"

namespace xact {
namespace {

constexpr uint32_t kRendererTable = 0x82003EA0;
constexpr uint32_t kVoiceTable = 0x82004A50;
constexpr uint32_t kSubmixVoiceTable = 0x82004A88;

constexpr uint32_t kMemTagRenderer = 0x20848029;
constexpr uint32_t kMemTagVoice = 0x2084802A;
constexpr uint32_t kMemTagSubmixVoice = 0x2084802B;

constexpr Result kFail = static_cast<Result>(0x80004005);

constexpr uint32_t kSpeakerOutput = 0;  // of a voice, the second one is the reverb
constexpr uint32_t kReverbOutput = 1;

// ── from the structures of XACT to those of the mixer ───────────────────────

template <typename Report>
void Forward(uint32_t context, Report report) {
    PacketReport data = {};
    data.m_pContext.m_address = context;
    report(&data);
}

const PacketEvents kPacketEvents = {
    [](uint32_t context) { Forward(context, OnPacketPlayed); },
    [](uint32_t context) { Forward(context, OnPacketLooped); },
};

void SetRoutes(rage::MixerOutput& output, const ChannelMap* map) {
    output.m_routeCount = map != nullptr ? std::min<uint32_t>(map->m_count, rage::MixerOutput::kMaxRoutes) : 0;
    for (uint32_t i = 0; i < output.m_routeCount; ++i) {
        const ChannelMapEntry& entry = map->m_pEntries[i];
        output.m_routes[i] = {entry.m_source, entry.m_destination, entry.m_volume};
    }
}

Result SetVolumes(rage::xaudVoice* voice, uint32_t output, const ChannelVolumes* volumes) {
    for (uint32_t i = 0; i < volumes->m_count; ++i) {
        const ChannelVolumeEntry& entry = volumes->m_pEntries[i];
        rage::mixer_SetRouteVolume(voice, output, entry.m_channel, entry.m_volume);
    }
    return kOk;
}

// ── Voice ───────────────────────────────────────────────────────────────────

Result GetVoiceState(Voice* voice, int32_t* isStopped) {
    *isStopped = rage::mixer_IsRunning(voice->m_pVoice) ? 0 : 1;
    return kOk;
}

Result SetVoiceVolume(Voice* voice, float volume) {
    rage::mixer_SetVolume(voice->m_pVoice, volume);
    return kOk;
}

Result SetVoicePitch(Voice* voice, float pitch) {
    rage::mixer_SetPitch(voice->m_pVoice, pitch);
    return kOk;
}

Result SubmitVoiceBuffer(Voice* voice, const WaveBuffer* buffer, int32_t isLast) {
    const WaveLoop& loop = buffer->m_loops[0];    // a wave of one or two channels has one stream
    const bool isXma = rage::mixer_GetFormat(voice->m_pVoice) == SampleFormat::kXma;
    SoundPacket packet = {};
    packet.m_pData = FromGuest<const uint8_t>(buffer->m_pData);
    packet.m_byteCount = buffer->m_byteCount;
    packet.m_loopCount =
        buffer->m_loopCount == kLoopForever ? SoundPacket::kLoopForever : static_cast<int32_t>(buffer->m_loopCount);
    packet.m_loop = {loop.m_start, isXma ? loop.m_length : loop.m_start + loop.m_length, loop.m_subframeEnd,
                     loop.m_subframeSkip};
    packet.m_context = buffer->m_pContext;
    packet.m_isLast = isLast != 0;
    return rage::mixer_Submit(voice->m_pVoice, packet) ? kOk : kFail;
}

Result StartVoice(Voice* voice) {
    rage::mixer_SetRunning(voice->m_pVoice, true);
    return kOk;
}

/** The packets and the place in them stay. */
Result StopVoice(Voice* voice, int32_t /*immediate*/) {
    rage::mixer_SetRunning(voice->m_pVoice, false);
    return kOk;
}

Result EndVoiceStream(Voice* voice) {
    rage::mixer_EndStream(voice->m_pVoice);
    return kOk;
}

Result SetVoiceOutputs(Voice* voice, const ChannelMatrix* matrix) {
    const auto* const list = reinterpret_cast<const VoiceOutputs*>(matrix);
    rage::MixerOutput outputs[rage::kMixerMaxOutputs] = {};
    const uint32_t count = std::min<uint32_t>(list->m_count, rage::kMixerMaxOutputs);
    for (uint32_t i = 0; i < count; ++i) {
        outputs[i].m_pVoice = list->m_pOutputs[i].m_pVoice;
        SetRoutes(outputs[i], list->m_pOutputs[i].m_pMap);
    }
    rage::mixer_SetOutputs(voice->m_pVoice, outputs, count);
    return kOk;
}

Result SetVoiceChannelMap(Voice* voice, const ChannelVolumes* map) {
    rage::MixerOutput output = {};
    SetRoutes(output, reinterpret_cast<const ChannelMap*>(map));
    rage::mixer_SetOutputs(voice->m_pVoice, &output, 1);
    return kOk;
}

Result UpdateVoiceOutputs(Voice* voice, const ChannelMatrix* matrix) {
    for (uint32_t i = 0; i < matrix->m_count; ++i) {
        const ChannelMatrixEntry& entry = matrix->m_pEntries[i];
        SetVolumes(voice->m_pVoice, entry.m_channel, entry.m_pVolumes);
    }
    return kOk;
}

Result SetVoiceChannelVolumes(Voice* voice, const ChannelVolumes* volumes) {
    return SetVolumes(voice->m_pVoice, kSpeakerOutput, volumes);
}

Result SetVoiceReverbSend(Voice* voice, const float* volumes, int32_t /*count*/) {
    constexpr uint32_t kReverbChannels = 2;
    for (uint32_t i = 0; i < kReverbChannels; ++i) {
        rage::mixer_SetRouteVolume(voice->m_pVoice, kReverbOutput, i, volumes[0]);
    }
    return kOk;
}

Result ExitVoiceLoop(Voice* voice) {
    rage::mixer_ExitLoop(voice->m_pVoice);
    return kOk;
}

Voice* DeleteVoiceObject(Voice* voice, uint32_t flags) {
    rage::mixer_Release(voice->m_pVoice);
    voice->m_pVoice = nullptr;
    if ((flags & 1) != 0) {
        XMemFree(voice, kMemTagVoice);
    }
    return voice;
}

// ── SubmixVoice ─────────────────────────────────────────────────────────────

/** XACT's own reverb. Never called with the game's files: pong.xgs has no preset for it. The reverb of a match is that of
 *  the sound driver, see xaudReverb_Create. */
Result SetReverbParameters(SubmixVoice*, const uint32_t* /*parameters*/) {
    HOST_NOT_IMPLEMENTED("the reverb of the sounds");
    return kOk;
}

rage::xaudVoice* GetSubmix(SubmixVoice* reverb) { return reverb->m_pVoice; }

SubmixVoice* DeleteSubmixObject(SubmixVoice* reverb, uint32_t flags) {
    rage::mixer_Release(reverb->m_pVoice);
    reverb->m_pVoice = nullptr;
    if ((flags & 1) != 0) {
        XMemFree(reverb, kMemTagSubmixVoice);
    }
    return reverb;
}

// ── Renderer ────────────────────────────────────────────────────────────────

SampleFormat GetSampleFormat(uint32_t format) {
    if ((format & 1) != 0) {
        return SampleFormat::kXma;
    }
    return (format >> 31) != 0 ? SampleFormat::kPcm16 : SampleFormat::kPcm8;
}

Result CreateVoice(Renderer* renderer, const uint32_t* format, uint32_t /*packetCount*/, int32_t /*isMusic*/,
                   SubmixVoice* const* reverbs, const float* reverbSends, int32_t reverbCount, GuestPtr<Voice>* result) {
    const uint32_t channelCount = *format >> 1 & 7;
    const uint32_t sampleRate = *format >> 4 & 0x7FFFFFF;
    auto* const voice = static_cast<Voice*>(XMemAlloc(sizeof(Voice), kMemTagVoice));
    if (voice == nullptr) {
        return kOutOfMemory;
    }
    voice->m_vtable = kVoiceTable;
    voice->m_pVoice = rage::mixer_CreateSource(GetSampleFormat(*format), channelCount, sampleRate, kPacketEvents);
    if (voice->m_pVoice == nullptr) {
        XMemFree(voice, kMemTagVoice);
        return kFail;
    }
    if (reverbCount != 0 && reverbs[0] != nullptr) {
        rage::MixerOutput outputs[2] = {};
        outputs[kReverbOutput].m_pVoice = reverbs[0]->m_pVoice;
        rage::mixer_SetOutputs(voice->m_pVoice, outputs, 2);
        SetVoiceReverbSend(voice, reverbSends, reverbCount);
    }
    renderer->m_voices.PushBack(voice);
    *result = voice;
    return kOk;
}

Result CreateReverb(Renderer* renderer, GuestPtr<SubmixVoice>* result) {
    auto* const reverb = static_cast<SubmixVoice*>(XMemAlloc(sizeof(SubmixVoice), kMemTagSubmixVoice));
    if (reverb == nullptr) {
        return kOutOfMemory;
    }
    reverb->m_vtable = kSubmixVoiceTable;
    reverb->m_pVoice = rage::mixer_CreateSubmix(2, 1);
    if (reverb->m_pVoice == nullptr) {
        XMemFree(reverb, kMemTagSubmixVoice);
        return kFail;
    }
    // Without the effect this voice would repeat the sound itself.
    rage::mixer_SetVolume(reverb->m_pVoice, 0.0f);
    renderer->m_reverbs.PushBack(reverb);
    *result = reverb;
    return kOk;
}

void Forget(ObserverList& list, const void* object) {
    ObserverNode* const node = list.Find(object);
    if (node != nullptr) {
        list.Remove(node);
    }
}

void DeleteVoice(Renderer* renderer, Voice* voice) {
    if (voice != nullptr) {
        Forget(renderer->m_voices, voice);
        CallSlot(voice, kVoiceDelete, 1u);
    }
}

void DeleteReverb(Renderer* renderer, SubmixVoice* reverb) {
    if (reverb != nullptr) {
        Forget(renderer->m_reverbs, reverb);
        CallSlot(reverb, kSubmixDelete, 1u);
    }
}

Renderer* DeleteRenderer(Renderer* renderer, uint32_t flags) {
    renderer->m_reverbs.Destroy();
    renderer->m_voices.Destroy();
    if ((flags & 1) != 0) {
        XMemFree(renderer, kMemTagRenderer);
    }
    return renderer;
}

Result DestroyRenderer(Renderer* renderer) {
    while (renderer->m_voices.m_pHead != nullptr) {
        DeleteVoice(renderer, FromGuest<Voice>(renderer->m_voices.m_pHead->m_pObject.m_address));
    }
    while (renderer->m_reverbs.m_pHead != nullptr) {
        DeleteReverb(renderer, FromGuest<SubmixVoice>(renderer->m_reverbs.m_pHead->m_pObject.m_address));
    }
    CallSlot(renderer, kRendererDelete, 1u);
    return kOk;
}

}  // namespace

// ── the tables ──────────────────────────────────────────────────────────────

void* const kRendererFunctions[] = {
    Entry<DestroyRenderer>(), Entry<CreateVoice>(), Entry<CreateReverb>(), Entry<DeleteVoice>(), Entry<DeleteReverb>(),
    Entry<DeleteRenderer>(),
};

void* const kVoiceFunctions[] = {
    Entry<GetVoiceState>(), Entry<SetVoiceVolume>(), Entry<SetVoicePitch>(), Entry<SubmitVoiceBuffer>(),
    Entry<StartVoice>(), Entry<StopVoice>(), Entry<EndVoiceStream>(), Entry<SetVoiceOutputs>(),
    Entry<SetVoiceChannelMap>(), Entry<UpdateVoiceOutputs>(), Entry<SetVoiceChannelVolumes>(),
    Entry<SetVoiceReverbSend>(), Entry<ExitVoiceLoop>(), Entry<DeleteVoiceObject>(),
};

void* const kSubmixVoiceFunctions[] = {
    Entry<SetReverbParameters>(), Entry<GetSubmix>(), Entry<DeleteSubmixObject>(),
};

/** In the original @ 0x8244C630. */
Result CreateRenderer(uint32_t /*reserved*/, Engine* engine, int32_t /*hasReverb*/, GuestPtr<Renderer>* result) {
    auto* const renderer = static_cast<Renderer*>(XMemAlloc(sizeof(Renderer), kMemTagRenderer));
    if (renderer == nullptr) {
        return kOutOfMemory;
    }
    renderer->m_vtable = kRendererTable;
    renderer->m_pEngine = engine;
    renderer->m_callback = 0;
    renderer->m_voices.Construct();
    renderer->m_reverbs.Construct();
    rage::mixer_Start();
    *result = renderer;
    return kOk;
}

}  // namespace xact

#endif  // !TT_PLATFORM_XBOX360
