/**
 * sound_effects.cpp — the effects that a voice of the mixer sends its sound through
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/sound_effects.hpp"

#include <memory>

#include "rage/audio/xaudio_api.hpp"

namespace rage {
namespace {

constexpr uint32_t kMaxTypes = 16;
constexpr uint32_t kAlignment = 16;

struct EffectType {
    xaudEffectGetSize m_getSize;
    xaudEffectCreate  m_create;
};
EffectType s_types[kMaxTypes];
uint8_t    s_typeCount = 0;

}  // namespace

static_assert(kEffectBlockSamples == kMixerBlockFrames && kEffectMaxChannels == kMixerChannels);

int32_t SoundEffect::Allocator::Commit(uint32_t) {
    m_pMemory = static_cast<uint8_t*>(std::calloc(1, m_size));
    return m_pMemory != nullptr ? kEffectOk : kEffectFail;
}

void* SoundEffect::Allocator::Alloc(uint32_t size) {
    size = (size + kAlignment - 1) & ~(kAlignment - 1);
    if (size > GetFreeSize()) {
        return nullptr;
    }
    void* const pMemory = m_pMemory + m_used;
    m_used += size;
    return pMemory;
}

void SoundEffect::Register(const xaudEffectRegistrations* types) {
    for (uint8_t i = 0; types != nullptr && i < types->m_count && s_typeCount < kMaxTypes; ++i) {
        s_types[s_typeCount] = {types->m_pEntries[i].m_getSize, types->m_pEntries[i].m_create};
        types->m_pEntries[i].m_id = s_typeCount++;
    }
}

SoundEffect* SoundEffect::Create(uint8_t type, uint32_t channelCount) {
    const audEffectFormat format = {0, 0, channelCount, 0};
    uint32_t size = 0;
    if (type >= s_typeCount || s_types[type].m_getSize(&format, &size) < 0) {
        return nullptr;
    }
    std::unique_ptr<SoundEffect> pEffect(new SoundEffect);
    constexpr uint32_t kMaxParts = 8;    // the effect and its buffers, each of them aligned
    pEffect->m_allocator.Reserve(size + kMaxParts * kAlignment);
    if (pEffect->m_allocator.Commit(0) < 0 ||
        s_types[type].m_create(&format, &pEffect->m_allocator, &pEffect->m_pEffect) < 0 || pEffect->m_pEffect == nullptr) {
        return nullptr;
    }
    return pEffect.release();
}

SoundEffect::~SoundEffect() {
    if (m_pEffect != nullptr) {
        m_pEffect->Release();
    }
}

void SoundEffect::Process(float* samples, uint32_t channelCount) {
    if (!m_isEnabled) {
        return;
    }
    for (uint32_t channel = 0; channel < channelCount; ++channel) {
        for (uint32_t i = 0; i < kEffectBlockSamples; ++i) {
            m_samples[channel * kEffectBlockSamples + i] = samples[i * channelCount + channel];
        }
    }
    xaudFrameBuffer frame = {};
    frame.m_block.m_channelCount = static_cast<uint8_t>(channelCount);
    frame.m_block.m_samples = m_samples;
    m_pEffect->Process(&frame);
    for (uint32_t channel = 0; channel < channelCount; ++channel) {
        for (uint32_t i = 0; i < kEffectBlockSamples; ++i) {
            samples[i * channelCount + channel] = m_samples[channel * kEffectBlockSamples + i];
        }
    }
}

int32_t SoundEffect::SetParameter(uint8_t index, uint8_t type, const xaudParamValue& value) {
    audEffectParam parameter = {};
    if (type == kXaudParamFloat) {
        parameter.m_float = value.m_float;
    } else {
        parameter.m_pointer = const_cast<void*>(value.m_pData);
    }
    return m_pEffect->SetParameter(index, type, &parameter);
}

}  // namespace rage
