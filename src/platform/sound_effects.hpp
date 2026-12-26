/**
 * sound_effects.hpp — the effects that a voice of the mixer sends its sound through
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The effects themselves are the game's (game/audio/pong_audio_effects.cpp); this creates them
 * and gives them the samples, as XAudio does on the console.
 */
#pragma once

#include <cstdint>
#include <cstdlib>

#include "game/audio/pong_audio_effects.hpp"
#include "platform/host_mixer.hpp"
#include "rage/audio/xact2_types.hpp"

namespace rage {

class SoundEffect final : public MixerEffect {
public:
    /** Gives the types their numbers, in the order of the calls. */
    static void Register(const xaudEffectRegistrations* types);
    /** Null: there is no such type, or it cannot be created. */
    static SoundEffect* Create(uint8_t type, uint32_t channelCount);
    ~SoundEffect() override;
    SoundEffect(const SoundEffect&) = delete;
    SoundEffect& operator=(const SoundEffect&) = delete;

    void Process(float* samples, uint32_t channelCount) override;

    // Under a MixerLock.
    void    Enable(bool isEnabled) { m_isEnabled = isEnabled; }
    int32_t SetParameter(uint8_t index, uint8_t type, const xaudParamValue& value);

private:
    /** Gives the effect its memory, all of it from one block. */
    struct Allocator final : audEffectAllocator {
        ~Allocator() { std::free(m_pMemory); }
        uint32_t AddRef() override { return 1; }
        uint32_t Release() override { return 1; }
        void     Reserve(uint32_t size) override { m_size += size; }
        int32_t  Commit(uint32_t attributes) override;
        uint32_t GetFreeSize() override { return m_size - m_used; }
        void*    Alloc(uint32_t size) override;

        uint8_t* m_pMemory = nullptr;
        uint32_t m_size = 0;
        uint32_t m_used = 0;
    };

    SoundEffect() = default;

    Allocator      m_allocator;
    IXAudioEffect* m_pEffect = nullptr;
    bool           m_isEnabled = true;
    float          m_samples[kEffectMaxChannels * kEffectBlockSamples];    // one channel after the other
};

}  // namespace rage
