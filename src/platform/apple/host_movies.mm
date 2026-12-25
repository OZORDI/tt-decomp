/**
 * host_movies.mm - decodes the converted movies with AVFoundation, for macOS and iOS
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. AVAssetReader decodes with VideoToolbox and gives the frames in the order in which they are
 * shown. A queue of each movie reads a few frames ahead, also over the end of the movie, so that the game does not wait. The
 * game has a texture for each plane and copies nothing itself, so the planes are copied into its memory here.
 *
 * On iOS a reader fails when the program goes into the background. A new one goes on with the frame that comes next.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#import <AVFoundation/AVFoundation.h>
#import <CoreVideo/CoreVideo.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#include "platform/host_movies.hpp"

namespace {

constexpr size_t kFramesAhead = 4;
constexpr int kMaxFailures = 20;                                    // one after the other
constexpr std::chrono::milliseconds kPauseAfterFailure{250};
constexpr std::chrono::seconds kMaxWait{2};

void Report(const char* pPath, const char* pWhat, NSError* error) {
    std::fprintf(stderr, "[movie] %s: %s%s%s\n", pPath, pWhat, error != nil ? ": " : "",
                 error != nil ? error.localizedDescription.UTF8String : "");
}

/** Waits for the tracks, which the file gives at once. */
NSArray<AVAssetTrack*>* LoadTracks(AVAsset* asset, AVMediaType type, NSError** pError) {
    __block NSArray<AVAssetTrack*>* result = nil;
    __block NSError* problem = nil;
    const dispatch_semaphore_t isLoaded = dispatch_semaphore_create(0);
    [asset loadTracksWithMediaType:type completionHandler:^(NSArray<AVAssetTrack*>* tracks, NSError* error) {
        result = tracks;
        problem = error;
        dispatch_semaphore_signal(isLoaded);
    }];
    dispatch_semaphore_wait(isLoaded, DISPATCH_TIME_FOREVER);
    *pError = problem;
    return result;
}

void CopyPlane(const uint8_t* pFrom, size_t fromPitch, uint8_t* pTo, uint32_t toPitch, uint32_t width, uint32_t height) {
    for (uint32_t y = 0; y < height; ++y) {
        std::memcpy(pTo + size_t{y} * toPitch, pFrom + y * fromPitch, width);
    }
}

}  // namespace

struct hostMovie {
    std::string                 m_path;
    hostMovieInfo               m_info{};
    AVURLAsset*                 m_asset = nil;
    AVAssetTrack*               m_track = nil;
    dispatch_queue_t            m_queue = nil;

    std::mutex                  m_mutex;                // for the rest
    std::condition_variable     m_changed;
    std::deque<CVPixelBufferRef> m_frames;
    bool                        m_isClosing = false;
    bool                        m_hasFailed = false;    // for good

    ~hostMovie() {
        for (CVPixelBufferRef frame : m_frames) {
            CVPixelBufferRelease(frame);
        }
    }

    AVAssetReader* Start(uint32_t firstFrame, AVAssetReaderTrackOutput** pOutput, NSError** pError);
    bool Push(CVPixelBufferRef frame);
    void Run();
};

AVAssetReader* hostMovie::Start(uint32_t firstFrame, AVAssetReaderTrackOutput** pOutput, NSError** pError) {
    AVAssetReader* const reader = [AVAssetReader assetReaderWithAsset:m_asset error:pError];
    if (reader == nil) {
        return nil;
    }
    AVAssetReaderTrackOutput* const output = [AVAssetReaderTrackOutput
        assetReaderTrackOutputWithTrack:m_track
                         outputSettings:@{
                             (id)kCVPixelBufferPixelFormatTypeKey : @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange)
                         }];
    output.alwaysCopiesSampleData = NO;
    if (![reader canAddOutput:output]) {
        return nil;
    }
    [reader addOutput:output];
    if (firstFrame != 0) {
        // Half a frame earlier, so that rounding does not lose the frame.
        const CMTime start = CMTimeMake(int64_t{firstFrame} * 2 - 1, static_cast<int32_t>(m_info.m_frameRate * 2));
        reader.timeRange = CMTimeRangeMake(start, kCMTimePositiveInfinity);
    }
    if (![reader startReading]) {
        *pError = reader.error;
        return nil;
    }
    *pOutput = output;
    return reader;
}

/** Waits for a free place. False: the movie is being closed. Takes the reference. */
bool hostMovie::Push(CVPixelBufferRef frame) {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_changed.wait(lock, [this] { return m_isClosing || m_frames.size() < kFramesAhead; });
    if (m_isClosing) {
        CVPixelBufferRelease(frame);
        return false;
    }
    m_frames.push_back(frame);
    m_changed.notify_all();
    return true;
}

