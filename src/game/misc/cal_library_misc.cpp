/**
 * cal_library_misc.cpp — single functions of the movie library
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * They lie between the functions of the CCal* objects (cal_object.cpp). The
 * binary names none of these classes, so the names are ours, and members
 * whose use is not known are called after their offset. The symbol list has
 * the functions under crAnimDofQuaternion, but animation does not use them.
 */
#include <cstddef>
#include <cstdint>

#include "cal_object.hpp"
#include "xam/xapi.h"

struct CCalDecoder;

// ── The reader of WMA files and its parts ───────────────────────────────────

/** What CCalChannel::SetMediaInfo gets  [vtable @ 0x82008DF0] */
struct CCalMediaInfo : CCalObject {
    ~CCalMediaInfo() override;  // [0] base part @ 0x824887F8

    uint32_t m_type;         // +0x2C  1 for sound
    uint32_t m_format;       // +0x30  6 for what CCalWmaReader decodes
    uint32_t m_reservedAfterFormat;  // +0x34  0 for sound, purpose unknown
};

/** Format of the decoded sound  [vtable @ 0x82008348] */
struct CCalAudioInfo : CCalMediaInfo {
    ~CCalAudioInfo() override;  // [0] base part @ 0x82483430
    void SetReservedAfterBitsPerSample(uint32_t value);
    void SetReservedAtEnd(float value);

    uint32_t m_channelCount;   // +0x38
    uint32_t m_sampleRate;     // +0x3C
    uint32_t m_bitRate;        // +0x40  of one channel
    uint32_t m_reservedAfterBitRate;        // +0x44  only set to 0, purpose unknown
    uint32_t m_bitsPerSample;  // +0x48
    uint32_t m_reservedAfterBitsPerSample;  // +0x4C  only set to 0, purpose unknown
    float    m_reservedAtEnd;               // +0x50  only set to 0, purpose unknown
};

/** Artist, album, genre and track of the file  [vtable @ 0x820091B8] */
struct CCalMetadata : CCalObject {
    ~CCalMetadata() override;  // [0] base part @ 0x8248D748
};

/** [vtable @ 0x82008A48]; the slots 9 to 32 are not listed. */
struct CCalWmaReader : CCalObject {
    ~CCalWmaReader() override;  // [0] @ 0x824864B8
    int32_t Shutdown();          // [15] @ 0x824858F0
    void Reset();                // [32] @ 0x824852E8

    static void operator delete(void* memory) { XMemFree(memory, 0x208C8017); }

    void*         m_pReadBuffer;      // +0x2C  data of the file, see m_bufferOffset
    void*         m_pOutput;          // +0x30  sample that is being filled
    void*         m_pSource;          // +0x34  the file
    CCalMediaInfo m_mediaInfo;        // +0x38
    uint8_t       m_initializeValues[0x0C];  // +0x70  three values that Initialize gets; slot 29 returns the last
    CCalAudioInfo m_audioInfo;        // +0x7C
    CCalMetadata  m_metadata;         // +0xD0
    uint8_t       m_skippedBeforeBufferOffset[0x198];  // +0xFC
    uint32_t      m_bufferOffset;     // +0x294  position in the file of what is in m_pReadBuffer
    uint32_t      m_bufferedSize;     // +0x298
    CCalDecoder*  m_pDecoder;         // +0x29C
    uint32_t      m_readySampleCount; // +0x2A0  decoded and not fetched
};

void CalWmaReader_ResetBase(CCalObject* object);  // @ 0x8248BA30

/** Base part of the destructor @ 0x824887F8 | size: 0x10 */
CCalMediaInfo::~CCalMediaInfo() {}

/** Base part of the destructor @ 0x82483430 | size: 0x10 */
CCalAudioInfo::~CCalAudioInfo() {}

/** Base part of the destructor @ 0x8248D748 | size: 0x10 */
CCalMetadata::~CCalMetadata() {}

/** CCalAudioInfo::SetReservedAfterBitsPerSample @ 0x824834C0 | size: 0x8 */
void CCalAudioInfo::SetReservedAfterBitsPerSample(uint32_t value) {
    m_reservedAfterBitsPerSample = value;
}

/** CCalAudioInfo::SetReservedAtEnd @ 0x824834C8 | size: 0x8 */
void CCalAudioInfo::SetReservedAtEnd(float value) {
    m_reservedAtEnd = value;
}

/** CCalWmaReader::~CCalWmaReader @ 0x824864B8 | size: 0x84 */
CCalWmaReader::~CCalWmaReader() {
    Shutdown();
}

/** CCalWmaReader::Reset @ 0x824852E8 | size: 0x40 */
void CCalWmaReader::Reset() {
    CalWmaReader_ResetBase(this);
    m_pDecoder = nullptr;
    m_readySampleCount = 0;
    m_bufferOffset = 0;
    m_bufferedSize = 0;
}

// ── Properties of a decoder ─────────────────────────────────────────────────

