/**
 * aud_driver.hpp — command interface of the software mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The game does not call the mixer directly. It appends commands to a buffer, and audDriver_Flush hands the buffer over
 * and receives a status block with the state of every sound, stream and bank.
 */
#pragma once

#include <cstdint>

namespace rage {

/** First byte of a command. */
enum audCommandClass : uint8_t {
    kAudCommandSystem = 1,
    kAudCommandSfx    = 2,
    kAudCommandStream = 3,
};

/** Header word of a command. */
struct audCommandHeader {
    uint8_t  m_class;
    uint8_t  m_numWords;  // parameters + 1
    uint16_t m_id;
};

/** Command numbers. PlayFile, SetPan and SetDistances do nothing in this version of the mixer. */
enum audCommandId : uint16_t {
    kAudSystemInit              = 0x1000,
    kAudSystemShutdown          = 0x1001,
    kAudSystemIgnoredBeforeAllocStreamBuffer = 0x1005,  // ignored by this version of the mixer
    kAudSystemAllocStreamBuffer = 0x1006,
    kAudSystemFreeStreamBuffer  = 0x1007,
    kAudSystemLoadBank          = 0x1009,
    kAudSystemUnloadBank        = 0x100A,
    kAudSystemSetReverbVolume   = 0x100D,
    kAudSystemSetReverbPreset   = 0x100E,
    kAudSystemSetReverb         = 0x100F,
    kAudSystemIgnoredBeforeSetListener = 0x1014,  // ignored by this version of the mixer
    kAudSystemSetListener       = 0x1015,
    kAudSystemSetCategoryVolume = 0x101A,
    kAudSystemPauseCategory     = 0x101B,
    kAudSystemEnableEffect      = 0x101C,
    kAudSystemSetEffectLevels   = 0x101D,
    kAudSystemSetEffectParameter = 0x101E,

    kAudStreamPrime             = 0x2002,
    kAudStreamPlayFile          = 0x2003,
    kAudStreamPlay              = 0x2005,
    kAudStreamStop              = 0x2007,
    kAudStreamPause             = 0x2008,
    kAudStreamResume            = 0x2009,
    kAudStreamSetVolume         = 0x200A,
    kAudStreamSetPan            = 0x200B,
    kAudStreamSetPitch          = 0x200D,
    kAudStreamSetPosition       = 0x200E,
    kAudStreamSetReverbVolume   = 0x200F,
    kAudStreamSetEffect         = 0x2010,
    kAudStreamSetEffectVolume   = 0x2011,

