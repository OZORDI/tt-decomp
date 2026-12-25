/**
 * xact2_sound.cpp — sound effects and streams of the mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "xact2_sound.hpp"

#include "xact2_system.hpp"

#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
[[noreturn]] void rage_FatalError(const char* format, ...);  // @ 0x823DA138

namespace rage {

x3dListener g_xact2Listener;
xact2Sound* g_apXact2Sfx[kXact2NumSfx];
xact2Sound* g_apXact2Streams[kXact2NumStreams];

// Angle of the only source channel of every sound.
static float s_aChannelAzimuths[1];  // @ 0x82606480

// Cues that were replaced while they were still playing; they are destroyed once they have stopped.
struct StoppingCues {
    xactCue* m_apCues[32];
    int32_t  m_count;  // +0x80
};
static StoppingCues s_stoppingCues;  // @ 0x826197F8

static constexpr int32_t kOutOfMemory = static_cast<int32_t>(0x8007000E);

// ── Pan tables ───────────────────────────────────────────────────────────────────────────────────────────────────────
// Speakers: 0 left, 1 right, 2 center, 3 low frequency, 4 rear left, 5 rear right.

static const xaudChannelMapEntry s_aPanEntries[][kSpeakerChannels] = {  // @ 0x825C7CAC
    // 3D sounds, before the first update
    {{0, 0, 0.0f}, {0, 1, 0.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // center
    {{0, 0, 0.0f}, {0, 1, 0.0f}, {0, 2, 1.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // center and low frequency
    {{0, 0, 0.0f}, {0, 1, 0.0f}, {0, 2, 1.0f}, {0, 3, 1.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // low frequency
    {{0, 0, 0.0f}, {0, 1, 0.0f}, {0, 2, 0.0f}, {0, 3, 1.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // all but center
    {{0, 0, 1.0f}, {1, 1, 1.0f}, {0, 3, 1.0f}, {1, 3, 1.0f}, {0, 4, 1.0f}, {1, 5, 1.0f}},
    // all but center, less in the rear
    {{0, 0, 1.0f}, {1, 1, 1.0f}, {0, 3, 0.5f}, {1, 3, 0.5f}, {0, 4, 0.5f}, {1, 5, 0.5f}},
    // front, rear at half volume
    {{0, 0, 1.0f}, {1, 1, 1.0f}, {0, 3, 0.0f}, {1, 3, 0.0f}, {0, 4, 0.5f}, {1, 5, 0.5f}},
    // rear, front at half volume
    {{0, 0, 0.5f}, {1, 1, 0.5f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 1.0f}, {1, 5, 1.0f}},
    // front
    {{0, 0, 1.0f}, {1, 1, 1.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // front, from one channel
    {{0, 0, 1.0f}, {0, 1, 1.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // front and low frequency
    {{0, 0, 1.0f}, {1, 1, 1.0f}, {0, 3, 0.5f}, {1, 3, 0.5f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // front at half volume
    {{0, 0, 0.5f}, {1, 1, 0.5f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {0, 5, 0.0f}},
    // rear
    {{0, 0, 0.0f}, {1, 1, 0.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 1.0f}, {1, 5, 1.0f}},
    // rear and low frequency
    {{0, 0, 0.0f}, {1, 1, 0.0f}, {0, 3, 0.5f}, {1, 3, 0.5f}, {0, 4, 1.0f}, {1, 5, 1.0f}},
    // rear at half volume
    {{0, 0, 0.0f}, {1, 1, 0.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.5f}, {1, 5, 0.5f}},
    // left
    {{0, 0, 0.7071f}, {0, 1, 0.0f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {1, 4, 1.0f}, {0, 5, 0.0f}},
    // right
    {{0, 0, 0.0f}, {0, 1, 0.7071f}, {0, 2, 0.0f}, {0, 3, 0.0f}, {0, 4, 0.0f}, {1, 5, 1.0f}},
};

enum PanTable { kPan3d = 0, kPanFront = 8, kPanFrontMono = 9 };

static const xaudChannelMap s_aPans[] = {  // @ 0x8202D1B0
    {kSpeakerChannels, s_aPanEntries[0]}, {kSpeakerChannels, s_aPanEntries[1]}, {kSpeakerChannels, s_aPanEntries[2]},
    {kSpeakerChannels, s_aPanEntries[3]}, {kSpeakerChannels, s_aPanEntries[4]}, {kSpeakerChannels, s_aPanEntries[5]},
    {kSpeakerChannels, s_aPanEntries[6]}, {kSpeakerChannels, s_aPanEntries[7]}, {kSpeakerChannels, s_aPanEntries[8]},
    {kSpeakerChannels, s_aPanEntries[9]}, {kSpeakerChannels, s_aPanEntries[10]}, {kSpeakerChannels, s_aPanEntries[11]},
    {kSpeakerChannels, s_aPanEntries[12]}, {kSpeakerChannels, s_aPanEntries[13]}, {kSpeakerChannels, s_aPanEntries[14]},
    {kSpeakerChannels, s_aPanEntries[15]}, {kSpeakerChannels, s_aPanEntries[16]},
};

// Table for the pan numbers that the game sends; the first one depends on the cue.
static constexpr uint8_t kPanOfNumber[] = {kPanFront, 1, 2, 3, 4, 5, 6, 7, 8, 10, 11, 12, 13, 14, 15, 16};

// ── Sounds ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** xact2Sound::xact2Sound @ 0x821AE880 | size: 0x190 */
xact2Sound::xact2Sound(bool isStream) {
    const x3dVector zero = {0.0f, 0.0f, 0.0f};

    m_pCue = nullptr;
    m_isStream = isStream;
    m_is3d = false;
    m_hasEffect = false;
    m_effect = kXact2NoEffect;
    m_controlsEffectVolumes = false;
    m_pPan = nullptr;
    m_volume = 1.0f;
    m_reverbVolume = 0.0f;
    m_effectVolume = 0.0f;

    m_emitter.m_pCone = &m_cone;
    m_emitter.m_front = {0.0f, 0.0f, 1.0f};
    m_emitter.m_top = {0.0f, 1.0f, 0.0f};
    m_emitter.m_position = zero;
    m_emitter.m_velocity = zero;
    m_emitter.m_channelCount = 1;
    m_emitter.m_channelRadius = 0.0f;
    m_emitter.m_pChannelAzimuths = s_aChannelAzimuths;
    for (const void*& pCurve : m_emitter.m_apCurves) {
        pCurve = nullptr;
    }
    m_emitter.m_curveDistanceScaler = 999.0f;
    m_emitter.m_dopplerScaler = 1.0f;
    m_cone = {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f};

    m_dsp.m_sourceChannels = 1;
    m_dsp.m_destinationChannels = kSpeakerChannels;
    m_dsp.m_pMatrix = new float[kSpeakerChannels];

    m_state = m_isStream ? static_cast<int8_t>(kAudStreamIdle) : static_cast<int8_t>(kAudSfxIdle);
}