/** Reads the headers of a WMA file and decodes one of its audio streams. */
struct CCalDecoder {
    uint8_t  m_skippedBeforeContentInfo[0xCC];  // +0x00
    uint32_t m_pContentInfo;        // +0xCC  five sizes, then the texts, the first two of them title and artist
    uint32_t m_pExtendedInfo;       // +0xD0  a count and the named values, "WM/AlbumArtist" and so on
    uint8_t  m_skippedBeforeSelectedStream[0x18];  // +0xD4
    uint16_t m_selectedStream;      // +0xEC  1 is the first one
    uint16_t m_audioStreamCount;    // +0xEE  counted while the headers are read
    uint8_t  m_skippedBeforeHasDecryptor[0x138];  // +0xF0
    uint32_t m_hasDecryptor;        // +0x228
    uint8_t  m_skippedBeforeDecryptor[0x24];  // +0x22C
    void*    m_pDecryptor;          // +0x250  for files with a "DRM" header; without it they cannot be opened
};

static constexpr int32_t kResultOk = 0;
static constexpr int32_t kResultBadArgument = 2;

/** CalDecoder_GetAudioStreamCount @ 0x8248BF80 | size: 0x28 */
int32_t CalDecoder_GetAudioStreamCount(const CCalDecoder* decoder, uint16_t* out) {
    if (decoder == nullptr || out == nullptr) {
        return kResultBadArgument;
    }
    *out = decoder->m_audioStreamCount;
    return kResultOk;
}

/** CalDecoder_SelectAudioStream @ 0x8248BFA8 | size: 0x2C */
int32_t CalDecoder_SelectAudioStream(CCalDecoder* decoder, uint16_t number) {
    if (decoder == nullptr || number == 0) {
        return kResultBadArgument;
    }
    decoder->m_selectedStream = number;
    return kResultOk;
}

/** CalDecoder_SetDecryptor @ 0x8248C300 | size: 0x2C */
int32_t CalDecoder_SetDecryptor(CCalDecoder* decoder, void* decryptor) {
    if (decryptor != nullptr) {
        decoder->m_pDecryptor = decryptor;
        decoder->m_hasDecryptor = 1;
    } else {
        decoder->m_hasDecryptor = 0;
    }
    return kResultOk;
}

/** CalDecoder_GetContentInfo @ 0x8248CD70 | size: 0x28 */
int32_t CalDecoder_GetContentInfo(const CCalDecoder* decoder, uint32_t* out) {
    if (decoder == nullptr || out == nullptr) {
        return kResultBadArgument;
    }
    *out = decoder->m_pContentInfo;
    return kResultOk;
}

/** CalDecoder_GetExtendedInfo @ 0x8248CD98 | size: 0x28 */
int32_t CalDecoder_GetExtendedInfo(const CCalDecoder* decoder, uint32_t* out) {
    if (decoder == nullptr || out == nullptr) {
        return kResultBadArgument;
    }
    *out = decoder->m_pExtendedInfo;
    return kResultOk;
}

// ── Others ──────────────────────────────────────────────────────────────────

void rage_DebugLog(int32_t level, int32_t a, int32_t b) __asm__("_rage_DebugLog");  // @ 0x8240E6D0 (was rage_debugLog), empty in this build
void CalState_Shutdown(void* state);                     // @ 0x82498188
void CalState_Free(void* state);                         // @ 0x824ADC40

/** CalState_Destroy @ 0x82498380 | size: 0x50 */
void CalState_Destroy(void* state) {
    if (state == nullptr) {
        return;
    }
    rage_DebugLog(2, 0, 0);
    CalState_Shutdown(state);
    CalState_Free(state);
}

/** State of the WMA decoder, made by 0x8249F430. */
struct CCalWmaState {
    struct Stream {
        uint8_t m_skippedBeforeVersion[0x3C];  // +0x00
        int32_t m_version;      // +0x3C  of WMA: 1 for the format 0x160, 2 for 0x161, 3 for 0x162 and 0x163
    };

    Stream*  m_pStream;          // +0x000
    uint8_t  m_skippedBeforeSubframeState[0x34];  // +0x004
    uint32_t m_subframeState;    // +0x038  of the state machine 0x8249C338; it begins with 0 or 4
    uint8_t  m_skippedBeforeCallback[0x1C4];  // +0x03C
    void   (*m_pBeginSubframe)(CCalWmaState* state);  // +0x200  may be null
};

/** CalWmaState_BeginSubframe @ 0x8249B168 | size: 0x38 */
void CalWmaState_BeginSubframe(CCalWmaState* state) {
    if (state->m_pStream->m_version <= 2) {
        state->m_subframeState = 0;
        return;
    }
    state->m_subframeState = 4;
    if (state->m_pBeginSubframe != nullptr) {
        state->m_pBeginSubframe(state);
    }
}

// TODO 0x8249F3B0: calls 0x8249F070 with its ten arguments under a structured
// exception handler, which returns 0x80004005 (E_FAIL).

static_assert(sizeof(void*) != 4 || offsetof(CCalDecoder, m_pDecryptor) == 0x250, "CCalDecoder layout");
