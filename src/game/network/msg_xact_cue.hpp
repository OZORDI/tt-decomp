/**
 * msg_xact_cue.hpp — XACT cues, sounds and tracks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A Cue is what the game plays. It owns a Sound, which owns one Track per
 * wave being played. A TransitionCue picks its sound from a variable and
 * crossfades when the variable moves to another range.
 *
 * See msg_xact.hpp for where these names come from.
 */
#pragma once

#include "game/network/msg_xact.hpp"

namespace xact {

struct Sound;
struct Track;
struct Cue;
struct Wave;
struct WaveInstance;
struct WaveBank;
struct SoundBank;
struct TransitionCue;

// ── Track ───────────────────────────────────────────────────────────────────

#pragma pack(push, 1)
struct TrackData {
    uint8_t  m_volume;       // +0x00  index into the table at 0x820050A0
    BigEndian<uint32_t> m_eventOffset;  // +0x01
};
#pragma pack(pop)

// One track of a playing sound, 0x40 bytes. Tracks are list nodes of
// Sound::m_tracks.
struct Track {
    ListNode            m_link;           // +0x00
    GuestPtr<Engine>    m_pEngine;        // +0x0C
    GuestPtr<TrackData> m_pData;          // +0x10  null for a simple sound
    GuestPtr<Sound>     m_pSound;         // +0x14
    GuestPtr<Wave>      m_pWave;          // +0x18
    GuestPtr<Wave>      m_pNextWave;      // +0x1C
    uint8_t             m_flags;          // +0x20  bit 7: play m_pNextWave when it is ready
    GuestPtr<struct NextWaveEvent> m_pPendingEvent;  // +0x24
    float               m_volume;         // +0x28
    float               m_pitch;          // +0x2C
    uint8_t             m_index;          // +0x30
    GuestPtr<struct RpcInstance> m_pRpcInstances;  // +0x34
    float               m_rpcVolume;      // +0x38  volume factor
    float               m_rpcPitch;       // +0x3C

    Track* Construct(Engine* engine, Sound* sound, TrackData* data, uint8_t index);  // @ 0x8245A4F8
    Result PrepareEvent(EventData* event, int32_t startTime);    // @ 0x8245A1F0
    Result PrepareEvents(uint32_t eventOffset, int32_t startTime);  // @ 0x8245A2C0
    Result Play();                                               // @ 0x82459A48
    Result Pause(bool pause);                                    // @ 0x82459D70
    Result Stop(bool immediate);                                 // @ 0x8245A150
    void Destroy();                                              // @ 0x82459988
    Track* Delete(uint32_t flags);                               // @ 0x8245A0F8
    float GetVolume();                                           // @ 0x82459A50
    float GetPitch();                                            // @ 0x82459A98
    void SetPitch(float pitch);                                  // @ 0x8245A490
    void SetVolume(float volume);                                // @ 0x8245A408
    void UpdateVolume();                                         // @ 0x82459C10
    void Update();                                               // @ 0x8245A5A0
    void SwitchToNextWave();                                     // @ 0x8245A380
    Result CreateRpcInstances();                                 // @ 0x82459F30
    void EvaluateRpcInstances();                                 // @ 0x8245A088
    void SetRpcVolume(float volume);                             // @ 0x82459E40
    void SetRpcPitch(float pitch);                               // @ 0x82459EC8
    void UpdatePitch();                                          // @ 0x82459C90
    bool HasReleaseVolumeRpc();                                  // @ 0x82459D88
    Result CreateWave(uint32_t eventOffset, GuestPtr<Wave>* result, int32_t startTime);  // @ 0x82459AE0
    void LoadNextWave(const struct NextWaveEvent* event);        // @ 0x8245A318
    void ReleasePendingEvent();                                  // @ 0x8245A650
    bool UsesWaveBank(const WaveBank* bank);                     // @ 0x82459B98
    int32_t IsBusy();                                       // @ 0x82459D58, not 0 while the wave is busy
    void SetReverbSend(float value);                    // @ 0x82459C78
    void SetChannelMatrix(ChannelMatrix* matrix);                // @ 0x82459CF8
    void UpdateChannelMatrix(ChannelMatrix* matrix);             // @ 0x82459D10
    void SetChannelMap(ChannelVolumes* map);                     // @ 0x82459D28
    void SetChannelVolumes(ChannelVolumes* volumes);             // @ 0x82459D40
};
static_assert(sizeof(Track) == 0x40, "Track is overlaid on guest memory");

// ── Sound ───────────────────────────────────────────────────────────────────

// Runtime parameter control: a curve that maps a variable to a sound
// parameter. The names are inferred.
struct RpcInstance {
    uint32_t           m_vtable;      // +0x00  slot 0x00: Apply
    ListNode           m_link;        // +0x04  slot 0x00: deleting destructor
    GuestPtr<Engine>   m_pEngine;     // +0x10
    GuestPtr<RpcData>  m_pData;       // +0x14
    GuestPtr<Variable> m_pVariable;   // +0x18
    GuestPtr<Track>    m_pTrack;      // +0x1C  null for a curve of the whole sound
    GuestPtr<Sound>    m_pSound;      // +0x20  null for a curve of a track
    float              m_lastValue;   // +0x24
    int32_t            m_hasLastValue;  // +0x28
    int32_t            m_isAttackRunning;  // +0x2C  at 0 the attack time is no longer followed

