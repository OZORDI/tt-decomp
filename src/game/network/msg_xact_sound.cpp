/**
 * msg_xact_sound.cpp — XACT sounds, tracks and waves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include <initializer_list>

#include "game/network/msg_xact_cue.hpp"

#include "game/network/msg_xact_bank.hpp"
#include "xdk/xact/xact_volumes.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableListNode        = 0x82003DC8;
constexpr uint32_t kVtableSoundBase       = 0x82004EB0;
constexpr uint32_t kVtableTrackedSound    = 0x82004ECC;
constexpr uint32_t kVtableSoundFade       = 0x82004EE8;
constexpr uint32_t kVtableSimpleSound     = 0x82004EF0;
constexpr uint32_t kVtableTrack           = 0x820054A0;

constexpr uint32_t kMemTagTrack        = 0x20848004;
constexpr uint32_t kMemTagWave         = 0x20848008;
constexpr uint32_t kMemTagSoundBase    = 0x20848060;

constexpr uint32_t kSlotSoundDelete      = 0x04;
constexpr uint32_t kSlotDetach           = 0x04;  // of what is observed
constexpr uint32_t kSlotSoundGetRpcTable = 0x10;
constexpr uint32_t kSlotEventFire        = 0x04;

constexpr uint8_t kTrackSwitchPending = 0x80;
constexpr uint8_t kWavePlayPending    = 0x40;

Track* TrackFromLink(ListNode* link) {
    return reinterpret_cast<Track*>(link);
}

ScheduledEvent* EventFromLink(ListNode* link) {
    return reinterpret_cast<ScheduledEvent*>(link);
}

uint16_t ReadU16(const uint8_t* data) {
    return ReadBigEndian<uint16_t>(data);
}

// Calls `method` on every track until it fails.
template <typename Method>
Result ForEachTrack(ListNode& tracks, Method method) {
    Result result = kOk;
    for (ListNode* link = tracks.m_pNext; link != &tracks; link = link->m_pNext) {
        result = method(TrackFromLink(link));
        if (result < 0) {
            break;
        }
    }
    return result;
}

}  // namespace

// ── creation ────────────────────────────────────────────────────────────────

/** Sound::ConstructBase @ 0x82454CF0 | size: 0x170 */
void Sound::ConstructBase(Engine* engine, Cue* cue, SoundData* data) {
    constexpr int16_t kMaxPitch = 2400;

    m_fade.ConstructBase();
    m_pEngine = engine;
    m_pData = data;
    m_fade.m_vtable = kVtableSoundFade;
    m_vtable = kVtableSoundBase;
    for (ListNode* list : {&m_tracks, &m_scheduled, &m_waiting}) {
        list->m_vtable = kVtableListNode;
        list->m_pNext = list;
        list->m_pPrev = list;
    }
    m_pCue = cue;
    m_flags = 0;
    m_rpcVolume = 1.0f;
    m_rpcReverbSend = 1.0f;
    m_rpcPitch = 0.0f;
    m_countedInCategory = 0;
    m_pRpcInstances = nullptr;
    m_playTick = 0;
    m_startTime = 0;
    m_state = 0;
    m_pauseTick = 0;
    m_stopImmediately = 0;
    CallSlot(&m_pCue->m_observable, 0, this);

    m_volume = kTrackVolumes[m_pData->m_volume];
    const int16_t pitch = m_pData->m_pitch;
    if (pitch >= kMaxPitch) {
        m_pitch = 2.0f;
    } else if (pitch <= -kMaxPitch) {
        m_pitch = -2.0f;
    } else {
        m_pitch = static_cast<float>(pitch) * (1.0f / 1200.0f);
    }
    m_state = kPlaybackCreated;
}

/** Sound::ConstructTracked @ 0x82455550 | size: 0x48 */
Sound* Sound::ConstructTracked(Engine* engine, Cue* cue, SoundData* data) {
    ConstructBase(engine, cue, data);
    m_vtable = kVtableTrackedSound;
    m_fade.m_vtable = kVtableSoundFade;
    return this;
}

/** Sound::ConstructSimple @ 0x82455940 | size: 0x48 */
Sound* Sound::ConstructSimple(Engine* engine, Cue* cue, SoundData* data) {
    ConstructBase(engine, cue, data);
    m_vtable = kVtableSimpleSound;
    m_fade.m_vtable = kVtableSoundFade;
    return this;
}

// ── playback ────────────────────────────────────────────────────────────────

/** Sound::OnSourceDestroyed @ 0x824544F0 | size: 0x60 */
void Sound::OnSourceDestroyed(void* source) {
    CallSlot(source, kSlotDetach, static_cast<void*>(this));
    CallSlot(this, kSlotSoundDelete, 1u);
}

/** Sound::DeleteBase @ 0x82454E60 | size: 0x58 */
Sound* Sound::DeleteBase(uint32_t flags) {
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagSoundBase);
    }
    return this;
}

/**
 * Sound::SetState @ 0x824546B8 | size: 0x180
 * Moving forward into prepared, playing or stopped also informs the cue. A
 * transition cue handles these events itself.
 */
