/**
 * msg_xact_cue.cpp — XACT cues: public interface, preparation, destruction
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_cue.hpp"

#include <cstring>

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableCueBase       = 0x82004320;
constexpr uint32_t kVtableCueBaseLink   = 0x82004318;
constexpr uint32_t kVtableSimpleCue     = 0x820043A8;
constexpr uint32_t kVtableSimpleCueLink = 0x820043A4;
constexpr uint32_t kVtableVariationCue     = 0x82004430;
constexpr uint32_t kVtableVariationCueLink = 0x8200442C;
constexpr uint32_t kVtableCueObservable = 0x82004F58;
constexpr uint32_t kVtableCueObserver   = 0x8200431C;
constexpr uint32_t kVtableCueFade       = 0x82004F4C;
constexpr uint32_t kVtableListNode      = 0x82003DC8;

constexpr uint32_t kMemTagSound       = 0x20848015;
constexpr uint32_t kMemTagSimpleSound = 0x20848016;
constexpr uint32_t kMemTagSelector    = 0x20848017;
constexpr uint32_t kMemTagVariable    = 0x20848026;

constexpr uint32_t kSlotSoundDelete  = 0x04;
constexpr uint32_t kSlotSoundPrepare = 0x08;

Cue* CueFromLink(ListNode* link) {
    return reinterpret_cast<Cue*>(reinterpret_cast<uint8_t*>(link) - offsetof(Cue, m_link));
}

void SetCueVtables(Cue* cue, uint32_t main, uint32_t link) {
    cue->m_vtable = main;
    cue->m_observable = kVtableCueObservable;
    cue->m_observer = kVtableCueObserver;
    cue->m_link.m_vtable = link;
    cue->m_fade.m_vtable = kVtableCueFade;
}

}  // namespace

// ── playback ────────────────────────────────────────────────────────────────

/** Cue::Play @ 0x8244DD50 | size: 0xA4 */
Result Cue::Play() {
    EngineLock lock(m_pEngine);
    if ((StateBits() & kCuePreparing) == 0 && (StateBits() & kCuePrepared) == 0) {
        return kInvalidUsage;
    }
    return m_pSound->Play();
}

/**
 * Cue::Stop @ 0x8244DDF8 | size: 0xC8
 * A cue that is already stopping can only be asked to stop at once.
 */
Result Cue::Stop(uint32_t flags) {
    EngineLock lock(m_pEngine);
    if ((StateBits() & kCueStopped) != 0) {
        return kOk;
    }
    if ((StateBits() & kCueStopping) != 0 &&
        (m_stopMode == kStopModeImmediate || (flags & kStopImmediate) == 0)) {
        return kOk;
    }
    SetStopMode(flags);
    if (m_pSound == nullptr) {
        return kOk;
    }
    return m_pSound->Stop(m_stopMode == kStopModeImmediate);
}

/** Cue::Pause @ 0x8244DEC0 | size: 0x94 */
Result Cue::Pause(bool pause) {
    EngineLock lock(m_pEngine);
    if (m_pSound == nullptr) {
        return kOk;
    }
    if ((StateBits() & kCueStopped) != 0) {
        return kInvalidUsage;
    }
    return m_pSound->Pause(pause);
}

/** Cue::GetState @ 0x8244DFF8 | size: 0x54 */
Result Cue::GetState(uint32_t* state) {
    EngineLock lock(m_pEngine);
    *state = StateBits();
    return kOk;
}

/**
 * Cue::PlayAndRelease @ 0x8244EF20 | size: 0x18
 * With a nonzero argument the cue deletes itself once it has stopped.
 */
Result Cue::PlayAndRelease(int32_t releaseWhenStopped) {
    m_releaseWhenStopped = releaseWhenStopped;
    return CallSlot<Result>(this, kSlotPlay);
}

/** Cue::GetReleaseWhenStopped @ 0x8244EF38 | size: 0x8 */
int32_t Cue::GetReleaseWhenStopped() {
    return m_releaseWhenStopped;
}