    void Construct();                 // @ 0x82453098
    Result AttachToSound(Engine* engine, Sound* sound, RpcData* data);   // @ 0x82453198
    Result AttachToTrack(Engine* engine, Track* track, RpcData* data);   // @ 0x82453250
    Result AttachToEffect(Engine* engine, RpcData* data);                // @ 0x82453308
    void Apply(float variable);       // @ 0x82452A30
    void Destroy();                   // @ 0x82453108
    void Evaluate();                  // @ 0x82452EE0
    void Update();                    // @ 0x82453078

private:
    Result ObserveVariable(Cue* cue);
};
static_assert(sizeof(RpcInstance) == 0x30, "RpcInstance is overlaid on guest memory");
constexpr uint32_t kVtableRpc     = 0x82004A4C;
constexpr uint32_t kVtableRpcLink = 0x82004A48;
RpcInstance* CreateRpcArray(uint8_t count);
void* DeleteRpcInstance(RpcInstance* rpc, uint32_t flags);        // @ 0x8244BC40
void* DeleteRpcInstanceFromLink(ListNode* link, uint32_t flags);  // @ 0x82453100

// An event waiting to happen: on Sound::m_scheduled when its time is known, on
// Sound::m_waiting while it waits for m_pReference.
struct ScheduledEvent {
    ListNode                 m_link;         // +0x00  slot 0x04: Fire
    GuestPtr<Engine>         m_pEngine;      // +0x0C
    GuestPtr<EventData>      m_pData;        // +0x10
    int32_t                  m_time;         // +0x14
    int32_t                  m_earlyEndTime;  // +0x18  a time as well
    int32_t                  m_endTime;      // +0x1C
    uint32_t                 m_startTime;    // +0x20
    GuestPtr<ScheduledEvent> m_pReference;   // +0x24
    uint8_t                  m_flags;        // +0x28
    GuestPtr<Wave>           m_pWave;        // +0x2C

    // Virtual functions, with their places in the table at 0x82004A34.
    ScheduledEvent* Delete(uint32_t flags);  // [0] @ 0x82452770
    void Fire();                             // [1] @ 0x824522E0
    Result Prepare(int32_t time);            // [2] @ 0x82452760
    void SetScheduled(int32_t isScheduled);  // [4] @ 0x82452740

    int32_t GetTimeOffset() const;           // @ 0x82452880
    void Cancel();                           // @ 0x824527C0
    void Schedule();                         // @ 0x824528A8
    void Finish();                           // @ 0x82452378
    void Reset();                            // @ 0x82452250
    void Vary(const struct WaveVariation* variation);  // @ 0x82452400

protected:
    void DestroyBase();                      // @ 0x824522D0
    void ConstructBase(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                       bool isInWaveList);   // @ 0x824526E8
};
static_assert(sizeof(ScheduledEvent) == 0x30, "ScheduledEvent is overlaid on guest memory");
constexpr uint8_t kEventScheduled = 0x20;  // in ScheduledEvent::m_flags

// How an event changes the volume and the pitch of its track by a random amount.
#pragma pack(push, 1)
struct WaveVariation {
    enum Mode : uint32_t { kReplace = 0, kAdd = 1, kSubtract = 2, kPercent = 3 };

    BigEndian<int16_t> m_minPitch;   // +0x00  hundredths of a semitone
    BigEndian<int16_t> m_maxPitch;   // +0x02
    uint8_t            m_minVolume;  // +0x04  index into kVolumeLevels
    uint8_t            m_maxVolume;  // +0x05
    uint8_t            m_flags;      // +0x06  bits 0..1 Mode of the volume, 2..3 Mode of the pitch, see kVary*

    uint32_t VolumeMode() const { return m_flags & 3; }
    uint32_t PitchMode() const { return m_flags >> 2 & 3; }
};
#pragma pack(pop)
constexpr uint8_t kVaryPitchEachLoop  = 0x10;  // otherwise only once
constexpr uint8_t kVaryVolumeEachLoop = 0x20;
constexpr uint8_t kVaryPitch          = 0x40;
constexpr uint8_t kVaryVolume         = 0x80;

// What a playing event says of the wave that it plays, and what a wave instance answers.
constexpr Result kNoNextWave = static_cast<Result>(0x8AC70006);

// The event that plays one wave.
struct PlayEvent : ScheduledEvent {
    uint32_t m_notifyOnLoop;  // +0x30
    uint8_t  m_loopCount;  // +0x34  from the data
    uint32_t m_reservedAfterLoopCount;  // +0x38  always 0, purpose unknown
    GuestPtr<WaveInstance> m_pWaveInstance;  // +0x3C  what plays
    int32_t  m_startTick;    // +0x40
    int32_t  m_releaseTick;  // +0x44

    PlayEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                         uint32_t reservedAfterLoopCount);    // @ 0x8245D3E8
    PlayEvent* DeleteBase(uint32_t flags);             // @ 0x8245D718

