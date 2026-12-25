/**
 * xact_interface.cpp — connects the game's sound driver with XACT on a host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. In the original the driver in src/rage/audio calls the virtual functions of XACT's objects
 * directly, see rage/audio/xact_api.cpp. Here XACT's objects have the layout of the console, with addresses of 32 bits, and the
 * driver is a program of the host. Small objects between them pass the calls on, and copy the lists in the parameters.
 */
#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360

#include <algorithm>

#include "platform/host_log.h"
#include "platform/host_mixer.hpp"
#include "platform/xact_outputs.hpp"
#include "rage/audio/xact2_types.hpp"
#include "xdk/xact/xact_streaming_bank.hpp"

namespace rage {
namespace {

constexpr int32_t kInvalidArgument = static_cast<int32_t>(0x80070057);
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);
constexpr int32_t kOutOfMemory = static_cast<int32_t>(0x8007000E);

/** The outputs of a cue. XACT keeps only the address of the maps, for the voices that a cue creates later. */
class CueOutputs {
public:
    static constexpr uint32_t kMaxOutputs = kMixerMaxOutputs;
    static constexpr uint32_t kMaxEntries = MixerOutput::kMaxRoutes;

    /** Null: there are more outputs or channels than the mixer has. */
    xact::ChannelMatrix* Set(const xaudVoiceOutputs& outputs) {
        if (outputs.m_count > kMaxOutputs) {
            return nullptr;
        }
        for (uint32_t i = 0; i < outputs.m_count; ++i) {
            const xaudChannelMap* const map = outputs.m_pOutputs[i].m_pChannelMap;
            m_outputs[i].m_pVoice = outputs.m_pOutputs[i].m_pVoice;
            m_outputs[i].m_pMap = nullptr;
            if (map == nullptr) {
                continue;
            }
            // The driver gives all outputs of a cue the same map, and a change of a volume in it is seen by all.
            uint32_t same = 0;
            while (outputs.m_pOutputs[same].m_pChannelMap != map) {
                ++same;
            }
            m_outputs[i].m_pMap = &m_maps[same];
            if (same == i && !CopyMap(i, *map)) {
                return nullptr;
            }
        }
        m_list.m_count = outputs.m_count;
        m_list.m_pOutputs = m_outputs;
        return reinterpret_cast<xact::ChannelMatrix*>(&m_list);
    }

private:
    bool CopyMap(uint32_t index, const xaudChannelMap& map) {
        if (map.m_count > kMaxEntries) {
            return false;
        }
        m_maps[index].m_count = map.m_count;
        m_maps[index].m_pEntries = m_entries[index];
        for (uint32_t i = 0; i < map.m_count; ++i) {
            const xaudChannelMapEntry& entry = map.m_pEntries[i];
            m_entries[index][i] = {entry.m_source, entry.m_destination, entry.m_volume};
        }
        return true;
    }

    xact::VoiceOutputs    m_list = {};
    xact::VoiceOutput     m_outputs[kMaxOutputs] = {};
    xact::ChannelMap      m_maps[kMaxOutputs] = {};
    xact::ChannelMapEntry m_entries[kMaxOutputs][kMaxEntries] = {};
};

/** Volumes of the driver in the form that XACT reads. Only for the time of a call. */
struct VolumeList {
    xact::ChannelVolumes     m_list;
    xact::ChannelVolumeEntry m_entries[CueOutputs::kMaxEntries];

    bool Set(const xaudChannelVolumes& volumes) {
        if (volumes.m_count > CueOutputs::kMaxEntries) {
            return false;
        }
        m_list.m_count = volumes.m_count;
        m_list.m_pEntries = m_entries;
        for (uint32_t i = 0; i < volumes.m_count; ++i) {
            m_entries[i].m_channel = volumes.m_pEntries[i].m_channel;
            m_entries[i].m_volume = volumes.m_pEntries[i].m_volume;
        }
        return true;
    }
};

struct OutputVolumeList {
    xact::ChannelMatrix      m_list;
    xact::ChannelMatrixEntry m_entries[CueOutputs::kMaxOutputs];
    VolumeList               m_volumes[CueOutputs::kMaxOutputs];
};

class HostCue final : public xactCue {
public:
    explicit HostCue(xact::Cue* cue) : m_pCue(cue) {}

    int32_t Play() override { return Call(xact::kSlotPlay); }
    int32_t Stop(uint32_t flags) override { return Call(xact::kSlotStop, flags); }
    int32_t GetState(uint32_t* state) override { return Call(kSlotGetState, state); }

    int32_t Destroy() override {
        const int32_t result = Call(xact::kSlotDestroy);
        delete this;
        return result;
    }

