/**
 * host_audio.mm — sound output with AVAudioEngine, for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A source node asks the game's mixer for samples and another one the movie; the engine converts
 * the rate and adds them. The
 * engine stops by itself when the output changes (headphones, another device) or, on iOS, when a call comes in. It is
 * started again on a queue of its own, because the notifications come on queues of the system.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#import <AVFAudio/AVFAudio.h>
#include <mach/mach.h>
#include <mach/mach_error.h>
#include <mach/mach_time.h>
#include <os/lock.h>
#include <pthread.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "platform/apple/audio_session.hpp"
#include "platform/host_audio.h"

namespace {

constexpr uint32_t kSurroundChannels = 6;
constexpr uint32_t kChunk = 512;

struct Source {
    AVAudioSourceNode* m_node = nil;
    uint32_t          m_sampleRate = 0;
    uint32_t          m_channelCount = 0;     // of the game
    os_unfair_lock    m_lock = OS_UNFAIR_LOCK_INIT;
    HostAudioFill     m_fill = nullptr;       // under m_lock; null when closed
    void*             m_context = nullptr;
    float             m_samples[kChunk * kSurroundChannels];    // only for the thread of the output
};

struct Output {
    AVAudioEngine*    m_engine = nil;         // while a source is open
    dispatch_queue_t  m_queue = nil;          // for everything but the filling
    NSMutableArray*   m_observers = nil;
    Source            m_sources[HOST_AUDIO_SOURCE_COUNT];
} s_output;

/** Rounds off what is louder than the output can play: the hit of a ball reaches 1.2. Most samples stay as they are. */
float LimitPeak(float sample) {
    constexpr float kExact = 0.9f;
    constexpr float kRest = 1.0f - kExact;
    const float size = std::fabs(sample);
    return size <= kExact ? sample : std::copysign(kExact + kRest * std::tanh((size - kExact) / kRest), sample);
}

/** The channels of the center and the back go to both sides with half their power, as usual for this layout. */
void MixToStereo(const float* pSamples, uint32_t frameCount, float* pLeft, float* pRight) {
    constexpr float kHalfPower = 0.70710678f;
    for (uint32_t i = 0; i < frameCount; ++i) {
        const float* const pFrame = pSamples + i * kSurroundChannels;
        pLeft[i] = LimitPeak(pFrame[0] + kHalfPower * (pFrame[2] + pFrame[4]));
        pRight[i] = LimitPeak(pFrame[1] + kHalfPower * (pFrame[2] + pFrame[5]));
    }
}

/** In the thread of the output. */
void Fill(Source& source, uint32_t frameCount, AudioBufferList* pOutput) {
    const uint32_t outputCount = pOutput->mNumberBuffers;    // one buffer for each channel
    os_unfair_lock_lock(&source.m_lock);
    const uint32_t channelCount = source.m_channelCount;
    for (uint32_t done = 0; done < frameCount;) {
        const uint32_t count = std::min(frameCount - done, kChunk);
        if (source.m_fill != nullptr) {
            source.m_fill(source.m_context, source.m_samples, count);
        } else {
            std::memset(source.m_samples, 0, sizeof(source.m_samples));
        }
        if (channelCount == kSurroundChannels && outputCount == 2) {
            MixToStereo(source.m_samples, count, static_cast<float*>(pOutput->mBuffers[0].mData) + done,
                        static_cast<float*>(pOutput->mBuffers[1].mData) + done);
        } else {
            for (uint32_t channel = 0; channel < outputCount; ++channel) {
                float* const pChannel = static_cast<float*>(pOutput->mBuffers[channel].mData) + done;
                for (uint32_t i = 0; i < count; ++i) {
                    pChannel[i] = channel < channelCount ? source.m_samples[i * channelCount + channel] : 0.0f;
                }
            }
        }
        done += count;
    }
    os_unfair_lock_unlock(&source.m_lock);
}

void Report(const char* pWhat, NSError* error) {
    std::fprintf(stderr, "[audio] %s: %s\n", pWhat, error != nil ? error.localizedDescription.UTF8String : "failed");
}