    // Virtual functions, with their places in the table at 0x82005590.
    PlayEvent* Delete(uint32_t flags);                 // [0]  @ 0x8245D780
    void Fire();                                       // [1]  @ 0x8245D460
    Result Prepare(int32_t time);                      // [2]  @ 0x8245D818
    int32_t GetDuration();                             // [3]  @ 0x8245D960
    void SetScheduled(int32_t isScheduled);            // [4]  @ 0x8245D5F0
    int32_t IsPrepared();                              // [5]  @ 0x8245F040
    int32_t HasStarted();                              // [6]  @ 0x8245F0A8
    void ForgetWaveInstance();                         // [7]  @ 0x8245F4F8
    void OnWaveLooped();                               // [8]  @ 0x8245D630
    void SetNotifyOnLoop(int32_t notifyOnLoop);        // [9]  @ 0x82488828
    int32_t GetTimeToLoopEnd();                        // [10] @ 0x8245D688
    int32_t IsBusy();                                  // [11] @ 0x8245EED0
    uint8_t GetLoopCount();                            // [12] @ 0x8245D458
    struct WaveBank* GetWaveBank();                    // [13] @ 0x8245D580
    WaveInstance* GetWaveInstance();                   // [14] @ 0x820F0730
    Result Stop(int32_t immediate);                    // [15] @ 0x8245D4E0
    void SetVolume(float volume);                      // [16] @ 0x8245D030
    void SetReverbSend(float volume);                  // [17] @ 0x8245D098
    void SetPitch(float pitch);                        // [18] @ 0x8245D100
    void SetChannelMap(ChannelVolumes* map);           // [19] @ 0x8245D238
    void SetChannelVolumes(ChannelVolumes* volumes);   // [20] @ 0x8245D2A0
    Result Pause(int32_t isPaused);                    // [21] @ 0x8245D308
    const WaveVariation* GetVariation();               // [22] @ 0x8245DA10
    void Vary();                                       // [23] @ 0x8245D388
    void SetWaveInstance(WaveInstance* instance);      // [25] @ 0x824834A0
    Result ChooseNextWave(uint16_t* index, uint8_t* bank);  // [26] @ 0x8245D3D8
    int32_t GetStartTick();                            // [27] @ 0x82483350
    int32_t GetReleaseTick();                          // [28] @ 0x8248DBC8
    void SetChannelMatrix(ChannelMatrix* matrix);      // [29] @ 0x8245D168
    void UpdateChannelMatrix(ChannelMatrix* matrix);   // [30] @ 0x8245D1D0
};
static_assert(sizeof(PlayEvent) == 0x48, "PlayEvent is overlaid on guest memory");

// The event that makes Track::ReleasePendingEvent load another wave.
struct NextWaveEvent : ScheduledEvent {
    int32_t  m_isUnconditional;  // +0x30
    int32_t  m_hasEventOffset;   // +0x34  the data has an offset of events at +0x29

    NextWaveEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                             int32_t hasEventOffset);  // @ 0x8245A698

    // Virtual functions, with their places in the table at 0x820054A4.
    NextWaveEvent* Delete(uint32_t flags);  // [0] @ 0x8245A6F0
    void Fire();                            // [1] @ 0x8245A7A0

    bool IsConditionMet();   // @ 0x8245A758
};

// How often an event happens again.
struct RepeatData {
    BigEndian<uint16_t> m_count;     // +0x00  kRepeatForever, or the number of repeats
    BigEndian<uint16_t> m_interval;  // +0x02  ms
};
constexpr uint16_t kRepeatForever = 0xFFFF;

// Base class of the events that can happen more than once. Its functions are in xact_parameter_event.cpp.
struct RepeatingEvent : ScheduledEvent {
    uint16_t             m_repeatIndex;  // +0x30
    GuestPtr<RepeatData> m_pRepeats;     // +0x34  null without repeats
    uint16_t             m_repeatsLeft;  // +0x38

    // Virtual functions, with their places in the table at 0x820057A4.
    RepeatingEvent* Delete(uint32_t flags);  // [0] @ 0x8245FA50
    void Fire();                             // [1] @ 0x8245FA18
    Result Prepare(int32_t time);            // [2] @ 0x8245FB68
    int32_t GetDuration();                   // [3] @ 0x8245DBC8

protected:
    void ConstructRepeating(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference,
                            RepeatData* repeats, bool isInWaveList);  // @ 0x8245F998
    void DestroyRepeating();                 // @ 0x8245FA08
    void Repeat();                           // @ 0x8245FAB8
};
static_assert(sizeof(RepeatingEvent) == 0x3C, "RepeatingEvent is overlaid on guest memory");

// A marker. A TransitionCue waits for them.
struct ScheduledMarker : RepeatingEvent {
    enum Kind : int32_t { kNotify = 0, kNextWave = 1 };

    int32_t                m_kind;           // +0x3C  Kind
    int32_t                m_isWaitedFor;    // +0x40  set while TransitionCue::m_pLeaveMarker points here
    GuestPtr<WaveInstance> m_pWaveInstance;  // +0x44  only for kNextWave: it asks for its next wave

    ScheduledMarker* Construct(Engine* engine, Wave* wave, EventData* data, int32_t kind, ScheduledEvent* reference,
                               RepeatData* repeats, bool isInWaveList, WaveInstance* waveInstance);  // @ 0x8245DAE8
    void Destroy();                           // @ 0x8245DB50