void Sound::SetState(int32_t state) {
    const bool isNew = m_state < state;
    m_state = state;
    if (!isNew) {
        return;
    }
    switch (state) {
        case kPlaybackPrepared:
            if (CallSlot<int32_t>(m_pCue, kSlotIsTransitionCue) == 0) {
                m_pCue->PostNotification(kNotifyCuePrepared);
            }
            break;
        case kPlaybackPlaying:
            m_countedInCategory = 1;
            m_pEngine->AddCategoryInstance(m_pData->m_category);
            if (CallSlot<int32_t>(m_pCue, kSlotIsTransitionCue) == 0) {
                CallSlot(m_pCue, kSlotOnStarted);
            }
            break;
        case kPlaybackStopped:
            if (m_countedInCategory != 0) {
                m_countedInCategory = 0;
                m_pEngine->RemoveCategoryInstance(m_pData->m_category);
            }
            if (CallSlot<int32_t>(m_pCue, kSlotIsTransitionCue) == 0) {
                CallSlot(m_pCue, kSlotOnStopped);
            }
            break;
        default:
            break;
    }
}

/** Sound::CheckInstanceLimits @ 0x82453FD0 | size: 0x50 */
LimitResult Sound::CheckInstanceLimits() {
    const auto result = CallSlot<LimitResult>(m_pCue, kSlotCheckInstanceLimit);
    return result != kLimitPass ? result : m_pEngine->LimitCategoryInstances(this);
}

/**
 * Sound::Play @ 0x82454EB8 | size: 0x1DC
 * A sound that is still being prepared starts as soon as it is ready.
 */
Result Sound::Play() {
    if (m_state != kPlaybackPrepared) {
        if (m_state >= kPlaybackPlaying) {
            return kInvalidUsage;
        }
        m_flags |= kSoundPlayPending;
        return kOk;
    }
    if (CallSlot<int32_t>(m_pCue, kSlotIsTransitionCue) == 0) {
        const LimitResult limit = CheckInstanceLimits();
        if (limit == kLimitReject) {
            SetState(kPlaybackStopped);
            return kInstanceLimit;
        }
        if (limit == kLimitQueued) {
            return kOk;
        }
    }
    const Result result = ForEachTrack(m_tracks, [](Track* track) { return track->Play(); });
    if (result < 0) {
        return result;
    }
    m_playTick = static_cast<int32_t>(GetTickCount());
    SetState(kPlaybackPlaying);
    return result;
}

/**
 * Sound::SetReverbSend @ 0x82454048 | size: 0x74
 * Only sounds with bit 4 of the data set take the value. It is at least 0.
 */
void Sound::SetReverbSend(float value) {
    if ((m_pData->m_flags & 0x10) == 0) {
        return;
    }
    m_rpcReverbSend = value >= 0.0f ? value : 0.0f;
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->SetReverbSend(m_rpcReverbSend);
    }
}

/** Sound::CancelEvent @ 0x82453C80 | size: 0x8 */
void Sound::CancelEvent(ScheduledEvent* event) {
    event->Cancel();
}

/**
 * Sound::Pause @ 0x82453C88 | size: 0xE8
 * Resuming moves the scheduled events by the time spent paused.
 */
Result Sound::Pause(bool pause) {
    if (m_state > kPlaybackPlaying || pause == ((m_flags & kSoundPaused) != 0)) {
        return kOk;
    }
    if (pause) {
        m_flags |= kSoundPaused;
        m_pauseTick = static_cast<int32_t>(GetTickCount());
    } else {
        m_flags &= static_cast<uint8_t>(~kSoundPaused);
        const int32_t pausedFor = static_cast<int32_t>(GetTickCount()) - m_pauseTick;
        for (ListNode* link = m_scheduled.m_pNext; link != &m_scheduled; link = link->m_pNext) {
            EventFromLink(link)->m_time += pausedFor;
        }
    }
    return ForEachTrack(m_tracks, [pause](Track* track) { return track->Pause(pause); });
}

/**
 * Sound::Stop @ 0x82455098 | size: 0xB0
 * A paused sound is always stopped immediately.
 */
Result Sound::Stop(bool immediate) {
    if ((m_flags & kSoundPaused) != 0) {
        Pause(false);
        immediate = true;
    }
    if (m_state == kPlaybackStopped) {
        return kOk;
    }
    if (m_state == kPlaybackStopping && (m_stopImmediately != 0 || !immediate)) {
        return kOk;
    }
    if (immediate) {
        m_stopImmediately = 1;
    }
    m_state = kPlaybackStopping;
    return ForEachTrack(m_tracks, [immediate](Track* track) { return track->Stop(immediate); });
}

