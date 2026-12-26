/**
 * host_mixer.cpp — the mixer that stands for the sound hardware of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The voices are in a fixed table: other structures keep their 32-bit addresses, and the thread
 * of the mixer needs no memory while it works.
 */
#include "platform/host_mixer.hpp"

#include <pthread.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "platform/host_audio.h"

namespace rage {
namespace {

constexpr uint32_t kBlockFrames = kMixerBlockFrames;
constexpr uint32_t kMaxVoices = 256;
constexpr float    kMaxPitch = 2.0f;    // octaves, as XACT asks for
constexpr float    kMaxRatio = 8.0f;    // of the rate of a source to that of the output

enum class VoiceKind : uint8_t { kFree, kSource, kSubmix, kMastering };

}  // namespace

struct xaudVoice {
    VoiceKind m_kind;
    bool      m_isRunning;
    bool      m_isNew;         // the volumes do not glide in the first block
    uint32_t  m_channelCount;
    uint32_t  m_stage;
    float     m_volume;
    uint32_t  m_outputCount;
    MixerOutput m_outputs[kMixerMaxOutputs];
    float     m_heardVolumes[kMixerMaxOutputs][MixerOutput::kMaxRoutes];  // at the end of the last block

    // Sources: the samples around the place between two of them that is heard next.
    SoundSource m_source;
    float     m_pitch;
    float     m_history[4][SoundSource::kMaxChannels];
    double    m_fraction;
    uint32_t  m_silentReads;   // after the end, until the history is empty

    // Submixes and the mastering voice.
    MixerEffect* m_pEffect;
    float     m_bus[kBlockFrames * kMixerChannels];
};

namespace {

// ── the way to the output ───────────────────────────────────────────────────

/** One thread writes, one reads. */
class Ring {
public:
    static constexpr uint32_t kFrames = 4096;    // a power of two

    uint32_t GetFill() const { return m_written.load(std::memory_order_acquire) - m_read.load(std::memory_order_acquire); }

    void Write(const float* frames, uint32_t count) {
        const uint32_t written = m_written.load(std::memory_order_relaxed);
        for (uint32_t i = 0; i < count; ++i) {
            std::memcpy(m_frames[(written + i) % kFrames], frames + i * kMixerChannels, sizeof(m_frames[0]));
        }
        m_written.store(written + count, std::memory_order_release);
    }

    /** Silence for what is not there yet. */
    void Read(float* frames, uint32_t count) {
        const uint32_t read = m_read.load(std::memory_order_relaxed);
        const uint32_t ready = std::min(count, m_written.load(std::memory_order_acquire) - read);
        for (uint32_t i = 0; i < ready; ++i) {
            std::memcpy(frames + i * kMixerChannels, m_frames[(read + i) % kFrames], sizeof(m_frames[0]));
        }
        std::memset(frames + ready * kMixerChannels, 0, (count - ready) * sizeof(m_frames[0]));
        m_read.store(read + ready, std::memory_order_release);
        if (read + ready != 0) {    // not before the first samples are there
            m_missing.fetch_add(count - ready, std::memory_order_relaxed);
        }
        m_largestRead.store(std::max(count, m_largestRead.load(std::memory_order_relaxed)), std::memory_order_relaxed);
    }

    uint32_t GetLargestRead() const { return m_largestRead.load(std::memory_order_relaxed); }
    uint32_t TakeMissing() { return m_missing.exchange(0, std::memory_order_relaxed); }

private:
    float                 m_frames[kFrames][kMixerChannels];
    std::atomic<uint32_t> m_written{0};
    std::atomic<uint32_t> m_read{0};
    std::atomic<uint32_t> m_missing{0};
    std::atomic<uint32_t> m_largestRead{0};
};

/**
 * Writes the output to a file, for checks without ears: TT_SOUND_FILE, and TT_SOUND_SECONDS for its length. The output
 * itself is silent then. The mixer only copies into memory, because it cannot wait for a disk.
 */
class Recorder {
public:
    void Open() {
        const char* const path = std::getenv("TT_SOUND_FILE");
        m_pFile = path != nullptr ? std::fopen(path, "wb") : nullptr;
        if (m_pFile != nullptr) {
            constexpr uint32_t kUsualSeconds = 60;
            const char* const seconds = std::getenv("TT_SOUND_SECONDS");
            m_samples.resize((seconds != nullptr ? std::strtoul(seconds, nullptr, 10) : kUsualSeconds) * kMixerSampleRate *
                             kMixerChannels);
            m_end = m_samples.size();
        }
    }