    // Virtual functions, with their places in the table at 0x82005624. [2] and [3] are those of RepeatingEvent.
    ScheduledMarker* Delete(uint32_t flags);  // [0] @ 0x8245DB60
    void Fire();                              // [1] @ 0x8245DCC8

private:
    void PostNotification(NotificationType type);  // @ 0x8245DBF0
};
static_assert(sizeof(ScheduledMarker) == 0x48, "ScheduledMarker is overlaid on guest memory");

constexpr uint8_t kSoundPaused       = 0x20;
constexpr uint8_t kSoundPlayPending  = 0x40;
constexpr uint8_t kSoundOwnedByCue   = 0x10;

// A playing sound. Virtual slots: 0x00 OnSourceDestroyed, 0x04 deleting
// destructor, 0x08 Prepare, 0x0C GetEndTime, 0x10 GetRpcTable. The three-way
// split of the last ones depends on SoundData bit 0: sounds with tracks use the
// vtable at 0x82004ECC (0x80 bytes), simple ones 0x82004EF0 (0x8C bytes).
struct Sound {
    uint32_t            m_vtable;          // +0x00
    Fade                m_fade;            // +0x04  fade-out finished: Stop(true)
    GuestPtr<SoundData> m_pData;           // +0x1C
    GuestPtr<Engine>    m_pEngine;         // +0x20
    ListNode            m_tracks;          // +0x24
    GuestPtr<Cue>       m_pCue;            // +0x30
    uint8_t             m_flags;           // +0x34
    ListNode            m_scheduled;       // +0x38  ScheduledEvent, ordered by time
    ListNode            m_waiting;         // +0x44  ScheduledEvent
    int32_t             m_state;           // +0x50  PlaybackState
    int32_t             m_countedInCategory;  // +0x54
    float               m_volume;          // +0x58
    float               m_pitch;           // +0x5C  -2 to 2, 1 for 1200 units of the sound data
    GuestPtr<struct RpcInstance> m_pRpcInstances;  // +0x60  the element count precedes them
    int32_t             m_playTick;        // +0x64
    int32_t             m_startTime;       // +0x68
    int32_t             m_pauseTick;       // +0x6C
    float               m_rpcVolume;       // +0x70  volume factor
    float               m_rpcReverbSend;   // +0x74  starts with 1
    float               m_rpcPitch;        // +0x78
    int32_t             m_stopImmediately;  // +0x7C

    Track* FirstTrack() const {
        return reinterpret_cast<Track*>(m_tracks.m_pNext.Get());
    }
    bool IsPlaying() const { return m_state == kPlaybackPlaying || m_state == kPlaybackStopping; }

    void ConstructBase(Engine* engine, Cue* cue, SoundData* data);       // @ 0x82454CF0
    Sound* ConstructTracked(Engine* engine, Cue* cue, SoundData* data);  // @ 0x82455550
    Sound* ConstructSimple(Engine* engine, Cue* cue, SoundData* data);   // @ 0x82455940
    void Destroy();                              // @ 0x824543A8
    Sound* DeleteBase(uint32_t flags);           // @ 0x82454E60
    Sound* DeleteTracked(uint32_t flags);        // @ 0x82455698
    Sound* DeleteSimple(uint32_t flags);         // @ 0x824559F0
    void OnSourceDestroyed(void* source);        // @ 0x824544F0
    void SetState(int32_t state);                // @ 0x824546B8
    LimitResult CheckInstanceLimits();           // @ 0x82453FD0

    Result PrepareTracks(int32_t startTime);     // @ 0x824557C8
    Result PrepareSimple(int32_t startTime);     // @ 0x82455AB0
    Result CreateRpcInstances();                 // @ 0x82454960
    Result Play();                               // @ 0x82454EB8
    Result Pause(bool pause);                    // @ 0x82453C88
    Result Stop(bool immediate);                 // @ 0x82455098
    void Update();                               // @ 0x82455148
    void ReleaseFinished();                      // @ 0x82454550

    float GetVolume();                                   // @ 0x82454AC0
    float GetPitch();                                    // @ 0x82454148
    void UpdateVolume();                                 // @ 0x82453DC8
    void SetReverbSend(float value);                          // @ 0x82454048
    float GetPitch() const;                              // @ 0x82454148
    void UpdatePitch();                                  // @ 0x82453E18
    void SetRpcVolume(float volume);                     // @ 0x82454020
    void SetRpcPitch(float pitch);                       // @ 0x824540C0
    void SetChannelMatrix(ChannelMatrix* matrix);        // @ 0x82453E68
    void UpdateChannelMatrix(ChannelMatrix* matrix);     // @ 0x82453EA8
    void SetChannelMap(ChannelVolumes* map);             // @ 0x82453EE8
    void SetChannelVolumes(ChannelVolumes* volumes);     // @ 0x82453F28
    bool UsesWaveBank(const WaveBank* bank);             // @ 0x82453D70
    bool IsAnyWaveBusy();                               // @ 0x82453F68
    void SetNotifyOnLoop(int32_t argument);                  // @ 0x824542D0
    int32_t GetEndTimeTracked();                         // @ 0x82454B78
    int32_t GetEndTimeSimple();                          // @ 0x82455A60

