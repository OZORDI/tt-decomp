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

/**
 * Command numbers whose effect is known from the function that sends them.
 */
enum audCommandId : uint16_t {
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

/** State of a bank. A second value, 28, also counts as loaded. */
enum audBankState : int8_t {
    kAudBankLoaded     = 25,
    kAudBankLoading    = 27,
    kAudBankLoadedAlt  = 28,
};

/** A sound effect or stream of the driver. */
struct audVoiceRef {
    uint32_t m_handle;  // +0x00  index, repeated in every command
    int32_t  m_state;   // +0x04  audSfxState or audStreamState
};

static constexpr int32_t kAudMaxBanks = 64;
static constexpr int32_t kAudMaxSfxStates = 256;
static constexpr int32_t kAudMaxStreamStates = 16;

/** Reply of the driver to a flush. */
struct audDriverStatus {
    int16_t m_result;                              // +0x000  1 when the block is valid, -1 after an error
    int16_t m_error;                               // +0x002  24 before the driver has started
    uint8_t m_unk004[0x0C];                        // +0x004
    int8_t  m_aBankStates[kAudMaxBanks];           // +0x010
    int8_t  m_aSfxStates[kAudMaxSfxStates];        // +0x050
    int8_t  m_aStreamStates[kAudMaxStreamStates];  // +0x150
    uint8_t m_unk160[0x110];                       // +0x160
};
static_assert(sizeof(audDriverStatus) == 0x270, "size is used by the original to select a block");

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
    int8_t m_numListeners;        // +0x04  with more listeners than this, positions are sent relative to the nearest one
};
extern audDriverSettings g_audDriverSettings;  // @ 0x825EDD38

void audDriver_Init();                        // @ 0x821AA750
void audDriver_Start(int32_t bufferSize, int32_t unk, void* pUnkHeap, void* pHeap);  // @ 0x821AA8A0
void audDriver_Shutdown();                    // inlined in 0x821600F8
void audDriver_Reset();                       // @ 0x821AA9D8
void audDriver_StopAll();                     // @ 0x821AAB40
void audDriver_Flush(bool keepBuffer);        // @ 0x821AAD18
void audDriver_UpdateVoiceStates();           // @ 0x821AADE8

/** Appends a command: a header word followed by the parameters. */
void audDriver_Send(uint8_t commandClass, uint16_t commandId, const uint32_t* pParams, uint8_t numParams);

void audDriver_SendFlag(uint32_t id, bool flag);                     // @ 0x821AAF58
void audDriver_SendLevels(uint32_t id, float level1, float level2);  // @ 0x821AAFB0

/** Parameters shared by the two "play a bank entry" commands. */
struct audPlayParams {
    float    m_volume;            // 0 to 1
    float    m_reverbVolume;      // 0 to 1
    float    m_effectVolume;      // 0 to 1
    float    m_pitch;             // octaves
    bool     m_is3d;              // the control has a position
    uint32_t m_unk;               // the caller passes +0x38 of the control
    bool     m_useGlobalEffects;  // "UseGlobalEffects" of the control group
};

void audStream_PlayFile(audVoiceRef* pRef, const char* pName, float volume, bool is3d);  // @ 0x821AB020
void audStream_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, const audPlayParams& params);  // @ 0x821AB148
void audStream_SetPosition(const audVoiceRef* pRef, float x, float y, float z, bool isRelative);    // @ 0x821AB298
void audSfx_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, const audPlayParams& params);     // @ 0x821AB328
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
