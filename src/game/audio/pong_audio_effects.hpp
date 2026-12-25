/**
 * pong_audio_effects.hpp — signal processors plugged into the XAudio mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Five classes implement IXAudioEffect. They work in place on blocks of 256 samples per
 * channel, one channel after the other, at 48 kHz. The parameter names are those of the
 * parameter tables in the image (built by the function at 0x821B02A8).
 *
 * The interface names IXAudioRefCount and IXAudioEffect come from the RTTI; the method and
 * structure names are ours.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr uint32_t kEffectBlockSamples = 256;
constexpr uint32_t kEffectMaxChannels  = 6;

constexpr int32_t kEffectOk   = 0;
constexpr int32_t kEffectFail = static_cast<int32_t>(0x80004005);

/** Value passed to GetParameter and SetParameter: 8 bytes, a float or a pointer in the first word. */
union audEffectParam {
    uint64_t m_bits;
    float    m_float;
    void*    m_pointer;
};

/** Description of a block, filled by xaudGetEffectBlock. */
struct audEffectBlock {
    uint8_t  m_reservedAtStart;
    uint8_t  m_channelCount;  // +0x1
    uint16_t m_reservedAfterChannelCount;
    uint32_t m_reservedBeforeSamples;
    float*   m_samples;       // +0x8
};

struct audEffectInfo {
    uint8_t  m_reservedAtStart;  // purpose unknown
    uint16_t m_reservedInMiddle;  // +0x2  purpose unknown
    uint8_t  m_reservedAtEnd;  // +0x4  purpose unknown
};

/** Creation data; the last two words are used by CPeakMeterEffect only. */
struct audEffectFormat {
    uint32_t m_reservedAtStart;
    uint32_t m_context;       // +0x4  returned by GetContext
    uint32_t m_channelCount;  // +0x8
    uint32_t m_historyLength; // +0xC  blocks remembered
};

/** Memory source handed over by XAudio [vtable @ 0x82006EBC]; the effects only call Alloc. The names are ours. */
struct audEffectAllocator {
    virtual uint32_t AddRef() = 0;                       // [0] @ 0x824613C0
    virtual uint32_t Release() = 0;                      // [1] @ 0x824613D8
    /** Adds to the size of the block that Commit takes. */
    virtual void     Reserve(uint32_t size) = 0;         // [2] @ 0x8247E988
    virtual int32_t  Commit(uint32_t attributes) = 0;    // [3] @ 0x8247E9A0
    virtual uint32_t GetFreeSize() = 0;                  // [4] @ 0x8247EB00
    /** Null if the rest of the block is too small. */
    virtual void*    Alloc(uint32_t size) = 0;           // [5] @ 0x8247EA18
};

struct IXAudioRefCount {
    virtual uint32_t AddRef() = 0;
    virtual uint32_t Release() = 0;
};

struct IXAudioEffect : IXAudioRefCount {
    virtual int32_t GetInfo(audEffectInfo* info) = 0;
    virtual int32_t GetParameter(uint8_t index, uint32_t type, audEffectParam* value) = 0;
    virtual int32_t SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) = 0;
    virtual int32_t GetContext(uint32_t* context) = 0;
    virtual int32_t Process(void* frameBuffer) = 0;
};

/** What CPeakMeterEffect::GetParameter writes; one entry per channel. */
struct audPeakMeterReading {
    uint32_t m_historyFull;   // +0x00
    uint32_t m_writeIndex;    // +0x04
    float    m_clipRatio[8];  // +0x08  share of samples above full scale
    float    m_peak[8];       // +0x28
    float    m_rms[8];        // +0x48
};

/** CPeakMeterEffect [vtable @ 0x8203B260], 0x34 bytes */
struct CPeakMeterEffect : IXAudioEffect {
    uint32_t            m_refCount;      // +0x04
    audEffectFormat     m_format;        // +0x08
    uint32_t            m_writeIndex;    // +0x18
    float*              m_clipCounts;    // +0x1C  [history][channels]
    float*              m_peaks;         // +0x20
    float*              m_rmsLevels;     // +0x24
    uint32_t            m_reservedAfterRmsLevels;  // +0x28  purpose unknown
    uint32_t            m_historyFull;   // +0x2C
    audEffectAllocator* m_allocator;     // +0x30

    CPeakMeterEffect();
    uint32_t AddRef() override;
    uint32_t Release() override;
    int32_t  GetInfo(audEffectInfo* info) override;
    int32_t  GetParameter(uint8_t index, uint32_t type, audEffectParam* value) override;
    int32_t  SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) override;
    int32_t  GetContext(uint32_t* context) override;
    int32_t  Process(void* frameBuffer) override;
    virtual int32_t Init(const audEffectFormat* format, audEffectAllocator* allocator);

