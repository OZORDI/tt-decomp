/**
 * xact2_types.hpp — the parts of XAudio and XACT that the mixer layer calls
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Microsoft's sound engine is linked statically into the game (0x82447A68 to 0x8245BFFF for XACT, 0x82460920 and later
 * for XAudio). The structures below describe the arguments our code builds for it. There is no RTTI for them; the names
 * are descriptive. Fields whose purpose was not established are called m_unkXX.
 */
#pragma once

#include <cstdint>

struct audEffectFormat;
struct audEffectAllocator;
struct IXAudioEffect;

namespace rage {

constexpr int32_t kSpeakerChannels = 6;

// ── XAudio ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** Volume from one channel of a voice to one channel of its destination. */
struct xaudChannelMapEntry {
    uint8_t m_source;       // +0x00
    uint8_t m_destination;  // +0x01
    float   m_volume;       // +0x04
};

struct xaudChannelMap {
    uint8_t                    m_count;     // +0x00
    const xaudChannelMapEntry* m_pEntries;  // +0x04
};

struct xaudVoice;  // only passed on

/** One destination of a voice. */
struct xaudVoiceOutput {
    xaudVoice*            m_pVoice;       // +0x00  null: the mastering voice
    const xaudChannelMap* m_pChannelMap;  // +0x04
};

struct xaudVoiceOutputs {
    uint8_t                m_count;     // +0x00
    const xaudVoiceOutput* m_pOutputs;  // +0x04
};

struct xaudChannelVolume {
    uint8_t m_channel;  // +0x00
    float   m_volume;   // +0x04
};

struct xaudChannelVolumes {
    uint8_t                  m_count;     // +0x00
    const xaudChannelVolume* m_pEntries;  // +0x04
};

/** Channel volumes for one entry of a voice's output list. */
struct xaudOutputVolumes {
    uint8_t                   m_output;    // +0x00  index into the output list
    const xaudChannelVolumes* m_pVolumes;  // +0x04
};

struct xaudOutputVolumeList {
    uint8_t                  m_count;     // +0x00
    const xaudOutputVolumes* m_pEntries;  // +0x04
};

/** An effect that is already registered, and its creation data. */
struct xaudEffect {
    uint8_t     m_id;       // +0x00  given out by xaudRegisterEffect
    const void* m_pFormat;  // +0x04
};

struct xaudEffectChain {
    uint8_t                  m_count;      // +0x00
    const xaudEffect* const* m_ppEffects;  // +0x04
};

/** What xaudCreateSubmixVoice needs. */
struct xaudSubmixDesc {
    uint8_t                 m_unk00;          // +0x00
    uint8_t                 m_channels;       // +0x01
    uint8_t                 m_unk02[6];       // +0x02
    uint8_t                 m_unk08;          // +0x08  1 for the global effect, 2 for the DSP effects
    uint8_t                 m_numMapEntries;  // +0x09  equal to the size of each channel map
    uint8_t                 m_unk0A;          // +0x0A  1 for the main submix, 2 for the global effect
    const xaudEffectChain*  m_pEffects;       // +0x0C
    const xaudVoiceOutputs* m_pOutputs;       // +0x10
    uint32_t                m_unk14[2];       // +0x14
};

/** What xaudCreateSourceVoice needs. */
struct xaudSourceDesc {
    uint8_t                 m_unk00;          // +0x00  1
    uint8_t                 m_pad01[3];
    uint8_t                 m_unk04;          // +0x04  2
    uint32_t                m_sampleRate;     // +0x08
    uint32_t                m_unk0C[11];      // +0x0C
    uint8_t                 m_unk38;          // +0x38
    uint8_t                 m_unk39;          // +0x39  1
    uint8_t                 m_numMapEntries;  // +0x3A
    uint8_t                 m_unk3B;          // +0x3B  1
    uint32_t                m_unk3C[3];       // +0x3C
    const xaudVoiceOutputs* m_pOutputs;       // +0x48
    uint32_t                m_unk4C[4];       // +0x4C
};

/** A piece of sample data for a source voice. */
struct xaudPacket {
    const void* m_pData;       // +0x00
    uint32_t    m_size;        // +0x04
    int32_t     m_loopCount;   // +0x08  -1: forever
    uint32_t    m_loopStart;   // +0x0C
    uint32_t    m_loopLength;  // +0x10
    uint32_t    m_unk14[17];   // +0x14
};

/** Value of an effect parameter: a float, or the address and size of a structure. */
struct xaudParamValue {
    union {
        float       m_float;
        const void* m_pData;
    };
    uint32_t m_size;
};

enum xaudParamType : uint8_t {
    kXaudParamFloat = 1,
    kXaudParamData  = 3,
};

using xaudEffectGetSize = int32_t (*)(const audEffectFormat* format, uint32_t* size);
using xaudEffectCreate = int32_t (*)(const audEffectFormat* format, audEffectAllocator* allocator,
                                     IXAudioEffect** effect);

struct xaudEffectRegistration {
    uint8_t           m_id;       // +0x00  written by the call
    xaudEffectGetSize m_getSize;  // +0x04
    xaudEffectCreate  m_create;   // +0x08
};

struct xaudEffectRegistrations {
    uint8_t                 m_count;     // +0x00
    xaudEffectRegistration* m_pEntries;  // +0x04
};

/** Effects of the mastering voice. */
struct xaudMasteringDesc {
    const xaudEffectChain* m_pEffects;  // +0x00
    uint32_t               m_unk04[2];  // +0x04
};

struct xaudInitParams {
    uint8_t                        m_unk00;         // +0x00
    uint8_t                        m_unk01;         // +0x01  3
    const xaudEffectRegistrations* m_pEffectTypes;  // +0x04
    const xaudMasteringDesc*       m_pMastering;    // +0x08
};

int32_t xaudReleaseVoice(xaudVoice* voice);                                       // @ 0x824608B8
int32_t xaudEnableEffect(xaudVoice* voice, uint8_t effect, bool enable);          // @ 0x82460920
int32_t xaudSetEffectParam(xaudVoice* voice, uint8_t effect, uint8_t param, uint8_t type,
                           const xaudParamValue* value);                          // @ 0x82460980
int32_t xaudSetOutputVolumes(xaudVoice* voice, const xaudOutputVolumeList* volumes);  // @ 0x82460A48
int32_t xaudSubmitPacket(xaudVoice* voice, const xaudPacket* packet, uint32_t flags);  // @ 0x82460B50
int32_t xaudStartVoice(xaudVoice* voice, uint32_t flags);                         // @ 0x82460C08
int32_t xaudStopVoice(xaudVoice* voice, uint32_t flags);                          // @ 0x82460C58
int32_t xaudSetVoiceVolume(xaudVoice* voice, float volume);                       // @ 0x82460E20
int32_t xaudGetMasteringVoice(xaudVoice** voice);                                 // @ 0x82461068
int32_t xaudRegisterEffects(xaudEffectRegistrations* effects);                    // @ 0x824611E8
int32_t xaudInitialize(const xaudInitParams* params);                             // @ 0x82461270
int32_t xaudCreateSourceVoice(const xaudSourceDesc* desc, xaudVoice** voice);     // @ 0x82461278
int32_t xaudCreateSubmixVoice(const xaudSubmixDesc* desc, xaudVoice** voice);     // @ 0x824612D8

// ── XACT ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** Bits of the state reported by cues, sound banks and wave banks. */
enum xactState : uint32_t {
    kXactInUse        = 0x01,  // banks: still referenced
    kXactBankPrepared = 0x02,
    kXactPrepared     = 0x04,
    kXactPlaying      = 0x08,
    kXactStopping     = 0x10,
    kXactStopped      = 0x20,
};

constexpr uint16_t kXactInvalidIndex = 0xFFFF;
constexpr uint8_t  kXactLoopForever = 0xFF;

struct xactCueProperties {
    uint8_t m_unk00[0x0C];
    uint8_t m_channelCount;  // +0x0C
    uint8_t m_loopCount;     // +0x0D
    uint8_t m_pad0E[2];
};

/** Interface of the cues in game/network/msg_xact_cue.hpp. */
struct xactCue {
    virtual int32_t  Play() = 0;                                                  // [0]
    virtual int32_t  Stop(uint32_t flags) = 0;                                    // [1]
    virtual int32_t  GetState(uint32_t* state) = 0;                               // [2]
    virtual int32_t  Destroy() = 0;                                               // [3]
    virtual int32_t  GetChannelMap(xaudChannelVolumes* map, uint32_t size, uint32_t* requiredSize) = 0;  // [4]
    virtual int32_t  SetChannelMap(const xaudChannelVolumes* map) = 0;            // [5]
    virtual int32_t  GetChannelVolume(xaudChannelVolumes* volumes) = 0;           // [6]
    virtual int32_t  SetChannelVolume(const xaudChannelVolumes* volumes) = 0;     // [7]
    virtual uint16_t GetVariableIndex(const char* name) = 0;                      // [8]
    virtual int32_t  SetVariable(uint16_t index, float value) = 0;                // [9]
    virtual int32_t  GetVariable(uint16_t index, float* value) = 0;               // [10]
    virtual int32_t  Pause(bool pause) = 0;                                       // [11]
    virtual int32_t  SetOutputs(const xaudVoiceOutputs* outputs) = 0;             // [12]
    virtual int32_t  SetOutputVolumes(const xaudOutputVolumeList* volumes) = 0;   // [13]
    virtual int32_t  GetProperties(xactCueProperties* properties) = 0;            // [14]
};

struct xactSoundBank {
    virtual uint16_t GetCueIndex(const char* name) = 0;                           // [0] @ 0x8244FF38
    virtual int32_t Prepare(uint16_t cueIndex, uint32_t flags, xactCue** cue) = 0;  // [1]
    virtual int32_t Play(uint16_t cueIndex, uint32_t flags, xactCue** cue) = 0;   // [2] @ 0x8244FC80
    virtual int32_t Stop(uint16_t cueIndex, uint32_t flags) = 0;                  // [3] @ 0x8244FE80
    virtual int32_t Destroy() = 0;                                                // [4]
    virtual int32_t GetState(uint32_t* state) = 0;                                // [5]
};

struct xactWaveBank {
    virtual int32_t Destroy() = 0;                                                // [0]
    virtual int32_t GetState(uint32_t* state) = 0;                                // [1]
};

/** File position and progress of an asynchronous read, laid out like the system's OVERLAPPED. */
struct xactOverlapped {
    uint32_t m_status;      // +0x00  kXactIoPending until the read has finished
    uint32_t m_bytesRead;   // +0x04
    uint32_t m_offset;      // +0x08
    uint32_t m_offsetHigh;  // +0x0C
    uint32_t m_event;       // +0x10
};
constexpr uint32_t kXactIoPending = 0x103;

struct xactStreamingWaveBankParams {
    int32_t  m_file;         // +0x00
    uint32_t m_offset;       // +0x04
    uint32_t m_flags;        // +0x08
    uint16_t m_packetBlocks; // +0x0C  packet size in blocks of 2048 bytes
};

using xactReadFile = int32_t (*)(int32_t file, void* buffer, uint32_t size, uint32_t* bytesRead,
                                 xactOverlapped* overlapped);
using xactGetOverlappedResult = int32_t (*)(int32_t file, xactOverlapped* overlapped, uint32_t* bytesRead, bool wait);

struct xactFileCallbacks {
    xactReadFile            m_readFile;
    xactGetOverlappedResult m_getOverlappedResult;
};

struct xactInitParams {
    uint32_t          m_flags;           // +0x00
    void*             m_pSettings;       // +0x04  contents of the global settings file
    uint32_t          m_settingsSize;    // +0x08
    uint32_t          m_unk0C[2];        // +0x0C
    xactFileCallbacks m_fileCallbacks;   // +0x14
    uint32_t          m_unk1C;           // +0x1C
};

int32_t  xactShutDown();                                                          // @ 0x82447A68
int32_t  xactCreateSoundBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                             xactSoundBank** soundBank);                          // @ 0x82447A80
int32_t  xactCreateInMemoryWaveBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                                    xactWaveBank** waveBank);                     // @ 0x82447AB0
int32_t  xactCreateStreamingWaveBank(const xactStreamingWaveBankParams* params, xactWaveBank** waveBank);
                                                                                  // @ 0x82447AE0
int32_t  xactPauseCategory(uint16_t category, bool pause);                        // @ 0x82447B08
uint16_t xactGetCategory(const char* name);                                       // @ 0x82447B30
int32_t  xactSetCategoryVolume(uint16_t category, float volume);                  // @ 0x82447B50
int32_t  xactDoWork();                                                            // @ 0x82447B70
int32_t  xactInitialize(const xactInitParams* params);                            // @ 0x82447C10

}  // namespace rage
