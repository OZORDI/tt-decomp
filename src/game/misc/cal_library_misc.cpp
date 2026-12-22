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

extern "C" void XMemFree(void* memory, uint32_t attributes);  // @ 0x820C02D0

// ── The object with the vtable 0x82008A48 and its parts ─────────────────────

/** [vtable @ 0x82008DF0] */
struct CCalPart38 : CCalObject {
    ~CCalPart38() override;  // [0] base part @ 0x824887F8

    uint32_t m_unk2C[6];     // +0x2C
};

/** [vtable @ 0x82008348] */
struct CCalPart7C : CCalPart38 {
    ~CCalPart7C() override;  // [0] base part @ 0x82483430
    void SetUnk4C(uint32_t value);
    void SetUnk50(float value);

    uint32_t m_unk44[2];     // +0x44
    uint32_t m_unk4C;        // +0x4C
    float    m_unk50;        // +0x50
};

/** [vtable @ 0x820091B8] */
struct CCalPartD0 : CCalObject {
    ~CCalPartD0() override;  // [0] base part @ 0x8248D748
};

/** [vtable @ 0x82008A48]; the slots 9 to 32 are not listed. */
struct CCalObject8A48 : CCalObject {
    ~CCalObject8A48() override;  // [0] @ 0x824864B8
    int32_t Shutdown();          // [15] @ 0x824858F0
    void Reset();                // [32] @ 0x824852E8

    static void operator delete(void* memory) { XMemFree(memory, 0x208C8017); }

    uint32_t   m_unk2C[3];     // +0x2C
    CCalPart38 m_part38;       // +0x38
    CCalPart7C m_part7C;       // +0x7C
    CCalPartD0 m_partD0;       // +0xD0
    uint8_t    m_unkFC[0x198];  // +0xFC
    uint32_t   m_unk294[4];    // +0x294
};

void CalObject8A48_ResetBase(CCalObject* object);  // @ 0x8248BA30

/** Base part of the destructor @ 0x824887F8 | size: 0x10 */
CCalPart38::~CCalPart38() {}

/** Base part of the destructor @ 0x82483430 | size: 0x10 */
CCalPart7C::~CCalPart7C() {}

/** Base part of the destructor @ 0x8248D748 | size: 0x10 */
CCalPartD0::~CCalPartD0() {}

/** CCalPart7C::SetUnk4C @ 0x824834C0 | size: 0x8 */
void CCalPart7C::SetUnk4C(uint32_t value) {
    m_unk4C = value;
}

/** CCalPart7C::SetUnk50 @ 0x824834C8 | size: 0x8 */
void CCalPart7C::SetUnk50(float value) {
    m_unk50 = value;
}

/** CCalObject8A48::~CCalObject8A48 @ 0x824864B8 | size: 0x84 */
CCalObject8A48::~CCalObject8A48() {
    Shutdown();
}

/** CCalObject8A48::Reset @ 0x824852E8 | size: 0x40 */
void CCalObject8A48::Reset() {
    CalObject8A48_ResetBase(this);
    m_unk294[2] = 0;
    m_unk294[3] = 0;
    m_unk294[0] = 0;
    m_unk294[1] = 0;
}

// ── Properties of a decoder ─────────────────────────────────────────────────

struct CCalDecoder {
    uint8_t  m_unk00[0xCC];    // +0x00
    uint32_t m_unkCC;          // +0xCC
    uint32_t m_unkD0;          // +0xD0
    uint8_t  m_unkD4[0x18];    // +0xD4
    uint16_t m_unkEC;          // +0xEC
    uint16_t m_unkEE;          // +0xEE
    uint8_t  m_unkF0[0x138];   // +0xF0
    uint32_t m_hasUnk250;      // +0x228
    uint8_t  m_unk22C[0x24];   // +0x22C
    void*    m_unk250;         // +0x250
};

static constexpr int32_t kResultOk = 0;
static constexpr int32_t kResultBadArgument = 2;

/** CalDecoder_GetUnkEE @ 0x8248BF80 | size: 0x28 */
int32_t CalDecoder_GetUnkEE(const CCalDecoder* decoder, uint16_t* out) {
    if (decoder == nullptr || out == nullptr) {
        return kResultBadArgument;
    }
    *out = decoder->m_unkEE;
    return kResultOk;
}

/** CalDecoder_SetUnkEC @ 0x8248BFA8 | size: 0x2C */
int32_t CalDecoder_SetUnkEC(CCalDecoder* decoder, uint16_t value) {
    if (decoder == nullptr || value == 0) {
        return kResultBadArgument;
    }
    decoder->m_unkEC = value;
    return kResultOk;
}

/** CalDecoder_SetUnk250 @ 0x8248C300 | size: 0x2C */
int32_t CalDecoder_SetUnk250(CCalDecoder* decoder, void* value) {
    if (value != nullptr) {
        decoder->m_unk250 = value;
        decoder->m_hasUnk250 = 1;
    } else {
        decoder->m_hasUnk250 = 0;
    }
    return kResultOk;
}

/** CalDecoder_GetUnkCC @ 0x8248CD70 | size: 0x28 */
int32_t CalDecoder_GetUnkCC(const CCalDecoder* decoder, uint32_t* out) {
    if (decoder == nullptr || out == nullptr) {
        return kResultBadArgument;
    }
    *out = decoder->m_unkCC;
    return kResultOk;
}

/** CalDecoder_GetUnkD0 @ 0x8248CD98 | size: 0x28 */
int32_t CalDecoder_GetUnkD0(const CCalDecoder* decoder, uint32_t* out) {
    if (decoder == nullptr || out == nullptr) {
        return kResultBadArgument;
    }
    *out = decoder->m_unkD0;
    return kResultOk;
}

// ── Others ──────────────────────────────────────────────────────────────────

void rage_debugLog(int32_t level, int32_t a, int32_t b) __asm__("_nop_8240E6D0");  // @ 0x8240E6D0, empty in this build
void CalState_Shutdown(void* state);                     // @ 0x82498188
void CalState_Free(void* state);                         // @ 0x824ADC40

/** CalState_Destroy @ 0x82498380 | size: 0x50 */
void CalState_Destroy(void* state) {
    if (state == nullptr) {
        return;
    }
    rage_debugLog(2, 0, 0);
    CalState_Shutdown(state);
    CalState_Free(state);
}

struct CCalContext9B168 {
    struct Header {
        uint8_t m_unk00[0x3C];  // +0x00
        int32_t m_unk3C;        // +0x3C
    };

    Header*  m_header;           // +0x000
    uint8_t  m_unk04[0x34];      // +0x004
    uint32_t m_mode;             // +0x038  0 or 4
    uint8_t  m_unk3C[0x1C4];     // +0x03C
    void   (*m_unk200)(CCalContext9B168* context);  // +0x200
};

/** CalContext_ChooseMode @ 0x8249B168 | size: 0x38 */
void CalContext_ChooseMode(CCalContext9B168* context) {
    if (context->m_header->m_unk3C <= 2) {
        context->m_mode = 0;
        return;
    }
    context->m_mode = 4;
    if (context->m_unk200 != nullptr) {
        context->m_unk200(context);
    }
}

// TODO 0x8249F3B0: calls 0x8249F070 with its ten arguments under a structured
// exception handler, which returns 0x80004005 (E_FAIL).

static_assert(sizeof(void*) != 4 || offsetof(CCalDecoder, m_unk250) == 0x250, "CCalDecoder layout");