/** Cue::GetStateBits @ 0x8244DF58 | size: 0xA0 */
uint32_t Cue::GetStateBits() {
    if (m_pSound == nullptr) {
        return kCueStopped;
    }
    uint32_t bits = 0;
    switch (m_pSound->m_state) {
        case kPlaybackCreated:   bits = kCueCreated;   break;
        case kPlaybackPreparing: bits = kCuePreparing; break;
        case kPlaybackPrepared:  bits = kCuePrepared;  break;
        case kPlaybackPlaying:   bits = kCuePlaying;   break;
        case kPlaybackStopping:  bits = kCueStopping;  break;
        case kPlaybackStopped:   bits = kCueStopped;   break;
        default: break;
    }
    if ((m_pSound->m_flags & kSoundPaused) != 0) {
        bits |= kCuePaused;
    }
    return bits;
}

/** Cue::SetStopMode @ 0x8244DB70 | size: 0xD0 */
void Cue::SetStopMode(uint32_t stopFlags) {
    switch (stopFlags) {
        case kStopImmediate:
            m_stopMode = kStopModeImmediate;
            break;
        case 2:
            m_stopMode = CallSlot<int32_t>(this, kSlotIsTransitionCue) != 0 ? kStopModeAtRelease
                                                                            : kStopModeNone;
            break;
        default:
            m_stopMode = kStopModeNone;
            break;
    }
}

/** Cue::Update @ 0x8244E050 | size: 0x6C */
void Cue::Update() {
    if ((StateBits() & (kCuePlaying | kCueStopping)) != 0 && m_fade.Update()) {
        m_pSound->UpdateVolume();
    }
    if (m_pSound != nullptr) {
        m_pSound->Update();
    }
}

/** Cue::ReleaseFinished @ 0x8244E0C0 | size: 0x78 */
void Cue::ReleaseFinished() {
    if (m_pSound != nullptr) {
        m_pSound->ReleaseFinished();
    }
    if (m_releaseWhenStopped != 0 && StateBits() == kCueStopped) {
        CallSlot(&m_link, 0, 1u);
    }
}

// ── channel map, volumes and matrix ─────────────────────────────────────────

/**
 * Cue::GetChannelMap @ 0x8244E160 | size: 0x78
 * `size` only selects whether the map is copied; it is not compared with the
 * size needed.
 */
Result Cue::GetChannelMap(ChannelVolumes* map, uint32_t size, uint32_t* requiredSize) {
    EngineLock lock(m_pEngine);
    const uint32_t entryBytes = m_channelVolumes.m_count * sizeof(ChannelVolumeEntry);
    if (size != 0 && map != nullptr) {
        map->m_count = m_channelVolumes.m_count;
        std::memcpy(map->m_pEntries, m_channelVolumes.m_pEntries, entryBytes);
    }
    if (requiredSize != nullptr) {
        *requiredSize = entryBytes + sizeof(ChannelVolumes);
    }
    return kOk;
}

/**
 * Cue::SetChannelMap @ 0x8244E3B0 | size: 0x10C
 * Keeps a copy of the map, passes it to the sound and also installs it as a
 * matrix for input channel 0.
 */
