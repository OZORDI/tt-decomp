/**
 * msg_xact_bank.hpp — XACT sound banks, wave banks and waves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */
#pragma once

#include "game/network/msg_xact_cue.hpp"

namespace xact {

// ── Wave ────────────────────────────────────────────────────────────────────

// Virtual slots of the event that plays a wave. It is a ScheduledEvent and
// controls the WaveInstance, or whatever else produces the sound.
enum PlayEventSlot : uint32_t {
    kPlayEventIsPrepared     = 0x14,
    kPlayEventHasStarted     = 0x18,
    kPlayEventForgetWaveInstance = 0x1C,
    kPlayEventOnWaveLooped   = 0x20,
    kPlayEventSetNotifyOnLoop = 0x24,
    kPlayEventGetTimeToLoopEnd = 0x28,
    kPlayEventIsBusy         = 0x2C,
    kPlayEventGetLoopCount   = 0x30,
    kPlayEventGetWaveBank    = 0x34,
    kPlayEventGetWaveInstance = 0x38,
    kPlayEventStop           = 0x3C,
    kPlayEventSetVolume      = 0x40,
    kPlayEventSetReverbSend  = 0x44,
    kPlayEventSetPitch       = 0x48,
    kPlayEventSetChannelMap  = 0x4C,
    kPlayEventSetChannelVolumes = 0x50,
    kPlayEventPause          = 0x54,
    kPlayEventGetVariation   = 0x58,
    kPlayEventVary           = 0x5C,
    kPlayEventBeforeNextWave = 0x60,
    kPlayEventSetWaveInstance = 0x64,
    kPlayEventChooseNextWave = 0x68,
    kPlayEventGetStartTick   = 0x6C,
    kPlayEventGetReleaseTick = 0x70,
    kPlayEventSetChannelMatrix = 0x74,
    kPlayEventUpdateChannelMatrix = 0x78,
    kPlayEventContinueWith   = 0x7C,  // only for events that choose among several waves
};

struct WaveEventLink {
    ListNode                 m_link;    // +0x00
    GuestPtr<ScheduledEvent> m_pEvent;  // +0x0C
};

struct Wave {
    ListNode                             m_link;         // +0x00  slot 0x00: deleting destructor
    GuestPtr<Engine>                     m_pEngine;      // +0x0C
    GuestPtr<Track>                      m_pTrack;       // +0x10
    GuestPtr<GuestPtr<ScheduledEvent>>   m_pEvents;      // +0x14
    uint8_t                              m_eventCount;   // +0x18
    int32_t                              m_playTick;     // +0x1C
    uint8_t                              m_flags;        // +0x20  bit 6: play once prepared
    GuestPtr<ScheduledEvent>             m_pPlayEvent;      // +0x24
    int32_t                              m_state;        // +0x28  PlaybackState
    uint8_t                              m_activeEvents;  // +0x2C
    uint8_t                              m_countedEvents;  // +0x2D
    ListNode                             m_eventLinks;   // +0x30  WaveEventLink
    int32_t                              m_isStoppingImmediately;  // +0x3C

    Wave*  Construct(Engine* engine, Track* track);       // @ 0x82458EB0
    void   Destroy();                                     // @ 0x82458F18
    Result PrepareSingle(EventData* event, int32_t startTime);  // @ 0x82458AE0
    Result Stop(int32_t immediate);                       // @ 0x82459760
    int32_t CancelEvents();                               // @ 0x82458C28
    Result CreateEvents(uint32_t eventOffset, int32_t startTime);  // @ 0x82459110
    void   AddEventLink(struct WaveEventLink* link);      // @ 0x82459830
    void   RemoveEventLink(const ScheduledEvent* event);  // @ 0x82459850
    void   StopWhenFinished();                            // @ 0x82458CE8

