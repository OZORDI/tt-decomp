/**
 * movie_converter.mm — turns a Bink movie into one that Apple's systems play
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. libavcodec decodes the Bink movie, the system makes HEVC of the picture, with the size, the
 * rate and the number of frames of the original. The sound stays exact: Apple Lossless, every track by itself, because the
 * game sends the tracks to the speakers. The planes stay as they are, 16 to 235: the game's own shader makes colors of them.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/movie_converter.hpp"

#include "installer/asset_converter.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <memory>
#include <vector>

#include <unistd.h>

#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <VideoToolbox/VideoToolbox.h>

#if TT_HAS_LIBAVFORMAT
#define AVMediaType FfmpegMediaType     // AVFoundation has another type of this name
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
}
#undef AVMediaType

namespace {

using installer::Error;

constexpr double kQuality = 0.85;
constexpr int kTicksPerFrame = 100;

struct ContextCloser {
    void operator()(AVCodecContext* p) const { avcodec_free_context(&p); }
};
struct PacketCloser {
    void operator()(AVPacket* p) const { av_packet_free(&p); }
};
struct FrameCloser {
    void operator()(AVFrame* p) const { av_frame_free(&p); }
};

/** An owned object of Core Foundation. */
template <typename T>
class Owned {
public:
    explicit Owned(T value = nullptr) : m_value(value) {}
    Owned(Owned&& other) noexcept : m_value(other.m_value) { other.m_value = nullptr; }
    Owned& operator=(Owned&& other) noexcept {
        std::swap(m_value, other.m_value);
        return *this;
    }
    ~Owned() {
        if (m_value != nullptr) {
            CFRelease(m_value);
        }
    }
    T Get() const { return m_value; }
    T* Place() { return &m_value; }

private:
    T m_value;
};

/** Reads a Bink movie from anywhere, also from the middle of a disc image. */
class BinkReader {
public:
    explicit BinkReader(const installer::SourcePtr& source) : m_source(source) {
        constexpr int kBufferSize = 1 << 16;
        auto* const pBuffer = static_cast<unsigned char*>(av_malloc(kBufferSize));
        m_pIo = pBuffer != nullptr ? avio_alloc_context(pBuffer, kBufferSize, 0, this, Read, nullptr, Seek) : nullptr;
        m_pFormat = avformat_alloc_context();
        if (m_pIo == nullptr || m_pFormat == nullptr) {
            Close();
            throw Error("there is not enough memory");
        }
        m_pFormat->pb = m_pIo;
        if (avformat_open_input(&m_pFormat, "", av_find_input_format("bink"), nullptr) < 0) {
            Close();        // it has freed m_pFormat
            throw Error("it is not a Bink movie");
        }
    }
    ~BinkReader() { Close(); }
    BinkReader(const BinkReader&) = delete;
    BinkReader& operator=(const BinkReader&) = delete;

    AVFormatContext* Format() const { return m_pFormat; }

private:
    static int Read(void* pThis, uint8_t* pOut, int size) {
        auto& self = *static_cast<BinkReader*>(pThis);
        const uint64_t rest = self.m_source->Size() - self.m_at;
        const auto count = static_cast<size_t>(std::min<uint64_t>(rest, static_cast<uint64_t>(size)));
        if (count == 0) {
            return AVERROR_EOF;
        }
        try {
            self.m_source->Read(self.m_at, pOut, count);
        } catch (const Error&) {
            return AVERROR(EIO);
        }
        self.m_at += count;
        return static_cast<int>(count);
    }
    static int64_t Seek(void* pThis, int64_t offset, int whence) {
        auto& self = *static_cast<BinkReader*>(pThis);
        const auto size = static_cast<int64_t>(self.m_source->Size());
        if ((whence & AVSEEK_SIZE) != 0) {
            return size;
        }
        const int64_t place = (whence & 3) == SEEK_CUR ? static_cast<int64_t>(self.m_at) + offset
                              : (whence & 3) == SEEK_END ? size + offset : offset;
        if (place < 0 || place > size) {
            return AVERROR(EINVAL);
        }
        self.m_at = static_cast<uint64_t>(place);
        return place;
    }
    void Close() {
        avformat_close_input(&m_pFormat);
        if (m_pIo != nullptr) {
            av_freep(&m_pIo->buffer);
            avio_context_free(&m_pIo);
        }
    }