/** Sound::Update @ 0x82455148 | size: 0x3F8 */
void Sound::Update() {
    if ((m_flags & kSoundPaused) != 0) {
        return;
    }
    if (IsPlaying()) {
        if (m_fade.Update()) {
            UpdateVolume();
        }
        bool anyWavePlaying = false;
        for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
            const Wave* wave = TrackFromLink(link)->m_pWave;
            if (wave != nullptr &&
                (wave->m_state == kPlaybackPlaying || wave->m_state == kPlaybackStopping)) {
                anyWavePlaying = true;
                break;
            }
        }
        if (!anyWavePlaying) {
            SetState(kPlaybackStopped);
            return;
        }
    } else if (m_state == kPlaybackPreparing) {
        bool allPrepared = true;
        for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
            const Wave* wave = TrackFromLink(link)->m_pWave;
            if (wave == nullptr || wave->m_state != kPlaybackPrepared) {
                allPrepared = false;
                break;
            }
        }
        if (allPrepared) {
            SetState(kPlaybackPrepared);
            if ((m_flags & kSoundPlayPending) != 0) {
                m_flags &= static_cast<uint8_t>(~kSoundPlayPending);
                if (Play() < 0) {
                    return;
                }
            }
        }
    }

    if ((m_pData->m_flags & kSoundHasSoundRpc) != 0) {
        const uint8_t count = GetRpcCount();
        for (uint8_t i = 0; i < count; ++i) {
            m_pRpcInstances[i].Update();
        }
    }
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->Update();
    }

    // Fire the events that are due.
    while (m_scheduled.m_pNext != &m_scheduled) {
        ScheduledEvent* event = EventFromLink(m_scheduled.m_pNext);
        if (event->m_time > m_pEngine->m_time) {
            break;
        }
        event->m_link.Unlink();
        CallSlot(event, kSlotEventFire);
    }

    // Look one update ahead for events that replace the wave of their track.
    const int32_t horizon = m_pEngine->m_updateInterval + static_cast<int32_t>(GetTickCount());
    ListNode* next = nullptr;
    for (ListNode* link = m_scheduled.m_pNext; link != &m_scheduled; link = next) {
        ScheduledEvent* event = EventFromLink(link);
        next = link->m_pNext;
        if (event->m_time > horizon) {
            break;
        }
        const uint32_t type = event->m_pData->Type();
        if (type != 10 && type != 11) {
            continue;
        }
        if (!static_cast<NextWaveEvent*>(event)->IsConditionMet()) {
            event->Cancel();
            continue;
        }
        event->m_pWave->m_pTrack->m_pPendingEvent = static_cast<NextWaveEvent*>(event);
        // Everything scheduled after it is cancelled. The original then goes
        // on with `next`, which has just been cancelled as well.
        ListNode* cancelled = link->m_pNext;
        while (cancelled != &m_scheduled) {
            ListNode* following = cancelled->m_pNext;
            reinterpret_cast<ScheduledEvent*>(cancelled)->Cancel();
            cancelled = following;
        }
    }

    // Put events whose reference event has started back on the schedule.
    for (ListNode* link = m_waiting.m_pNext; link != &m_waiting; link = next) {
        ScheduledEvent* event = EventFromLink(link);
        next = link->m_pNext;
        const ScheduledEvent* reference = event->m_pReference;
        if ((reference->m_flags & 0x80) == 0) {
            continue;
        }
        int32_t startTime = reference->m_endTime;
        if ((event->m_pData->m_header & 0x40000000) != 0) {
            startTime = reference->m_time;
        } else if ((reference->m_flags & 0x40) != 0) {
            startTime = reference->m_earlyEndTime;
        }
        if (m_pEngine->m_time - startTime >= event->GetTimeOffset()) {
            event->m_link.Unlink();
            event->Schedule();
        }
    }
}

/**
 * Sound::ReleaseFinished @ 0x82454550 | size: 0x88
 * Deletes the sound once it has stopped and no wave is busy any more.
 */
void Sound::ReleaseFinished() {
    if (m_state == kPlaybackStopped && !IsAnyWaveBusy()) {
        CallSlot(this, kSlotSoundDelete, 1u);
        return;
    }
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->ReleasePendingEvent();
    }
}

/** SoundFade_OnFadeOutFinished @ 0x82455540 | size: 0x10 */
void SoundFade_OnFadeOutFinished(Fade* fade) {
    auto* sound = reinterpret_cast<Sound*>(reinterpret_cast<uint8_t*>(fade) -
                                           offsetof(Sound, m_fade));
    sound->Stop(true);
}

// ── preparation ─────────────────────────────────────────────────────────────

/**
 * Sound::PrepareTracks @ 0x824557C8 | size: 0x178
 * Creates a track for each entry of the sound data and loads its first wave.
 */
Result Sound::PrepareTracks(int32_t startTime) {
    SetState(kPlaybackPreparing);
    bool allPrepared = true;
    for (uint8_t i = 0; i < m_pData->m_trackCount; ++i) {
        auto* track = static_cast<Track*>(XMemAlloc(sizeof(Track), kMemTagTrack));
        if (track == nullptr) {
            return kOutOfMemory;
        }
        track->Construct(m_pEngine, this, GetTrackData(i), i);
        const Result result = track->PrepareEvents(track->m_pData->m_eventOffset, startTime);
        if (result < 0) {
            CallSlot(track, 0, 1u);
            return result;
        }
        m_startTime = startTime;
        if (track->m_pWave == nullptr || track->m_pWave->m_state != kPlaybackPrepared) {
            allPrepared = false;
        }
        track->m_link.InsertBefore(&m_tracks);
    }
    const Result result = CreateRpcInstances();
    if (result >= 0 && allPrepared) {
        SetState(kPlaybackPrepared);
    }
    return result;
}

/**
 * Sound::PrepareSimple @ 0x82455AB0 | size: 0x160
 * A simple sound has no track data. It gets one track, driven by a "play wave"
 * event made up here.
 */