    Result Play();                                        // @ 0x82459048
    void   Update();                                      // @ 0x824598F8
    void   SetVolume(float volume);                       // @ 0x82458D80
    void   SetReverbSend(float value);               // @ 0x82458DA0
    void   SetPitch(float pitch);                         // @ 0x82458DC0
    void   SetChannelMatrix(ChannelMatrix* matrix);       // @ 0x82458DE0
    void   UpdateChannelMatrix(ChannelMatrix* matrix);    // @ 0x82458E00
    void   SetChannelMap(ChannelVolumes* map);            // @ 0x82458E20
    void   SetChannelVolumes(ChannelVolumes* volumes);    // @ 0x82458E40
    int32_t IsBusy();                                // @ 0x82458E60, not 0 while the event is busy
    Result Pause(bool pause);                             // @ 0x82458E88
    bool   UsesWaveBank(const WaveBank* bank);            // @ 0x82458D28
};
static_assert(sizeof(Wave) == 0x40, "Wave is overlaid on guest memory");
void* DeleteWave(void* wave, uint32_t flags);             // @ 0x824598A0

// ── WaveEntry ───────────────────────────────────────────────────────────────

enum WaveFormatTag : int32_t {
    kFormatPcm = 0,
    kFormatXma = 1,
};

// Entry of a wave bank as stored in the file, 0x28 bytes.
struct WaveEntry {
    BigEndian<uint32_t> m_flagsAndDuration;  // +0x00  XMA: duration in samples << 4
    BigEndian<uint32_t> m_format;            // +0x04  bit 0 tag, bits 1..3 channels,
                                  //        bits 4..30 sample rate, bit 31 16-bit samples
    BigEndian<uint32_t> m_playOffset;        // +0x08
    BigEndian<uint32_t> m_playLength;        // +0x0C
    BigEndian<uint32_t> m_loopStart;         // +0x10  bytes for PCM, bits for XMA
    BigEndian<uint32_t> m_loopLength;        // +0x14  XMA: packed loop data
    BigEndian<uint32_t> m_otherLoops[4];     // +0x18  XMA: loop start and data of the second and the third stream

    void     Clear();                                     // @ 0x82451B98
    void     CopyFrom(const void* source);                // @ 0x82451BB8
    uint32_t MsToSamples(uint32_t time) const;            // @ 0x82451E18
    uint32_t SamplesToBytes(uint32_t samples, uint32_t* remainder) const;  // @ 0x82451F60, 0 for XMA
    uint32_t GetLoopStartInSamples() const;               // @ 0x82451E60
    uint32_t GetLoopStartSample() const;                  // @ 0x82452048
    int32_t  GetFormatTag() const;                        // @ 0x82451BE0
    bool     IsPcm() const;                               // @ 0x82451C08
    uint32_t GetChannelCount() const;                     // @ 0x82451D20
    uint32_t GetLoopStart() const;                        // @ 0x82451D30
    uint32_t GetLoopEnd() const;                          // @ 0x82451D80
    int32_t  SamplesToMs(uint32_t samples) const;         // @ 0x82451DE8
    uint32_t GetPlayLength() const { return m_playLength; }  // @ 0x8215D6A8
    uint32_t GetBytesPerSample() const;                   // all channels together
    uint32_t GetSampleCount() const;                      // @ 0x82451FD0
    uint32_t GetLoopEndSample() const;                    // @ 0x82451ED8
    uint32_t GetLoopSampleCount() const;           // @ 0x824520F0
    Result   GetLoops(struct WaveBuffer* buffer) const;   // @ 0x82451C40
    void     GetStreamLoops(struct WaveLoop* loops, int32_t count) const;  // @ 0x82455C70
};
static_assert(sizeof(WaveEntry) == 0x28, "WaveEntry is read from wave bank files");

// A copy of a wave entry together with where it came from.
struct WaveReference {
    WaveEntry          m_entry;   // +0x00
    GuestPtr<WaveBank> m_pBank;   // +0x28
    uint16_t           m_index;   // +0x2C
};
static_assert(sizeof(WaveReference) == 0x30, "WaveReference is overlaid on guest memory");

// ── WaveBank ────────────────────────────────────────────────────────────────

struct WaveLoop {
    uint32_t m_start;   // +0x00  as in WaveEntry
    uint32_t m_length;  // +0x04  XMA: the end
    uint8_t  m_subframeEnd;  // +0x08  XMA only
    uint8_t  m_subframeSkip;  // +0x09  XMA only, 1 to 4
    uint8_t  m_padding[2];
};

// Memory for one wave, or one piece of a streamed wave. 0x8C bytes. The first
// 0x58 bytes are handed to the audio renderer.
struct WaveBuffer {
    uint32_t        m_pData;           // +0x00
    uint32_t        m_byteCount;       // +0x04
    uint32_t        m_loopCount;       // +0x08  the flag passed to Allocate
    WaveLoop        m_loops[6];        // +0x0C  one for PCM; XMA has more
    uint32_t        m_pContext;        // +0x54  address of m_pWaveInstance, the voice gives it back
    uint32_t        m_overlapped[2];   // +0x58  start of the OVERLAPPED of the read, which goes on to m_event
    uint32_t        m_fileOffset;      // +0x60
    uint32_t        m_fileOffsetHigh;  // +0x64
    uint32_t        m_event;           // +0x68
    int32_t         m_state;           // +0x6C
    uint32_t        m_capacity;        // +0x70
    uint32_t        m_bytesToRead;     // +0x74
    GuestPtr<void>  m_pMemory;         // +0x78
    uint32_t        m_alignmentOffset; // +0x7C  of the wave inside the first sector
    uint32_t        m_pWaveInstance;   // +0x80  the wave that plays the buffer
    GuestPtr<int32_t> m_pState;        // +0x84  address of m_isReading
    uint32_t        m_isLast;          // +0x88