/** xact2CreateSounds @ 0x821AEA10 | size: 0xD0 */
void xact2CreateSounds() {
    for (xact2Sound*& pSound : g_apXact2Sfx) {
        pSound = new xact2Sound(false);
    }
    for (xact2Sound*& pSound : g_apXact2Streams) {
        pSound = new xact2Sound(true);
    }
}

/** xact2DestroySounds @ 0x821B0040 | size: 0x180 — leaves the old pointers in the tables. */
void xact2DestroySounds() {
    for (xact2Sound*& pSound : g_apXact2Sfx) {
        if (pSound->m_pCue != nullptr) {
            pSound->m_pCue->Destroy();
            pSound->m_pCue = nullptr;
        }
        delete pSound;
    }
    for (xact2Sound*& pSound : g_apXact2Streams) {
        if (pSound->m_pCue != nullptr) {
            pSound->m_pCue->Destroy();
            pSound->m_pCue = nullptr;
        }
        delete pSound;
    }
}

/**
 * xact2Sound::Play @ 0x821AF098 | size: 0x470
 *
 * Volumes are in the driver's unit. pan selects one of the tables above and is ignored for 3D sounds.
 */
void xact2Sound::Play(int32_t bank, int32_t cue, int32_t volume, int32_t reverbVolume, int32_t effectVolume,
                      int32_t pitch, bool is3d, uint32_t pan, bool useGlobalEffects) {
    const xact2Bank& soundBank = g_aXact2Banks[bank];
    if (soundBank.m_state != kAudBankLoaded) {
        rage_DebugLog("[xact2Sound] Trying to play a sound (%d) whose bank (%d) is not loaded!", cue, bank);
        return;
    }

    uint32_t state;
    if (soundBank.m_isStreaming) {
        bool isPrepared = false;
        if (soundBank.m_pWaveBank != nullptr) {
            soundBank.m_pWaveBank->GetState(&state);
            isPrepared = (state & kXactBankPrepared) != 0;
        }
        if (!isPrepared) {
            rage_DebugLog("[xact2Sound] Attempting to play from a streaming bank (%d) that is not yet prepared!", bank);
            return;
        }
        if (m_state == kAudStreamRequested) {
            rage_DebugLog("[xact2Sound] Attempting to play a stream that is still pending");
            return;
        }
    }

    xactCueProperties properties;
    if (m_pCue != nullptr && m_state != kAudStreamRequested) {
        m_pCue->GetState(&state);
        if (state & kXactPlaying) {
            m_pCue->GetProperties(&properties);
            if (properties.m_loopCount == kXactLoopForever) {
                m_pCue->Stop(0);
            }
        }
        const int32_t index = s_stoppingCues.m_count++;
        s_stoppingCues.m_apCues[index] = m_pCue;
        m_pCue = nullptr;
    }

    if (m_state != kAudStreamPrimed && !Prime(bank, cue)) {
        rage_DebugLog("[xact2Sound] Unable to prepare cue %d from bank %d!", cue, bank);
        return;
    }

    if (is3d) {
        m_is3d = true;
        SetPan(&s_aPans[kPan3d]);
    } else {
        m_is3d = false;
        if (pan == 0) {
            m_pCue->GetProperties(&properties);
            SetPan(properties.m_channelCount == 1 ? &s_aPans[kPanFrontMono] : &s_aPans[kPanFront]);
        } else if (pan < sizeof(kPanOfNumber)) {
            SetPan(&s_aPans[kPanOfNumber[pan]]);
        }
    }
    for (int32_t i = 0; i < kSpeakerChannels; ++i) {
        m_dsp.m_pMatrix[i] = 0.0f;
    }

    m_hasEffect = m_effect != kXact2NoEffect;
    SetOutputs(m_hasEffect, useGlobalEffects);
    m_volume = audLevelFromDriver(volume);
    ApplyVolume();
    SetReverbVolume(reverbVolume);
    SetEffectVolume(effectVolume);
    SetPitch(static_cast<float>(pitch));

    if (m_pCue->Play() < 0) {
        rage_DebugLog("[xact2Sound] Unable to play sound cue %d from bank %d", cue, bank);
        return;
    }
    m_state = m_isStream ? static_cast<int8_t>(kAudStreamSubmitted) : static_cast<int8_t>(kAudSfxSubmitted);
}

