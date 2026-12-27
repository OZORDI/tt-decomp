/**
 * installer_sounds.mm — the sounds of the installer's screens
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/installer_sounds.hpp"

#include <cmath>
#include <cstdint>
#include <initializer_list>

#import <AVFAudio/AVFAudio.h>

namespace sounds {

namespace {

constexpr double kRate = 48000.0;

/** One hit: a short knock with a few tones that die away at once. */
struct Hit {
    double m_start;             // seconds
    double m_tone;              // of the lowest tone
    double m_length;            // until it is about gone
    double m_volume;
    double m_wood;              // how much of the deep body of the table is in it
};

struct Player {
    AVAudioEngine*     m_engine = nil;
    AVAudioPlayerNode* m_node = nil;
    AVAudioPCMBuffer*  m_buffers[5] = {};
} s_player;

AVAudioPCMBuffer* Make(AVAudioFormat* format, std::initializer_list<Hit> hits) {
    double end = 0.0;
    for (const Hit& hit : hits) {
        end = std::fmax(end, hit.m_start + 2.5 * hit.m_length);
    }
    const auto count = static_cast<AVAudioFrameCount>(end * kRate);
    AVAudioPCMBuffer* const buffer = [[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:count];
    buffer.frameLength = count;
    float* const pOut = buffer.floatChannelData[0];
    uint32_t noise = 1;
    for (AVAudioFrameCount i = 0; i < count; ++i) {
        double sum = 0.0;
        for (const Hit& hit : hits) {
            const double t = i / kRate - hit.m_start;
            if (t < 0.0) {
                continue;
            }
            noise = noise * 1664525u + 1013904223u;
            const double fade = std::exp(-6.0 * t / hit.m_length), turn = 2.0 * M_PI * hit.m_tone * t;
            const double knock = std::exp(-t * 2200.0) * (static_cast<int32_t>(noise) / 2147483648.0);
            const double ball = 0.6 * std::sin(turn) + 0.3 * std::sin(2.76 * turn) * std::exp(-t * 60.0) + 0.2 * std::sin(5.4 * turn) * std::exp(-t * 140.0);
            const double wood = hit.m_wood * std::sin(turn * 0.21) * std::exp(-t * 38.0);
            sum += hit.m_volume * std::fmin(t * 4000.0, 1.0) * (fade * ball + wood + 0.5 * knock);
        }
        pOut[i] = static_cast<float>(std::tanh(sum));
    }
    return buffer;
}

bool Start() {
    if (s_player.m_engine != nil) {
        return s_player.m_engine.isRunning || [s_player.m_engine startAndReturnError:nil];
    }
#if TT_PLATFORM_IOS
    [AVAudioSession.sharedInstance setCategory:AVAudioSessionCategoryAmbient error:nil];
#endif
    AVAudioFormat* const format = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:kRate channels:1];
    s_player.m_engine = [AVAudioEngine new];
    s_player.m_node = [AVAudioPlayerNode new];
    [s_player.m_engine attachNode:s_player.m_node];
    [s_player.m_engine connect:s_player.m_node to:s_player.m_engine.mainMixerNode format:format];
    s_player.m_buffers[static_cast<int>(Sound::kMove)] = Make(format, {{0.0, 1450.0, 0.035, 0.22, 0.3}});
    s_player.m_buffers[static_cast<int>(Sound::kAccept)] = Make(format, {{0.0, 980.0, 0.06, 0.4, 0.9}, {0.09, 1320.0, 0.06, 0.4, 0.4}});
    s_player.m_buffers[static_cast<int>(Sound::kBack)] = Make(format, {{0.0, 1200.0, 0.05, 0.3, 0.4}, {0.08, 820.0, 0.06, 0.3, 0.8}});
    s_player.m_buffers[static_cast<int>(Sound::kRefuse)] = Make(format, {{0.0, 420.0, 0.09, 0.45, 1.2}, {0.13, 380.0, 0.10, 0.4, 1.2}});
    s_player.m_buffers[static_cast<int>(Sound::kDone)] =
        Make(format, {{0.0, 980.0, 0.06, 0.4, 0.9}, {0.16, 1320.0, 0.06, 0.4, 0.4}, {0.32, 980.0, 0.06, 0.4, 0.9}, {0.46, 1650.0, 0.12, 0.45, 0.5}});
    return [s_player.m_engine startAndReturnError:nil];
}

}  // namespace

void Play(Sound sound) {
    if (!Start()) {
        return;
    }
    [s_player.m_node scheduleBuffer:s_player.m_buffers[static_cast<int>(sound)] atTime:nil options:AVAudioPlayerNodeBufferInterrupts completionHandler:nil];
    [s_player.m_node play];
}

void Stop() {
    [s_player.m_engine stop];
    s_player = {};
}

}  // namespace sounds

#endif  // TT_PLATFORM_APPLE