    WaveBuffer* Construct();                              // @ 0x8245BF40
    void        FreeMemory();                             // @ 0x8245BFA0
    Result      Allocate(uint32_t size, bool isLoop);     // @ 0x8245BFC0
    uint32_t    SetDataFromRead(uint32_t bytesRead);      // @ 0x8245C030
};
static_assert(sizeof(WaveBuffer) == 0x8C, "WaveBuffer is overlaid on guest memory");
constexpr uint32_t kWavePacketSize = 0x58;  // the part for the voice

// First piece of a streamed wave, shared by all instances of it.
struct LoopBuffer {
    ListNode             m_link;       // +0x00  slot 0x00: deleting destructor
    uint32_t             m_refVtable;  // +0x0C  slot 0x04: AddRef
    int32_t              m_refCount;   // +0x10
    uint16_t             m_waveIndex;  // +0x14
    GuestPtr<WaveBuffer> m_pBuffer;    // +0x18

    void Destroy();                                       // @ 0x824584F8
};
static_assert(sizeof(LoopBuffer) == 0x1C, "LoopBuffer is overlaid on guest memory");
LoopBuffer* DeleteLoopBuffer(LoopBuffer* buffer, uint32_t flags);          // @ 0x82458A88
LoopBuffer* DeleteLoopBufferFromRef(void* reference, uint32_t flags);      // @ 0x824584F0

enum WaveBankSlot : uint32_t {
    kSlotGetWaveEntry  = 0x10,
    kSlotGetWaveBankName = 0x14,
    kSlotGetWaveCount  = 0x18,
    kSlotReadWaveData  = 0x38,
    kSlotGetReadResult = 0x3C,
    kSlotGetSectorSize = 0x40,
    kSlotAllocateStreamBuffers = 0x44,
    kSlotGetLoopBuffer = 0x48,
    kSlotOnFileRead    = 0x4C,
};

/** The OVERLAPPED structure of one read. */
struct FileRead {
    uint32_t m_status[2];   // +0x00  written by the system
    uint32_t m_offset;      // +0x08
    uint32_t m_offsetHigh;  // +0x0C
    uint32_t m_event;       // +0x10
};
static_assert(sizeof(FileRead) == 0x14, "FileRead is overlaid on guest memory");

// Where a wave that is being played stands.
enum WaveState : int32_t {
    kWavePreparing = 1,
    kWavePrepared  = 2,
    kWavePlaying   = 3,
    kWaveStopping  = 4,
    kWaveStopped   = 5,
};

// WaveInstance::m_streamFlags
constexpr uint8_t kStreamPlayWhenPrepared = 0x20;
constexpr uint8_t kStreamLoopIsRead       = 0x40;
constexpr uint8_t kStreamNothingToRead    = 0x80;

constexpr uint8_t kLoopForever = 0xFF;  // WaveInstance::m_loopCount

// How WaveInstance::StopStreaming stops.
enum WaveStopMode : uint32_t {
    kWaveStopNow       = 0,
    kWaveStopAfterLoop = 1,
};

// One wave being played from a bank: list node of WaveBank::m_preparedWaves.
struct WaveInstanceBase {
    ListNode                 m_link;             // +0x00
    uint32_t                 m_observer;         // +0x0C  told when the wave bank is destroyed
    int32_t                  m_isStoppingImmediately;  // +0x10
    GuestPtr<Engine>         m_pEngine;          // +0x14
    uint8_t                  m_flags;            // +0x18  see kWave*
    GuestPtr<WaveBank>       m_pBank;            // +0x1C
    int32_t                  m_state;            // +0x20  WaveState
    GuestPtr<struct Voice>   m_pVoice;           // +0x24  see xdk/xact/xact_voice.hpp
    GuestPtr<ScheduledEvent> m_pPlayEvent;       // +0x28
    uint16_t                 m_waveIndex;        // +0x2C
    int32_t                  m_hasEnded;         // +0x30  set by interrupt code after the last packet
    int32_t                  m_hasLooped;        // +0x34  set by interrupt code at the end of a loop
    uint8_t                  m_loopCount;        // +0x38
    GuestPtr<ListNode>       m_pNextWave;        // +0x3C  the wave instance that follows without a gap
    int32_t                  m_hasData;          // +0x40  the voice has a packet, or the reading has begun