/** xact2Sound::Prime @ 0x821AF508 | size: 0xE8 — creates the cue. A stream then waits until its data is there. */
bool xact2Sound::Prime(int32_t bank, int32_t cue) {
    const xact2Bank& soundBank = g_aXact2Banks[bank];
    if (soundBank.m_state != kAudBankLoaded) {
        rage_DebugLog("[xact2Sound] Trying to prime a sound (%d) whose bank (%d) is not loaded!", cue, bank);
        return false;
    }

    const int32_t result = soundBank.m_pSoundBank->Prepare(static_cast<uint16_t>(cue), 0, &m_pCue);
    if (result >= 0) {
        if (m_isStream) {
            m_state = kAudStreamRequested;
        }
    } else {
        if (result == kOutOfMemory) {
            rage_FatalError("[xact2Sound] Unable to prepare cue %d from bank %d! OUT OF MEMEORY!!!!", cue, bank);
        }
        rage_DebugLog("[xact2Sound] Unable to prepare cue %d from bank %d!", cue, bank);
    }
    return result >= 0;
}

/** xact2Sound::Pause @ 0x821AF5F0 | size: 0x80 */
void xact2Sound::Pause() {
    if (m_pCue != nullptr) {
        uint32_t state;
        m_pCue->GetState(&state);
        if (!(state & kXactStopped) && !(state & kXactStopping)) {
            m_pCue->Pause(true);
        }
    }
}

