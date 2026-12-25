/**
 * host_audio.mm — sound output with AVAudioEngine, for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. One source node asks the game's mixer for samples; the engine converts the rate. The
 * engine stops by itself when the output changes (headphones, another device) or, on iOS, when a call comes in. It is
 * started again on a queue of its own, because the notifications come on queues of the system.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#import <AVFAudio/AVFAudio.h>
#include <os/lock.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "platform/host_audio.h"

namespace {

constexpr uint32_t kSurroundChannels = 6;
constexpr uint32_t kChunk = 512;

struct Output {
    AVAudioEngine*    m_engine = nil;
    dispatch_queue_t  m_queue = nil;          // for everything but the filling
    NSMutableArray*   m_observers = nil;
    uint32_t          m_channelCount = 0;     // of the game
    os_unfair_lock    m_lock = OS_UNFAIR_LOCK_INIT;
    HostAudioFill     m_fill = nullptr;       // under m_lock; null when closed
    void*             m_context = nullptr;
    float             m_samples[kChunk * kSurroundChannels];    // only for the thread of the output
} s_output;

/** The channels of the center and the back go to both sides with half their power, as usual for this layout. */
void MixToStereo(const float* pSamples, uint32_t frameCount, float* pLeft, float* pRight) {
    constexpr float kHalfPower = 0.70710678f;
    for (uint32_t i = 0; i < frameCount; ++i) {
        const float* const pFrame = pSamples + i * kSurroundChannels;
        pLeft[i] = pFrame[0] + kHalfPower * (pFrame[2] + pFrame[4]);
        pRight[i] = pFrame[1] + kHalfPower * (pFrame[2] + pFrame[5]);
    }
}

/** In the thread of the output. */
void Fill(uint32_t frameCount, AudioBufferList* pOutput) {
    const uint32_t outputCount = pOutput->mNumberBuffers;    // one buffer for each channel
    const uint32_t channelCount = s_output.m_channelCount;
    os_unfair_lock_lock(&s_output.m_lock);
    for (uint32_t done = 0; done < frameCount;) {
        const uint32_t count = std::min(frameCount - done, kChunk);
        if (s_output.m_fill != nullptr) {
            s_output.m_fill(s_output.m_context, s_output.m_samples, count);
        } else {
            std::memset(s_output.m_samples, 0, sizeof(s_output.m_samples));
        }
        if (channelCount == kSurroundChannels && outputCount == 2) {
            MixToStereo(s_output.m_samples, count, static_cast<float*>(pOutput->mBuffers[0].mData) + done,
                        static_cast<float*>(pOutput->mBuffers[1].mData) + done);
        } else {
            for (uint32_t channel = 0; channel < outputCount; ++channel) {
                float* const pChannel = static_cast<float*>(pOutput->mBuffers[channel].mData) + done;
                for (uint32_t i = 0; i < count; ++i) {
                    pChannel[i] = channel < channelCount ? s_output.m_samples[i * channelCount + channel] : 0.0f;
                }
            }
        }
        done += count;
    }
    os_unfair_lock_unlock(&s_output.m_lock);
}

void Report(const char* pWhat, NSError* error) {
    std::fprintf(stderr, "[audio] %s: %s\n", pWhat, error != nil ? error.localizedDescription.UTF8String : "failed");
}

#if TT_PLATFORM_IOS
bool ActivateSession() {
    AVAudioSession* const session = AVAudioSession.sharedInstance;
    NSError* error = nil;
    // Follows the switch for silence and does not stop the music of other programs.
    if (![session setCategory:AVAudioSessionCategoryAmbient error:&error] || ![session setActive:YES error:&error]) {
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

/** On m_queue. A new engine with the source connected to the mixer. */
bool Build(uint32_t sampleRate) {
    AVAudioEngine* const engine = [AVAudioEngine new];
    const AVAudioChannelCount deviceChannels = [engine.outputNode outputFormatForBus:0].channelCount;
    if (deviceChannels == 0) {
        std::fprintf(stderr, "[audio] there is no output\n");
        return false;
    }
    AVAudioFormat* format = nil;
    if (s_output.m_channelCount == kSurroundChannels && deviceChannels >= kSurroundChannels) {
        format = [[AVAudioFormat alloc]
            initStandardFormatWithSampleRate:sampleRate
                               channelLayout:[AVAudioChannelLayout layoutWithLayoutTag:kAudioChannelLayoutTag_MPEG_5_1_A]];
    } else {
        format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:sampleRate
                                                                channels:std::min(s_output.m_channelCount, 2u)];
    }
    AVAudioSourceNode* const source = [[AVAudioSourceNode alloc]
        initWithFormat:format
           renderBlock:^OSStatus(BOOL*, const AudioTimeStamp*, AVAudioFrameCount frameCount, AudioBufferList* pOutput) {
               Fill(frameCount, pOutput);
               return noErr;
           }];
    [engine attachNode:source];
    [engine connect:source to:engine.mainMixerNode format:format];
    s_output.m_engine = engine;
    return true;
}

void RemoveObservers() {
    for (id observer in s_output.m_observers) {
        [NSNotificationCenter.defaultCenter removeObserver:observer];
    }
    s_output.m_observers = nil;
}

void AddObservers(uint32_t sampleRate) {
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
        if (Build(sampleRate)) {
            AddObservers(sampleRate);
            Start();
        }
    });
#else
    (void)sampleRate;
#endif
}

}  // namespace

bool hostAudio_Open(uint32_t sampleRate, uint32_t channelCount, HostAudioFill fill, void* context) {
    if (channelCount == 0 || channelCount > kSurroundChannels) {
        return false;
    }
    if (s_output.m_queue == nil) {
        s_output.m_queue = dispatch_queue_create("audio", DISPATCH_QUEUE_SERIAL);
    }
    __block bool isOpen = false;
    dispatch_sync(s_output.m_queue, ^{
        s_output.m_channelCount = channelCount;
        if (!ActivateSession() || !Build(sampleRate)) {
            return;
        }
        os_unfair_lock_lock(&s_output.m_lock);
        s_output.m_fill = fill;
        s_output.m_context = context;
        os_unfair_lock_unlock(&s_output.m_lock);
        AddObservers(sampleRate);
        Start();
        isOpen = s_output.m_engine.isRunning;
    });
    if (!isOpen) {
        hostAudio_Close();
    }
    return isOpen;
}

void hostAudio_Close(void) {
    if (s_output.m_queue == nil) {
        return;
    }
    os_unfair_lock_lock(&s_output.m_lock);    // from here on nobody calls the old function
    s_output.m_fill = nullptr;
    os_unfair_lock_unlock(&s_output.m_lock);
    dispatch_sync(s_output.m_queue, ^{
        RemoveObservers();
        [s_output.m_engine stop];
        s_output.m_engine = nil;
    });
}

#endif  // TT_PLATFORM_APPLE