    struct WaveInstance* ConstructBase(Engine* engine, WaveBank* bank, uint16_t waveIndex,
                                       ScheduledEvent* playEvent);  // @ 0x8244A970
    void ReleasePlayEvent();                                       // @ 0x8244A670
    void Detach();                                                 // @ 0x8244AE38
    void DestroyBase();                                            // @ 0x8244AF18
    WaveInstance* DeleteBase(uint32_t flags);                      // @ 0x8244AF78
    void UpdateBase();                                             // @ 0x8244ACD8
    Result Pause(int32_t isPaused);                                // @ 0x8244A578
    void CheckEnd();                                               // @ 0x8244AAE8
    void SetState(int32_t state);                                  // @ 0x8244AA58
    void PostNotification(NotificationType type);                  // @ 0x8244A6C8
    void SetVoice(struct Voice* voice);                            // @ 0x8244A4F8
    void CountLoop();                                              // @ 0x8244A380
    void OnStreamEnded();                                          // @ 0x8244A3A0
    void OnLooped();                                               // @ 0x8244A3C8
    Result FindStartSample(const WaveEntry* entry, int32_t startTime, uint32_t* startSample);  // @ 0x8244A7F8
    void SetVolume(float volume);                                  // @ 0x8244A3F0
    void SetReverbSend(float volume);                              // @ 0x8244A410
    void SetPitch(float pitch);                                    // @ 0x8244A458
    void SetChannelMatrix(ChannelMatrix* matrix);                  // @ 0x8244A478
    void UpdateChannelMatrix(ChannelMatrix* matrix);               // @ 0x8244A498
    void SetChannelMap(ChannelVolumes* map);                       // @ 0x8244A4B8
    void SetChannelVolumes(ChannelVolumes* volumes);               // @ 0x8244A4D8
};
static_assert(sizeof(WaveInstanceBase) == 0x44, "WaveInstanceBase is overlaid on guest memory");
constexpr uint8_t kWaveStarted         = 0x02;  // in WaveInstanceBase::m_flags
constexpr uint8_t kWaveDetached        = 0x04;
constexpr uint8_t kWaveNeedsNextWave   = 0x08;
constexpr uint8_t kWaveReleased        = 0x10;
constexpr uint8_t kWaveChoosesNextWave = 0x20;  // each loop is a wave of its own
constexpr uint8_t kWaveStreamEnded     = 0x40;  // the voice knows its last packet
constexpr uint8_t kWavePaused          = 0x80;

// One wave that is read while it plays.
struct WaveInstance : WaveInstanceBase {
    GuestPtr<WaveBuffer>     m_pBuffers[2];      // +0x44
    GuestPtr<WaveBuffer>     m_pLoopBuffer;      // +0x4C
    GuestPtr<WaveBuffer>     m_pLastBuffer;      // +0x50  handed to the voice last
    uint32_t                 m_readOffset;       // +0x54
    GuestPtr<WaveBuffer>     m_pReadBuffer;      // +0x58  the next one to fill
    GuestPtr<WaveBuffer>     m_pPlayBuffer;      // +0x5C  the next one to play
    int32_t                  m_loopPacketState;  // +0x60  0 free, 2 handed to the voice
    uint32_t                 m_loopPacketContext[3];  // +0x64  PacketContext with the address of m_loopPacketState
    uint32_t                 m_loopPacket[22];   // +0x70
    uint32_t                 m_endOffset;        // +0xC8
    uint32_t                 m_loopStart;        // +0xCC
    uint32_t                 m_readEnd;          // +0xD0
    uint8_t                  m_streamFlags;      // +0xD4  the low five bits are not initialised

