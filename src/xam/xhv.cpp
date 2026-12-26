/**
 * xhv.cpp - the voice library of the console, with the microphone and the sound output of the host
 * Rockstar Presents Table Tennis
 *
 * The microphone is open only while a gamer of this console and one of another console are registered. The game fetches the
 * packets ten times per second and sends them itself, see rage::rlVoice.
 */

#include "xam/xhv.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <thread>

#include "platform/host_audio.h"
#include "platform/host_microphone.h"
#include "xam/live/voice_codec.hpp"

namespace {

using namespace xlive::voice;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr int32_t kOk             = 0;
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);   // E_NOTIMPL
constexpr int32_t kOutOfMemory    = static_cast<int32_t>(0x8007000E);   // E_OUTOFMEMORY
constexpr int32_t kInvalid        = static_cast<int32_t>(0x80070057);   // E_INVALIDARG
constexpr int32_t kPending        = static_cast<int32_t>(0x8000000A);   // E_PENDING

constexpr uint32_t kUserCount = 4;
constexpr auto kTalkingTime = 300ms;        // somebody still counts as talking after his last packet

constexpr size_t GetSampleCount(std::chrono::milliseconds time) {
    return static_cast<size_t>(time.count()) * kHostMicrophoneRate / 1000;
}

/** Lets only sound through that is louder than the room, and a little of what follows it. */
class Gate {
public:
    bool IsOpen(const Samples& samples, bool isVoicePlaying) {
        constexpr float kLeastLevel = 250.0f, kRatio = 3.0f;
        constexpr float kPlayingRatio = 4.0f;       // the microphone hears the loudspeakers
        constexpr int kHoldPackets = 30;            // 360 ms

        float sum = 0.0f;
        for (const int16_t sample : samples) {
            sum += static_cast<float>(sample) * static_cast<float>(sample);
        }
        const float level = std::sqrt(sum / static_cast<float>(samples.size()));
        // While somebody talks the room hardly gets louder, or a long sentence would close the gate. A new noise that
        // stays, like a fan, does so after about 25 seconds.
        const float rise = m_hold > 0 ? 0.0002f : 0.001f;
        m_room += (level - m_room) * (level < m_room ? 0.1f : rise);
        const float limit = std::max(kLeastLevel, m_room * kRatio) * (isVoicePlaying ? kPlayingRatio : 1.0f);
        m_hold = level > limit ? kHoldPackets : std::max(m_hold - 1, 0);
        return m_hold > 0;
    }

private:
    float m_room = 100.0f;
    int m_hold = 0;
};

/** The voice of a gamer on another console. */
struct RemoteTalker {
    std::deque<int16_t> m_samples;
    bool m_isPlaying = false;               // false: waits until there is enough
    bool m_isMuted = false;
    Clock::time_point m_firstWaiting{};
    Clock::time_point m_lastHeard{};
};

class VoiceEngine;
std::mutex s_engineMutex;                   // for the next one; the microphone has no context
VoiceEngine* s_pEngine = nullptr;

class VoiceEngine final : public IXHVEngine {
public:
    VoiceEngine() {
        const std::lock_guard lock(s_engineMutex);
        s_pEngine = this;
    }

    int32_t AddRef() override { return ++m_references; }
    int32_t Release() override {
        const int32_t references = --m_references;
        if (references == 0) {
            delete this;
        }
        return references;
    }
    int32_t Lock(int32_t) override { return kOk; }

    // There is only one mode, voice chat, and it is on for everybody who is registered.
    int32_t StartLocalProcessingModes(uint32_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }
    int32_t StopLocalProcessingModes(uint32_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }
    int32_t StartRemoteProcessingModes(uint64_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }
    int32_t StopRemoteProcessingModes(uint64_t, const XHV_PROCESSING_MODE*, uint32_t) override { return kOk; }

    int32_t RegisterLocalTalker(uint32_t user) override {
        if (user >= kUserCount) {
            return kInvalid;
        }
        m_localTalkers |= 1u << user;
        UpdateDevices();
        return kOk;
    }

    int32_t UnregisterLocalTalker(uint32_t user) override {
        if (user >= kUserCount) {
            return kInvalid;
        }
        m_localTalkers &= ~(1u << user);
        UpdateDevices();
        return kOk;
    }

    int32_t RegisterRemoteTalker(uint64_t xuid, const void*, const void*, const void*) override {
        {
            const std::lock_guard lock(m_mutex);
            m_remoteTalkers[xuid];
        }
        UpdateDevices();
        return kOk;
    }

    int32_t UnregisterRemoteTalker(uint64_t xuid) override {
        {
            const std::lock_guard lock(m_mutex);
            m_remoteTalkers.erase(xuid);
        }
        UpdateDevices();
        return kOk;
    }