Result Sound::PrepareSimple(int32_t startTime) {
    SetState(kPlaybackPreparing);

    SimpleEventData& event = static_cast<SimpleSound*>(this)->m_event;
    event.m_header = (event.m_header & 0xC0000000) | 0x20000000 | 1;
    event.m_time = 0;
    event.m_separator = 0xFF;
    const auto* data = reinterpret_cast<const uint8_t*>(m_pData.Get());
    event.m_waveIndex = ReadU16(data + 9);
    event.m_waveBank = data[11];
    event.m_loopCount = 0;

    auto* track = static_cast<Track*>(XMemAlloc(sizeof(Track), kMemTagTrack));
    if (track == nullptr) {
        return kOutOfMemory;
    }
    track->Construct(m_pEngine, this, nullptr, 0);
    Result result = track->PrepareEvent(reinterpret_cast<EventData*>(&event), startTime);
    if (result < 0) {
        CallSlot(track, 0, 1u);
        return result;
    }
    m_startTime = startTime;
    track->m_link.InsertBefore(&m_tracks);

    result = CreateRpcInstances();
    if (result >= 0 && track->m_pWave != nullptr && track->m_pWave->m_state == kPlaybackPrepared) {
        SetState(kPlaybackPrepared);
    }
    return result;
}

/** Sound::CreateRpcInstances @ 0x82454960 | size: 0x15C */
Result Sound::CreateRpcInstances() {
    if ((m_pData->m_flags & kSoundHasSoundRpc) == 0) {
        return kOk;
    }
    const uint8_t count = GetRpcCount();
    m_pRpcInstances = CreateRpcArray(count);
    if (m_pRpcInstances == nullptr) {
        return kOutOfMemory;
    }
    Result result = kOk;
    for (uint8_t i = 0; i < count; ++i) {
        RpcData* data = m_pEngine->GetRpcData(GetRpcOffset(i));
        result = m_pRpcInstances[i].AttachToSound(m_pEngine, this, data);
        if (result < 0) {
            return result;
        }
        m_pRpcInstances[i].Evaluate();
    }
    return result;
}

/**
 * RpcInstance::Update @ 0x82453078 | size: 0x20
 * Only curves over the attack and the release time are evaluated on every update.
 */
void RpcInstance::Update() {
    const uint16_t variable = m_pData->m_variable;
    if (variable == kVariableAttackTime || variable == kVariableReleaseTime) {
        Evaluate();
    }
}

// ── volumes ─────────────────────────────────────────────────────────────────

/** Sound::GetVolume @ 0x82454AC0 | size: 0x74 */
float Sound::GetVolume() {
    const float categoryVolume = m_pEngine->GetCategoryVolume(m_pData->m_category);
    return m_pCue->m_fade.m_gain * m_volume * categoryVolume * m_rpcVolume * m_fade.m_gain;
}

/** Sound::UpdateVolume @ 0x82453DC8 | size: 0x50 */
void Sound::UpdateVolume() {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->UpdateVolume();
    }
}

/** Sound::SetChannelMatrix @ 0x82453E68 | size: 0x40 */
void Sound::SetChannelMatrix(ChannelMatrix* matrix) {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->SetChannelMatrix(matrix);
    }
}

/** Sound::UpdateChannelMatrix @ 0x82453EA8 | size: 0x40 */
void Sound::UpdateChannelMatrix(ChannelMatrix* matrix) {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->UpdateChannelMatrix(matrix);
    }
}

/** Sound::SetChannelMap @ 0x82453EE8 | size: 0x40 */
void Sound::SetChannelMap(ChannelVolumes* map) {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->SetChannelMap(map);
    }
}

/** Sound::SetChannelVolumes @ 0x82453F28 | size: 0x40 */
void Sound::SetChannelVolumes(ChannelVolumes* volumes) {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        TrackFromLink(link)->SetChannelVolumes(volumes);
    }
}

// ── queries ─────────────────────────────────────────────────────────────────

/** Sound::UsesWaveBank @ 0x82453D70 | size: 0x58 */
bool Sound::UsesWaveBank(const WaveBank* bank) {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        if (TrackFromLink(link)->UsesWaveBank(bank)) {
            return true;
        }
    }
    return false;
}

/** Sound::IsAnyWaveBusy @ 0x82453F68 | size: 0x64 */
bool Sound::IsAnyWaveBusy() {
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = link->m_pNext) {
        if (TrackFromLink(link)->IsBusy() != 0) {
            return true;
        }
    }
    return false;
}

/**
 * Sound::SetNotifyOnLoop @ 0x824542D0 | size: 0x30
 * Used by transition cues around the end of a loop; what the event does with
 * the argument was not established.
 */
void Sound::SetNotifyOnLoop(int32_t argument) {
    Track* track = FirstTrack();
    if (track == nullptr) {
        return;
    }
    if (ScheduledEvent* playEvent = track->m_pWave->m_pPlayEvent) {
        CallSlot(playEvent, kPlayEventSetNotifyOnLoop, argument);
    }
}

/** Sound::LoopsForever @ 0x82454158 | size: 0x64 */
bool Sound::LoopsForever() {
    Track* track = FirstTrack();
    if (track == nullptr) {
        return false;
    }
    ScheduledEvent* playEvent = track->m_pWave->m_pPlayEvent;
    return playEvent != nullptr && CallSlot<uint8_t>(playEvent, kPlayEventGetLoopCount) == 0xFF;
}