    installer::SourcePtr m_source;
    uint64_t m_at = 0;
    AVIOContext* m_pIo = nullptr;
    AVFormatContext* m_pFormat = nullptr;
};

/** A track of the new movie, with what is ready for it. */
struct Track {
    int m_stream = 0;
    std::unique_ptr<AVCodecContext, ContextCloser> m_decoder;
    AVAssetWriterInput* m_input = nil;
    std::deque<Owned<CMSampleBufferRef>> m_sounds;
    std::deque<Owned<CVPixelBufferRef>> m_pictures;
    Owned<CMAudioFormatDescriptionRef> m_format;
    int64_t m_made = 0;         // frames of the picture, or samples of each channel
    int64_t m_appended = 0;     // frames of the picture
    bool m_isFinished = false;

    bool IsPicture() const { return m_decoder->codec_type == AVMEDIA_TYPE_VIDEO; }
    bool IsEmpty() const { return m_sounds.empty() && m_pictures.empty(); }
};

std::string Describe(NSError* error) {
    return error != nil ? error.localizedDescription.UTF8String : "no reason is known";
}

class Converter {
public:
    Converter(const installer::SourcePtr& source, NSURL* target, const std::atomic<bool>* pStop)
        : m_reader(source), m_pStop(pStop) {
        uint8_t header[0x24];
        source->Read(0, header, sizeof(header));
        m_frameCount = installer::ReadLittle32(header + 8);
        const double rate = static_cast<double>(installer::ReadLittle32(header + 0x1C)) / installer::ReadLittle32(header + 0x20);
        if (!(rate >= 1.0 && rate <= 240.0)) {
            throw Error("its rate is not right");
        }
        m_rate = static_cast<int>(std::lround(rate));      // the game reads a whole number
        if (std::fabs(m_frameCount / rate - static_cast<double>(m_frameCount) / m_rate) > 0.001) {
            throw Error("it would have another length");
        }
        NSError* error = nil;
        m_writer = [AVAssetWriter assetWriterWithURL:target fileType:AVFileTypeQuickTimeMovie error:&error];
        if (m_writer == nil) {
            throw Error(Describe(error));
        }
        m_writer.movieTimeScale = m_rate * kTicksPerFrame;
        AVFormatContext* const pFormat = m_reader.Format();
        int pictures = 0;
        for (unsigned i = 0; i < pFormat->nb_streams; ++i) {
            const AVCodecParameters* const pParameters = pFormat->streams[i]->codecpar;
            if (pParameters->codec_type != AVMEDIA_TYPE_VIDEO && pParameters->codec_type != AVMEDIA_TYPE_AUDIO) {
                continue;
            }
            Track track;
            track.m_stream = static_cast<int>(i);
            const AVCodec* const pCodec = avcodec_find_decoder(pParameters->codec_id);
            track.m_decoder.reset(avcodec_alloc_context3(pCodec));
            if (pCodec == nullptr || track.m_decoder == nullptr || avcodec_parameters_to_context(track.m_decoder.get(), pParameters) < 0
                || avcodec_open2(track.m_decoder.get(), pCodec, nullptr) < 0) {
                throw Error("there is no decoder for it");
            }
            pictures += track.IsPicture();
            track.m_input = track.IsPicture() ? MakePictureInput(*track.m_decoder) : MakeSoundInput(*track.m_decoder);
            if (![m_writer canAddInput:track.m_input]) {
                throw Error("this system cannot write its format");
            }
            [m_writer addInput:track.m_input];
            m_tracks.push_back(std::move(track));
        }
        if (pictures != 1) {
            throw Error("it does not have one picture");
        }
    }