/** xact2Sound::Resume @ 0x821AF670 | size: 0x80 */
void xact2Sound::Resume() {
    if (m_pCue != nullptr) {
        uint32_t state;
        m_pCue->GetState(&state);
        if (!(state & kXactStopped) && !(state & kXactStopping)) {
            m_pCue->Pause(false);
        }
    }
}

/** xact2Sound::Stop @ 0x821AF6F0 | size: 0x80 — lets the cue play its release. */
void xact2Sound::Stop() {
    if (m_pCue != nullptr) {
        uint32_t state;
        m_pCue->GetState(&state);
        if (!(state & kXactStopped) && !(state & kXactStopping)) {
            m_pCue->Stop(0);
        }
    }
}

/**
 * xact2Sound::SetOutputs @ 0x821AF770 | size: 0xF0
 *
 * m_outputs keeps the address of a local variable, as in the original. XACT copies the list, and nothing else reads it.
 */
void xact2Sound::SetOutputs(bool hasEffect, bool useGlobalEffects) {
    if (m_pCue == nullptr) {
        return;
    }
    xaudVoiceOutput aOutputs[3] = {};
    aOutputs[0].m_pVoice = useGlobalEffects ? g_xact2GlobalEffect.m_pVoice : nullptr;
    aOutputs[0].m_pChannelMap = &m_channelMap;
    aOutputs[1].m_pVoice = g_pXact2MainSubmix;
    aOutputs[1].m_pChannelMap = &m_channelMap;
    if (hasEffect) {
        aOutputs[2].m_pVoice = g_aXact2Effects[m_effect].m_pVoice;
        aOutputs[2].m_pChannelMap = &m_channelMap;
    }
    std::memset(&m_outputs, 0, sizeof(m_outputs));
    m_outputs.m_count = hasEffect ? 3 : 2;
    m_outputs.m_pOutputs = aOutputs;
    m_pCue->SetOutputs(&m_outputs);
}

/**
 * xact2Sound::ApplyVolume @ 0x821AF860 | size: 0x2F0
 *
 * Volume of each speaker on the first output. If the sound controls its DSP effect, the effect follows the position of
 * the sound but not its volume.
 */
void xact2Sound::ApplyVolume() {
    if (m_pCue == nullptr) {
        return;
    }

    xaudChannelVolume aVolumes[kSpeakerChannels];
    for (int32_t i = 0; i < kSpeakerChannels; ++i) {
        aVolumes[i].m_channel = static_cast<uint8_t>(i);
        aVolumes[i].m_volume = (m_is3d ? m_dsp.m_pMatrix[i] : m_pPan->m_pEntries[i].m_volume) * m_volume;
    }
    const xaudChannelVolumes volumes = {kSpeakerChannels, aVolumes};
    const xaudOutputVolumes output = {0, &volumes};
    const xaudOutputVolumeList outputs = {1, &output};
    m_pCue->SetOutputVolumes(&outputs);

    if (m_effect != kXact2NoEffect && m_controlsEffectVolumes) {
        for (int32_t i = 0; i < kSpeakerChannels; ++i) {
            aVolumes[i].m_channel = static_cast<uint8_t>(i);
            aVolumes[i].m_volume = m_is3d ? m_dsp.m_pMatrix[i] : m_pPan->m_pEntries[i].m_volume;
        }
        xact2SetEffectVolumes(m_effect, volumes);
    }
}

// Sets all channels of an output to one volume.
inline void xact2Sound::SetOutputVolume(uint8_t output, float volume) {
    xaudChannelVolume aVolumes[kSpeakerChannels];
    for (int32_t i = 0; i < kSpeakerChannels; ++i) {
        aVolumes[i].m_channel = static_cast<uint8_t>(i);
        aVolumes[i].m_volume = volume;
    }
    const xaudChannelVolumes volumes = {kSpeakerChannels, aVolumes};
    const xaudOutputVolumes outputVolumes = {output, &volumes};
    const xaudOutputVolumeList outputs = {1, &outputVolumes};
    m_pCue->SetOutputVolumes(&outputs);
}