private:
    void DownmixToStereo(const float* samples);
};

/** Coefficients of a second-order section */
struct audBiquadCoefficients {
    float m_b0;
    float m_b1;
    float m_b2;
    float m_a1;
    float m_a2;
};

/** CShelvingFilterEffect [vtable @ 0x8203B288], 0xB4 bytes */
struct CShelvingFilterEffect : IXAudioEffect {
    enum Mode { kModeLow = 1, kModeHigh = 2, kModeBoth = 3 };

    uint32_t              m_context;                       // +0x04
    uint32_t              m_refCount;                      // +0x08
    audBiquadCoefficients m_low;                           // +0x0C
    audBiquadCoefficients m_high;                          // +0x20
    float                 m_lowState1[kEffectMaxChannels];   // +0x34
    float                 m_lowState2[kEffectMaxChannels];   // +0x4C
    float                 m_highState1[kEffectMaxChannels];  // +0x64
    float                 m_highState2[kEffectMaxChannels];  // +0x7C
    int32_t               m_mode;                          // +0x94
    float                 m_gainDb;                        // +0x98
    float                 m_gain;                          // +0x9C
    float                 m_lowCutFrequency;               // +0xA0
    float                 m_highCutFrequency;              // +0xA4
    float                 m_lowGainDb;                     // +0xA8
    float                 m_highGainDb;                    // +0xAC
    float                 m_slope;                         // +0xB0

    explicit CShelvingFilterEffect(uint32_t context);
    uint32_t AddRef() override;
    uint32_t Release() override;
    int32_t  GetInfo(audEffectInfo* info) override;
    int32_t  GetParameter(uint8_t index, uint32_t type, audEffectParam* value) override;
    int32_t  SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) override;
    int32_t  GetContext(uint32_t* context) override;
    int32_t  Process(void* frameBuffer) override;
    virtual int32_t Init(const audEffectFormat* format, audEffectAllocator* allocator);

    void UpdateCoefficients();

private:
    void ClearState();
};

/** CCompEffect [vtable @ 0x8203B54C], a compressor; its vtable has no Init */
struct CCompEffect : IXAudioEffect {
    static constexpr uint32_t kGainRows = 98;

    uint32_t m_context;          // +0x04
    uint32_t m_refCount;         // +0x08
    int32_t  m_linkFront;        // +0x0C  front channels share a detector, rear channels the other
    float    m_threshold;        // +0x10
    float    m_thresholdDb;      // +0x14
    float    m_ratio;            // +0x18
    float    m_gainDb;           // +0x1C
    float    m_gain;             // +0x20
    float    m_attack;           // +0x24  seconds
    float    m_release;          // +0x28  seconds
    float    m_average;          // +0x2C  seconds
    float    m_level[2];         // +0x30  averaged input level of each detector
    float    m_targetGain[2];    // +0x38
    float    m_smoothedGain[2];  // +0x40
    float    m_attackRate;       // +0x48
    float    m_releaseRate;      // +0x4C
    float    m_reductionSlope;   // +0x50
    float    m_averageScale;     // +0x54  1 / samples averaged
    float    m_averageKeep;      // +0x58  samples averaged - 1
    float    m_gainTable[kGainRows][4];  // +0x5C  linear gain for each quarter dB of reduction

    explicit CCompEffect(uint32_t context);
    uint32_t AddRef() override;
    uint32_t Release() override;
    int32_t  GetInfo(audEffectInfo* info) override;
    int32_t  GetParameter(uint8_t index, uint32_t type, audEffectParam* value) override;
    int32_t  SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) override;
    int32_t  GetContext(uint32_t* context) override;
    int32_t  Process(void* frameBuffer) override;

private:
    float ReductionGain(float level) const;
};

/** CDelayEffect [vtable @ 0x8203B570], an echo; 0xA4 bytes plus the delay line */
struct CDelayEffect : IXAudioEffect {
    uint32_t m_context;                            // +0x04
    uint32_t m_refCount;                           // +0x08
    float    m_gain;                               // +0x0C  level of the echo
    float    m_delayTime;                          // +0x10  milliseconds
    float    m_feedback;                           // +0x14
    int32_t  m_delaySamples;                       // +0x18
    float*   m_delayLine;                          // +0x1C
    int32_t  m_position;                           // +0x20
    float    m_highCutFrequency;                   // +0x24
    float    m_highCutB0;                          // +0x28
    float    m_highCutB1;                          // +0x2C
    float    m_highCutA1;                          // +0x30
    float    m_highCutInput[kEffectMaxChannels];   // +0x34
    float    m_highCutOutput[kEffectMaxChannels];  // +0x4C
    float    m_lowCutFrequency;                    // +0x64
    float    m_lowCutB0;                           // +0x68
    float    m_lowCutB1;                           // +0x6C
    float    m_lowCutA1;                           // +0x70
    float    m_lowCutInput[kEffectMaxChannels];    // +0x74
    float    m_lowCutOutput[kEffectMaxChannels];   // +0x8C