/** On m_queue, until the movie is closed. */
void hostMovie::Run() {
    uint32_t next = 0;
    int failures = 0;
    while (true) {
        @autoreleasepool {
            NSError* error = nil;
            AVAssetReaderTrackOutput* output = nil;
            AVAssetReader* const reader = Start(next, &output, &error);
            while (reader != nil) {
                @autoreleasepool {
                    const CMSampleBufferRef sample = [output copyNextSampleBuffer];
                    if (sample == nullptr) {
                        break;
                    }
                    const CVPixelBufferRef frame = CMSampleBufferGetImageBuffer(sample);
                    const bool isOpen = frame == nullptr || Push(CVPixelBufferRetain(frame));
                    CFRelease(sample);
                    if (!isOpen) {
                        [reader cancelReading];
                        return;
                    }
                    failures = 0;
                    next += frame != nullptr;
                }
            }
            if (reader != nil && reader.status == AVAssetReaderStatusCompleted && next != 0) {
                next = 0;
                continue;
            }
            std::unique_lock<std::mutex> lock(m_mutex);
            if (++failures == 1) {
                Report(m_path.c_str(), "reading stopped", reader != nil ? reader.error : error);
            }
            if (failures > kMaxFailures) {
                m_hasFailed = true;
                m_changed.notify_all();
                return;
            }
            if (m_changed.wait_for(lock, kPauseAfterFailure, [this] { return m_isClosing; })) {
                return;
            }
        }
    }
}

hostMovie* hostMovie_Open(const char* path, hostMovieInfo& info) {
    @autoreleasepool {
        NSError* error = nil;
        AVURLAsset* const asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@(path)]
                                                      options:@{AVURLAssetPreferPreciseDurationAndTimingKey : @YES}];
        AVAssetTrack* const track = LoadTracks(asset, AVMediaTypeVideo, &error).firstObject;
        if (track == nil) {
            Report(path, "there is no picture in it", error);
            return nullptr;
        }
        NSArray<AVAssetTrack*>* const sounds = LoadTracks(asset, AVMediaTypeAudio, &error);

        hostMovie* const movie = new hostMovie;
        movie->m_path = path;
        movie->m_asset = asset;
        movie->m_track = track;
        const CGSize size = track.naturalSize;
        movie->m_info.m_width = static_cast<uint32_t>(size.width);
        movie->m_info.m_height = static_cast<uint32_t>(size.height);
        movie->m_info.m_frameRate = std::max(1u, static_cast<uint32_t>(std::lround(track.nominalFrameRate)));
        movie->m_info.m_frameCount =
            static_cast<uint32_t>(std::lround(CMTimeGetSeconds(track.timeRange.duration) * movie->m_info.m_frameRate));
        movie->m_info.m_soundTrackCount = static_cast<uint32_t>(sounds.count);
        movie->m_queue = dispatch_queue_create("movie", dispatch_queue_attr_make_with_qos_class(
            DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INITIATED, 0));
        dispatch_async(movie->m_queue, ^{ movie->Run(); });
        info = movie->m_info;
        return movie;
    }
}

bool hostMovie_ReadFrame(hostMovie* movie, const hostMoviePlanes& planes) {
    CVPixelBufferRef frame;
    {
        std::unique_lock<std::mutex> lock(movie->m_mutex);
        movie->m_changed.wait_for(lock, kMaxWait, [movie] { return movie->m_hasFailed || !movie->m_frames.empty(); });
        if (movie->m_frames.empty()) {
            return false;
        }
        frame = movie->m_frames.front();
        movie->m_frames.pop_front();
        movie->m_changed.notify_all();
    }

    const bool isReadable = CVPixelBufferLockBaseAddress(frame, kCVPixelBufferLock_ReadOnly) == kCVReturnSuccess;
    if (isReadable) {
        const uint32_t width = movie->m_info.m_width, height = movie->m_info.m_height;
        CopyPlane(static_cast<const uint8_t*>(CVPixelBufferGetBaseAddressOfPlane(frame, 0)),
                  CVPixelBufferGetBytesPerRowOfPlane(frame, 0), planes.m_pLuminance, planes.m_luminancePitch, width, height);
        const uint8_t* const pColors = static_cast<const uint8_t*>(CVPixelBufferGetBaseAddressOfPlane(frame, 1));
        const size_t pitch = CVPixelBufferGetBytesPerRowOfPlane(frame, 1);
        for (uint32_t y = 0; y < height / 2; ++y) {
            const uint8_t* const pFrom = pColors + y * pitch;       // Cb and Cr side by side
            uint8_t* const pBlue = planes.m_pBlue + size_t{y} * planes.m_bluePitch;
            uint8_t* const pRed = planes.m_pRed + size_t{y} * planes.m_redPitch;
            for (uint32_t x = 0; x < width / 2; ++x) {
                pBlue[x] = pFrom[2 * x];
                pRed[x] = pFrom[2 * x + 1];
            }
        }
        CVPixelBufferUnlockBaseAddress(frame, kCVPixelBufferLock_ReadOnly);
    }
    CVPixelBufferRelease(frame);
    return isReadable;
}

void hostMovie_Close(hostMovie* movie) {
    {
        const std::lock_guard<std::mutex> lock(movie->m_mutex);
        movie->m_isClosing = true;
        movie->m_changed.notify_all();
    }
    dispatch_sync(movie->m_queue, ^{});     // Run has returned
    delete movie;
}

#endif  // TT_PLATFORM_APPLE