/** Sound::IsLooping @ 0x824541C0 | size: 0x64 */
bool Sound::IsLooping() {
    Track* track = FirstTrack();
    if (track == nullptr) {
        return false;
    }
    ScheduledEvent* playEvent = track->m_pWave->m_pPlayEvent;
    return playEvent != nullptr && CallSlot<uint8_t>(playEvent, kPlayEventGetLoopCount) != 0;
}

/**
 * Sound::GetTimeToLoopEnd @ 0x82454228 | size: 0xA8
 * Value of slot 0x28 of the play event for a looping sound, 0 otherwise. The caller uses
 * it as the time to leave the sound.
 */
int32_t Sound::GetTimeToLoopEnd() {
    return IsLooping() ? CallSlot<int32_t>(FirstTrack()->m_pWave->m_pPlayEvent, kPlayEventGetTimeToLoopEnd) : 0;
}

/**
 * Sound::PlaysWaveVariation @ 0x82454B38 | size: 0x40
 * Whether the sound picks its waves from a list (event type 3). Type 6, a list with one more
 * block of data in front, does not count.
 */
bool Sound::PlaysWaveVariation() {
    Track* track = FirstTrack();
    if (track == nullptr) {
        return false;
    }
    const ScheduledEvent* playEvent = track->m_pWave->m_pPlayEvent;
    return playEvent != nullptr && playEvent->m_pData->Type() == 3;
}

/**
 * Sound::FindUpcomingMarker @ 0x82454BE0 | size: 0x110
 * Marker event of the first track that is still to come and whose id lies in
 * the given range: the first, or a random one of up to 256.
 */
ScheduledMarker* Sound::FindUpcomingMarker(bool takeFirst, uint32_t minMarker,
                                           uint32_t maxMarker) {
    const auto now = static_cast<int32_t>(GetTickCount());
    ScheduledEvent* markers[256] = {};
    int32_t count = 0;
    for (ListNode* link = m_scheduled.m_pNext; link != &m_scheduled; link = link->m_pNext) {
        ScheduledEvent* event = EventFromLink(link);
        const EventData* data = event->m_pData;
        if (event->m_pWave->m_pTrack != FirstTrack() ||
            (data->Type() != kEventMarker && data->Type() != kEventMarkerRepeated) ||
            event->m_endTime <= now || data->m_marker < minMarker || data->m_marker > maxMarker) {
            continue;
        }
        markers[count++] = event;
        if (takeFirst || count == 256) {
            break;
        }
    }
    if (count == 0) {
        return nullptr;
    }
    const int32_t index = takeFirst ? 0 : m_pEngine->Random(0, count - 1);
    return static_cast<ScheduledMarker*>(markers[index]);
}

/**
 * Sound::GetEndTimeTracked @ 0x82454B78 | size: 0x68
 * Latest end of the scheduled events of the first track. An event of type 0
 * decides alone.
 */
int32_t Sound::GetEndTimeTracked() {
    int32_t endTime = 0;
    for (ListNode* link = m_scheduled.m_pNext; link != &m_scheduled; link = link->m_pNext) {
        const ScheduledEvent* event = EventFromLink(link);
        if (event->m_pWave->m_pTrack != FirstTrack()) {
            continue;
        }
        if (event->m_pData->Type() == 0) {
            return event->m_endTime;
        }
        if (event->m_endTime > endTime) {
            endTime = event->m_endTime;
        }
    }
    return endTime;
}

/** Sound::GetEndTimeSimple @ 0x82455A60 | size: 0x50 */
int32_t Sound::GetEndTimeSimple() {
    ScheduledEvent* playEvent = FirstTrack()->m_pWave->m_pPlayEvent;
    return m_playTick - m_startTime + CallSlot<int32_t>(playEvent, 0x0C);
}

/**
 * ScheduledEvent::GetTimeOffset @ 0x82452880 | size: 0x28
 * The original also tests for a negative offset, but only after masking the
 * sign bit away, so the result is never negative.
 */
int32_t ScheduledEvent::GetTimeOffset() const {
    return static_cast<int32_t>(m_pData->Offset());
}

// ── tables in the sound data ────────────────────────────────────────────────
//
// The RPC table starts with its size in bytes (u16) and the number of curves
// that apply to the whole sound (u8), followed by four bytes per curve. With
// track curves, another count and list follows for each track.

/** Sound::GetRpcTableTracked @ 0x82455688 | size: 0x10 */
uint8_t* Sound::GetRpcTableTracked() {
    return reinterpret_cast<uint8_t*>(m_pData.Get()) + 0x0A;
}

/** Sound::GetRpcTableSimple @ 0x824559E0 | size: 0x10 */
uint8_t* Sound::GetRpcTableSimple() {
    return reinterpret_cast<uint8_t*>(m_pData.Get()) + 0x0C;
}

/** Sound::GetRpcTableSizeTracked @ 0x82455630 | size: 0x10 */
uint16_t Sound::GetRpcTableSizeTracked() {
    return ReadU16(GetRpcTableTracked());
}

/** Sound::GetRpcTableSizeSimple @ 0x82455988 | size: 0x10 */
uint16_t Sound::GetRpcTableSizeSimple() {
    return ReadU16(GetRpcTableSimple());
}

/** Sound::GetDspTableSizeSimple @ 0x82455998 | size: 0x48 */
uint16_t Sound::GetDspTableSizeSimple() {
    auto* const start = reinterpret_cast<uint8_t*>(m_pData.Get());
    return ReadU16(start + ReadU16(CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable)) + 0x0C);
}

