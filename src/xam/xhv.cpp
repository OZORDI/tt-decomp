/**
 * xhv.cpp - the voice library of the console, without voices
 * Rockstar Presents Table Tennis
 *
 * The game creates the engine at the start and uses it without a test, so there
 * has to be one. Nothing is recorded and nothing is played.
 */

#include "xam/xhv.h"

#include <new>

#include "platform/host_log.h"

namespace {

constexpr int32_t kOk             = 0;
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);   // E_NOTIMPL
constexpr int32_t kOutOfMemory    = static_cast<int32_t>(0x8007000E);   // E_OUTOFMEMORY
constexpr int32_t kPending        = static_cast<int32_t>(0x8000000A);   // E_PENDING

/** Accepts talkers, but no user has a headset and no voice is heard. */
class SilentEngine final : public IXHVEngine {
public:
    int32_t AddRef() override { return ++m_references; }
    int32_t Release() override {
        const int32_t references = --m_references;
        if (references == 0) {
            delete this;
        }
        return references;
    }
    int32_t Lock(int32_t) override { return kOk; }

    int32_t StartLocalProcessingModes(uint32_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }
    int32_t StopLocalProcessingModes(uint32_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }
    int32_t StartRemoteProcessingModes(uint64_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }
    int32_t StopRemoteProcessingModes(uint64_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }

    int32_t RegisterLocalTalker(uint32_t) override { return kOk; }
    int32_t UnregisterLocalTalker(uint32_t) override { return kOk; }
    int32_t RegisterRemoteTalker(uint64_t, const void*, const void*, const void*) override { return kOk; }
    int32_t UnregisterRemoteTalker(uint64_t) override { return kOk; }

    int32_t IsLocalTalking(uint32_t) override { return 0; }
    int32_t IsRemoteTalking(uint64_t) override { return 0; }

    uint32_t GetDataReadyFlags() override { return 0; }
    int32_t GetLocalChatData(uint32_t, void*, uint32_t* size, uint32_t* packetCount) override {
        *size = 0;
        *packetCount = 0;
        return kPending;
    }
    int32_t SetPlaybackPriority(uint64_t, uint32_t, int32_t) override { return kOk; }
    int32_t SubmitIncomingChatData(uint64_t, const void*, uint32_t*) override {
        HOST_NOT_IMPLEMENTED("playing the voices of other gamers");
        return kNotImplemented;
    }

    // The game does not call these.
    int32_t SetMaxDecodePackets(uint32_t) override { return kNotImplemented; }
    int32_t GetRemoteTalkers(uint32_t*, uint64_t*) override { return kNotImplemented; }
    int32_t IsHeadsetPresent(uint32_t) override { return kNotImplemented; }
    int32_t SetRemoteTalkerOutputVoice(uint64_t, void*) override { return kNotImplemented; }
    int32_t SetRemoteTalkerEffectParam(uint64_t, int32_t, uint8_t, uint8_t, uint8_t, const void*) override {
        return kNotImplemented;
    }

private:
    ~SilentEngine() = default;

    int32_t m_references = 1;
};

}  // namespace

extern "C" {

const XHV_PROCESSING_MODE XHV_VOICECHAT_MODE = nullptr;

int32_t XHVCreateEngine(const XHV_INIT_PARAMS* params, void** workerThread, IXHVEngine** engine) {
    HOST_NOT_IMPLEMENTED("voice chat: no headset is found and no voice is played");

    (void)params;
    *workerThread = nullptr;
    *engine = new (std::nothrow) SilentEngine;
    return *engine != nullptr ? kOk : kOutOfMemory;
}

}  // extern "C"
