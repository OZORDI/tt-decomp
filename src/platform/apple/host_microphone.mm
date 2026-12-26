/**
 * host_microphone.mm — the microphone with an audio queue, which converts to the rate that is asked for
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_microphone.h"

#include "platform/apple/audio_session.hpp"

#include <atomic>
#include <cstdio>
#include <mutex>

#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>

namespace {

constexpr UInt32 kBufferCount = 4;
constexpr UInt32 kBufferSamples = kHostMicrophoneRate / 50;     // 20 ms

std::mutex s_mutex;                     // for the next two
AudioQueueRef s_queue = nullptr;
bool s_isWanted = false;
std::atomic<HostMicrophoneHandler> s_handler{nullptr};

void Receive(void*, AudioQueueRef queue, AudioQueueBufferRef buffer, const AudioTimeStamp*, UInt32,
             const AudioStreamPacketDescription*) {
    const HostMicrophoneHandler handler = s_handler;
    if (handler != nullptr && buffer->mAudioDataByteSize > 0) {
        handler(static_cast<const int16_t*>(buffer->mAudioData), buffer->mAudioDataByteSize / sizeof(int16_t));
    }
    AudioQueueEnqueueBuffer(queue, buffer, 0, nullptr);
}

bool StartLocked() {
    AudioStreamBasicDescription format = {};
    format.mSampleRate = kHostMicrophoneRate;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    format.mBitsPerChannel = 16;
    format.mChannelsPerFrame = 1;
    format.mFramesPerPacket = 1;
    format.mBytesPerFrame = sizeof(int16_t);
    format.mBytesPerPacket = sizeof(int16_t);
    audioSession_SetRecording(true);
    OSStatus status = AudioQueueNewInput(&format, Receive, nullptr, nullptr, nullptr, 0, &s_queue);
    for (UInt32 i = 0; i < kBufferCount && status == noErr; ++i) {
        AudioQueueBufferRef buffer;
        status = AudioQueueAllocateBuffer(s_queue, kBufferSamples * sizeof(int16_t), &buffer);
        if (status == noErr) {
            status = AudioQueueEnqueueBuffer(s_queue, buffer, 0, nullptr);
        }
    }
    if (status == noErr) {
        status = AudioQueueStart(s_queue, nullptr);
    }
    if (status != noErr) {
        std::fprintf(stderr, "[audio] the microphone cannot be used: %d\n", static_cast<int>(status));
        if (s_queue != nullptr) {
            AudioQueueDispose(s_queue, true);
            s_queue = nullptr;
        }
        audioSession_SetRecording(false);
    }
    return status == noErr;
}

}  // namespace

bool hostMicrophone_Open(HostMicrophoneHandler handler) {
    @autoreleasepool {
        const std::lock_guard lock(s_mutex);
        s_handler = handler;
        s_isWanted = true;
        switch ([AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]) {
        case AVAuthorizationStatusAuthorized:
            return s_queue != nullptr || StartLocked();
        case AVAuthorizationStatusNotDetermined:
            [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL isGranted) {
                const std::lock_guard answerLock(s_mutex);
                if (isGranted && s_isWanted && s_queue == nullptr) {
                    StartLocked();
                }
            }];
            return true;
        default:
            std::fprintf(stderr, "[audio] the system does not allow this program to use the microphone\n");
            return false;
        }
    }
}

void hostMicrophone_Close() {
    s_handler = nullptr;
    const std::lock_guard lock(s_mutex);
    s_isWanted = false;
    if (s_queue != nullptr) {
        AudioQueueDispose(s_queue, true);       // waits for the callback
        s_queue = nullptr;
        audioSession_SetRecording(false);
    }
}

#endif  // TT_PLATFORM_APPLE