    kAudSfxPlay                 = 0x4002,
    kAudSfxStop                 = 0x4003,
    kAudSfxPause                = 0x4004,
    kAudSfxResume               = 0x4005,
    kAudSfxSetVolume            = 0x4006,
    kAudSfxSetPan               = 0x4007,
    kAudSfxSetPitch             = 0x400A,
    kAudSfxSetPosition          = 0x400B,
    kAudSfxSetDistances         = 0x400C,
    kAudSfxSetReverbVolume      = 0x400E,
    kAudSfxSetEffect            = 0x4010,
    kAudSfxSetEffectVolume      = 0x4011,
};

/**
 * State of a stream. The other values the driver reports are not identified; IsPlaying also accepts 6, 12, 13 and 16.
 */
enum audStreamState : int32_t {
    kAudStreamSubmitted = 5,   // the request was handed to the driver
    kAudStreamIdle      = 11,  // initial state
    kAudStreamRequested = 14,  // a prime or play command is waiting in the command buffer
    kAudStreamPrimed    = 15,
};

/** State of a sound effect. IsPlaying also accepts 18, 20 and 21, which are not identified. */
enum audSfxState : int32_t {
    kAudSfxSubmitted = 17,  // the request was handed to the driver
    kAudSfxIdle      = 19,  // initial state
    kAudSfxRequested = 22,  // a play command is waiting in the command buffer
};

/** State of a bank. The game counts a bank that is still unloading as loaded. */
enum audBankState : int8_t {
    kAudBankLoaded    = 25,
    kAudBankUnloaded  = 26,
    kAudBankLoading   = 27,
    kAudBankUnloading = 28,
};

/** A sound effect or stream of the driver. */
struct audVoiceRef {
    uint32_t m_handle;  // +0x00  index, repeated in every command
    int32_t  m_state;   // +0x04  audSfxState or audStreamState
};

static constexpr int32_t kAudMaxBanks = 64;
static constexpr int32_t kAudMaxSfxStates = 256;
static constexpr int32_t kAudMaxStreamStates = 16;

/** Values of audDriverStatus::m_error. */
enum audDriverError : int16_t {
    kAudDriverStarted = 23,
    kAudDriverStopped = 24,
};

/** Reply of the driver to a flush. */
struct audDriverStatus {
    int16_t m_result;                              // +0x000  1 when the block is valid, -1 after an error
    int16_t m_error;                               // +0x002  audDriverError
    uint32_t m_sampleMemoryUsed;                   // +0x004  bytes
    uint32_t m_sampleMemoryAvailable;              // +0x008
    uint32_t m_reservedAfterSampleMemory;          // +0x00C  always 0, purpose unknown
    int8_t  m_aBankStates[kAudMaxBanks];           // +0x010
    int8_t  m_aSfxStates[kAudMaxSfxStates];        // +0x050
    int8_t  m_aStreamStates[kAudMaxStreamStates];  // +0x150
    uint8_t m_aSfxCueStates[kAudMaxSfxStates];     // +0x160  3 while a sound has a cue, 0 otherwise; never read
    uint8_t m_reservedAtEnd[0x10];                 // +0x260  purpose unknown
};
static_assert(sizeof(audDriverStatus) == 0x270, "size is used by the original to select a block");

struct audHeap;

// Parameters of audDriver_Start.
extern int32_t     g_audDriverNumBlocks;     // @ 0x82606448  packet size of streaming banks, in blocks of 2048 bytes
extern const char* g_audDriverSettingsName;  // @ 0x82606450  name of the global settings file, without ".xgs"

extern audDriverStatus* g_audDriverStatus;   // @ 0x825EE224  most recent reply
extern int32_t          g_audNumStreams;     // @ 0x825EE228
extern audVoiceRef*     g_audStreamRefs;     // @ 0x825EE22C
extern int32_t          g_audNumSfx;         // @ 0x825EE230
extern audVoiceRef*     g_audSfxRefs;        // @ 0x825EE234
extern bool             g_audDriverStarted;  // @ 0x825EBCA3

/**
 * What the mixer does itself. When a flag is off, the game computes the result and folds it into the volume, the pan or
 * the pitch of each voice. The names follow from the code that each flag disables.
 */
struct audDriverSettings {
    bool   m_handles3d;           // +0x00  positions and listeners are sent
    bool   m_handlesAttenuation;  // +0x01  volume over distance
    bool   m_handlesDoppler;      // +0x02
    bool   m_handlesGroups;       // +0x03  volume and pause state of control groups
    int8_t m_numListeners;        // +0x04  with more listeners, positions are sent relative to the nearest one
};
extern audDriverSettings g_audDriverSettings;  // @ 0x825EDD38

void audDriver_Init();                        // @ 0x821AA750
void audDriver_Start(int32_t packetSize, const char* pSettingsName, audHeap* pSampleHeap,
                     audHeap* pDriverHeap);   // @ 0x821AA8A0
void audDriver_Shutdown();                    // inlined in 0x821600F8
void audDriver_Reset();                       // @ 0x821AA9D8
void audDriver_StopAll();                     // @ 0x821AAB40
void audDriver_Flush(bool keepBuffer);        // @ 0x821AAD18
void audDriver_UpdateVoiceStates();           // @ 0x821AADE8

/** Appends a command: a header word followed by the parameters. */
void audDriver_Send(uint8_t commandClass, uint16_t commandId, const uint32_t* pParams, uint8_t numParams);

void audDriver_EnableEffect(uint32_t effect, bool enable);                    // @ 0x821AAF58
void audDriver_SetEffectLevels(uint32_t effect, float level, float reverbLevel);  // @ 0x821AAFB0

void audStream_PlayFile(audVoiceRef* pRef, const char* pName, float volume, int32_t,
                        bool is3d);  // @ 0x821AB020
/**
 * Plays an entry of a bank. The volumes are 0 to 1, the pitch is in octaves. is3d: the control has a position.
 * panTable: see audControl::m_panTable. useGlobalEffects: "UseGlobalEffects" of the control group.
 */
void audStream_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, float volume, float reverbVolume,
                    float effectVolume, float pitch, bool is3d, uint32_t panTable,
                    bool useGlobalEffects);  // @ 0x821AB148
void audStream_SetPosition(const audVoiceRef* pRef, float x, float y, float z, bool isRelative);    // @ 0x821AB298
/** Likewise. */
void audSfx_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, float volume, float reverbVolume,
                 float effectVolume, float pitch, bool is3d, uint32_t panTable,
                 bool useGlobalEffects);     // @ 0x821AB328
void audSfx_SetPosition(const audVoiceRef* pRef, float x, float y, float z, bool isRelative);       // @ 0x821AB430

/** Converts a level from 0 to 1 to the driver's unit; full level is 0 and silence -5000. Inlined in the original. */
inline uint32_t audLevelToDriver(float level) {
    return static_cast<uint32_t>(static_cast<int32_t>((level - 1.0f) * 5000.0f));
}

/** Converts octaves to cents. Inlined in the original. */
inline uint32_t audOctavesToCents(float octaves) {
    return static_cast<uint32_t>(static_cast<int32_t>(octaves * 1200.0f));
}

/** Converts a distance to thousandths. Inlined in the original. */
inline uint32_t audToThousandths(float value) {
    return static_cast<uint32_t>(static_cast<int64_t>(value * 1000.0f));
}

}  // namespace rage