    int32_t IsLocalTalking(uint32_t user) override {
        const std::lock_guard lock(m_mutex);
        return (m_localTalkers >> user & 1) != 0 && IsRecent(m_lastSpoken);
    }

    int32_t IsRemoteTalking(uint64_t xuid) override {
        const std::lock_guard lock(m_mutex);
        const auto talker = m_remoteTalkers.find(xuid);
        return talker != m_remoteTalkers.end() && IsRecent(talker->second.m_lastHeard);
    }

    /** The host has one microphone, and it belongs to the first user. */
    uint32_t GetDataReadyFlags() override {
        const std::lock_guard lock(m_mutex);
        const uint32_t users = m_localTalkers;
        return m_spoken.empty() ? 0 : users & ~(users - 1);
    }

    int32_t GetLocalChatData(uint32_t, void* data, uint32_t* size, uint32_t* packetCount) override {
        const std::lock_guard lock(m_mutex);
        auto* const bytes = static_cast<uint8_t*>(data);
        uint32_t count = 0;
        for (; !m_spoken.empty() && (count + 1) * kPacketSize <= *size; ++count) {
            std::memcpy(bytes + count * kPacketSize, m_spoken.front().data(), kPacketSize);
            m_spoken.pop_front();
        }
        *size = count * static_cast<uint32_t>(kPacketSize);
        *packetCount = count;
        return count > 0 ? kOk : kPending;
    }

    int32_t SetPlaybackPriority(uint64_t xuid, uint32_t, int32_t priority) override {
        const std::lock_guard lock(m_mutex);
        const auto talker = m_remoteTalkers.find(xuid);
        if (talker == m_remoteTalkers.end()) {
            return kInvalid;
        }
        talker->second.m_isMuted = priority < 0;
        return kOk;
    }