    int32_t GetChannelMap(xaudChannelVolumes*, uint32_t, uint32_t*) override {
        HOST_NOT_IMPLEMENTED("reading the channel map of a cue");
        return kNotImplemented;
    }

    int32_t SetChannelMap(const xaudChannelVolumes* map) override {
        VolumeList list = {};
        return list.Set(*map) ? Call(kSlotSetChannelMap, &list.m_list) : kInvalidArgument;
    }

    int32_t GetChannelVolume(xaudChannelVolumes*) override {
        HOST_NOT_IMPLEMENTED("reading the channel volumes of a cue");
        return kNotImplemented;
    }

    int32_t SetChannelVolume(const xaudChannelVolumes* volumes) override {
        VolumeList list = {};
        return list.Set(*volumes) ? Call(kSlotSetChannelVolume, &list.m_list) : kInvalidArgument;
    }

    uint16_t GetVariableIndex(const char* name) override {
        return xact::CallSlot<uint16_t>(m_pCue, kSlotGetVariableIndex, name);
    }
    int32_t SetVariable(uint16_t index, float value) override { return Call(xact::kSlotSetVariable, index, value); }
    int32_t GetVariable(uint16_t index, float* value) override { return Call(xact::kSlotGetVariable, index, value); }
    int32_t Pause(bool pause) override { return Call(kSlotPause, pause); }

    int32_t SetOutputs(const xaudVoiceOutputs* outputs) override {
        xact::ChannelMatrix* const matrix = m_outputs.Set(*outputs);
        return matrix != nullptr ? Call(xact::kSlotSetChannelMatrix, matrix) : kInvalidArgument;
    }

    int32_t SetOutputVolumes(const xaudOutputVolumeList* volumes) override {
        OutputVolumeList list = {};
        if (volumes->m_count > CueOutputs::kMaxOutputs) {
            return kInvalidArgument;
        }
        for (uint32_t i = 0; i < volumes->m_count; ++i) {
            if (!list.m_volumes[i].Set(*volumes->m_pEntries[i].m_pVolumes)) {
                return kInvalidArgument;
            }
            list.m_entries[i].m_channel = volumes->m_pEntries[i].m_output;
            list.m_entries[i].m_pVolumes = &list.m_volumes[i].m_list;
        }
        list.m_list.m_count = volumes->m_count;
        list.m_list.m_pEntries = list.m_entries;
        return Call(kSlotUpdateChannelMatrix, &list.m_list);
    }

    int32_t GetProperties(xactCueProperties* properties) override {
        static_assert(sizeof(xactCueProperties) == sizeof(xact::CueProperties), "both describe the same structure");
        return Call(kSlotGetProperties, reinterpret_cast<xact::CueProperties*>(properties));
    }

private:
    // The places that msg_xact_cue.hpp has no names for.
    enum Slot : uint32_t {
        kSlotGetState            = 0x08,
        kSlotSetChannelMap       = 0x14,
        kSlotSetChannelVolume    = 0x1C,
        kSlotGetVariableIndex    = 0x20,
        kSlotPause               = 0x2C,
        kSlotUpdateChannelMatrix = 0x34,
        kSlotGetProperties       = 0x38,
    };

    template <typename... Args>
    int32_t Call(uint32_t slot, Args... args) {
        return xact::CallSlot<int32_t>(m_pCue, slot, args...);
    }

    xact::Cue* m_pCue;
    CueOutputs m_outputs;
};

class HostSoundBank final : public xactSoundBank {
public:
    explicit HostSoundBank(xact::SoundBank* bank) : m_pBank(bank) {}

    uint16_t GetCueIndex(const char* name) override { return m_pBank->GetCueIndex(name); }

    int32_t Prepare(uint16_t cueIndex, uint32_t flags, xactCue** cue) override {
        xact::GuestPtr<xact::Cue> created = {};
        return Wrap(m_pBank->PrepareCue(cueIndex, flags, &created), created, cue);
    }

    /** Without a place for the cue it deletes itself after it has stopped. */
    int32_t Play(uint16_t cueIndex, uint32_t flags, xactCue** cue) override {
        if (cue == nullptr) {
            return m_pBank->Play(cueIndex, flags, nullptr);
        }
        xact::GuestPtr<xact::Cue> created = {};
        return Wrap(m_pBank->Play(cueIndex, flags, &created), created, cue);
    }

    int32_t Stop(uint16_t cueIndex, uint32_t flags) override { return m_pBank->Stop(cueIndex, flags); }