    // Content data that follows SoundData.
    uint8_t* GetRpcTableTracked();                       // @ 0x82455688
    uint8_t* GetRpcTableSimple();                        // @ 0x824559E0
    uint16_t GetRpcTableSizeTracked();                   // @ 0x82455630
    uint16_t GetRpcTableSizeSimple();                    // @ 0x82455988
    uint16_t GetDspTableSizeTracked();                   // @ 0x82455640
    uint16_t GetDspTableSizeSimple();                    // @ 0x82455998
    uint16_t GetDspTableSize();                          // @ 0x82455598
    uint8_t  GetRpcCount();                              // @ 0x82454318
    uint8_t  GetTrackRpcCount(uint8_t trackIndex);       // @ 0x82454838
    uint32_t GetRpcOffset(uint8_t index);                // @ 0x824540C8
    uint32_t GetTrackRpcOffset(uint8_t trackIndex, uint8_t index);  // @ 0x824548C8
    void AddWaiting(ScheduledEvent* event);              // @ 0x82454698
    void AddScheduled(ScheduledEvent* event);            // @ 0x824545D8
    void CancelEvent(ScheduledEvent* event);             // @ 0x82453C80
    void OnWaveLooped();                                 // @ 0x82454300
    bool     LoopsForever();                             // @ 0x82454158
    bool     IsLooping();                                // @ 0x824541C0
    int32_t  GetTimeToLoopEnd();                         // @ 0x82454228
    bool     PlaysWaveVariation();                  // @ 0x82454B38
    ScheduledMarker* FindUpcomingMarker(bool takeFirst, uint32_t minMarker,
                                        uint32_t maxMarker);  // @ 0x82454BE0
    TrackData* GetTrackData(uint8_t index);              // @ 0x82455708
};
static_assert(sizeof(Sound) == 0x80, "Sound is overlaid on guest memory");

#pragma pack(push, 1)
// Event synthesised for sounds that have no track data of their own.
struct SimpleEventData {
    BigEndian<uint32_t> m_header;     // +0x00
    BigEndian<uint16_t> m_time;       // +0x04
    uint8_t  m_separator;  // +0x06  always 0xFF
    BigEndian<uint16_t> m_waveIndex;  // +0x07
    uint8_t  m_waveBank;   // +0x09
    uint8_t  m_loopCount;  // +0x0A  always 0
};
#pragma pack(pop)

struct SimpleSound : Sound {
    SimpleEventData m_event;  // +0x80
    uint8_t         m_padding;
};
static_assert(sizeof(SimpleSound) == 0x8C, "SimpleSound is overlaid on guest memory");

// ── Cue ─────────────────────────────────────────────────────────────────────

// Virtual slots of a cue. The first fourteen are the public interface.
enum CueSlot : uint32_t {
    kSlotPlay                = 0x00,
    kSlotStop                = 0x04,
    kSlotDestroy             = 0x0C,
    kSlotSetVariable         = 0x24,
    kSlotGetVariable         = 0x28,
    kSlotSetChannelMatrix    = 0x30,
    kSlotPlayAndRelease      = 0x3C,
    kSlotGetStateBits        = 0x40,
    kSlotPrepareVariables    = 0x50,
    kSlotOnSoundDestroyed    = 0x54,
    kSlotOnSoundLooped       = 0x58,
    kSlotOnMarkerReached     = 0x5C,
    kSlotUsesWaveBank        = 0x60,
    kSlotGetLimitData        = 0x64,
    kSlotHasInstanceLimit    = 0x68,
    kSlotOnStopped           = 0x6C,
    kSlotOnStarted           = 0x70,
    kSlotCheckInstanceLimit  = 0x74,
    kSlotStartFadeIn         = 0x78,
    kSlotIsTransitionCue     = 0x7C,
    kSlotGetReleaseWhenStopped = 0x80,
};

struct Cue {
    uint32_t            m_vtable;          // +0x00
    uint32_t            m_observable;      // +0x04  slots: attach, detach
    uint32_t            m_observer;        // +0x08  slot 0x00: OnSourceDestroyed
    ListNode            m_link;            // +0x0C  slot 0x00: deleting destructor
    Fade                m_fade;            // +0x18
    GuestPtr<CueData>   m_pData;           // +0x30
    GuestPtr<Sound>     m_pSound;          // +0x34
    GuestPtr<Engine>    m_pEngine;         // +0x38
    int32_t             m_stopMode;        // +0x3C
    ObserverList        m_observers;       // +0x40
    uint32_t            m_reservedAfterObservers;  // +0x118  only cleared, purpose unknown
    GuestPtr<SoundBank> m_pBank;           // +0x11C
    GuestPtr<struct VariationSelector> m_pVariation;  // +0x120
    uint16_t            m_index;           // +0x124
    ChannelVolumes      m_channelVolumes;  // +0x128
    int32_t             m_hasChannelMap;   // +0x130
    int32_t             m_countedInBank;   // +0x134
    ListNode            m_variables;       // +0x138
    int32_t             m_releaseWhenStopped;  // +0x144
    ChannelMatrix       m_channelMatrix;   // +0x148
    int32_t             m_hasChannelMatrix;  // +0x150