    WaveInstance* ConstructStreaming(Engine* engine, WaveBank* bank, uint16_t waveIndex,
                                     ScheduledEvent* playEvent);   // @ 0x8245C078

    // ── table of streamed waves, 0x820054E8 ──
    Result PrepareStreaming(uint8_t loopCount, int32_t choosesNextWave, int32_t startTime);  // [1] @ 0x8245CB18
    Result PlayStreaming();                                        // [2] @ 0x8245CFA8
    Result StopStreaming(uint32_t mode);                           // [3] @ 0x8245C108  WaveStopMode
    Result StopCue(int32_t immediate);                             // [4] @ 0x8245C200
    int32_t IsReading();                                           // [5] @ 0x8245C238
    void UpdateStreaming();                                        // [6] @ 0x8245C638
    uint32_t GetLoopEndTime();                                     // [7] @ 0x8245C420
    uint32_t GetEndTime();                                         // [8] @ 0x8245C4E8
    void DestroyStreaming();                                       // @ 0x8245C560

private:
    Result StartVoice();                                           // @ 0x8245C350
    bool IsBeingRead(WaveBuffer* buffer);
    bool RepeatsItself() const { return (m_flags & kWaveChoosesNextWave) == 0 && m_loopCount != 0; }
    void ReleaseBuffers();
    Result CreateVoice(uint8_t bufferCount);
    Result ReadFirstPart(uint32_t startOffset, uint32_t loopEnd);
    bool QueueLoopBuffer();
    void SubmitPlayBuffer();
    void Repeat();
    void ReadNextPart();
};
static_assert(sizeof(WaveInstance) == 0xD8, "WaveInstance is overlaid on guest memory");
WaveInstance* DeleteStreamingWave(WaveInstance* wave, uint32_t flags);    // [0] @ 0x8245CFD8

// Handed to the voice with a packet and given back when it has been played.
struct PacketContext {
    GuestPtr<WaveInstanceBase> m_pWaveInstance;  // +0x00
    GuestPtr<int32_t>          m_pState;         // +0x04  set to 0 at the end of the packet; can be null
    int32_t                    m_isLast;         // +0x08
};

// What a voice reports about a packet, given by XAudio.
struct PacketReport {
    uint32_t                m_pVoice;    // +0x00
    GuestPtr<PacketContext> m_pContext;  // +0x04
};
void OnPacketPlayed(const PacketReport* report);  // @ 0x82448A78
void OnPacketLooped(const PacketReport* report);  // @ 0x824484A0

// One wave that lies in memory as a whole.
struct MemoryWaveInstance : WaveInstanceBase {
    PacketContext m_contexts[2];  // +0x44  the second one for the loop when the wave starts in the middle of it

    MemoryWaveInstance* Construct(Engine* engine, WaveBank* bank, uint16_t waveIndex, ScheduledEvent* playEvent);  // @ 0x8245B570