    int32_t SubmitIncomingChatData(uint64_t xuid, const void* data, uint32_t* size) override {
        constexpr size_t kMostSamples = GetSampleCount(600ms), kKeptSamples = GetSampleCount(250ms);

        const std::lock_guard lock(m_mutex);
        const auto found = m_remoteTalkers.find(xuid);
        if (found == m_remoteTalkers.end()) {
            return kInvalid;
        }
        RemoteTalker& talker = found->second;
        const auto now = Clock::now();
        talker.m_lastHeard = now;
        if (talker.m_samples.empty()) {
            talker.m_firstWaiting = now;
        }
        const auto* const bytes = static_cast<const uint8_t*>(data);
        for (uint32_t i = 0; i + kPacketSize <= *size && !talker.m_isMuted; i += kPacketSize) {
            Samples samples;
            if (!Decode(bytes + i, &samples)) {
                return kInvalid;
            }
            talker.m_samples.insert(talker.m_samples.end(), samples.begin(), samples.end());
        }
        if (talker.m_samples.size() > kMostSamples) {       // the clocks of two consoles differ
            talker.m_samples.erase(talker.m_samples.begin(),
                                   talker.m_samples.end() - static_cast<std::ptrdiff_t>(kKeptSamples));
        }
        return kOk;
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
    /** What of the host is in use. It outlives the engine, because opening a device takes longer than the game can wait. */
    struct Devices {
        std::atomic<bool> m_wantsMicrophone{false}, m_wantsOutput{false};
        std::mutex m_mutex;                 // for the next two, and while a device is opened or closed
        bool m_isMicrophoneOpen = false, m_isOutputOpen = false;
    };

    ~VoiceEngine() {
        {
            const std::lock_guard lock(s_engineMutex);
            s_pEngine = s_pEngine == this ? nullptr : s_pEngine;
        }
        m_localTalkers = 0;
        {
            const std::lock_guard lock(m_mutex);
            m_remoteTalkers.clear();
        }
        UpdateDevices();
    }

    static bool IsRecent(Clock::time_point time) { return time != Clock::time_point{} && Clock::now() - time < kTalkingTime; }

    void UpdateDevices() {
        static const std::shared_ptr<Devices> s_devices = std::make_shared<Devices>();
        bool hasRemote;
        {
            const std::lock_guard lock(m_mutex);
            hasRemote = !m_remoteTalkers.empty();
            if (!hasRemote || m_localTalkers == 0) {
                m_spoken.clear();
                m_lead.clear();
            }
        }
        s_devices->m_wantsOutput = hasRemote;
        s_devices->m_wantsMicrophone = hasRemote && m_localTalkers != 0;
        std::thread([devices = s_devices] {
            const std::lock_guard lock(devices->m_mutex);
            // The threads can come here in another order than they were started, so each does what is wanted by now.
            const bool wantsOutput = devices->m_wantsOutput, wantsMicrophone = devices->m_wantsMicrophone;
            if (wantsOutput != devices->m_isOutputOpen) {
                devices->m_isOutputOpen =
                    wantsOutput && hostAudio_Open(HOST_AUDIO_VOICE, kHostMicrophoneRate, 1, Play, nullptr);
                if (!wantsOutput) {
                    hostAudio_Close(HOST_AUDIO_VOICE);
                }
            }
            if (wantsMicrophone != devices->m_isMicrophoneOpen) {
                devices->m_isMicrophoneOpen = wantsMicrophone && hostMicrophone_Open(Record);
                if (!wantsMicrophone) {
                    hostMicrophone_Close();
                }
            }
        }).detach();
    }

    static void Record(const int16_t* samples, uint32_t count) {
        const std::lock_guard lock(s_engineMutex);
        if (s_pEngine != nullptr) {
            s_pEngine->AddRecorded(samples, count);
        }
    }

    void AddRecorded(const int16_t* samples, uint32_t count) {
        constexpr size_t kMostPackets = 40;     // half a second, if the game does not fetch them
        constexpr size_t kLeadPackets = 5;      // 60 ms before the gate opens, or words lose their first sound

        const std::lock_guard lock(m_mutex);
        for (uint32_t i = 0; i < count; ++i) {
            m_recorded[m_recordedCount++] = samples[i];
            if (m_recordedCount < m_recorded.size()) {
                continue;
            }
            m_recordedCount = 0;
            const Packet packet = m_encoder.Encode(m_recorded);
            m_lead.push_back(packet);
            if (m_localTalkers != 0 && m_gate.IsOpen(m_recorded, m_isVoicePlaying)) {
                m_lastSpoken = Clock::now();
                m_spoken.insert(m_spoken.end(), m_lead.begin(), m_lead.end());
                m_lead.clear();
                while (m_spoken.size() > kMostPackets) {
                    m_spoken.pop_front();
                }
            } else if (m_lead.size() > kLeadPackets) {
                m_lead.pop_front();
            }
        }
    }

    /** In the thread of the output. */
    static void Play(void*, float* samples, uint32_t count) {
        std::fill_n(samples, count, 0.0f);
        const std::lock_guard lock(s_engineMutex);
        if (s_pEngine != nullptr) {
            s_pEngine->Mix(samples, count);
        }
    }

    void Mix(float* samples, uint32_t count) {
        constexpr size_t kStartSamples = GetSampleCount(150ms);     // the packets come ten times per second
        constexpr auto kLongestWait = 200ms;                        // for a short word

        const std::lock_guard lock(m_mutex);
        const auto now = Clock::now();
        m_isVoicePlaying = false;
        for (auto& [xuid, talker] : m_remoteTalkers) {
            (void)xuid;
            if (!talker.m_isPlaying) {
                talker.m_isPlaying = talker.m_samples.size() >= kStartSamples ||
                                     (!talker.m_samples.empty() && now - talker.m_firstWaiting > kLongestWait);
            }
            if (!talker.m_isPlaying) {
                continue;
            }
            const size_t available = std::min<size_t>(count, talker.m_samples.size());
            for (size_t i = 0; i < available; ++i) {
                samples[i] += static_cast<float>(talker.m_samples[i]) / 32768.0f;
            }
            talker.m_samples.erase(talker.m_samples.begin(), talker.m_samples.begin() + static_cast<std::ptrdiff_t>(available));
            talker.m_isPlaying = !talker.m_samples.empty();
            m_isVoicePlaying = true;
        }
        for (uint32_t i = 0; i < count; ++i) {
            samples[i] = std::clamp(samples[i], -1.0f, 1.0f);
        }
    }

    std::atomic<int32_t> m_references{1};
    std::atomic<uint32_t> m_localTalkers{0};    // a bit for each user
    std::mutex m_mutex;                         // for the rest
    std::map<uint64_t, RemoteTalker> m_remoteTalkers;
    std::deque<Packet> m_spoken;                // that the game has not fetched yet
    std::deque<Packet> m_lead;                  // the last ones that were too quiet
    Clock::time_point m_lastSpoken{};
    Samples m_recorded{};
    size_t m_recordedCount = 0;
    Encoder m_encoder;
    Gate m_gate;
    bool m_isVoicePlaying = false;
};

}  // namespace

extern "C" {

const XHV_PROCESSING_MODE XHV_VOICECHAT_MODE = nullptr;

int32_t XHVCreateEngine(const XHV_INIT_PARAMS*, void** workerThread, IXHVEngine** engine) {
    *workerThread = nullptr;
    *engine = new (std::nothrow) VoiceEngine;
    return *engine != nullptr ? kOk : kOutOfMemory;
}

}  // extern "C"