    uint32_t StateBits() { return CallSlot<uint32_t>(this, kSlotGetStateBits); }

    // ── public interface ──
    Result Play();                                              // @ 0x8244DD50
    Result Stop(uint32_t flags);                                // @ 0x8244DDF8
    Result GetState(uint32_t* state);                           // @ 0x8244DFF8
    Result Destroy();                                           // @ 0x8244DCF0
    Result GetChannelMap(ChannelVolumes* map, uint32_t size, uint32_t* requiredSize);  // @ 0x8244E160
    Result SetChannelMap(ChannelVolumes* map);                  // @ 0x8244E3B0
    Result GetChannelVolume(ChannelVolumes* volumes);           // @ 0x8244E4C0
    Result SetChannelVolume(ChannelVolumes* volumes);           // @ 0x8244E568
    uint16_t GetVariableIndex(const char* name);                // @ 0x8244E6D0
    Result SetVariable(uint16_t index, float value);            // @ 0x8244F268
    Result GetVariable(uint16_t index, float* value);           // @ 0x8244F330
    Result Pause(bool pause);                                   // @ 0x8244DEC0
    Result SetChannelMatrix(ChannelMatrix* matrix);             // @ 0x8244E1D8
    Result UpdateChannelMatrix(ChannelMatrix* matrix);          // @ 0x8244E2A0
    Result GetProperties(CueProperties* properties);            // @ 0x8244EA58
    Result PlayAndRelease(int32_t releaseWhenStopped);          // @ 0x8244EF20

    // ── engine-side virtuals ──
    uint32_t GetStateBits();                                    // @ 0x8244DF58
    void Update();                                              // @ 0x8244E050
    void ReleaseFinished();                                     // @ 0x8244E0C0
    Result PrepareSimple();                                     // @ 0x82456278
    Result PrepareVariation();                                  // @ 0x82456378
    Result PrepareVariables();                                  // @ 0x8244ED38
    void OnSoundDestroyed();                                    // @ 0x8244E138
    void UpdateVolume();                                        // @ 0x8244E610
    bool UsesWaveBank(const WaveBank* bank);                    // @ 0x8244E148
    InstanceLimit* GetInstanceLimitData();                      // @ 0x8244F7B8
    void OnStopped();                                           // @ 0x8244E628
    void OnStarted();                                           // @ 0x8244E680
    LimitResult CheckInstanceLimit();                           // @ 0x8244F768
    void StartFadeInInstant();                                  // @ 0x8244DB58
    void StartFadeIn();                                         // @ 0x824564A0
    int32_t GetReleaseWhenStopped();                            // @ 0x8244EF38
    bool HasInstanceLimit();                                    // @ 0x8244F778

    // ── helpers ──
    Cue* ConstructBase(Engine* engine, SoundBank* bank, CueData* data, uint16_t index);       // @ 0x8244ED68
    Cue* ConstructSimple(Engine* engine, SoundBank* bank, CueData* data, uint16_t index);     // @ 0x8244F688
    Cue* ConstructVariation(Engine* engine, SoundBank* bank, CueData* data, uint16_t index);  // @ 0x8244F6F8
    Result PrepareSound(uint32_t soundOffset);                  // @ 0x82456300
    void DestroyBase();                                         // @ 0x8244EFF0
    void PostNotification(NotificationType type);               // @ 0x8244DC40
    void SetStopMode(uint32_t stopFlags);                       // @ 0x8244DB70
    Variable* FindVariable(uint16_t index);                     // @ 0x8244E758
    Result GetOrCreateVariable(uint16_t index, Variable** result);  // @ 0x8244EC28
    Result CreateSound(uint32_t soundOffset, Sound** result);   // @ 0x8244E790
    Result CreatePreparedSound(uint32_t soundOffset, Sound** result, int32_t startTime);  // @ 0x8244E860
    Result CreateSoundAtMarker(uint32_t soundOffset, bool takeFirst, uint16_t repeatIndex,
                               uint32_t minMarker, uint32_t maxMarker, Sound** result);  // @ 0x8244E978
};
static_assert(offsetof(Cue, m_pBank) == 0x11C && offsetof(Cue, m_variables) == 0x138 &&
                  sizeof(Cue) == 0x154,
              "Cue is overlaid on guest memory");

// Destructors reached through the observer or list-node vtables receive a
// pointer to that part of the cue.
void  CueObserver_OnSourceDestroyed(void* observer, void* source);   // @ 0x8244EE90
void  CueObservable_Attach(void* observable, void* observer);        // @ 0x8244EFE8
void  CueObservable_Detach(void* observable, void* observer);        // @ 0x8244EFA8
void  CueFade_OnFadeOutFinished(Fade* fade);                         // @ 0x8244EF08
void  SoundFade_OnFadeOutFinished(Fade* fade);                       // @ 0x82455540
Cue*  DeleteCueBase(Cue* cue, uint32_t flags);                       // @ 0x8244F3F8
Cue*  DeleteSimpleCue(Cue* cue, uint32_t flags);                     // @ 0x824503E8
Cue*  DeleteVariationCue(Cue* cue, uint32_t flags);                  // @ 0x82450480
Cue*  DeleteCueBaseFromLink(ListNode* link, uint32_t flags);         // @ 0x8244EE88
Cue*  DeleteSimpleCueFromLink(ListNode* link, uint32_t flags);       // @ 0x8244F8A8
Cue*  DeleteVariationCueFromLink(ListNode* link, uint32_t flags);    // @ 0x8244F8B0