/** xact2Sound::SetReverbVolume @ 0x821AFB50 | size: 0xD8 */
void xact2Sound::SetReverbVolume(int32_t level) {
    m_reverbVolume = audLevelFromDriver(level);
    if (m_pCue != nullptr) {
        SetOutputVolume(1, m_reverbVolume);
    }
}

/** xact2Sound::SetEffectVolume @ 0x821AFC28 | size: 0xE8 */
void xact2Sound::SetEffectVolume(int32_t level) {
    m_effectVolume = audLevelFromDriver(level);
    if (m_pCue != nullptr && m_hasEffect) {
        SetOutputVolume(2, m_effectVolume);
    }
}

/** xact2Sound::SetPitch @ 0x821AFD10 | size: 0x80 — the cue decides what its "Pitch" variable does. */
void xact2Sound::SetPitch(float cents) {
    if (m_pCue != nullptr) {
        const uint16_t index = m_pCue->GetVariableIndex("Pitch");
        if (index != kXactInvalidIndex) {
            m_pCue->SetVariable(index, cents);
        }
    }
}

/**
 * xact2Sound::Update @ 0x821AFD90 | size: 0x148
 *
 * Follows the state of the cue, and computes the speaker volumes of a 3D sound from the current listener.
 */
void xact2Sound::Update() {
    if (m_pCue == nullptr) {
        return;
    }

    uint32_t state;
    m_pCue->GetState(&state);
    if (m_state == kAudStreamRequested && (state & kXactPrepared)) {
        m_state = kAudStreamPrimed;
    } else if (state & kXactStopped) {
        if (m_pCue != nullptr) {
            m_pCue->Destroy();
            m_pCue = nullptr;
        }
        m_state = m_isStream ? static_cast<int8_t>(kAudStreamIdle) : static_cast<int8_t>(kAudSfxIdle);
    } else if (m_is3d) {
        constexpr uint32_t kCalculateFlags = 0x3D;  // everything but the delay
        x3dCalculate(&g_xact2Listener, &m_emitter, kCalculateFlags, &m_dsp);
        const uint16_t index = m_pCue->GetVariableIndex("Distance");
        m_pCue->SetVariable(index, m_dsp.m_distance);
        ApplyVolume();
    }
}

/** xact2Sound::SetPan @ 0x821AFED8 | size: 0x78 */
void xact2Sound::SetPan(const xaudChannelMap* pPan) {
    for (int32_t i = 0; i < pPan->m_count; ++i) {
        m_aMapEntries[i].m_source = pPan->m_pEntries[i].m_source;
        m_aMapEntries[i].m_destination = pPan->m_pEntries[i].m_destination;
        m_aMapEntries[i].m_volume = pPan->m_pEntries[i].m_volume;
    }
    m_pPan = pPan;
    m_channelMap = {pPan->m_count, m_aMapEntries};
}

/** xact2UpdateStoppingCues @ 0x821AFF50 | size: 0xF0 */
void xact2UpdateStoppingCues() {
    for (int32_t i = 0; i < s_stoppingCues.m_count; ++i) {
        uint32_t state;
        if (s_stoppingCues.m_apCues[i]->GetState(&state) < 0) {
            rage_DebugLog("Failed to get state from stopping cue!");
        } else if (state & kXactStopped) {
            if (s_stoppingCues.m_apCues[i] != nullptr) {
                s_stoppingCues.m_apCues[i]->Destroy();
                s_stoppingCues.m_apCues[i] = nullptr;
            }
            for (int32_t j = i; j < s_stoppingCues.m_count; ++j) {
                s_stoppingCues.m_apCues[j] = s_stoppingCues.m_apCues[j + 1];
            }
            --s_stoppingCues.m_count;
            --i;
        }
    }
}

// ── Commands ─────────────────────────────────────────────────────────────────────────────────────────────────────────

static void SetPosition(xact2Sound* pSound, const uint32_t* pParams) {
    const x3dVector position = {static_cast<float>(static_cast<int32_t>(pParams[1])) * 0.001f,
                                static_cast<float>(static_cast<int32_t>(pParams[2])) * 0.001f,
                                -(static_cast<float>(static_cast<int32_t>(pParams[3])) * 0.001f)};
    pSound->m_emitter.m_position = position;
}