    /** In the thread of the mixer. */
    void Add(const float* samples, size_t count) {
        const size_t recorded = m_recorded.load(std::memory_order_relaxed);
        count = std::min(count, m_end.load(std::memory_order_acquire) - recorded);
        std::copy_n(samples, count, m_samples.data() + recorded);
        m_recorded.store(recorded + count, std::memory_order_release);
    }

    /** In another thread: writes what is new, once in a second. The file can be read at any time. */
    void Save() {
        const size_t recorded = m_recorded.load(std::memory_order_acquire);
        if (m_pFile == nullptr || recorded == m_saved ||
            (recorded - m_saved < kMixerSampleRate * kMixerChannels && recorded != m_samples.size())) {
            return;
        }
        WriteHeader(static_cast<uint32_t>(recorded * sizeof(float)));
        std::fwrite(m_samples.data() + m_saved, sizeof(float), recorded - m_saved, m_pFile);
        std::fflush(m_pFile);
        m_saved = recorded;
    }

private:
    void Put(uint32_t value, uint32_t size) {
        for (uint32_t i = 0; i < size; ++i) {
            std::fputc(static_cast<int>(value >> (8 * i) & 0xFF), m_pFile);
        }
    }

    void WriteHeader(uint32_t dataSize) {
        constexpr uint32_t kFormatFloat = 3, kFormatSize = 16, kMomentSize = sizeof(float) * kMixerChannels;
        std::fseek(m_pFile, 0, SEEK_SET);
        std::fputs("RIFF", m_pFile);
        Put(dataSize + 36, 4);
        std::fputs("WAVEfmt ", m_pFile);
        Put(kFormatSize, 4);
        Put(kFormatFloat, 2);
        Put(kMixerChannels, 2);
        Put(kMixerSampleRate, 4);
        Put(kMixerSampleRate * kMomentSize, 4);
        Put(kMomentSize, 2);
        Put(32, 2);
        std::fputs("data", m_pFile);
        Put(dataSize, 4);
        std::fseek(m_pFile, 0, SEEK_END);
    }