// ── TransitionCue ───────────────────────────────────────────────────────────

struct VariationRange {
    BigEndian<uint32_t> m_soundOffset;  // +0x00
    BigEndian<float>    m_min;          // +0x04
    BigEndian<float>    m_max;          // +0x08
    BigEndian<int32_t>  m_stayInRange;  // +0x0C
};

// How a VariationSelector chooses. The names follow what the code does.
enum SelectionMode : uint32_t {
    kSelectInOrder           = 0,
    kSelectInOrderFromRandom = 1,  // the first one at random
    kSelectRandom            = 2,
    kSelectRandomNoRepeat    = 3,
    kSelectShuffled          = 4,
};

struct VariationTableHeader {
    BigEndian<uint32_t> m_flags;      // +0x00  bits 0..15 number of entries, 16..18 SelectionMode, 19..21 layout of the entries
    BigEndian<uint16_t> m_lastEntry;  // +0x04  changes while the game runs
    BigEndian<uint16_t> m_variable;   // +0x06

    uint32_t Mode() const { return (m_flags >> 16) & 7; }
    uint32_t Layout() const { return (m_flags >> 19) & 7; }
};

// Reads the variation table of a cue, 0x10 bytes.
struct VariationSelector {
    uint32_t         m_vtable;       // +0x00
    GuestPtr<Engine> m_pEngine;      // +0x04
    GuestPtr<void>   m_pTable;       // +0x08  VariationTableHeader, then the entries
    uint32_t         m_totalWeight;  // +0x0C

    VariationSelector* Construct(Engine* engine, void* table);  // @ 0x8245B110
    void Destroy();                                             // @ 0x8245A828
    VariationSelector* Delete(uint32_t flags);                  // @ 0x8245AA78
    Result Select(uint32_t* soundOffset);                       // @ 0x8245B3E0
    Result SelectWave(uint16_t* waveIndex, uint8_t* waveBank);  // @ 0x8245B370
    bool   EntryMatches(uint16_t index, float value);           // @ 0x8245AC18
    Result SelectByValue(float value, uint16_t* index, uint32_t* soundOffset);  // @ 0x8245AAC8

    uint16_t ChooseEntry();                                     // @ 0x8245B1F0
    uint16_t ChooseByWeight();                                  // @ 0x8245AE48
    void   Shuffle();                                           // @ 0x8245AF28

    bool   UsesWaveBank(SoundBank* soundBank, const WaveBank* bank);       // @ 0x8245B0E8
    bool   WavesUseWaveBank(SoundBank* soundBank, const WaveBank* bank);   // @ 0x8245AC70
    bool   SoundsUseWaveBank(SoundBank* soundBank, const WaveBank* bank);  // @ 0x8245AD10
    bool   RangesUseWaveBank(SoundBank* soundBank, const WaveBank* bank);  // @ 0x8245ADB0
    bool   SoundUsesWaveBank(SoundBank* soundBank, const WaveBank* bank, uint32_t soundOffset);  // @ 0x8245A8D0
    bool   ChoicesUseWaveBank(const void* choices, SoundBank* soundBank, const WaveBank* bank);  // @ 0x8245A838

    const VariationTableHeader* GetHeader() const { return static_cast<const VariationTableHeader*>(m_pTable.Get()); }
    uint8_t* GetEntries() const { return static_cast<uint8_t*>(m_pTable.Get()) + sizeof(VariationTableHeader); }
    uint32_t GetCount() const { return GetHeader()->m_flags & 0xFFFF; }

    // Entries of the table used by transition cues.
    const VariationRange* Ranges() const {
        return reinterpret_cast<const VariationRange*>(
            static_cast<const uint8_t*>(m_pTable.Get()) + 8);
    }
};

struct TransitionTable {
    uint32_t       m_vtable;    // +0x00
    GuestPtr<void> m_pData;     // +0x04
    uint16_t       m_rowCount;  // +0x08

    TransitionTable* Construct(void* data, uint16_t rowCount);  // @ 0x8245B450
    Result GetTransition(uint16_t from, uint16_t to, GuestPtr<struct TransitionData>* result);  // @ 0x8245B540
    struct TransitionData* FindTransition(uint16_t from, uint16_t to);  // @ 0x8245B4B8
};

TransitionTable* DeleteTransitionTable(TransitionTable* table, uint32_t flags);  // @ 0x8245B468

#pragma pack(push, 1)
struct TransitionData {
    BigEndian<uint32_t> m_soundOffset;    // +0x00  sound played in between, -1 for none
    BigEndian<uint32_t> m_minMarker;      // +0x04
    BigEndian<uint32_t> m_maxMarker;      // +0x08
    BigEndian<uint32_t> m_nextMinMarker;  // +0x0C
    BigEndian<uint32_t> m_nextMaxMarker;  // +0x10
    BigEndian<uint16_t> m_fadeInTime;     // +0x14
    BigEndian<uint16_t> m_fadeOutTime;    // +0x16
    BigEndian<uint16_t> m_flags;          // +0x18