Result Cue::SetChannelMap(ChannelVolumes* map) {
    EngineLock lock(m_pEngine);
    Result result = m_pEngine->CheckNotCallback();
    if (result < 0) {
        return result;
    }
    const uint32_t entryBytes = map->m_count * sizeof(ChannelVolumeEntry);
    auto* entries = static_cast<ChannelVolumeEntry*>(XMemAlloc(entryBytes, kMemTagGeneral));
    if (entries == nullptr) {
        return kOutOfMemory;
    }
    std::memcpy(entries, map->m_pEntries, entryBytes);
    if (m_channelVolumes.m_pEntries != nullptr) {
        XMemFree(m_channelVolumes.m_pEntries, kMemTagGeneral);
    }
    m_channelVolumes.m_pEntries = entries;
    m_channelVolumes.m_count = map->m_count;
    m_pSound->SetChannelMap(&m_channelVolumes);
    m_hasChannelMap = 1;

    ChannelMatrixEntry matrixEntry = {};
    matrixEntry.m_pVolumes = map;
    ChannelMatrix matrix = {};
    matrix.m_count = 1;
    matrix.m_pEntries = &matrixEntry;
    result = CallSlot<Result>(this, kSlotSetChannelMatrix, &matrix);
    m_hasChannelMatrix = 0;
    return result;
}

/**
 * Cue::GetChannelVolume @ 0x8244E4C0 | size: 0xA8
 * The caller fills in the channel of each entry. Unknown channels read as 1.
 */
Result Cue::GetChannelVolume(ChannelVolumes* volumes) {
    EngineLock lock(m_pEngine);
    for (uint8_t i = 0; i < volumes->m_count; ++i) {
        ChannelVolumeEntry& entry = volumes->m_pEntries[i];
        entry.m_volume = entry.m_channel < m_channelVolumes.m_count
                             ? m_channelVolumes.m_pEntries[entry.m_channel].m_volume
                             : 1.0f;
    }
    return kOk;
}

/** Cue::SetChannelVolume @ 0x8244E568 | size: 0xA8 */
Result Cue::SetChannelVolume(ChannelVolumes* volumes) {
    EngineLock lock(m_pEngine);
    for (uint8_t i = 0; i < volumes->m_count; ++i) {
        const ChannelVolumeEntry& entry = volumes->m_pEntries[i];
        if (entry.m_channel < m_channelVolumes.m_count) {
            m_channelVolumes.m_pEntries[entry.m_channel].m_volume = entry.m_volume;
        }
    }
    if (m_pSound != nullptr) {
        m_pSound->SetChannelVolumes(volumes);
    }
    return kOk;
}

/**
 * Cue::SetChannelMatrix @ 0x8244E1D8 | size: 0xC4
 * The copy is shallow: the volume lists still belong to the caller.
 */
Result Cue::SetChannelMatrix(ChannelMatrix* matrix) {
    EngineLock lock(m_pEngine);
    const uint32_t entryBytes = matrix->m_count * sizeof(ChannelMatrixEntry);
    auto* entries = static_cast<ChannelMatrixEntry*>(XMemAlloc(entryBytes, kMemTagGeneral));
    if (entries == nullptr) {
        return kOutOfMemory;
    }
    std::memcpy(entries, matrix->m_pEntries, entryBytes);
    if (m_channelMatrix.m_pEntries != nullptr) {
        XMemFree(m_channelMatrix.m_pEntries, kMemTagGeneral);
    }
    m_channelMatrix.m_pEntries = entries;
    m_channelMatrix.m_count = matrix->m_count;
    m_pSound->SetChannelMatrix(&m_channelMatrix);
    m_hasChannelMatrix = 1;
    return kOk;
}

/**
 * Cue::UpdateChannelMatrix @ 0x8244E2A0 | size: 0x110
 * Changes volumes of an existing matrix. Entries are matched by position; the
 * channel numbers are only checked against the sizes.
 */
Result Cue::UpdateChannelMatrix(ChannelMatrix* matrix) {
    EngineLock lock(m_pEngine);
    Result result = kOk;
    for (uint8_t i = 0; i < matrix->m_count; ++i) {
        const ChannelMatrixEntry& entry = matrix->m_pEntries[i];
        if (entry.m_channel >= m_channelMatrix.m_count) {
            result = kInvalidArg;
            continue;
        }
        const ChannelVolumes* source = entry.m_pVolumes;
        for (uint8_t j = 0; j < source->m_count; ++j) {
            const ChannelVolumeEntry& volume = source->m_pEntries[j];
            ChannelVolumes* target = m_channelMatrix.m_pEntries[i].m_pVolumes;
            if (volume.m_channel < target->m_count) {
                target->m_pEntries[j].m_volume = volume.m_volume;
            } else {
                result = kInvalidArg;
            }
        }
    }
    if (result >= 0 && m_pSound != nullptr) {
        m_pSound->UpdateChannelMatrix(matrix);
    }
    return result;
}