    // Virtual functions, with their places in the table at 0x820054C0.
    MemoryWaveInstance* Delete(uint32_t flags);                                    // [0] @ 0x8245B5E0
    Result  Prepare(uint8_t loopCount, int32_t choosesNextWave, uint32_t startMs);  // [1] @ 0x8245BA50
    Result  Play();                                                                // [2] @ 0x8245B6F8
    Result  Stop(uint32_t atLoopEnd);                                              // [3] @ 0x8245B7D0
    void    Update();                                                              // [6] @ 0x8245B650
    int32_t GetLoopEndMs();                                                        // [7] @ 0x8245B8B8
    int32_t GetDurationMs();                                                       // [8] @ 0x8245B998
};
static_assert(sizeof(MemoryWaveInstance) == 0x5C, "MemoryWaveInstance is overlaid on guest memory");

struct WaveBank {
    uint32_t         m_vtable;          // +0x00
    uint32_t         m_observable;      // +0x04  slots: attach, detach
    ListNode         m_link;            // +0x08  slot 0x00: deleting destructor
    GuestPtr<Engine> m_pEngine;         // +0x14
    ObserverList     m_observers;       // +0x18
    ListNode         m_preparedWaves;   // +0xF0  WaveInstance; slot 0x18: Update
    int32_t          m_isPrepared;      // +0xFC
    uint32_t         m_fileHandle;      // +0x100
    uint32_t         m_fileOffset;      // +0x104  where the bank starts in the file
    uint32_t         m_openFlags;       // +0x108
    uint16_t         m_packetSectors;   // +0x10C  size of one streaming buffer
    uint8_t          m_padding[2];
    uint8_t          m_overlapped[0x14];  // +0x110
    ListNode         m_loopBuffers;     // +0x124

    Result GetWave(uint16_t index, WaveReference* reference);          // @ 0x82455EB0
    void   SetPrepared();                                              // @ 0x82456080
    void   PostNotification(NotificationType type);                    // @ 0x82455CD0
    void   UpdateWaves();                                              // @ 0x82455FD0
    void   UpdateStreaming();                                          // @ 0x824580C0
    Result PrepareWave(uint16_t index, ScheduledEvent* playEvent,
                       GuestPtr<WaveInstance>* result);            // @ 0x82457FF8
    int32_t RoundUpToSector(uint32_t size);                            // @ 0x82457EF8
    uint32_t RoundDownToSector(uint32_t offset);                       // @ 0x82457F68
    Result ReadFile(uint32_t file, void* memory, uint32_t size, FileRead* read);  // @ 0x82458150
    Result ReadBankFile(void* memory, uint32_t size, FileRead* read);  // @ 0x824581D8, the offset counts from the bank
    int32_t ReleaseLoopBuffer(uint16_t index);                         // @ 0x824586C0
    WaveBank* ConstructBase(Engine* engine);                           // @ 0x82456090
    WaveBank* ConstructStreaming(Engine* engine);                      // @ 0x824585A0
    Result AllocateStreamBuffers(uint16_t index, GuestPtr<WaveBuffer>* first,
                                 GuestPtr<WaveBuffer>* second, bool allowSingle);                   // @ 0x82458218
    Result GetLoopBuffer(uint16_t index, GuestPtr<WaveBuffer>* result);        // @ 0x82458708
    Result GetWaveDuration(uint16_t index, int32_t* totalMs, int32_t* loopMs);  // @ 0x82455F40
    void   GetWaveFormat(uint16_t index, uint32_t* format);            // @ 0x82455C10
    void   DestroyBase();                                              // @ 0x82456138
    Result Destroy();                                                  // @ 0x82455DC0
    Result GetState(uint32_t* state);                                  // @ 0x82455D50
    void   CheckWaveEnds();                                            // @ 0x82456030
    Result PrepareMemoryWave(uint16_t index, ScheduledEvent* playEvent, GuestPtr<MemoryWaveInstance>* result);  // @ 0x82457E58

private:
    uint32_t GetStreamBufferSize(const WaveEntry& entry);
};
static_assert(offsetof(WaveBank, m_loopBuffers) == 0x124, "WaveBank is overlaid on guest memory");

void      WaveInstanceObserver_OnBankDestroyed(void* observer, void* source);  // @ 0x8244AA30
void      WaveBankObservable_Attach(void* observable, void* observer);     // @ 0x824514E8
void      WaveBankObservable_Detach(void* observable, void* observer);     // @ 0x824513D0
void      DestroyMemoryWaveBank(WaveBank* bank);                           // @ 0x82457DA8
void      DestroyStreamingWaveBank(WaveBank* bank);                        // @ 0x82457FB8
WaveBank* DeleteWaveBankBase(WaveBank* bank, uint32_t flags);              // @ 0x82456220
WaveBank* DeleteMemoryWaveBank(WaveBank* bank, uint32_t flags);            // @ 0x82457DD8
WaveBank* DeleteStreamingWaveBank(WaveBank* bank, uint32_t flags);         // @ 0x82458638
WaveBank* DeleteWaveBankBaseFromLink(ListNode* link, uint32_t flags);      // @ 0x82456130
WaveBank* DeleteMemoryWaveBankFromLink(ListNode* link, uint32_t flags);    // @ 0x82457DD0
WaveBank* DeleteStreamingWaveBankFromLink(ListNode* link, uint32_t flags);  // @ 0x82457FF0

// ── SoundBank ───────────────────────────────────────────────────────────────

enum SoundBankSlot : uint32_t {
    kSlotPrepareCue        = 0x04,
    kSlotFirstEvent        = 0x18,
    kSlotNextEvent         = 0x1C,
    kSlotGetVariationTable = 0x20,
    kSlotGetTransitions    = 0x24,
    kSlotGetSound          = 0x28,
    kSlotGetTrack          = 0x2C,
    kSlotGetCueName        = 0x30,
    kSlotGetNameOfCue      = 0x34,
    kSlotGetCueIndex       = 0x38,
    kSlotIsValidNameEntry  = 0x3C,
    kSlotGetBankHeader     = 0x40,
    kSlotGetCueHashTable   = 0x44,
    kSlotGetCueData        = 0x48,
    kSlotGetCueNameEntry   = 0x4C,
    kSlotGetWaveBankNames  = 0x50,  // 64 characters each
};

struct SoundBank {
    // Position of the event walk of kSlotFirstEvent and kSlotNextEvent.
    struct EventIterator {
        uint32_t m_trackOffset;
        uint32_t m_eventOffset;
        uint8_t  m_eventCount;
        uint8_t  m_index;
        uint8_t  m_padding[2];
    };