    int32_t Destroy() override {
        const int32_t result = m_pBank->Destroy();
        delete this;
        return result;
    }

    int32_t GetState(uint32_t* state) override { return m_pBank->GetState(state); }

private:
    static int32_t Wrap(int32_t result, xact::Cue* created, xactCue** cue) {
        *cue = result >= 0 && created != nullptr ? new HostCue(created) : nullptr;
        return result;
    }

    xact::SoundBank* m_pBank;
};

class HostWaveBank final : public xactWaveBank {
public:
    explicit HostWaveBank(xact::WaveBank* bank) : m_pBank(bank) {}

    int32_t Destroy() override {
        const int32_t result = m_pBank->Destroy();
        delete this;
        return result;
    }

    int32_t GetState(uint32_t* state) override { return m_pBank->GetState(state); }

private:
    xact::WaveBank* m_pBank;
};

xact::Engine* s_pEngine = nullptr;

int32_t WrapWaveBank(int32_t result, xact::WaveBank* created, xactWaveBank** waveBank) {
    *waveBank = result >= 0 ? new HostWaveBank(created) : nullptr;
    return result;
}

}  // namespace

int32_t xactInitialize(const xactInitParams* params) {
    if (s_pEngine == nullptr) {
        auto* const memory = static_cast<xact::Engine*>(::operator new(sizeof(xact::Engine)));
        s_pEngine = memory->Construct();
        if (s_pEngine == nullptr) {
            return kOutOfMemory;
        }
    }
    xact::RuntimeParameters parameters = {};
    parameters.m_lookAheadTime = params->m_lookAheadTime;
    parameters.m_pSettings = HostAddress(params->m_pSettings);
    parameters.m_settingsSize = params->m_settingsSize;
    parameters.m_flags = params->m_settingsFlags;
    parameters.m_memoryAttributes = params->m_settingsAllocAttributes;
    parameters.m_pReadFile = HostAddress(reinterpret_cast<const void*>(params->m_fileCallbacks.m_readFile));
    parameters.m_pGetOverlappedResult =
        HostAddress(reinterpret_cast<const void*>(params->m_fileCallbacks.m_getOverlappedResult));
    parameters.m_pNotificationCallback = params->m_pNotificationCallback;
    const int32_t result = s_pEngine->Initialize(&parameters);
    if (result >= 0) {
        // In the original the renderer registers this with XAudio.
        mixer_SetUpdate([](void* engine) { static_cast<xact::Engine*>(engine)->UpdatePlayback(); }, s_pEngine);
    }
    return result;
}

int32_t xactShutDown() {
    mixer_ClearUpdate();    // first: ShutDown holds the lock that the update waits for
    return s_pEngine->ShutDown();
}

int32_t xactDoWork() { return s_pEngine->DoWork(); }

int32_t xactCreateSoundBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                            xactSoundBank** soundBank) {
    xact::GuestPtr<xact::SoundBank> bank = {};
    const int32_t result = s_pEngine->CreateSoundBank(const_cast<void*>(data), size, flags, allocAttributes, &bank);
    *soundBank = result >= 0 ? new HostSoundBank(bank) : nullptr;
    return result;
}

int32_t xactCreateInMemoryWaveBank(const void* data, uint32_t size, uint32_t flags, uint32_t allocAttributes,
                                   xactWaveBank** waveBank) {
    xact::GuestPtr<xact::WaveBank> bank = {};
    const int32_t result =
        s_pEngine->CreateInMemoryWaveBank(const_cast<void*>(data), size, flags, allocAttributes, &bank);
    return WrapWaveBank(result, bank, waveBank);
}

int32_t xactCreateStreamingWaveBank(const xactStreamingWaveBankParams* params, xactWaveBank** waveBank) {
    xact::StreamingParameters parameters = {};
    parameters.m_file = static_cast<uint32_t>(params->m_file);
    parameters.m_offset = params->m_offset;
    parameters.m_flags = params->m_flags;
    parameters.m_packetSectors = params->m_packetBlocks;
    xact::GuestPtr<xact::WaveBank> bank = {};
    const int32_t result = s_pEngine->CreateStreamingWaveBank(&parameters, &bank);
    return WrapWaveBank(result, bank, waveBank);
}

int32_t xactPauseCategory(uint16_t category, bool pause) { return s_pEngine->PauseCategory(category, pause); }

uint16_t xactGetCategory(const char* name) { return s_pEngine->GetCategory(name); }

int32_t xactSetCategoryVolume(uint16_t category, float volume) { return s_pEngine->SetCategoryVolume(category, volume); }

}  // namespace rage

#endif  // !TT_PLATFORM_XBOX360
