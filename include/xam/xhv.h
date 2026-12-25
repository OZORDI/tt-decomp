/**
 * xhv.h - the voice library of the console (Xbox Hardware Voice)
 * Rockstar Presents Table Tennis
 *
 * An engine records the headsets of this console and plays what the gamers on
 * other consoles say. The host has no voice chat: its engine finds no headset and
 * plays nothing.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus

/** What the engine does with a voice: a function in the library. */
typedef void* XHV_PROCESSING_MODE;

struct XHV_INIT_PARAMS {
    uint32_t dwMaxRemoteTalkers;                            // +0x00
    uint32_t dwMaxLocalTalkers;                             // +0x04
    const XHV_PROCESSING_MODE* localTalkerEnabledModes;     // +0x08
    uint32_t dwNumLocalTalkerEnabledModes;                  // +0x0C
    const XHV_PROCESSING_MODE* remoteTalkerEnabledModes;    // +0x10
    uint32_t dwNumRemoteTalkerEnabledModes;                 // +0x14
    uint32_t options[6];                                    // +0x18  all 0 here
};

/** The interface of the library. The names are those that the debug texts of the game and the documentation use. */
class IXHVEngine {
public:
    virtual int32_t AddRef() = 0;                                                           // [0]
    virtual int32_t Release() = 0;                                                          // [1]
    virtual int32_t Lock(int32_t lock) = 0;                                                 // [2]
    virtual int32_t StartLocalProcessingModes(uint32_t userIndex, const XHV_PROCESSING_MODE* modes,
                                              uint32_t modeCount) = 0;                      // [3]
    virtual int32_t StopLocalProcessingModes(uint32_t userIndex, const XHV_PROCESSING_MODE* modes,
                                             uint32_t modeCount) = 0;                       // [4]
    virtual int32_t StartRemoteProcessingModes(uint64_t xuid, const XHV_PROCESSING_MODE* modes,
                                               uint32_t modeCount) = 0;                     // [5]
    virtual int32_t StopRemoteProcessingModes(uint64_t xuid, const XHV_PROCESSING_MODE* modes,
                                              uint32_t modeCount) = 0;                      // [6]
    /** @ 0x8256DFD0  one atomic store at +0x52C of the engine */
    virtual int32_t SetMaxDecodePackets(uint32_t packetCount) = 0;                          // [7]
    virtual int32_t RegisterLocalTalker(uint32_t userIndex) = 0;                            // [8]
    virtual int32_t UnregisterLocalTalker(uint32_t userIndex) = 0;                          // [9]
    virtual int32_t RegisterRemoteTalker(uint64_t xuid, const void* effects, const void* pairEffects,
                                         const void* outputEffects) = 0;                    // [10]
    virtual int32_t UnregisterRemoteTalker(uint64_t xuid) = 0;                              // [11]
    /** Those that are registered. @ 0x8256EC98 */
    virtual int32_t GetRemoteTalkers(uint32_t* count, uint64_t* xuids) = 0;                 // [12]
    /** @ 0x8256E138  the word at +0xC0 of the local talker */
    virtual int32_t IsHeadsetPresent(uint32_t userIndex) = 0;                               // [13]
    virtual int32_t IsLocalTalking(uint32_t userIndex) = 0;                                 // [14]
    virtual int32_t IsRemoteTalking(uint64_t xuid) = 0;                                     // [15]
    /** Null: the voice of the talker itself. @ 0x8256EDB0 */
    virtual int32_t SetRemoteTalkerOutputVoice(uint64_t xuid, void* voice) = 0;             // [16]
    /** voice: 0 for the one at +0x44 of the talker, else that at +0x4C. @ 0x8256EE18 */
    virtual int32_t SetRemoteTalkerEffectParam(uint64_t xuid, int32_t voice, uint8_t effect, uint8_t param,
                                               uint8_t type, const void* value) = 0;        // [17]
    /** A bit for each user who has said something. */
    virtual uint32_t GetDataReadyFlags() = 0;                                               // [18]
    virtual int32_t GetLocalChatData(uint32_t userIndex, void* data, uint32_t* size,
                                     uint32_t* packetCount) = 0;                            // [19]
    /** How loud a gamer is for a user, -1: not at all. */
    virtual int32_t SetPlaybackPriority(uint64_t xuid, uint32_t userIndex, int32_t priority) = 0;   // [20]
    virtual int32_t SubmitIncomingChatData(uint64_t xuid, const void* data, uint32_t* size) = 0;    // [21]
};

extern "C" {
extern const XHV_PROCESSING_MODE XHV_VOICECHAT_MODE;                          /* @ 0x820227C0 */

/** @ 0x8256BA00 */
int32_t XHVCreateEngine(const XHV_INIT_PARAMS* params, void** workerThread, IXHVEngine** engine);
}

#endif