    uint32_t                     m_vtable;          // +0x00
    uint32_t                     m_observable;      // +0x04  slots: attach, detach
    uint32_t                     m_observer;        // +0x08  slot 0x00: OnWaveBankDestroyed
    ListNode                     m_link;            // +0x0C  slot 0x00: deleting destructor
    GuestPtr<Engine>             m_pEngine;         // +0x18
    ObserverList                 m_observers;       // +0x1C  the cues of this bank
    GuestPtr<GuestPtr<WaveBank>> m_pWaveBanks;      // +0xF4
    GuestPtr<int32_t>            m_pInstanceCounts;  // +0xF8  one per cue

    // ── public interface ──
    uint16_t GetCueIndex(const char* name);                               // @ 0x8244FF38
    Result   PrepareCue(uint16_t cueIndex, uint32_t flags, GuestPtr<Cue>* result);  // @ 0x8244FAA8
    Result   Play(uint16_t cueIndex, uint32_t flags, GuestPtr<Cue>* result);  // @ 0x8244FC80
    Result   Stop(uint16_t cueIndex, uint32_t flags);                     // @ 0x8244FE80
    Result   Destroy();                                                   // @ 0x8244F9E8
    Result   GetState(uint32_t* isInUse);                                 // @ 0x8244FEE8