#if TT_PLATFORM_IOS
std::atomic<bool> s_isRecording{false};

bool ActivateSession() {
    AVAudioSession* const session = AVAudioSession.sharedInstance;
    NSError* error = nil;
    // Without the microphone the sound follows the switch for silence. It never stops the music of other programs.
    const bool isRecording = s_isRecording;
    const AVAudioSessionCategoryOptions options =
        isRecording ? AVAudioSessionCategoryOptionMixWithOthers | AVAudioSessionCategoryOptionDefaultToSpeaker |
                          AVAudioSessionCategoryOptionAllowBluetoothA2DP
                    : 0;
    if (![session setCategory:isRecording ? AVAudioSessionCategoryPlayAndRecord : AVAudioSessionCategoryAmbient
                  withOptions:options
                        error:&error] ||
        ![session setActive:YES error:&error]) {
        Report("session", error);
        return false;
    }
    return true;
}
#else
bool ActivateSession() { return true; }
#endif

/** On m_queue. Does nothing if the engine runs or has been closed. */
void Start() {
    if (s_output.m_engine == nil || s_output.m_engine.isRunning) {
        return;
    }
    NSError* error = nil;
    if (ActivateSession() && ![s_output.m_engine startAndReturnError:&error]) {
        Report("start", error);
    }
}

void Observe(NSNotificationName name, id object, void (^handler)(NSNotification*)) {
    [s_output.m_observers addObject:[NSNotificationCenter.defaultCenter
        addObserverForName:name object:object queue:nil usingBlock:^(NSNotification* notification) {
            dispatch_async(s_output.m_queue, ^{ handler(notification); });
        }]];
}

/** On m_queue. Connects a source to the mixer, also while the engine runs. */
void Connect(Source& source) {
    AVAudioEngine* const engine = s_output.m_engine;
    const AVAudioChannelCount deviceChannels = [engine.outputNode outputFormatForBus:0].channelCount;
    AVAudioFormat* format = nil;
    if (source.m_channelCount == kSurroundChannels && deviceChannels >= kSurroundChannels) {
        format = [[AVAudioFormat alloc]
            initStandardFormatWithSampleRate:source.m_sampleRate
                               channelLayout:[AVAudioChannelLayout layoutWithLayoutTag:kAudioChannelLayoutTag_MPEG_5_1_A]];
    } else {
        format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:source.m_sampleRate
                                                                channels:std::min(source.m_channelCount, 2u)];
    }
    Source* const pSource = &source;
    source.m_node = [[AVAudioSourceNode alloc]
        initWithFormat:format
           renderBlock:^OSStatus(BOOL*, const AudioTimeStamp*, AVAudioFrameCount frameCount, AudioBufferList* pOutput) {
               Fill(*pSource, frameCount, pOutput);
               return noErr;
           }];
    [engine attachNode:source.m_node];
    [engine connect:source.m_node to:engine.mainMixerNode format:format];
}

/** On m_queue. A new engine with all open sources. */
bool Build() {
    AVAudioEngine* const engine = [AVAudioEngine new];
    if ([engine.outputNode outputFormatForBus:0].channelCount == 0) {
        std::fprintf(stderr, "[audio] there is no output\n");
        return false;
    }
    if (std::getenv("TT_SOUND_FILE") != nullptr) {    // a check: the sound goes to a file, see host_mixer.cpp
        engine.mainMixerNode.outputVolume = 0.0f;
    }
    s_output.m_engine = engine;
    for (Source& source : s_output.m_sources) {
        if (source.m_sampleRate != 0) {
            Connect(source);
        }
    }
    return true;
}

void RemoveObservers() {
    for (id observer in s_output.m_observers) {
        [NSNotificationCenter.defaultCenter removeObserver:observer];
    }
    s_output.m_observers = nil;
}

