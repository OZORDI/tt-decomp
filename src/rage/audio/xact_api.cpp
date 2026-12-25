/**
 * xact_api.cpp — the C functions of XACT, which call the one engine object
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library. The engine is xact::Engine of msg_xact.hpp; here only its virtual functions matter.
 */
#include "xact2_types.hpp"

#include "game/network/msg_xact.hpp"

namespace rage {

/** The engine. @ vtable of the object that 0x82449000 constructs */
struct xactEngine {
    virtual uint32_t AddRef() = 0;                                   // [0]
    virtual uint32_t Release() = 0;                                  // [1]
    virtual int32_t  Initialize(const xactInitParams* params) = 0;   // [2]
    virtual int32_t  ShutDown() = 0;                                 // [3]
    virtual int32_t  DoWork() = 0;                                   // [4]
    virtual int32_t  CreateSoundBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                                     xactSoundBank** soundBank) = 0;  // [5]
    virtual int32_t  CreateInMemoryWaveBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                                            xactWaveBank** waveBank) = 0;  // [6]
    virtual int32_t  CreateStreamingWaveBank(const xactStreamingWaveBankParams* params,
                                             xactWaveBank** waveBank) = 0;  // [7]
    virtual int32_t  RegisterNotification(const void* description) = 0;      // [8] @ 0x824494A0
    /** All of them if `description` is null. */
    virtual int32_t  UnRegisterNotification(const void* description) = 0;    // [9] @ 0x824495A8
    virtual uint16_t GetCategory(const char* name) = 0;              // [10]
    virtual int32_t  StopCategory(uint16_t category, uint32_t flags) = 0;    // [11] @ 0x8244A020
    virtual int32_t  SetCategoryVolume(uint16_t category, float volume) = 0;  // [12]
    virtual int32_t  PauseCategory(uint16_t category, bool pause) = 0;        // [13]
};

static xactEngine* s_pEngine = nullptr;  // @ 0x825E7864

static constexpr int32_t kOutOfMemory = static_cast<int32_t>(0x8007000E);
static constexpr uint32_t kEngineSize = 0xC0;

/** xactShutDown @ 0x82447A68 | size: 0x18 */
int32_t xactShutDown() {
    return s_pEngine->ShutDown();
}

/** xactCreateSoundBank @ 0x82447A80 | size: 0x30 */
int32_t xactCreateSoundBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                            xactSoundBank** soundBank) {
    return s_pEngine->CreateSoundBank(data, size, flags, allocAttributes, soundBank);
}

/** xactCreateInMemoryWaveBank @ 0x82447AB0 | size: 0x30 */
int32_t xactCreateInMemoryWaveBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                                   xactWaveBank** waveBank) {
    return s_pEngine->CreateInMemoryWaveBank(data, size, flags, allocAttributes, waveBank);
}

/** xactCreateStreamingWaveBank @ 0x82447AE0 | size: 0x24 */
int32_t xactCreateStreamingWaveBank(const xactStreamingWaveBankParams* params, xactWaveBank** waveBank) {
    return s_pEngine->CreateStreamingWaveBank(params, waveBank);
}

/** xactPauseCategory @ 0x82447B08 | size: 0x24 */
int32_t xactPauseCategory(uint16_t category, bool pause) {
    return s_pEngine->PauseCategory(category, pause);
}

/** xactGetCategory @ 0x82447B30 | size: 0x20 */
uint16_t xactGetCategory(const char* name) {
    return s_pEngine->GetCategory(name);
}

/** xactSetCategoryVolume @ 0x82447B50 | size: 0x20 */
int32_t xactSetCategoryVolume(uint16_t category, float volume) {
    return s_pEngine->SetCategoryVolume(category, volume);
}

/** xactDoWork @ 0x82447B70 | size: 0x18 */
int32_t xactDoWork() {
    return s_pEngine->DoWork();
}

/** xactCreateEngine @ 0x82447B88 | size: 0x84 — returns the engine, and creates it at the first call. */
int32_t xactCreateEngine(uint32_t /*flags*/, xactEngine** engine) {
    if (s_pEngine == nullptr) {
        void* pMemory = ::operator new(kEngineSize);
        s_pEngine = pMemory != nullptr
                        ? reinterpret_cast<xactEngine*>(static_cast<xact::Engine*>(pMemory)->Construct())
                        : nullptr;
        if (s_pEngine == nullptr) {
            return kOutOfMemory;
        }
    }
    *engine = s_pEngine;
    return 0;
}

/** xactInitialize @ 0x82447C10 | size: 0x68 */
int32_t xactInitialize(const xactInitParams* params) {
    if (s_pEngine == nullptr) {
        xactEngine* pEngine;
        const int32_t result = xactCreateEngine(0, &pEngine);
        if (result < 0) {
            return result;
        }
    }
    return s_pEngine->Initialize(params);
}

}  // namespace rage