    // ── engine side ──
    SoundBank* ConstructBase(Engine* engine);                             // @ 0x82450518
    uint16_t GetCueCount();                                               // @ 0x8244F7C8
    Result CreateInstanceCounts();                                        // @ 0x824502C0
    Result PrepareSound(uint32_t soundOffset, GuestPtr<Cue>* result);     // @ 0x824501D0
    // Size in bytes of the table of curves of a sound, 0 without one.
    uint16_t GetSoundRpcTableSize(const uint8_t* soundData);              // @ 0x8244F450
    WaveBank* GetWaveBank(uint8_t index);                                 // @ 0x82450090
    void AddCueInstance(uint16_t cueIndex);                               // @ 0x82450388
    void RemoveCueInstance(uint16_t cueIndex);                            // @ 0x824503B8
    EventData* FindMarker(uint32_t soundOffset, bool takeFirst, uint16_t repeatIndex,
                          uint32_t minMarker, uint32_t maxMarker);        // @ 0x8244F518
    // Size in bytes of the DSP table of a sound, 0 without one.
    uint16_t GetSoundDspTableSize(const uint8_t* soundData);              // @ 0x8244F490
    void PostNotification(NotificationType type);                         // @ 0x8244F828
    void ForgetWaveBank(const WaveBank* bank);                            // @ 0x82450128
    void DestroyBase();                                                   // @ 0x8244F8B8
    void Destruct();                                                      // @ 0x824506D8
};
static_assert(offsetof(SoundBank, m_pWaveBanks) == 0xF4 && sizeof(SoundBank) == 0xFC,
              "SoundBank is overlaid on guest memory");

inline SoundBank* SoundBankFromLink(ListNode* link) {
    return reinterpret_cast<SoundBank*>(reinterpret_cast<uint8_t*>(link) -
                                        offsetof(SoundBank, m_link));
}

// A sound bank whose file was loaded into memory.
struct MemorySoundBank : SoundBank {
    int32_t  m_ownsMemory;        // +0xFC
    uint32_t m_memoryAttributes;  // +0x100  XMemFree attributes of the file data
    GuestPtr<SoundBankHeader> m_pHeader;  // +0x104
    uint32_t m_size;              // +0x108

    MemorySoundBank* Construct(Engine* engine);                           // @ 0x82450830
    Result Load(void* data, uint32_t size, int32_t ownsMemory, uint32_t memoryAttributes);  // @ 0x82450C78
    void DestroyMemory();                                                 // @ 0x82450BE0

    // Virtual functions, with their places in the table at 0x82004520.
    EventData* FirstEvent(EventIterator* iterator);                       // [6]  @ 0x82450D68
    EventData* NextEvent(EventIterator* iterator);                        // [7]  @ 0x82450DD0
    void* GetData(uint32_t offset);                                       // [8, 9, 10, 12] @ 0x82451170
    TrackData* GetTrack(uint32_t soundOffset, uint8_t index);             // [11] @ 0x824508B0
    const char* GetNameOfCue(uint16_t cueIndex);                          // [13] @ 0x82450B08
    uint16_t GetCueIndexOfName(const NameEntry* entry);                   // [14] @ 0x82450B78
    int32_t IsValidNameEntry(int32_t index);                              // [15] @ 0x82450B60
    SoundBankHeader* GetBankHeader();                                     // [16] @ 0x82450920
    BigEndian<uint16_t>* GetCueHashTable();                               // [17] @ 0x82450A48
    CueData* GetCueData(uint16_t cueIndex);                               // [18] @ 0x824510E8
    NameEntry* GetCueNameEntry(uint16_t index);                           // [19] @ 0x82450AA8
    char* GetWaveBankNames();                                             // [20] @ 0x824509E8

private:
    uint8_t* GetSimpleCues();                                             // @ 0x82450928
    uint8_t* GetComplexCues();                                            // @ 0x82450988
};
static_assert(sizeof(MemorySoundBank) == 0x10C, "MemorySoundBank is overlaid on guest memory");

void       SoundBankObservable_Attach(void* observable, void* observer);       // @ 0x824506D0
void       SoundBankObservable_Detach(void* observable, void* observer);       // @ 0x824505D0
void       SoundBankObserver_OnWaveBankDestroyed(void* observer, void* source);  // @ 0x82450610
SoundBank* DeleteSoundBank(SoundBank* bank, uint32_t flags);                   // @ 0x824507D8
SoundBank* DeleteSoundBankFromLink(ListNode* link, uint32_t flags);            // @ 0x824505C8
MemorySoundBank* DeleteMemorySoundBank(MemorySoundBank* bank, uint32_t flags);    // @ 0x824511B0
MemorySoundBank* DeleteMemorySoundBankFromLink(ListNode* link, uint32_t flags);   // @ 0x824508A8

}  // namespace xact