// ── variables ───────────────────────────────────────────────────────────────

/**
 * Cue::GetVariableIndex @ 0x8244E6D0 | size: 0x88
 * Only finds public variables that exist per cue.
 */
uint16_t Cue::GetVariableIndex(const char* name) {
    EngineLock lock(m_pEngine);
    const uint16_t index = m_pEngine->FindVariable(name);
    if (index == kInvalidIndex) {
        return index;
    }
    const VariableData* data = m_pEngine->GetVariableData(index);
    if (data == nullptr || (data->m_flags & kVariablePublic) == 0 ||
        (data->m_flags & kVariablePerCue) == 0) {
        return kInvalidIndex;
    }
    return index;
}

/** Cue::SetVariable @ 0x8244F268 | size: 0xC8 */
Result Cue::SetVariable(uint16_t index, float value) {
    EngineLock lock(m_pEngine);
    Result result = m_pEngine->CheckNotCallback();
    if (result < 0) {
        return result;
    }
    Variable* variable = nullptr;
    result = GetOrCreateVariable(index, &variable);
    if (result < 0) {
        return result;
    }
    const uint8_t flags = variable->m_pData->m_flags;
    if ((flags & kVariablePublic) == 0 || (flags & kVariableReadOnly) != 0) {
        return kInvalidVariable;
    }
    if (value != variable->m_value) {
        variable->Set(value, false);
    }
    return result;
}

/**
 * Cue::GetVariable @ 0x8244F330 | size: 0xC8
 * Variables 1 and 2 report success without writing a value.
 */
Result Cue::GetVariable(uint16_t index, float* value) {
    EngineLock lock(m_pEngine);
    Result result = m_pEngine->CheckNotCallback();
    if (result < 0 || index == 1 || index == 2) {
        return result;
    }
    Variable* variable = nullptr;
    result = GetOrCreateVariable(index, &variable);
    if (result < 0) {
        return result;
    }
    if ((variable->m_pData->m_flags & kVariablePublic) == 0) {
        return kInvalidVariable;
    }
    *value = variable->m_value;
    return result;
}

/** Cue::FindVariable @ 0x8244E758 | size: 0x38 */
Variable* Cue::FindVariable(uint16_t index) {
    for (ListNode* link = m_variables.m_pNext; link != &m_variables; link = link->m_pNext) {
        auto* variable = reinterpret_cast<Variable*>(link);
        if (variable->m_index == index) {
            return variable;
        }
    }
    return nullptr;
}

/**
 * Cue::GetOrCreateVariable @ 0x8244EC28 | size: 0x10C
 * Per-cue variables are created on first use. `result` may be null.
 */
Result Cue::GetOrCreateVariable(uint16_t index, Variable** result) {
    Result status = kOk;
    Variable* variable = FindVariable(index);
    if (variable == nullptr) {
        VariableData* data = m_pEngine->GetVariableData(index);
        if (data == nullptr || (data->m_flags & kVariablePerCue) == 0) {
            status = kInvalidVariable;
        } else if (void* memory = XMemAlloc(sizeof(Variable), kMemTagVariable)) {
            variable = static_cast<Variable*>(memory)->Construct();
            variable->Init(m_pEngine, this, index, data, 0);
            variable->m_link.InsertBefore(&m_variables);
        } else {
            status = kOutOfMemory;
        }
    }
    if (result != nullptr) {
        *result = variable;
    }
    return status;
}

/**
 * Cue::PrepareVariables @ 0x8244ED38 | size: 0x30
 * Creates variable 0, the instance count, if the settings define one.
 */