    std::FILE*          m_pFile = nullptr;
    std::vector<float>  m_samples;
    std::atomic<size_t> m_end{0};         // 0: nothing is recorded
    std::atomic<size_t> m_recorded{0};
    size_t              m_saved = 0;
};

class Lock {
public:
    explicit Lock(pthread_mutex_t& mutex) : m_mutex(mutex) { pthread_mutex_lock(&m_mutex); }
    ~Lock() { pthread_mutex_unlock(&m_mutex); }
    Lock(const Lock&) = delete;
    Lock& operator=(const Lock&) = delete;

private:
    pthread_mutex_t& m_mutex;
};

struct Mixer {
    pthread_mutex_t m_mutex = PTHREAD_MUTEX_INITIALIZER;          // for the voices
    pthread_mutex_t m_updateMutex = PTHREAD_MUTEX_INITIALIZER;    // held while the update runs
    void          (*m_update)(void*) = nullptr;
    void*           m_updateContext = nullptr;
    bool            m_isStarted = false;
    bool            m_hasOutput = false;
    Ring            m_ring;
    Recorder        m_recorder;
};

Mixer     s_mixer;
xaudVoice s_masteringVoice;
xaudVoice s_voices[kMaxVoices];
float     s_block[kBlockFrames * kMixerChannels];    // for a source, only for the thread of the mixer

// ── mixing ──────────────────────────────────────────────────────────────────

/** The curve through four samples that goes through the two in the middle. */
float Interpolate(float before, float first, float second, float after, float x) {
    const float slope = 0.5f * (second - before);
    const float bend = before - 2.5f * first + 2.0f * second - 0.5f * after;
    const float twist = 0.5f * (after - before) + 1.5f * (first - second);
    return ((twist * x + bend) * x + slope) * x + first;
}

/** Moves on by one sample of the source. */
void Advance(xaudVoice& voice) {
    std::memmove(voice.m_history[0], voice.m_history[1], sizeof(voice.m_history[0]) * 3);
    if (voice.m_source.Read(voice.m_history[3], 1) == 0) {
        std::memset(voice.m_history[3], 0, sizeof(voice.m_history[3]));
        voice.m_silentReads++;
    } else {
        voice.m_silentReads = 0;
    }
}

/** Fills s_block with the next block of a source voice, at the rate of the output. */
void RenderSource(xaudVoice& voice) {
    const float ratio = voice.m_source.GetSampleRate() * std::exp2(voice.m_pitch) / kMixerSampleRate;
    const double step = std::min(ratio, kMaxRatio);
    const uint32_t channelCount = voice.m_channelCount;
    for (uint32_t i = 0; i < kBlockFrames; ++i) {
        for (uint32_t channel = 0; channel < channelCount; ++channel) {
            s_block[i * channelCount + channel] =
                Interpolate(voice.m_history[0][channel], voice.m_history[1][channel], voice.m_history[2][channel],
                            voice.m_history[3][channel], static_cast<float>(voice.m_fraction));
        }
        voice.m_fraction += step;
        while (voice.m_fraction >= 1.0) {
            voice.m_fraction -= 1.0;
            Advance(voice);
        }
    }
    constexpr uint32_t kHistoryLength = 4;
    if (voice.m_source.IsFinished() && voice.m_silentReads >= kHistoryLength) {
        voice.m_isRunning = false;
    }
}

/** Adds a block to the voices that it goes to. A changed volume glides over the block, which avoids a click. */
void Send(xaudVoice& voice, const float* block) {
    for (uint32_t i = 0; i < voice.m_outputCount; ++i) {
        const MixerOutput& output = voice.m_outputs[i];
        xaudVoice& target = output.m_pVoice != nullptr ? *output.m_pVoice : s_masteringVoice;
        for (uint32_t j = 0; j < output.m_routeCount; ++j) {
            const MixerRoute& route = output.m_routes[j];
            const float wanted = route.m_volume * voice.m_volume;
            float& heard = voice.m_heardVolumes[i][j];
            float volume = voice.m_isNew ? wanted : heard;
            const float step = (wanted - volume) / kBlockFrames;
            heard = wanted;
            if (route.m_source >= voice.m_channelCount || route.m_destination >= target.m_channelCount ||
                (volume == 0.0f && step == 0.0f)) {
                continue;
            }
            const float* source = block + route.m_source;
            float* destination = target.m_bus + route.m_destination;
            for (uint32_t k = 0; k < kBlockFrames; ++k) {
                volume += step;
                *destination += *source * volume;
                source += voice.m_channelCount;
                destination += target.m_channelCount;
            }
        }
    }
    voice.m_isNew = false;
}

void ApplyEffect(xaudVoice& voice) {
    if (voice.m_pEffect != nullptr) {
        voice.m_pEffect->Process(voice.m_bus, voice.m_channelCount);
    }
}

/** Mixes the next block into the mastering voice. */
void MixBlock() {
    Lock lock(s_mixer.m_mutex);
    std::memset(s_masteringVoice.m_bus, 0, sizeof(s_masteringVoice.m_bus));
    uint32_t stageCount = 0;
    for (xaudVoice& voice : s_voices) {
        if (voice.m_kind == VoiceKind::kSubmix) {
            std::memset(voice.m_bus, 0, sizeof(voice.m_bus));
            stageCount = std::max(stageCount, voice.m_stage + 1);
        }
    }
    for (xaudVoice& voice : s_voices) {
        if (voice.m_kind == VoiceKind::kSource && voice.m_isRunning) {
            RenderSource(voice);
            Send(voice, s_block);
        }
    }
    for (uint32_t stage = 0; stage < stageCount; ++stage) {
        for (xaudVoice& voice : s_voices) {
            if (voice.m_kind == VoiceKind::kSubmix && voice.m_stage == stage) {
                ApplyEffect(voice);
                Send(voice, voice.m_bus);
            }
        }
    }
    ApplyEffect(s_masteringVoice);
    for (float& sample : s_masteringVoice.m_bus) {
        sample *= s_masteringVoice.m_volume;
    }
}

/** In the thread of the output. */
void FillOutput(void*, float* samples, uint32_t frameCount) {
    s_mixer.m_ring.Read(samples, frameCount);
}

void ReportMissing() {
    const uint32_t missing = s_mixer.m_ring.TakeMissing();
    if (missing != 0) {
        std::fprintf(stderr, "[host] sound: %u samples came too late\n", missing);
    }
}

/** How far ahead of the output the mixer works: what the output takes at a time, and some for the clock. */
uint32_t GetWantedFill() {
    constexpr uint32_t kReserve = 1024;    // 21 ms
    return std::min(s_mixer.m_ring.GetLargestRead() + kReserve, Ring::kFrames - kBlockFrames);
}

void Pause(uint32_t microseconds) {
    const timespec time = {0, static_cast<long>(microseconds) * 1000};
    nanosleep(&time, nullptr);
}

void SetThreadName([[maybe_unused]] const char* name) {
#if defined(__APPLE__)
    pthread_setname_np(name);
#endif
}

/** The update waits for locks of the game, for example while a bank is loaded. The mixer must not wait for them. */
void* RunUpdates(void*) {
    constexpr uint32_t kUpdateMicroseconds = 5000;
    SetThreadName("sound update");
#if defined(__APPLE__)
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
    for (;;) {
        {
            Lock lock(s_mixer.m_updateMutex);
            if (s_mixer.m_update != nullptr) {
                s_mixer.m_update(s_mixer.m_updateContext);
            }
        }
        s_mixer.m_recorder.Save();
        Pause(kUpdateMicroseconds);
    }
    return nullptr;
}

void* RunMixer(void*) {
    SetThreadName("sound mixer");
    constexpr uint32_t kBlockMicroseconds = kBlockFrames * 1000000ull / kMixerSampleRate;
    hostAudio_SetThreadPriority(kBlockMicroseconds);
    timespec next;
    clock_gettime(CLOCK_MONOTONIC, &next);
    for (;;) {
        if (s_mixer.m_hasOutput) {
            while (s_mixer.m_ring.GetFill() >= GetWantedFill()) {
                Pause(kBlockMicroseconds / 4);
            }
        } else {
            // Nobody asks for samples: the clock says when a block is due.
            next.tv_nsec += static_cast<long>(kBlockMicroseconds) * 1000;
            if (next.tv_nsec >= 1000000000) {
                next.tv_nsec -= 1000000000;
                ++next.tv_sec;
            }
            timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            const int64_t left = (next.tv_sec - now.tv_sec) * 1000000ll + (next.tv_nsec - now.tv_nsec) / 1000;
            if (left > 0) {
                Pause(static_cast<uint32_t>(left));
            }
        }
        MixBlock();
        s_mixer.m_recorder.Add(s_masteringVoice.m_bus, kBlockFrames * kMixerChannels);
        if (s_mixer.m_hasOutput) {
            s_mixer.m_ring.Write(s_masteringVoice.m_bus, kBlockFrames);
            ReportMissing();
        }
    }
    return nullptr;
}

// ── voices ──────────────────────────────────────────────────────────────────

/** Each channel to the one with the same number; one channel to both sides. */
void SetDefaultRoutes(MixerOutput& output, uint32_t channelCount) {
    if (channelCount == 1) {
        output.m_routeCount = 2;
        output.m_routes[0] = {0, 0, 1.0f};
        output.m_routes[1] = {0, 1, 1.0f};
        return;
    }
    output.m_routeCount = channelCount;
    for (uint32_t i = 0; i < channelCount; ++i) {
        output.m_routes[i] = {static_cast<uint8_t>(i), static_cast<uint8_t>(i), 1.0f};
    }
}

/** Under the lock. */
xaudVoice* NewVoice(VoiceKind kind, uint32_t channelCount) {
    for (xaudVoice& voice : s_voices) {
        if (voice.m_kind == VoiceKind::kFree) {
            voice = {};
            voice.m_kind = kind;
            voice.m_isNew = true;
            voice.m_channelCount = channelCount;
            voice.m_volume = 1.0f;
            voice.m_outputCount = 1;
            SetDefaultRoutes(voice.m_outputs[0], channelCount);
            return &voice;
        }
    }
    std::fprintf(stderr, "[host] sound: more than %u voices\n", kMaxVoices);
    return nullptr;
}

}  // namespace

void mixer_Start() {
    {
        Lock lock(s_mixer.m_mutex);
        if (s_mixer.m_isStarted) {
            return;
        }
        s_mixer.m_isStarted = true;
        s_masteringVoice.m_kind = VoiceKind::kMastering;
        s_masteringVoice.m_channelCount = kMixerChannels;
        s_masteringVoice.m_volume = 1.0f;
    }
    if (!hostXma_IsAvailable()) {
        std::fprintf(stderr, "[host] ALMOST ALL SOUNDS AND THE MUSIC WILL BE SILENT: this program was built without libavcodec, "
                             "the decoder for XMA. See docs/PLATFORMS.md\n");
    }
    s_mixer.m_recorder.Open();
    s_mixer.m_hasOutput = hostAudio_Open(HOST_AUDIO_GAME, kMixerSampleRate, kMixerChannels, FillOutput, nullptr);
    for (void* (*const run)(void*) : {RunMixer, RunUpdates}) {
        pthread_t thread;
        if (pthread_create(&thread, nullptr, run, nullptr) == 0) {
            pthread_detach(thread);
        }
    }
}

void mixer_SetUpdate(void (*update)(void* context), void* context) {
    Lock lock(s_mixer.m_updateMutex);
    s_mixer.m_update = update;
    s_mixer.m_updateContext = context;
}

void mixer_ClearUpdate() {
    mixer_SetUpdate(nullptr, nullptr);
}

xaudVoice* mixer_CreateSource(SampleFormat format, uint32_t channelCount, uint32_t sampleRate, const PacketEvents& events) {
    SoundSource source = {};
    if (!source.Open(format, channelCount, sampleRate, events)) {
        return nullptr;
    }
    Lock lock(s_mixer.m_mutex);
    xaudVoice* const voice = NewVoice(VoiceKind::kSource, channelCount);
    if (voice != nullptr) {
        voice->m_source = source;
    } else {
        source.Close();
    }
    return voice;
}

xaudVoice* mixer_CreateSubmix(uint32_t channelCount, uint32_t stage) {
    if (channelCount == 0 || channelCount > kMixerChannels) {
        return nullptr;
    }
    Lock lock(s_mixer.m_mutex);
    xaudVoice* const voice = NewVoice(VoiceKind::kSubmix, channelCount);
    if (voice != nullptr) {
        voice->m_stage = stage;
    }
    return voice;
}

xaudVoice* mixer_GetMastering() {
    return &s_masteringVoice;
}

void mixer_Release(xaudVoice* voice) {
    if (voice == nullptr || voice == &s_masteringVoice) {
        return;
    }
    mixer_SetEffect(voice, nullptr);
    Lock lock(s_mixer.m_mutex);
    if (voice->m_kind == VoiceKind::kSource) {
        voice->m_source.Close();
    } else {
        for (xaudVoice& other : s_voices) {
            for (uint32_t i = 0; i < other.m_outputCount; ++i) {
                if (other.m_outputs[i].m_pVoice == voice) {
                    other.m_outputs[i].m_pVoice = nullptr;
                    other.m_outputs[i].m_routeCount = 0;    // not to the mastering voice instead
                }
            }
        }
    }
    voice->m_outputCount = 0;
    voice->m_kind = VoiceKind::kFree;
}

void mixer_SetEffect(xaudVoice* voice, MixerEffect* effect) {
    {
        Lock lock(s_mixer.m_mutex);
        std::swap(voice->m_pEffect, effect);
    }
    delete effect;
}

MixerEffect* mixer_GetEffect(xaudVoice* voice) {
    return voice->m_pEffect;
}

MixerLock::MixerLock() { pthread_mutex_lock(&s_mixer.m_mutex); }
MixerLock::~MixerLock() { pthread_mutex_unlock(&s_mixer.m_mutex); }

void mixer_SetVolume(xaudVoice* voice, float volume) {
    Lock lock(s_mixer.m_mutex);
    voice->m_volume = volume;
}

void mixer_SetOutputs(xaudVoice* voice, const MixerOutput* outputs, uint32_t count) {
    Lock lock(s_mixer.m_mutex);
    voice->m_outputCount = std::min(count, kMixerMaxOutputs);
    for (uint32_t i = 0; i < voice->m_outputCount; ++i) {
        voice->m_outputs[i] = outputs[i];
        if (outputs[i].m_routeCount == 0) {
            SetDefaultRoutes(voice->m_outputs[i], voice->m_channelCount);
        }
    }
}

void mixer_SetRouteVolume(xaudVoice* voice, uint32_t output, uint32_t route, float volume) {
    Lock lock(s_mixer.m_mutex);
    if (output < voice->m_outputCount && route < voice->m_outputs[output].m_routeCount) {
        voice->m_outputs[output].m_routes[route].m_volume = volume;
    }
}

SampleFormat mixer_GetFormat(xaudVoice* voice) {
    return voice->m_source.GetFormat();
}

bool mixer_Submit(xaudVoice* voice, const SoundPacket& packet) {
    Lock lock(s_mixer.m_mutex);
    return voice->m_source.Submit(packet);
}

void mixer_SetRunning(xaudVoice* voice, bool isRunning) {
    Lock lock(s_mixer.m_mutex);
    voice->m_isRunning = isRunning;
}

bool mixer_IsRunning(xaudVoice* voice) {
    Lock lock(s_mixer.m_mutex);
    return voice->m_isRunning;
}

void mixer_EndStream(xaudVoice* voice) {
    Lock lock(s_mixer.m_mutex);
    voice->m_source.EndStream();
}

void mixer_ExitLoop(xaudVoice* voice) {
    Lock lock(s_mixer.m_mutex);
    voice->m_source.ExitLoop();
}

void mixer_SetPitch(xaudVoice* voice, float pitch) {
    Lock lock(s_mixer.m_mutex);
    voice->m_pitch = std::clamp(pitch, -kMaxPitch, kMaxPitch);
}

}  // namespace rage