static void SetEffect(xact2Sound* pSound, const uint32_t* pParams) {
    const int32_t effect = static_cast<int32_t>(pParams[1]);
    if (pSound->m_effect != effect) {
        pSound->m_effect = effect;
        pSound->m_controlsEffectVolumes = pParams[2] != 0;
    }
}

static void PlaySound(xact2Sound* pSound, const uint32_t* pParams) {
    pSound->Play(pParams[1], pParams[2], pParams[3], pParams[4], pParams[5], pParams[6], pParams[7] != 0, pParams[8],
                 pParams[9] != 0);
}

static void SetVolume(xact2Sound* pSound, int32_t level) {
    pSound->m_volume = audLevelFromDriver(level);
    pSound->ApplyVolume();
}

/**
 * xact2ExecuteSoundCommand @ 0x821AEAE0 | size: 0x5B8
 *
 * The first parameter is always the handle. A new effect only takes part from the next Play on. The commands without
 * an action below are accepted and ignored.
 */
void xact2ExecuteSoundCommand(uint16_t commandId, const uint32_t* pParams) {
    switch (commandId) {
        case kAudStreamPrime:
            g_apXact2Streams[pParams[0]]->Prime(pParams[1], pParams[2]);
            break;
        case kAudStreamPlay:
            PlaySound(g_apXact2Streams[pParams[0]], pParams);
            break;
        case kAudStreamStop:
            g_apXact2Streams[pParams[0]]->Stop();
            break;
        case kAudStreamPause:
            g_apXact2Streams[pParams[0]]->Pause();
            break;
        case kAudStreamResume:
            g_apXact2Streams[pParams[0]]->Resume();
            break;
        case kAudStreamSetVolume:
            SetVolume(g_apXact2Streams[pParams[0]], pParams[1]);
            break;
        case kAudStreamSetPitch:
            g_apXact2Streams[pParams[0]]->SetPitch(static_cast<float>(static_cast<int32_t>(pParams[1])));
            break;
        case kAudStreamSetPosition:
            SetPosition(g_apXact2Streams[pParams[0]], pParams);
            break;
        case kAudStreamSetReverbVolume:
            g_apXact2Streams[pParams[0]]->SetReverbVolume(pParams[1]);
            break;
        case kAudStreamSetEffect:
            SetEffect(g_apXact2Streams[pParams[0]], pParams);
            break;
        case kAudStreamSetEffectVolume:
            g_apXact2Streams[pParams[0]]->SetEffectVolume(pParams[1]);
            break;

        case kAudSfxPlay:
            PlaySound(g_apXact2Sfx[pParams[0]], pParams);
            break;
        case kAudSfxStop:
            g_apXact2Sfx[pParams[0]]->Stop();
            break;
        case kAudSfxPause:
            g_apXact2Sfx[pParams[0]]->Pause();
            break;
        case kAudSfxResume:
            g_apXact2Sfx[pParams[0]]->Resume();
            break;
        case kAudSfxSetVolume:
            SetVolume(g_apXact2Sfx[pParams[0]], pParams[1]);
            break;
        case kAudSfxSetPitch:
            g_apXact2Sfx[pParams[0]]->SetPitch(static_cast<float>(static_cast<int32_t>(pParams[1])));
            break;
        case kAudSfxSetPosition:
            SetPosition(g_apXact2Sfx[pParams[0]], pParams);
            break;
        case kAudSfxSetReverbVolume:
            g_apXact2Sfx[pParams[0]]->SetReverbVolume(pParams[1]);
            break;
        case kAudSfxSetEffect:
            SetEffect(g_apXact2Sfx[pParams[0]], pParams);
            break;
        case kAudSfxSetEffectVolume:
            g_apXact2Sfx[pParams[0]]->SetEffectVolume(pParams[1]);
            break;

        case kAudStreamPlayFile:
        case kAudStreamSetPan:
        case kAudSfxSetPan:
        case kAudSfxSetDistances:
            break;
        default:
            rage_DebugLog("AgeSnd: xactSound: Not a xactSound command SfxNum = %d, command = %d\n", pParams[0],
                          commandId);
            break;
    }
}

}  // namespace rage