Result Cue::PrepareVariables() {
    GetOrCreateVariable(0, nullptr);
    return kOk;
}

// ── properties ──────────────────────────────────────────────────────────────

/** Cue::GetProperties @ 0x8244EA58 | size: 0x1CC */
Result Cue::GetProperties(CueProperties* properties) {
    EngineLock lock(m_pEngine);
    properties->m_trackCount = 0;
    properties->m_category = kInvalidIndex;
    properties->m_priority = 0;
    properties->m_waveIndex = kInvalidIndex;
    properties->m_durationMs = 0;
    properties->m_channelCount = 0;
    properties->m_loopCount = 0;
    if (m_pSound == nullptr) {
        return kOk;
    }
    properties->m_category = m_pSound->m_pData->m_category;
    properties->m_priority = m_pSound->m_pData->m_priority;

    uint8_t trackCount = 0;
    ListNode* next = nullptr;
    for (ListNode* link = m_pSound->m_tracks.m_pNext; link != &m_pSound->m_tracks; link = next) {
        next = link->m_pNext;
        Wave* wave = reinterpret_cast<Track*>(link)->m_pWave;
        if (wave != nullptr) {
            ScheduledEvent* playEvent = wave->m_pPlayEvent;
            uint8_t loopCount = 0;
            if (playEvent != nullptr) {
                auto* reference = CallSlot<WaveReference*>(playEvent, kPlayEventGetWaveEntry);
                auto* bank = CallSlot<WaveBank*>(playEvent, kPlayEventGetWaveBank);
                if (reference != nullptr && trackCount == 0) {
                    properties->m_waveIndex = reference->m_index;
                    if (bank != nullptr) {
                        int32_t totalMs = 0;
                        int32_t loopMs = 0;
                        bank->GetWaveDuration(reference->m_index, &totalMs, &loopMs);
                        properties->m_durationMs = totalMs;
                    }
                }
                if (reference != nullptr && bank != nullptr) {
                    uint32_t format = 0;
                    bank->GetWaveFormat(reference->m_index, &format);
                    const auto channels = static_cast<uint8_t>((format >> 1) & 7);
                    if (channels > properties->m_channelCount) {
                        properties->m_channelCount = channels;
                    }
                }
                loopCount = CallSlot<uint8_t>(playEvent, kPlayEventGetLoopCount);
            }
            if (loopCount > properties->m_loopCount) {
                properties->m_loopCount = loopCount;
            }
        }
        ++trackCount;
    }
    properties->m_trackCount = trackCount;
    return kOk;
}

/** Cue::GetInstanceLimitData @ 0x8244F7B8 | size: 0x10 */
uint8_t* Cue::GetInstanceLimitData() {
    return &m_pData->m_instanceLimit;
}

/** Cue::CheckInstanceLimit @ 0x8244F768 | size: 0x10 */
LimitResult Cue::CheckInstanceLimit() {
    return m_pEngine->LimitCueInstances(this);
}

/** Cue::UsesWaveBank @ 0x8244E148 | size: 0x18 */
bool Cue::UsesWaveBank(const WaveBank* bank) {
    return m_pSound != nullptr && m_pSound->UsesWaveBank(bank);
}

// ── preparation ─────────────────────────────────────────────────────────────

/**
 * Cue::PrepareSimple @ 0x82456278 | size: 0x88
 * For cues that always play the same sound.
 */
Result Cue::PrepareSimple() {
    EngineLock lock(m_pEngine);
    Result result = CallSlot<Result>(this, kSlotPrepareVariables);
    if (result < 0) {
        return result;
    }
    Sound* sound = nullptr;
    result = CreatePreparedSound(m_pData->m_soundOffset, &sound, 0);
    if (result >= 0) {
        m_pSound = sound;
    }
    return result;
}