    void Run() {
        if (![m_writer startWriting]) {
            throw Error(Describe(m_writer.error));
        }
        [m_writer startSessionAtSourceTime:kCMTimeZero];
        try {
            while (Step()) {
            }
        } catch (...) {
            [m_writer cancelWriting];
            throw;
        }
        dispatch_semaphore_t const done = dispatch_semaphore_create(0);
        [m_writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
        dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
        if (m_writer.status != AVAssetWriterStatusCompleted) {
            throw Error(Describe(m_writer.error));
        }
        for (const Track& track : m_tracks) {
            if (track.IsPicture() && track.m_appended != m_frameCount) {
                throw Error("it has " + std::to_string(track.m_appended) + " frames and not " + std::to_string(m_frameCount));
            }
        }
    }

private:
    AVAssetWriterInput* MakePictureInput(const AVCodecContext& decoder) {
        NSDictionary* const settings = @{
            AVVideoCodecKey: AVVideoCodecTypeHEVC, AVVideoWidthKey: @(decoder.width), AVVideoHeightKey: @(decoder.height),
            AVVideoCompressionPropertiesKey: @{
                (__bridge NSString*)kVTCompressionPropertyKey_Quality: @(kQuality),
                AVVideoAllowFrameReorderingKey: @NO,
                AVVideoExpectedSourceFrameRateKey: @(m_rate),
            }};
        AVAssetWriterInput* const input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
        input.expectsMediaDataInRealTime = NO;
        input.mediaTimeScale = m_rate * kTicksPerFrame;
        m_adaptor = [AVAssetWriterInputPixelBufferAdaptor
            assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input
                                       sourcePixelBufferAttributes:@{
                (__bridge NSString*)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
                (__bridge NSString*)kCVPixelBufferWidthKey: @(decoder.width),
                (__bridge NSString*)kCVPixelBufferHeightKey: @(decoder.height),
                (__bridge NSString*)kCVPixelBufferIOSurfacePropertiesKey: @{}}];
        return input;
    }

    static AVAssetWriterInput* MakeSoundInput(const AVCodecContext& decoder) {
        AudioChannelLayout layout = {};
        const int channels = decoder.ch_layout.nb_channels;
        layout.mChannelLayoutTag = channels == 1 ? kAudioChannelLayoutTag_Mono : kAudioChannelLayoutTag_Stereo;
        if (channels != 1 && channels != 2) {
            throw Error("a sound track has more than two channels");
        }
        AVAssetWriterInput* const input = [AVAssetWriterInput
            assetWriterInputWithMediaType:AVMediaTypeAudio
                           outputSettings:@{AVFormatIDKey: @(kAudioFormatAppleLossless), AVSampleRateKey: @(decoder.sample_rate),
                                            AVNumberOfChannelsKey: @(channels), AVEncoderBitDepthHintKey: @16,
                                            AVChannelLayoutKey: [NSData dataWithBytes:&layout length:sizeof(layout)]}];
        input.expectsMediaDataInRealTime = NO;
        return input;
    }

    /** Gives the writer what it wants, or reads on. False at the end. */
    bool Step() {
        if (m_pStop != nullptr && m_pStop->load()) {
            throw installer::Stopped();
        }
        if (m_writer.status == AVAssetWriterStatusFailed) {
            throw Error(Describe(m_writer.error));
        }
        bool hasMoved = false, isHungry = false, isOver = true;
        for (Track& track : m_tracks) {
            while (!track.IsEmpty() && track.m_input.readyForMoreMediaData) {
                Append(track);
                hasMoved = true;
            }
            if (track.IsEmpty() && m_isAtEnd && !track.m_isFinished) {
                [track.m_input markAsFinished];
                track.m_isFinished = true;
            }
            isHungry = isHungry || (track.IsEmpty() && !m_isAtEnd);
            isOver = isOver && track.m_isFinished;
        }
        if (isHungry) {
            ReadPacket();
        } else if (!hasMoved && !isOver) {
            usleep(1000);
        }
        return !isOver;
    }

    void Append(Track& track) {
        BOOL isAccepted;
        if (track.IsPicture()) {
            const CMTime time = CMTimeMake(track.m_appended * kTicksPerFrame, m_rate * kTicksPerFrame);
            isAccepted = [m_adaptor appendPixelBuffer:track.m_pictures.front().Get() withPresentationTime:time];
            track.m_pictures.pop_front();
            ++track.m_appended;
        } else {
            isAccepted = [track.m_input appendSampleBuffer:track.m_sounds.front().Get()];
            track.m_sounds.pop_front();
        }
        if (!isAccepted) {
            throw Error(Describe(m_writer.error));
        }
    }

    void ReadPacket() {
        const int result = av_read_frame(m_reader.Format(), m_packet.get());
        if (result == AVERROR_EOF) {
            m_isAtEnd = true;
            for (Track& track : m_tracks) {
                Decode(track, nullptr);
            }
            return;
        }
        if (result < 0) {
            throw Error("the movie is damaged");
        }
        for (Track& track : m_tracks) {
            if (track.m_stream == m_packet->stream_index) {
                Decode(track, m_packet.get());
            }
        }
        av_packet_unref(m_packet.get());
    }

    void Decode(Track& track, const AVPacket* pPacket) {
        // A decoder that takes several packets at once wants to be emptied first.
        int result = avcodec_send_packet(track.m_decoder.get(), pPacket);
        while (result >= 0 || result == AVERROR(EAGAIN)) {
            const int received = avcodec_receive_frame(track.m_decoder.get(), m_frame.get());
            if (received == AVERROR(EAGAIN) || received == AVERROR_EOF) {
                return;
            }
            if (received < 0) {
                break;
            }
            track.IsPicture() ? KeepPicture(track, *m_frame) : KeepSound(track, *m_frame);
            av_frame_unref(m_frame.get());
            if (result == AVERROR(EAGAIN)) {
                result = avcodec_send_packet(track.m_decoder.get(), pPacket);
            }
        }
        throw Error("the movie is damaged");
    }

    void KeepPicture(Track& track, const AVFrame& frame) {
        if (frame.format != AV_PIX_FMT_YUV420P) {
            throw Error("its picture has planes that are not known");
        }
        Owned<CVPixelBufferRef> picture;
        if (CVPixelBufferPoolCreatePixelBuffer(nullptr, m_adaptor.pixelBufferPool, picture.Place()) != kCVReturnSuccess) {
            throw Error("there is not enough memory");
        }
        CVPixelBufferLockBaseAddress(picture.Get(), 0);
        auto* pLight = static_cast<uint8_t*>(CVPixelBufferGetBaseAddressOfPlane(picture.Get(), 0));
        for (int y = 0; y < frame.height; ++y, pLight += CVPixelBufferGetBytesPerRowOfPlane(picture.Get(), 0)) {
            std::memcpy(pLight, frame.data[0] + y * frame.linesize[0], static_cast<size_t>(frame.width));
        }
        auto* pColor = static_cast<uint8_t*>(CVPixelBufferGetBaseAddressOfPlane(picture.Get(), 1));
        for (int y = 0; y < (frame.height + 1) / 2; ++y, pColor += CVPixelBufferGetBytesPerRowOfPlane(picture.Get(), 1)) {
            const uint8_t* const pBlue = frame.data[1] + y * frame.linesize[1];
            const uint8_t* const pRed = frame.data[2] + y * frame.linesize[2];
            for (int x = 0; x < (frame.width + 1) / 2; ++x) {
                pColor[2 * x] = pBlue[x];
                pColor[2 * x + 1] = pRed[x];
            }
        }
        CVPixelBufferUnlockBaseAddress(picture.Get(), 0);
        track.m_pictures.push_back(std::move(picture));
        ++track.m_made;
    }

    void KeepSound(Track& track, const AVFrame& frame) {
        const auto channels = static_cast<uint32_t>(frame.ch_layout.nb_channels);
        const auto count = static_cast<size_t>(frame.nb_samples);
        const bool isPlanar = frame.format == AV_SAMPLE_FMT_FLTP;
        if (count == 0) {
            return;
        }
        if ((!isPlanar && frame.format != AV_SAMPLE_FMT_FLT) || channels != static_cast<uint32_t>(track.m_decoder->ch_layout.nb_channels)) {
            throw Error("a sound track has samples that are not known");
        }
        if (track.m_format.Get() == nullptr) {
            const AudioStreamBasicDescription description = {
                static_cast<double>(frame.sample_rate), kAudioFormatLinearPCM, kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked,
                2 * channels, 1, 2 * channels, channels, 16, 0};
            CMAudioFormatDescriptionCreate(nullptr, &description, 0, nullptr, 0, nullptr, nullptr, track.m_format.Place());
        }
        const size_t bytes = count * channels * sizeof(int16_t);
        Owned<CMBlockBufferRef> block;
        char* pBlock = nullptr;
        if (CMBlockBufferCreateWithMemoryBlock(nullptr, nullptr, bytes, nullptr, nullptr, 0, bytes, kCMBlockBufferAssureMemoryNowFlag,
                                               block.Place()) != noErr
            || CMBlockBufferGetDataPointer(block.Get(), 0, nullptr, nullptr, &pBlock) != noErr) {
            throw Error("there is not enough memory");
        }
        auto* const pOut = reinterpret_cast<int16_t*>(pBlock);
        for (uint32_t channel = 0; channel < channels; ++channel) {
            const auto* const pIn = reinterpret_cast<const float*>(frame.extended_data[isPlanar ? channel : 0]) + (isPlanar ? 0 : channel);
            for (size_t i = 0; i < count; ++i) {
                const long value = std::lrintf(pIn[isPlanar ? i : i * channels] * 32768.0f);
                pOut[i * channels + channel] = static_cast<int16_t>(std::clamp(value, -32768l, 32767l));
            }
        }
        Owned<CMSampleBufferRef> sound;
        if (CMAudioSampleBufferCreateReadyWithPacketDescriptions(nullptr, block.Get(), track.m_format.Get(), static_cast<CMItemCount>(count),
                                                                 CMTimeMake(track.m_made, frame.sample_rate), nullptr, sound.Place()) != noErr) {
            throw Error("there is not enough memory");
        }
        track.m_sounds.push_back(std::move(sound));
        track.m_made += frame.nb_samples;
    }

    BinkReader m_reader;
    const std::atomic<bool>* m_pStop;
    std::vector<Track> m_tracks;
    std::unique_ptr<AVPacket, PacketCloser> m_packet{av_packet_alloc()};
    std::unique_ptr<AVFrame, FrameCloser> m_frame{av_frame_alloc()};
    AVAssetWriter* m_writer = nil;
    AVAssetWriterInputPixelBufferAdaptor* m_adaptor = nil;
    uint32_t m_frameCount = 0;
    int m_rate = 0;
    bool m_isAtEnd = false;
};

}  // namespace

bool movieConverter_IsAvailable() {
    return true;
}

void movieConverter_Convert(const installer::SourcePtr& source, const std::string& path, const std::atomic<bool>* pStop) {
    @autoreleasepool {
        const std::string unfinished = path + ".new";
        unlink(unfinished.c_str());
        try {
            Converter(source, [NSURL fileURLWithPath:@(unfinished.c_str())], pStop).Run();
        } catch (...) {
            unlink(unfinished.c_str());
            throw;
        }
        if (rename(unfinished.c_str(), path.c_str()) != 0) {
            throw Error("the movie cannot be written");
        }
    }
}

#else

bool movieConverter_IsAvailable() {
    return false;
}

void movieConverter_Convert(const installer::SourcePtr&, const std::string&, const std::atomic<bool>*) {
    throw installer::Error("this program was built without the decoder for Bink");
}

#endif  // TT_HAS_LIBAVFORMAT

#endif  // TT_PLATFORM_APPLE