void AddObservers() {
    s_output.m_observers = [NSMutableArray new];
    Observe(AVAudioEngineConfigurationChangeNotification, s_output.m_engine, ^(NSNotification*) { Start(); });
#if TT_PLATFORM_IOS
    AVAudioSession* const session = AVAudioSession.sharedInstance;
    Observe(AVAudioSessionInterruptionNotification, session, ^(NSNotification* notification) {
        NSNumber* const type = notification.userInfo[AVAudioSessionInterruptionTypeKey];
        if (type.unsignedIntegerValue == AVAudioSessionInterruptionTypeEnded) {
            Start();
        }
    });
    Observe(AVAudioSessionMediaServicesWereResetNotification, session, ^(NSNotification*) {
        RemoveObservers();    // the old engine is dead
        if (Build()) {
            AddObservers();
            Start();
        }
    });
#endif
}

}  // namespace

void audioSession_SetRecording(bool isRecording) {
#if TT_PLATFORM_IOS
    s_isRecording = isRecording;
    ActivateSession();      // the engine starts itself again if that changes the output
#else
    (void)isRecording;
#endif
}

bool hostAudio_Open(HostAudioSource which, uint32_t sampleRate, uint32_t channelCount, HostAudioFill fill, void* context) {
    if (channelCount == 0 || channelCount > kSurroundChannels) {
        return false;
    }
    static dispatch_once_t once;
    dispatch_once(&once, ^{ s_output.m_queue = dispatch_queue_create("audio", DISPATCH_QUEUE_SERIAL); });
    Source& source = s_output.m_sources[which];
    __block bool isOpen = false;
    dispatch_sync(s_output.m_queue, ^{
        source.m_sampleRate = sampleRate;
        os_unfair_lock_lock(&source.m_lock);
        source.m_channelCount = channelCount;
        source.m_fill = fill;
        source.m_context = context;
        os_unfair_lock_unlock(&source.m_lock);
        if (s_output.m_engine != nil) {
            Connect(source);
        } else if (ActivateSession() && Build()) {
            AddObservers();
        } else {
            return;
        }
        Start();
        isOpen = s_output.m_engine.isRunning;
    });
    if (!isOpen) {
        hostAudio_Close(which);
    }
    return isOpen;
}

void hostAudio_Close(HostAudioSource which) {
    if (s_output.m_queue == nil) {
        return;
    }
    Source& source = s_output.m_sources[which];
    os_unfair_lock_lock(&source.m_lock);    // from here on nobody calls the old function
    source.m_fill = nullptr;
    os_unfair_lock_unlock(&source.m_lock);
    dispatch_sync(s_output.m_queue, ^{
        source.m_sampleRate = 0;
        bool isUsed = false;
        for (const Source& other : s_output.m_sources) {
            isUsed |= other.m_sampleRate != 0;
        }
        if (isUsed) {
            if (source.m_node != nil) {
                [s_output.m_engine detachNode:source.m_node];
            }
        } else {
            RemoveObservers();
            [s_output.m_engine stop];
            s_output.m_engine = nil;
        }
        source.m_node = nil;
    });
}

/** Real-time priority: with an ordinary one the thread was woken up to 44 ms late on a busy Mac. */
void hostAudio_SetThreadPriority(uint32_t periodMicroseconds) {
    mach_timebase_info_data_t base;
    mach_timebase_info(&base);
    const auto period = static_cast<uint32_t>(uint64_t(periodMicroseconds) * 1000 * base.denom / base.numer);
    thread_time_constraint_policy_data_t policy = {period, period / 4, period, TRUE};
    const kern_return_t result =
        thread_policy_set(pthread_mach_thread_np(pthread_self()), THREAD_TIME_CONSTRAINT_POLICY,
                          reinterpret_cast<thread_policy_t>(&policy), THREAD_TIME_CONSTRAINT_POLICY_COUNT);
    if (result != KERN_SUCCESS) {
        std::fprintf(stderr, "[audio] priority of a thread: %s\n", mach_error_string(result));
    }
}

#endif  // TT_PLATFORM_APPLE