/**
 * Cue::PrepareVariation @ 0x82456378 | size: 0x128
 * For cues that pick one of several sounds from a variation table.
 */
Result Cue::PrepareVariation() {
    EngineLock lock(m_pEngine);
    Result result = CallSlot<Result>(this, kSlotPrepareVariables);
    if (result < 0) {
        return result;
    }
    uint32_t soundOffset = 0xFFFFFFFF;
    if ((m_pData->m_flags & kCueSimpleSound) != 0) {
        soundOffset = m_pData->m_soundOffset;
    } else {
        auto* selector = static_cast<VariationSelector*>(
            XMemAlloc(sizeof(VariationSelector), kMemTagSelector));
        if (selector != nullptr) {
            void* table = CallSlot<void*>(m_pBank, kSlotGetVariationTable, m_pData->m_soundOffset);
            selector->Construct(m_pEngine, table);
        }
        m_pVariation = selector;
        if (selector == nullptr) {
            return kOutOfMemory;
        }
        result = selector->Select(&soundOffset);
        if (result < 0) {
            return result;
        }
    }
    Sound* sound = nullptr;
    result = CreatePreparedSound(soundOffset, &sound, 0);
    if (result >= 0) {
        m_pSound = sound;
    }
    return result;
}

/** Cue::CreateSound @ 0x8244E790 | size: 0xCC */
Result Cue::CreateSound(uint32_t soundOffset, Sound** result) {
    auto* data = CallSlot<SoundData*>(m_pBank, kSlotGetSound, soundOffset);
    Sound* sound = nullptr;
    if ((data->m_flags & kSoundHasTracks) == 0) {
        sound = static_cast<Sound*>(XMemAlloc(sizeof(SimpleSound), kMemTagSimpleSound));
        if (sound != nullptr) {
            snNotifyGamerAdded_5940_fw(sound, m_pEngine, this, data);
        }
    } else {
        sound = static_cast<Sound*>(XMemAlloc(sizeof(Sound), kMemTagSound));
        if (sound != nullptr) {
            snNotifyGamerAdded_5550_fw(sound, m_pEngine, this, data);
        }
    }
    if (sound == nullptr) {
        return kOutOfMemory;
    }
    sound->SetChannelMap(&m_channelVolumes);
    *result = sound;
    return kOk;
}

/**
 * Cue::CreatePreparedSound @ 0x8244E860 | size: 0x114
 * When the start time is rejected as an invalid argument, a new sound is
 * prepared from the beginning instead.
 */
Result Cue::CreatePreparedSound(uint32_t soundOffset, Sound** result, int32_t startTime) {
    Sound* sound = nullptr;
    Result status = CreateSound(soundOffset, &sound);
    if (status >= 0) {
        status = CallSlot<Result>(sound, kSlotSoundPrepare, startTime);
    }
    if (status == kInvalidArg) {
        if (sound != nullptr) {
            CallSlot(sound, kSlotSoundDelete, 1u);
        }
        // `sound` keeps its old value if this fails, so the original deletes
        // the first sound a second time below when it runs out of memory here.
        status = CreateSound(soundOffset, &sound);
        if (status >= 0) {
            status = CallSlot<Result>(sound, kSlotSoundPrepare, 0);
        }
    }
    if (status >= 0) {
        sound->m_flags |= kSoundOwnedByCue;
        *result = sound;
        return status;
    }
    if (sound != nullptr) {
        CallSlot(sound, kSlotSoundDelete, 1u);
    }
    return status;
}

/**
 * Cue::CreateSoundAtMarker @ 0x8244E978 | size: 0x84
 * Starts the sound at a marker inside the given range. For repeated markers
 * the start is advanced by `repeatIndex` intervals.
 */