    explicit CDelayEffect(uint32_t context);
    uint32_t AddRef() override;
    uint32_t Release() override;
    int32_t  GetInfo(audEffectInfo* info) override;
    int32_t  GetParameter(uint8_t index, uint32_t type, audEffectParam* value) override;
    int32_t  SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) override;
    int32_t  GetContext(uint32_t* context) override;
    int32_t  Process(void* frameBuffer) override;
    virtual int32_t Init(const audEffectFormat* format, audEffectAllocator* allocator);

private:
    void  UpdateCoefficients();
    float FilterEcho(uint32_t channel, float input);
};

/** CBiquadFilterEffect [vtable @ 0x8203B598], 0x94 bytes */
struct CBiquadFilterEffect : IXAudioEffect {
    /** Names from the table at 0x825C2C8C, whose last entry is the first band pass */
    enum Mode {
        kLowPass2Pole, kLowPass4Pole, kHighPass2Pole, kHighPass4Pole,
        kBandPass2Pole, kBandPass4Pole, kBandStop2Pole, kBandStop4Pole
    };

    uint32_t              m_context;                         // +0x04
    uint32_t              m_refCount;                        // +0x08
    audBiquadCoefficients m_coefficients;                    // +0x0C
    float                 m_firstState1[kEffectMaxChannels];   // +0x20
    float                 m_firstState2[kEffectMaxChannels];   // +0x38
    float                 m_secondState1[kEffectMaxChannels];  // +0x50
    float                 m_secondState2[kEffectMaxChannels];  // +0x68
    float                 m_cutoffFrequency;                 // +0x80
    float                 m_resonance;                       // +0x84
    float                 m_bandwidth;                       // +0x88
    float                 m_gain;                            // +0x8C
    int32_t               m_mode;                            // +0x90

    explicit CBiquadFilterEffect(uint32_t context);
    uint32_t AddRef() override;
    uint32_t Release() override;
    int32_t  GetInfo(audEffectInfo* info) override;
    int32_t  GetParameter(uint8_t index, uint32_t type, audEffectParam* value) override;
    int32_t  SetParameter(uint8_t index, uint32_t type, const audEffectParam* value) override;
    int32_t  GetContext(uint32_t* context) override;
    int32_t  Process(void* frameBuffer) override;
    virtual int32_t Init(const audEffectFormat* format, audEffectAllocator* allocator);

    void UpdateCoefficients();

private:
    void ClearState();
    bool HasTwoStages() const;
};

// Size and creation functions, referenced by the effect tables
int32_t CPeakMeterEffect_GetSize(const audEffectFormat* format, uint32_t* size);
int32_t CPeakMeterEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);
int32_t CShelvingFilterEffect_GetSize(const audEffectFormat* format, uint32_t* size);
int32_t CShelvingFilterEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator,
                                     IXAudioEffect** effect);
int32_t CCompEffect_GetSize(const audEffectFormat* format, uint32_t* size);
int32_t CCompEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);
int32_t CDelayEffect_GetSize(const audEffectFormat* format, uint32_t* size);
int32_t CDelayEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect);
int32_t CBiquadFilterEffect_GetSize(const audEffectFormat* format, uint32_t* size);
int32_t CBiquadFilterEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator,
                                   IXAudioEffect** effect);

/**
 * A product that is rounded by itself. The original does this where it uses a product more than once; a product that
 * is used once is joined with the sum behind it.
 */
inline float ScaleRounded(float value, float scale) {
#pragma clang fp contract(off)
    return value * scale;
}

// XAudio library functions the effects use (src/physics/ph_xaudio_effect_support.cpp)
enum audLockRequest : uint32_t {
    kAudLockSpinEnter = 0x10001,
    kAudLockSpinTry   = 0x10002,
    kAudLockSpinLeave = 0x10003,
    kAudLockCriticalEnter = 0x20001,
    kAudLockCriticalTry   = 0x20002,
    kAudLockCriticalLeave = 0x20003,
};
int32_t xaudLock(uint32_t request);
int32_t xaudGetEffectBlock(const void* frameBuffer, audEffectBlock* block);