/** Sound::GetDspTableSizeTracked @ 0x82455640 | size: 0x44 */
uint16_t Sound::GetDspTableSizeTracked() {
    const auto* rpcTable = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable);
    return ReadU16(reinterpret_cast<uint8_t*>(m_pData.Get()) + ReadU16(rpcTable) + 0x0A);
}

/**
 * Sound::GetDspTableSize @ 0x82455598 | size: 0x94
 * The DSP table follows the RPC table, if there is one.
 */
uint16_t Sound::GetDspTableSize() {
    const auto* tables = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable);
    uint16_t rpcTableSize = 0;
    if ((m_pData->m_flags & kSoundHasRpcMask) != 0) {
        rpcTableSize = ReadU16(CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable));
    }
    return ReadU16(tables + rpcTableSize);
}

/** Sound::GetRpcCount @ 0x82454318 | size: 0x90 */
uint8_t Sound::GetRpcCount() {
    const auto* table = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable);
    if ((m_pData->m_flags & kSoundHasEffectRpc) == 0) {
        return table[2];
    }
    const uint8_t skipped = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable)[2];
    return table[skipped * 4 + 3];
}

/** Sound::GetTrackRpcCount @ 0x82454838 | size: 0x8C */
uint8_t Sound::GetTrackRpcCount(uint8_t trackIndex) {
    const uint8_t* list = CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable) + 2;
    if ((m_pData->m_flags & kSoundHasSoundRpc) != 0) {
        list += GetRpcCount() * 4 + 1;
    }
    for (uint8_t i = 0; i < trackIndex; ++i) {
        list += *list * 4 + 1;
    }
    return *list;
}

/** Sound::GetTrackData @ 0x82455708 | size: 0xBC */
TrackData* Sound::GetTrackData(uint8_t index) {
    uint16_t rpcTableSize = 0;
    if ((m_pData->m_flags & kSoundHasRpcMask) != 0) {
        rpcTableSize = ReadU16(CallSlot<const uint8_t*>(this, kSlotSoundGetRpcTable));
    }
    uint16_t dspTableSize = 0;
    if ((m_pData->m_flags & kSoundHasDsp) != 0) {
        dspTableSize = GetDspTableSize();
    }
    uint8_t* tracks = reinterpret_cast<uint8_t*>(m_pData.Get()) + 0x0A + rpcTableSize + dspTableSize;
    return reinterpret_cast<TrackData*>(tracks) + index;
}

// ── destruction ─────────────────────────────────────────────────────────────

/** Sound::Destroy @ 0x824543A8 | size: 0x144 */
void Sound::Destroy() {
    m_vtable = kVtableSoundBase;
    m_fade.m_vtable = kVtableSoundFade;
    if (m_countedInCategory != 0) {
        m_countedInCategory = 0;
        m_pEngine->RemoveCategoryInstance(m_pData->m_category);
    }
    ListNode* next = nullptr;
    for (ListNode* link = m_tracks.m_pNext; link != &m_tracks; link = next) {
        next = link->m_pNext;
        link->Unlink();
        CallSlot(link, 0, 1u);
    }
    if (m_pRpcInstances != nullptr) {
        uint32_t* count = reinterpret_cast<uint32_t*>(m_pRpcInstances.Get()) - 1;
        if (*count != 0) {
            // Deletes the whole array: bit 0 frees it, bit 1 marks an array.
            CallSlot(&m_pRpcInstances->m_link, 0, 3u);
        } else {
            rage_free(count);
        }
    }
    if ((m_flags & kSoundOwnedByCue) != 0) {
        CallSlot(m_pCue, kSlotOnSoundDestroyed, this);
    }
    CallSlot(&m_pCue->m_observable, 4, this);
    m_waiting.m_vtable = kVtableListNode;
    m_scheduled.m_vtable = kVtableListNode;
    m_tracks.m_vtable = kVtableListNode;
    m_fade.DestroyBase();
}

/** Sound::DeleteTracked @ 0x82455698 | size: 0x70 */
Sound* Sound::DeleteTracked(uint32_t flags) {
    m_vtable = kVtableTrackedSound;
    m_fade.m_vtable = kVtableSoundFade;
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, 0x20848015);
    }
    return this;
}

/** Sound::DeleteSimple @ 0x824559F0 | size: 0x70 */
Sound* Sound::DeleteSimple(uint32_t flags) {
    m_vtable = kVtableSimpleSound;
    m_fade.m_vtable = kVtableSoundFade;
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, 0x20848016);
    }
    return this;
}

// ── tracks ──────────────────────────────────────────────────────────────────

/** Track::Construct @ 0x8245A4F8 | size: 0xA4 */
Track* Track::Construct(Engine* engine, Sound* sound, TrackData* data, uint8_t index) {
    m_pitch = 0.0f;
    m_link.m_pNext = &m_link;
    m_link.m_pPrev = &m_link;
    m_rpcPitch = 0.0f;
    m_pEngine = engine;
    m_pData = data;
    m_pSound = sound;
    m_link.m_vtable = kVtableTrack;
    m_rpcVolume = 1.0f;
    m_index = index;
    m_pWave = nullptr;
    m_pNextWave = nullptr;
    m_pPendingEvent = nullptr;
    m_pRpcInstances = nullptr;
    m_flags = 0;
    SetVolume(data != nullptr ? kTrackVolumes[data->m_volume] : 1.0f);
    return this;
}