Result Cue::CreateSoundAtMarker(uint32_t soundOffset, bool takeFirst, uint16_t repeatIndex,
                                uint32_t minMarker, uint32_t maxMarker, Sound** result) {
    const EventData* marker = m_pBank->FindMarker(soundOffset, takeFirst, repeatIndex, minMarker,
                                                 maxMarker);
    int32_t startTime = 0;
    if (marker != nullptr) {
        startTime = static_cast<int32_t>(marker->Offset());
        if (repeatIndex != 0 && marker->Type() == kEventMarkerRepeated &&
            marker->m_repeatCount > repeatIndex) {
            startTime = marker->m_repeatInterval * repeatIndex;
        }
    }
    return CreatePreparedSound(soundOffset, result, startTime);
}

// ── engine callbacks ────────────────────────────────────────────────────────

/** Cue::OnStarted @ 0x8244E680 | size: 0x50 */
void Cue::OnStarted() {
    if (m_index != kInvalidIndex) {
        m_countedInBank = 1;
        m_pBank->AddCueInstance(m_index);
        PostNotification(kNotifyCuePlay);
    }
}

/** Cue::OnStopped @ 0x8244E628 | size: 0x54 */
void Cue::OnStopped() {
    if (m_countedInBank != 0) {
        m_countedInBank = 0;
        m_pBank->RemoveCueInstance(m_index);
    }
    PostNotification(kNotifyCueStop);
}

/** Cue::OnSoundDestroyed @ 0x8244E138 | size: 0x10 */
void Cue::OnSoundDestroyed() {
    m_pSound = nullptr;
    m_fade.m_direction = Fade::kIdle;
}

/** Cue::StartFadeInInstant @ 0x8244DB58 | size: 0x18 */
void Cue::StartFadeInInstant() {
    m_fade.Start(Fade::kIn, 0, 0);
}

/** Cue::StartFadeIn @ 0x824564A0 | size: 0x20 */
void Cue::StartFadeIn() {
    m_fade.Start(Fade::kIn, m_pData->m_fadeInTime, m_pData->m_limitFlags & 3);
}

/** CueFade_OnFadeOutFinished @ 0x8244EF08 | size: 0x18 */
void CueFade_OnFadeOutFinished(Fade* fade) {
    auto* cue = reinterpret_cast<uint8_t*>(fade) - offsetof(Cue, m_fade);
    CallSlot(cue, kSlotStop, static_cast<uint32_t>(kStopImmediate));
}

/**
 * Cue::PostNotification @ 0x8244DC40 | size: 0xAC
 * Nothing is sent for a cue without a sound bank.
 */
void Cue::PostNotification(NotificationType type) {
    if (m_pBank == nullptr) {
        return;
    }
    Notification notification = {};
    notification.m_type = type;
    notification.m_cue.m_cueIndex = m_index;
    notification.m_cue.m_pBank = m_pBank.m_address;
    notification.m_cue.m_pCue = ToGuest(this);
    xact::PostNotification(m_pEngine, notification);
}

// ── observers ───────────────────────────────────────────────────────────────

/** CueObservable_Attach @ 0x8244EFE8 | size: 0x8 */
void CueObservable_Attach(void* observable, void* observer) {
    auto* cue = reinterpret_cast<Cue*>(static_cast<uint8_t*>(observable) -
                                       offsetof(Cue, m_observable));
    cue->m_observers.PushBack(observer);
}

/** CueObservable_Detach @ 0x8244EFA8 | size: 0x40 */
void CueObservable_Detach(void* observable, void* observer) {
    auto* cue = reinterpret_cast<Cue*>(static_cast<uint8_t*>(observable) -
                                       offsetof(Cue, m_observable));
    if (ObserverNode* node = cue->m_observers.Find(observer)) {
        cue->m_observers.Remove(node);
    }
}

/**
 * CueObserver_OnSourceDestroyed @ 0x8244EE90 | size: 0x78
 * The sound bank is going away: detach from it and delete the cue.
 */
void CueObserver_OnSourceDestroyed(void* observer, void* source) {
    if (source == nullptr) {
        return;
    }
    auto* cue = reinterpret_cast<Cue*>(static_cast<uint8_t*>(observer) - offsetof(Cue, m_observer));
    CallSlot(source, 4, observer);
    CallSlot(&cue->m_link, 0, 1u);
}

