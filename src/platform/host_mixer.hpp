/**
 * host_mixer.hpp — the mixer that stands for the sound hardware of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Voices as XAudio has them: source voices play packets, submix voices add what is sent to them,
 * the mastering voice is the output. A thread decodes and mixes ahead of the output, which only copies.
 * All functions can be called in any thread. The game's own engine, XACT, runs above this.
 */
#pragma once

#include <cstdint>

#include "platform/sound_source.hpp"

namespace rage {

struct xaudVoice;

constexpr uint32_t kMixerSampleRate = 48000;
constexpr uint32_t kMixerChannels = 6;
constexpr uint32_t kMixerBlockFrames = 256;

/** The volume from one channel of a voice to one channel of the voice it goes to. */
struct MixerRoute {
    uint8_t m_source;
    uint8_t m_destination;
    float   m_volume;
};

/** One voice that a voice goes to. */
struct MixerOutput {
    static constexpr uint32_t kMaxRoutes = 16;

    xaudVoice* m_pVoice;  // null: the mastering voice
    uint32_t   m_routeCount;
    MixerRoute m_routes[kMaxRoutes];
};

constexpr uint32_t kMixerMaxOutputs = 4;

/** Changes the sound of a submix voice or of the mastering voice before it goes on. */
struct MixerEffect {
    virtual ~MixerEffect() = default;
    /** In the thread of the mixer: kMixerBlockFrames samples for each channel, one sample of every channel after the other. */
    virtual void Process(float* samples, uint32_t channelCount) = 0;
};

/** Nothing is mixed while this exists. Only for short changes, and not around the functions below. */
class MixerLock {
public:
    MixerLock();
    ~MixerLock();
    MixerLock(const MixerLock&) = delete;
    MixerLock& operator=(const MixerLock&) = delete;
};

/** Starts the output and the thread; does nothing if they run. */
void mixer_Start();
/** `update` is called about 190 times in a second by a thread of its own, because it may wait for the game. */
void mixer_SetUpdate(void (*update)(void* context), void* context);
/** Returns when the function is not running and will not be called again. Not from a function that `update` may wait for. */
void mixer_ClearUpdate();

/** Null: there are too many voices, or the sound cannot be played. The voice goes to the mastering voice. */
xaudVoice* mixer_CreateSource(SampleFormat format, uint32_t channelCount, uint32_t sampleRate, const PacketEvents& events);
/** The voices of a stage go to those of a later one, or to the mastering voice. */
xaudVoice* mixer_CreateSubmix(uint32_t channelCount, uint32_t stage);
xaudVoice* mixer_GetMastering();
void       mixer_Release(xaudVoice* voice);

/** Null for none. The voice owns it from now on; the former one is deleted. */
void         mixer_SetEffect(xaudVoice* voice, MixerEffect* effect);
MixerEffect* mixer_GetEffect(xaudVoice* voice);

void mixer_SetVolume(xaudVoice* voice, float volume);
void mixer_SetOutputs(xaudVoice* voice, const MixerOutput* outputs, uint32_t count);
/** Changes the volume of one route of one output. */
void mixer_SetRouteVolume(xaudVoice* voice, uint32_t output, uint32_t route, float volume);

// For source voices.
SampleFormat mixer_GetFormat(xaudVoice* voice);
bool mixer_Submit(xaudVoice* voice, const SoundPacket& packet);
void mixer_SetRunning(xaudVoice* voice, bool isRunning);
bool mixer_IsRunning(xaudVoice* voice);
void mixer_EndStream(xaudVoice* voice);
void mixer_ExitLoop(xaudVoice* voice);
/** In octaves. */
void mixer_SetPitch(xaudVoice* voice, float pitch);

}  // namespace rage