/** Track::PrepareEvent @ 0x8245A1F0 | size: 0xCC */
Result Track::PrepareEvent(EventData* event, int32_t startTime) {
    Result result = CreateRpcInstances();
    auto* wave = static_cast<Wave*>(XMemAlloc(sizeof(Wave), kMemTagWave));
    if (wave != nullptr) {
        wave->Construct(m_pEngine, this);
    }
    m_pWave = wave;
    if (wave == nullptr) {
        return kOutOfMemory;
    }
    if (result >= 0) {
        result = wave->PrepareSingle(event, startTime);
        if (result >= 0) {
            EvaluateRpcInstances();
            return result;
        }
    }
    CallSlot(m_pWave, 0, 1u);
    m_pWave = nullptr;
    return result;
}

/** Track::PrepareEvents @ 0x8245A2C0 | size: 0x58 */
Result Track::PrepareEvents(uint32_t eventOffset, int32_t startTime) {
    CreateRpcInstances();
    GuestPtr<Wave> wave;
    const Result result = CreateWave(eventOffset, &wave, startTime);
    if (result >= 0) {
        m_pWave = wave;
        EvaluateRpcInstances();
    }
    return result;
}

/** Track::Play @ 0x82459A48 | size: 0x8 */
Result Track::Play() {
    return m_pWave->Play();
}

/** Track::Pause @ 0x82459D70 | size: 0x18 */
Result Track::Pause(bool pause) {
    return m_pWave != nullptr ? m_pWave->Pause(pause) : kOk;
}

/**
 * Track::Stop @ 0x8245A150 | size: 0x9C
 * Stops at once when nothing would keep the wave going until its release.
 */
Result Track::Stop(bool immediate) {
    Result result = kOk;
    if (m_pWave != nullptr) {
        if (!immediate) {
            ScheduledEvent* playEvent = nullptr;
            if (HasReleaseVolumeRpc()) {
                playEvent = m_pWave->m_pPlayEvent;
            }
            immediate = playEvent == nullptr || CallSlot<int32_t>(playEvent, kPlayEventHasStarted) == 0;
        }
        result = m_pWave->Stop(immediate);
    }
    if (m_pNextWave != nullptr) {
        m_pEngine->ReleaseWave(m_pNextWave);
        m_pNextWave = nullptr;
    }
    return result;
}

/** Track::Update @ 0x8245A5A0 | size: 0xB0 */
void Track::Update() {
    if ((m_pSound->m_pData->m_flags & kSoundHasTrackRpc) != 0) {
        const uint8_t count = m_pSound->GetTrackRpcCount(m_index);
        for (uint8_t i = 0; i < count; ++i) {
            m_pRpcInstances[i].Update();
        }
    }
    m_pWave->Update();
    if ((m_flags & kTrackSwitchPending) != 0 && m_pNextWave != nullptr &&
        m_pNextWave->m_state == kPlaybackPrepared) {
        m_flags &= static_cast<uint8_t>(~kTrackSwitchPending);
        SwitchToNextWave();
    }
}

/**
 * Track::SwitchToNextWave @ 0x8245A380 | size: 0x88
 * If the next wave is not ready yet, Update tries again later.
 */
void Track::SwitchToNextWave() {
    if (m_pNextWave == nullptr || m_pNextWave->m_state != kPlaybackPrepared) {
        m_flags |= kTrackSwitchPending;
        return;
    }
    m_pEngine->ReleaseWave(m_pWave);
    m_pWave = m_pNextWave;
    m_pNextWave = nullptr;
    m_pWave->Play();
}

/** Track::SetVolume @ 0x8245A408 | size: 0x84 */
void Track::SetVolume(float volume) {
    m_volume = volume >= 0.0f ? volume : 0.0f;
    UpdateVolume();
}

/** Track::UpdateVolume @ 0x82459C10 | size: 0x64 */
void Track::UpdateVolume() {
    if (m_pWave != nullptr) {
        m_pWave->SetVolume(m_volume * m_pSound->GetVolume() * m_rpcVolume);
    }
}

/** Track::SetPitch @ 0x8245A490 | size: 0x68 */
void Track::SetPitch(float pitch) {
    m_pitch = pitch;
    if (m_pWave != nullptr) {
        m_pWave->SetPitch(m_pSound->GetPitch() + m_rpcPitch + pitch);
    }
}

/** Track::Delete @ 0x8245A0F8 | size: 0x58 */
Track* Track::Delete(uint32_t flags) {
    Destroy();
    if ((flags & 1) != 0) {
        XMemFree(this, kMemTagTrack);
    }
    return this;
}

/**
 * Track::ReleasePendingEvent @ 0x8245A650 | size: 0x48
 * Loads the wave chosen by the pending event as the next wave.
 */
void Track::ReleasePendingEvent() {
    if (m_pPendingEvent != nullptr) {
        LoadNextWave(m_pPendingEvent);
        m_pPendingEvent = nullptr;
    }
    // The original also calls an empty debug function here.
}

/** Track::UsesWaveBank @ 0x82459B98 | size: 0x78 */
bool Track::UsesWaveBank(const WaveBank* bank) {
    return (m_pWave != nullptr && m_pWave->UsesWaveBank(bank)) ||
           (m_pNextWave != nullptr && m_pNextWave->UsesWaveBank(bank));
}

