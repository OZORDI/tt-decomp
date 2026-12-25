/**
 * aud_voice.hpp — voices, through which a control plays a sound effect or a stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "aud_control_mgr.hpp"
#include "aud_driver.hpp"
#include "rage/debug_log.h"

#include <cmath>

namespace rage {

/** Sound in a bank, created when the bank is loaded. */
struct audBankEntry {
    int32_t m_numControls;          // +0x00  controls that use this entry
    int32_t m_bank;                 // +0x04  -1 when the bank is not resident
    int32_t m_sound;                // +0x08  passed to the driver
    uint8_t m_type;                 // +0x0C  1 for a sound effect, 2 for a stream
    bool    m_restartWhenAudible;   // +0x0D  a control that is silent stops, and plays again when it can be heard
    int32_t m_length;               // +0x10  milliseconds, from the description file of the bank
};

/**
 * audVoice  [vtable @ 0x82035A9C]
 *
 * Voices are created once and move between lists: free, in use and, for streams, waiting to stop. The methods of this
 * class are placeholders; the original logs "virtual audVoice::... used" in some of them, which is where the names of
 * PlayByEntry, Play, Stop, Release, SetEffect and IsPlaying come from.
 */
class audVoice {
public:
    audVoice() = default;
    explicit audVoice(audVoiceRef* pRef) : m_pRef(pRef) {}
    audVoice(const audVoice&) = delete;
    audVoice& operator=(const audVoice&) = delete;

    virtual ~audVoice();                                      // [0] @ 0x82163358
    virtual void Prime(const audBankEntry* /*pEntry*/) {}     // [1]

    /** pitch is a frequency ratio. For the other parameters see audPlayParams. */
    virtual void PlayByEntry(const audBankEntry* pEntry, float volume, float reverbVolume, float effectVolume,
                             float pitch, bool is3d, uint32_t panTable, bool useGlobalEffects);  // [2] @ 0x82163190
    virtual void PlayFile(const char* pName, float volume, float pan, float pitch, bool is3d);  // [3]
    virtual void Play() {}                                    // [4] @ 0x821631A0
    virtual bool Pause() { return false; }                    // [5]
    virtual void Resume() {}                                  // [6]
    virtual void Stop() {}                                    // [7] @ 0x821631B0
    virtual void Release() {}                                 // [8] @ 0x821631C0
    virtual void SetVolume(float /*volume*/) {}               // [9]
    virtual void SetPitch(float /*pitch*/) {}                 // [10]
    virtual void SetPan(float /*pan*/) {}                     // [11]
    virtual void SetPosition(float /*x*/, float /*y*/, float /*z*/) {}                      // [12]
    virtual void SetRelativePosition(float /*x*/, float /*y*/, float /*z*/) {}              // [13]
    virtual void SetDistances(float /*minimum*/, float /*maximum*/) {}                      // [14]
    virtual void SetReverbVolume(const audBankEntry* /*pEntry*/, float /*volume*/) {}       // [15]
    virtual void SetEffectVolume(const audBankEntry* /*pEntry*/, float /*volume*/) {}       // [16]
    virtual void SetEffect(uint32_t /*effect*/, bool /*enable*/) {}                         // [17] @ 0x821631D0
    virtual bool IsPlaying() { return false; }                // [18] @ 0x821631E0
    virtual bool IsPriming() { return false; }                // [19]
    virtual bool IsPrimed() { return false; }                 // [20]
    virtual int32_t GetType() { return -1; }                  // [21]  same numbers as audBankEntry::m_type

    void Unlink();

    audVoice*    m_pPrevious = nullptr;  // +0x04
    audVoice*    m_pNext = nullptr;      // +0x08
    audVoiceRef* m_pRef = nullptr;       // +0x0C
};

/** Ring of voices around a head that is not a voice itself. */
class audVoiceList {
public:
    audVoiceList() { m_head.m_pPrevious = m_head.m_pNext = &m_head; }

    void Append(audVoice* pVoice);
    void DeleteAll();

    /** Moves the voice that has been in the list longest to g_audVoicesInUse. Null when the list is empty. */
    audVoice* Take();  // @ 0x821632F8

    audVoice m_head;
};

/** audVoiceSfx  [vtable @ 0x82035AFC] */
class audVoiceSfx : public audVoice {
public:
    using audVoice::audVoice;