    int32_t  Curve() const { return m_flags & 3; }
    uint32_t FadeMode() const { return (m_flags >> 2) & 7; }
    uint32_t LeaveMode() const { return (m_flags >> 5) & 7; }
    uint32_t EnterMode() const { return (m_flags >> 8) & 7; }
};
#pragma pack(pop)
static_assert(sizeof(TransitionData) == 0x1A, "TransitionData is read from sound bank files");

// When the current sound may be left, TransitionData::LeaveMode.
enum LeaveMode : uint32_t {
    kLeaveImmediately  = 0,
    kLeaveAtMarker     = 1,  // the first one in range
    kLeaveAtRandomMarker = 2,
    kLeaveAtSoundEnd   = 3,
    kLeaveAtSoundEndIfFinite = 4,  // like 3, but a sound that loops forever is left at once
};

struct TransitionCue : Cue {
    enum Phase : int32_t {
        kPhaseIdle         = 0,
        kPhaseWaiting      = 1,  // for the leave time of the current sound
        kPhaseIntermediate = 2,  // m_pIntermediate is playing
        kPhaseFinishing    = 3,  // the next sound has been started
    };

    uint32_t                   m_variableObserver;   // +0x154  directly after the base
    uint32_t                   m_state;              // +0x158  CueState
    int32_t                    m_isPaused;           // +0x15C
    GuestPtr<Variable>         m_pVariable;          // +0x160
    float                      m_variableValue;      // +0x164
    int32_t                    m_variableChanged;    // +0x168
    int32_t                    m_playTick;           // +0x16C
    int32_t                    m_pausedTime;         // +0x170
    int32_t                    m_pauseTick;          // +0x174
    int32_t                    m_leaveTime;          // +0x178
    int32_t                    m_leaveTimeKnown;     // +0x17C
    GuestPtr<TransitionTable>  m_pTransitions;       // +0x180
    GuestPtr<ScheduledMarker>  m_pLeaveMarker;       // +0x184
    GuestPtr<Sound>            m_pIntermediate;      // +0x188
    GuestPtr<Sound>            m_pNextSound;         // +0x18C
    GuestPtr<Sound>            m_pPreviousSound;     // +0x190
    uint16_t                   m_currentEntry;       // +0x194
    uint16_t                   m_nextEntry;          // +0x196
    GuestPtr<TransitionData>   m_pTransition;        // +0x198
    int32_t                    m_phase;              // +0x19C
    int32_t                    m_fadeCurrent;        // +0x1A0
    int32_t                    m_fadeNext;           // +0x1A4

    TransitionCue* Construct(Engine* engine, SoundBank* bank, CueData* data, uint16_t index);  // @ 0x824565B0
    Result Play();                                        // @ 0x82457B40
    Result PlayAndRelease(int32_t releaseWhenStopped);    // @ 0x821EFD10
    Result Stop(uint32_t flags);                          // @ 0x824577D0
    Result SetChannelMap(ChannelVolumes* map);            // @ 0x82456CC0
    Result Pause(int32_t isPaused);                       // @ 0x82456B78
    Result SetChannelMatrix(ChannelMatrix* matrix);       // @ 0x82456E38
    Result UpdateChannelMatrix(ChannelMatrix* matrix);    // @ 0x82456EB0
    uint32_t GetStateBits();                              // @ 0x824564C0
    void Update();                                        // @ 0x82457130
    void ReleaseFinished();                               // @ 0x82457C10
    Result Prepare();                                     // @ 0x82457540
    void OnSoundDestroyed(Sound* sound);                  // @ 0x82456810
    void OnSoundLooped(Sound* sound);                     // @ 0x82456920
    void OnLeaveMarkerReached();                          // @ 0x82456968
    bool UsesWaveBank(const WaveBank* bank);              // @ 0x82456F28

    void DestroyTransition();                             // @ 0x82456F90
    int32_t GetPlayTime();                                // @ 0x824564D8
    int32_t GetNextUpdateTime();                          // @ 0x82456550
    bool CanLeaveCurrentSound();                          // @ 0x824566B0
    void ComputeLeaveTime();                              // @ 0x824569A8
    void StartTransition();
    Result AttachVariable();                              // @ 0x82456D70
    void ObserveVariable();                               // @ 0x82457918
    void StopObservingVariable();                         // @ 0x82456F40
    Result ChooseNextSound(float value, int32_t* found);  // @ 0x824579C8
    Result CreateNextSound(uint32_t soundOffset, Sound** result);  // @ 0x82457690
    void ClearLeaveMarker();
};
static_assert(sizeof(TransitionCue) == 0x1A8, "TransitionCue is overlaid on guest memory");

void           TransitionCue_OnVariableChanged(void* observer, float value);     // @ 0x82456690
TransitionCue* DeleteTransitionCue(TransitionCue* cue, uint32_t flags);          // @ 0x82457970
TransitionCue* DeleteTransitionCueFromLink(ListNode* link, uint32_t flags);      // @ 0x82456688

}  // namespace xact