/** Track::IsBusy @ 0x82459D58 | size: 0x18 */
int32_t Track::IsBusy() {
    return m_pWave != nullptr ? m_pWave->IsBusy() : 0;
}

/** Track::SetReverbSend @ 0x82459C78 | size: 0x14 */
void Track::SetReverbSend(float value) {
    if (m_pWave != nullptr) {
        m_pWave->SetReverbSend(value);
    }
}

/** Track::SetChannelMatrix @ 0x82459CF8 | size: 0x18 */
void Track::SetChannelMatrix(ChannelMatrix* matrix) {
    if (m_pWave != nullptr) {
        m_pWave->SetChannelMatrix(matrix);
    }
}

/** Track::UpdateChannelMatrix @ 0x82459D10 | size: 0x18 */
void Track::UpdateChannelMatrix(ChannelMatrix* matrix) {
    if (m_pWave != nullptr) {
        m_pWave->UpdateChannelMatrix(matrix);
    }
}

/** Track::SetChannelMap @ 0x82459D28 | size: 0x18 */
void Track::SetChannelMap(ChannelVolumes* map) {
    if (m_pWave != nullptr) {
        m_pWave->SetChannelMap(map);
    }
}

/** Track::SetChannelVolumes @ 0x82459D40 | size: 0x18 */
void Track::SetChannelVolumes(ChannelVolumes* volumes) {
    if (m_pWave != nullptr) {
        m_pWave->SetChannelVolumes(volumes);
    }
}

// ── waves ───────────────────────────────────────────────────────────────────

/** Wave::Play @ 0x82459048 | size: 0xC4 */
Result Wave::Play() {
    if (m_state != kPlaybackPrepared) {
        m_flags |= kWavePlayPending;
        return kOk;
    }
    m_playTick = static_cast<int32_t>(GetTickCount());
    m_activeEvents = m_eventCount;
    m_state = kPlaybackPlaying;
    for (uint8_t i = 0; i < m_eventCount; ++i) {
        ScheduledEvent* event = m_pEvents[i];
        if ((event->m_pData->m_header & 0x20000000) != 0) {
            event->Schedule();
        } else {
            m_pTrack->m_pSound->AddWaiting(event);
        }
    }
    return kOk;
}

/** Wave::Update @ 0x824598F8 | size: 0x8C */
void Wave::Update() {
    if (m_state == kPlaybackPreparing && m_pPlayEvent != nullptr &&
        CallSlot<int32_t>(m_pPlayEvent, kPlayEventIsPrepared) != 0) {
        m_state = kPlaybackPrepared;
    }
    if ((m_flags & kWavePlayPending) != 0 && m_state == kPlaybackPrepared) {
        m_flags &= static_cast<uint8_t>(~kWavePlayPending);
        Play();
    }
}

/** Wave::Pause @ 0x82458E88 | size: 0x28 */
Result Wave::Pause(bool pause) {
    return m_pPlayEvent != nullptr
               ? CallSlot<Result>(m_pPlayEvent, kPlayEventPause, static_cast<int32_t>(pause))
               : kOk;
}

/** Wave::SetVolume @ 0x82458D80 | size: 0x20 */
void Wave::SetVolume(float volume) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventSetVolume, volume);
    }
}

/**
 * Wave::SetReverbSend @ 0x82458DA0 | size: 0x20
 * See Sound::SetReverbSend.
 */
void Wave::SetReverbSend(float value) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventSetReverbSend, value);
    }
}

/** Wave::SetChannelMatrix @ 0x82458DE0 | size: 0x20 */
void Wave::SetChannelMatrix(ChannelMatrix* matrix) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventSetChannelMatrix, matrix);
    }
}

/** Wave::UpdateChannelMatrix @ 0x82458E00 | size: 0x20 */
void Wave::UpdateChannelMatrix(ChannelMatrix* matrix) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventUpdateChannelMatrix, matrix);
    }
}

/** Wave::SetChannelMap @ 0x82458E20 | size: 0x20 */
void Wave::SetChannelMap(ChannelVolumes* map) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventSetChannelMap, map);
    }
}

/** Wave::SetChannelVolumes @ 0x82458E40 | size: 0x20 */
void Wave::SetChannelVolumes(ChannelVolumes* volumes) {
    if (m_pPlayEvent != nullptr) {
        CallSlot(m_pPlayEvent, kPlayEventSetChannelVolumes, volumes);
    }
}

/** Wave::IsBusy @ 0x82458E60 | size: 0x28 */
int32_t Wave::IsBusy() {
    return m_pPlayEvent != nullptr ? CallSlot<int32_t>(m_pPlayEvent, kPlayEventIsBusy) : 0;
}

/** Wave::UsesWaveBank @ 0x82458D28 | size: 0x54 */
bool Wave::UsesWaveBank(const WaveBank* bank) {
    return m_pPlayEvent != nullptr && CallSlot<WaveBank*>(m_pPlayEvent, kPlayEventGetWaveBank) == bank;
}

/** DeleteWave @ 0x824598A0 | size: 0x58 */
void* DeleteWave(void* wave, uint32_t flags) {
    static_cast<Wave*>(wave)->Destroy();
    if ((flags & 1) != 0) {
        XMemFree(wave, kMemTagWave);
    }
    return wave;
}

}  // namespace xact