// ── destruction ─────────────────────────────────────────────────────────────

/** Cue::Destroy @ 0x8244DCF0 | size: 0x60 */
Result Cue::Destroy() {
    EngineLock lock(m_pEngine);
    const Result result = m_pEngine->CheckNotCallback();
    if (result >= 0) {
        CallSlot(&m_link, 0, 1u);
    }
    return result;
}

/** Cue::DestroyBase @ 0x8244EFF0 | size: 0x274 */
void Cue::DestroyBase() {
    SetCueVtables(this, kVtableCueBase, kVtableCueBaseLink);
    if (GetStateBits() == kCueStopping || GetStateBits() == kCuePlaying) {
        OnStopped();
    }
    if (m_channelVolumes.m_pEntries != nullptr) {
        XMemFree(m_channelVolumes.m_pEntries, kMemTagGeneral);
    }
    if (m_channelMatrix.m_pEntries != nullptr) {
        XMemFree(m_channelMatrix.m_pEntries, kMemTagGeneral);
    }
    if (m_countedInBank != 0) {
        m_pBank->RemoveCueInstance(m_index);
    }
    while (m_observers.m_count != 0) {
        CallSlot(m_observers.m_pHead->m_pObject, 0, static_cast<void*>(&m_observable));
    }
    if (m_link.IsLinked()) {
        m_link.Unlink();
    }
    CallSlot(&m_pBank->m_observable, 4, static_cast<void*>(&m_observer));
    if (m_pVariation != nullptr) {
        CallSlot(m_pVariation, 0, 1u);
    }
    ListNode* next = nullptr;
    for (ListNode* link = m_variables.m_pNext; link != &m_variables; link = next) {
        next = link->m_pNext;
        link->Unlink();
        CallSlot(link, 0, 1u);
    }
    PostNotification(kNotifyCueDestroyed);
    m_variables.m_vtable = kVtableListNode;
    m_observers.Destroy();
    m_fade.DestroyBase();
    m_link.m_vtable = kVtableListNode;
}

/** DeleteCueBase @ 0x8244F3F8 | size: 0x58 */
Cue* DeleteCueBase(Cue* cue, uint32_t flags) {
    cue->DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(cue, 0x2084805A);
    }
    return cue;
}

/** DeleteSimpleCue @ 0x824503E8 | size: 0x94 */
Cue* DeleteSimpleCue(Cue* cue, uint32_t flags) {
    SetCueVtables(cue, kVtableSimpleCue, kVtableSimpleCueLink);
    cue->DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(cue, 0x20848005);
    }
    return cue;
}

/** DeleteVariationCue @ 0x82450480 | size: 0x94 */
Cue* DeleteVariationCue(Cue* cue, uint32_t flags) {
    SetCueVtables(cue, kVtableVariationCue, kVtableVariationCueLink);
    cue->DestroyBase();
    if ((flags & 1) != 0) {
        XMemFree(cue, 0x20848006);
    }
    return cue;
}

/** DeleteCueBaseFromLink @ 0x8244EE88 | size: 0x8 */
Cue* DeleteCueBaseFromLink(ListNode* link, uint32_t flags) {
    return DeleteCueBase(CueFromLink(link), flags);
}

/** DeleteSimpleCueFromLink @ 0x8244F8A8 | size: 0x8 */
Cue* DeleteSimpleCueFromLink(ListNode* link, uint32_t flags) {
    return DeleteSimpleCue(CueFromLink(link), flags);
}

/** DeleteVariationCueFromLink @ 0x8244F8B0 | size: 0x8 */
Cue* DeleteVariationCueFromLink(ListNode* link, uint32_t flags) {
    return DeleteVariationCue(CueFromLink(link), flags);
}

}  // namespace xact