    void PlayByEntry(const audBankEntry* pEntry, float volume, float reverbVolume, float effectVolume, float pitch,
                     bool is3d, uint32_t panTable, bool useGlobalEffects) override;    // @ 0x82163498
    bool Pause() override;                                                           // @ 0x821635B8
    void Resume() override;                                                          // @ 0x82163608
    void Stop() override;                                                            // @ 0x82163658
    void Release() override;                                                         // @ 0x821636A8
    void SetVolume(float volume) override;                                           // @ 0x82163778
    void SetPitch(float pitch) override;                                             // @ 0x821637D8
    void SetPan(float pan) override;                                                 // @ 0x82163868
    void SetPosition(float x, float y, float z) override;                            // @ 0x82163918
    void SetRelativePosition(float x, float y, float z) override;                    // @ 0x82163928
    void SetDistances(float minimum, float maximum) override;                        // @ 0x82163938
    void SetReverbVolume(const audBankEntry* pEntry, float volume) override;         // @ 0x821639A0
    void SetEffectVolume(const audBankEntry* pEntry, float volume) override;         // @ 0x82163A28
    void SetEffect(uint32_t effect, bool enable) override;                           // @ 0x82163AB0
    bool IsPlaying() override;                                                       // @ 0x82163B10
    int32_t GetType() override { return 1; }

    static void CreateVoices(int32_t count);  // @ 0x821633D0
    static audVoice* GetSfxRef();             // null when there is none

private:
    void Send(uint16_t commandId);
    void Send(uint16_t commandId, uint32_t value);
};

/** audVoiceStream  [vtable @ 0x82035B5C] */
class audVoiceStream : public audVoice {
public:
    using audVoice::audVoice;

    ~audVoiceStream() override;                                                      // @ 0x82163B58
    void Prime(const audBankEntry* pEntry) override;                                 // @ 0x82163E50
    void PlayByEntry(const audBankEntry* pEntry, float volume, float reverbVolume, float effectVolume, float pitch,
                     bool is3d, uint32_t panTable, bool useGlobalEffects) override;    // @ 0x82163ED8
    void PlayFile(const char* pName, float volume, float pan, float pitch, bool is3d) override;  // @ 0x82163FA0
    bool Pause() override;                                                           // @ 0x82164020
    void Resume() override;                                                          // @ 0x82164080
    void Stop() override;                                                            // @ 0x821640D0
    void Release() override;                                                         // @ 0x82164120
    void SetVolume(float volume) override;                                           // @ 0x82164238
    void SetPitch(float pitch) override;                                             // @ 0x82164298
    void SetPan(float pan) override;                                                 // @ 0x82164328
    void SetPosition(float x, float y, float z) override;                            // @ 0x821643D0
    void SetRelativePosition(float x, float y, float z) override;                    // @ 0x821643E0
    void SetReverbVolume(const audBankEntry* pEntry, float volume) override;         // @ 0x821643F0
    void SetEffectVolume(const audBankEntry* pEntry, float volume) override;         // @ 0x82164478
    void SetEffect(uint32_t effect, bool enable) override;                           // @ 0x82164500
    bool IsPlaying() override;                                                       // @ 0x82164560
    bool IsPriming() override;                                                       // @ 0x821645B8
    bool IsPrimed() override;                                                        // @ 0x821645D8
    int32_t GetType() override { return 2; }

    static void CreateVoices(int32_t count, const char* pPath);    // @ 0x82163C48
    static audVoice* GetStreamRef();                               // @ 0x82163D28
    static bool ReclaimStopped();                                  // @ 0x82163D88

private:
    void Send(uint16_t commandId);
    void Send(uint16_t commandId, uint32_t value);
};

void audVoice_DeleteAll();  // @ 0x82163210


extern audVoiceList g_audVoicesInUse;           // @ 0x825CA920
extern audVoiceList g_audFreeSfxVoices;         // @ 0x825CA92C

inline audVoice* audVoiceSfx::GetSfxRef() {
    audVoice* const pVoice = g_audFreeSfxVoices.Take();
    if (!pVoice && audIsEnabled()) {
        rage_DebugLog("audVoiceSfx::GetSfxRef out of free sounds");
    }
    return pVoice;
}
extern audVoiceList g_audFreeStreamVoices;      // @ 0x825CA938
extern audVoiceList g_audStoppingStreamVoices;  // @ 0x825CA944
extern char*        g_audStreamPath;            // @ 0x825EBCB8  copy of the path given to CreateVoices

/** Converts a frequency ratio to octaves; ratios that are not positive count as 1. Inlined in the original. */
inline float audRatioToOctaves(float ratio) {
    static constexpr float kOneOverLn2 = 1.442695f;  // @ 0x8202D99C
    return ratio > 0.0f ? static_cast<float>(std::log(static_cast<double>(ratio))) * kOneOverLn2 : 0.0f;
}

/** Limits a pan to [-1, 3]. NaN becomes -1. Inlined in the original. */
inline float audClampPan(float pan) {
    const float raised = pan >= -1.0f ? pan : -1.0f;
    return raised >= 3.0f ? 3.0f : raised;
}

}  // namespace rage
