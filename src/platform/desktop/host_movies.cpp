/**
 * host_movies.cpp - decodes the movies of the disc with FFmpeg
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. libavformat and libavcodec know Bink, so nothing is converted ahead of time. A thread of each
 * movie decodes a few frames ahead, also over the end of the movie, so that the game does not wait. The planes stay as they
 * are, 16 to 235: the game's own shader makes colors of them.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_log.h"
#include "platform/host_movies.hpp"

#if TT_HAS_LIBAVFORMAT

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#include <pthread.h>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}

namespace {

constexpr size_t kFramesAhead = 4;
constexpr size_t kMostSoundSeconds = 4;     // if nobody takes the sound
constexpr std::chrono::seconds kMaxWait{2};
constexpr size_t kStackSize = 0x100000;     // FFmpeg needs more than some systems give

/** Sound that has been decoded and not yet played. */
struct SoundTrack {
    AVCodecContext*   m_pDecoder;
    int               m_stream;
    size_t            m_channelCount;
    std::deque<float> m_samples;            // the channels side by side; under m_mutex of the movie
    size_t            m_decoded;            // moments of this round
};

}  // namespace

struct hostMovie {
    std::string             m_path;
    hostMovieInfo           m_info{};
    AVFormatContext*        m_pFile = nullptr;
    AVCodecContext*         m_pDecoder = nullptr;
    int                     m_stream = -1;
    SoundTrack              m_sounds[hostMovieInfo::kMaxSoundTracks]{};
    pthread_t               m_thread;

    std::mutex              m_mutex;        // for the rest
    std::condition_variable m_changed;
    std::deque<AVFrame*>    m_frames;
    bool                    m_isClosing = false;
    bool                    m_hasFailed = false;
    bool                    m_hasPictures = false;  // in this round; only for m_thread

    ~hostMovie();
    bool Open();
    bool Decode(AVCodecContext* pDecoder, const AVPacket* pPacket, SoundTrack* pSound);
    bool Push(AVFrame* pFrame);
    void AddSound(SoundTrack& sound, const AVFrame& frame);
    void FinishSound();
    void Run();
};

hostMovie::~hostMovie() {
    for (AVFrame*& pFrame : m_frames) {
        av_frame_free(&pFrame);
    }
    for (SoundTrack& sound : m_sounds) {
        avcodec_free_context(&sound.m_pDecoder);
    }
    avcodec_free_context(&m_pDecoder);
    avformat_close_input(&m_pFile);
}

static AVCodecContext* OpenDecoder(const AVStream& stream) {
    const AVCodec* const pCodec = avcodec_find_decoder(stream.codecpar->codec_id);
    AVCodecContext* pDecoder = avcodec_alloc_context3(pCodec);
    if (pCodec == nullptr || pDecoder == nullptr || avcodec_parameters_to_context(pDecoder, stream.codecpar) < 0 ||
        avcodec_open2(pDecoder, pCodec, nullptr) < 0) {
        avcodec_free_context(&pDecoder);
    }
    return pDecoder;
}

bool hostMovie::Open() {
    if (avformat_open_input(&m_pFile, m_path.c_str(), nullptr, nullptr) < 0) {
        return false;
    }
    for (unsigned i = 0; i < m_pFile->nb_streams; ++i) {
        const AVStream& stream = *m_pFile->streams[i];
        const AVCodecParameters& format = *stream.codecpar;
        if (format.codec_type == AVMEDIA_TYPE_VIDEO && m_pDecoder == nullptr) {
            m_pDecoder = OpenDecoder(stream);
            m_stream = static_cast<int>(i);
            m_info.m_width = static_cast<uint32_t>(format.width);
            m_info.m_height = static_cast<uint32_t>(format.height);
            m_info.m_frameRate = std::max(1u, static_cast<uint32_t>(av_q2d(stream.avg_frame_rate) + 0.5));
            m_info.m_frameCount = static_cast<uint32_t>(stream.duration);    // counted in frames
        } else if (format.codec_type == AVMEDIA_TYPE_AUDIO && m_info.m_soundTrackCount < hostMovieInfo::kMaxSoundTracks) {
            SoundTrack& sound = m_sounds[m_info.m_soundTrackCount];
            sound.m_pDecoder = OpenDecoder(stream);
            if (sound.m_pDecoder == nullptr) {
                return false;
            }
            sound.m_stream = static_cast<int>(i);
            sound.m_channelCount = static_cast<size_t>(format.ch_layout.nb_channels);
            m_info.m_soundRate = static_cast<uint32_t>(format.sample_rate);
            m_info.m_soundChannelCounts[m_info.m_soundTrackCount++] = static_cast<uint32_t>(format.ch_layout.nb_channels);
        }
    }
    return m_pDecoder != nullptr && m_info.m_frameCount != 0;
}

/** Waits for a free place. False: the movie is being closed. Takes the frame. */
bool hostMovie::Push(AVFrame* pFrame) {
    std::unique_lock<std::mutex> lock(m_mutex);
    m_changed.wait(lock, [this] { return m_isClosing || m_frames.size() < kFramesAhead; });
    if (m_isClosing) {
        av_frame_free(&pFrame);
        return false;
    }
    m_frames.push_back(pFrame);
    m_changed.notify_all();
    return true;
}

/** Not more than belongs to the pictures. */
void hostMovie::AddSound(SoundTrack& sound, const AVFrame& frame) {
    const size_t total = size_t{m_info.m_frameCount} * m_info.m_soundRate / m_info.m_frameRate;
    const size_t count = std::min(static_cast<size_t>(frame.nb_samples), total - std::min(total, sound.m_decoded));
    const bool isPlanar = frame.format == AV_SAMPLE_FMT_FLTP;
    if (!isPlanar && frame.format != AV_SAMPLE_FMT_FLT) {
        HOST_NOT_IMPLEMENTED("sound of a movie that is not in floating point numbers");
        return;
    }
    const std::lock_guard<std::mutex> lock(m_mutex);
    for (size_t i = 0; i < count; ++i) {
        for (size_t channel = 0; channel < sound.m_channelCount; ++channel) {
            sound.m_samples.push_back(isPlanar ? reinterpret_cast<const float*>(frame.extended_data[channel])[i]
                                               : reinterpret_cast<const float*>(frame.data[0])[i * sound.m_channelCount + channel]);
        }
    }
    sound.m_decoded += count;
    size_t waiting = SIZE_MAX;
    for (uint32_t i = 0; i < m_info.m_soundTrackCount; ++i) {
        waiting = std::min(waiting, m_sounds[i].m_samples.size() / m_sounds[i].m_channelCount);
    }
    const size_t most = kMostSoundSeconds * m_info.m_soundRate;
    for (uint32_t i = 0; waiting > most && i < m_info.m_soundTrackCount; ++i) {
        std::deque<float>& samples = m_sounds[i].m_samples;
        samples.erase(samples.begin(), samples.begin() + static_cast<ptrdiff_t>((waiting - most) * m_sounds[i].m_channelCount));
    }
}

/** At the end of a round: a track that is too short goes on with silence, so that it stays together with the pictures. */
void hostMovie::FinishSound() {
    const size_t total = size_t{m_info.m_frameCount} * m_info.m_soundRate / m_info.m_frameRate;
    const std::lock_guard<std::mutex> lock(m_mutex);
    for (uint32_t i = 0; i < m_info.m_soundTrackCount; ++i) {
        SoundTrack& sound = m_sounds[i];
        sound.m_samples.insert(sound.m_samples.end(), (total - std::min(total, sound.m_decoded)) * sound.m_channelCount, 0.0f);
        sound.m_decoded = 0;
    }
}

/** pPacket: null at the end. pSound: null for the pictures. False: the movie is being closed. */
bool hostMovie::Decode(AVCodecContext* pDecoder, const AVPacket* pPacket, SoundTrack* pSound) {
    avcodec_send_packet(pDecoder, pPacket);
    while (true) {
        AVFrame* pFrame = av_frame_alloc();
        if (avcodec_receive_frame(pDecoder, pFrame) < 0) {
            av_frame_free(&pFrame);
            return true;
        }
        if (pSound == nullptr) {
            m_hasPictures = true;
            if (!Push(pFrame)) {
                return false;
            }
        } else {
            AddSound(*pSound, *pFrame);
            av_frame_free(&pFrame);
        }
    }
}

/** In m_thread, until the movie is closed. */
void hostMovie::Run() {
    AVPacket* pPacket = av_packet_alloc();
    bool isOpen = true;
    while (isOpen) {
        m_hasPictures = false;
        while (isOpen && av_read_frame(m_pFile, pPacket) >= 0) {
            if (pPacket->stream_index == m_stream) {
                isOpen = Decode(m_pDecoder, pPacket, nullptr);
            }
            for (uint32_t i = 0; i < m_info.m_soundTrackCount; ++i) {
                if (pPacket->stream_index == m_sounds[i].m_stream) {
                    Decode(m_sounds[i].m_pDecoder, pPacket, &m_sounds[i]);
                }
            }
            av_packet_unref(pPacket);
        }
        if (!isOpen) {
            break;
        }
        isOpen = Decode(m_pDecoder, nullptr, nullptr);
        avcodec_flush_buffers(m_pDecoder);
        for (uint32_t i = 0; i < m_info.m_soundTrackCount; ++i) {
            Decode(m_sounds[i].m_pDecoder, nullptr, &m_sounds[i]);
            avcodec_flush_buffers(m_sounds[i].m_pDecoder);
        }
        FinishSound();
        if (!m_hasPictures || av_seek_frame(m_pFile, m_stream, 0, AVSEEK_FLAG_BACKWARD) < 0) {
            std::fprintf(stderr, "[movie] %s: reading stopped\n", m_path.c_str());
            const std::lock_guard<std::mutex> lock(m_mutex);
            m_hasFailed = true;
            m_changed.notify_all();
            break;
        }
    }
    av_packet_free(&pPacket);
}

hostMovie* hostMovie_Open(const char* path, hostMovieInfo& info) {
    hostMovie* const movie = new hostMovie;
    movie->m_path = path;
    if (!movie->Open()) {
        std::fprintf(stderr, "[movie] %s: it cannot be read\n", path);
        delete movie;
        return nullptr;
    }
    info = movie->m_info;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes, kStackSize);
    const auto run = [](void* pMovie) -> void* {
        static_cast<hostMovie*>(pMovie)->Run();
        return nullptr;
    };
    const bool isStarted = pthread_create(&movie->m_thread, &attributes, run, movie) == 0;
    pthread_attr_destroy(&attributes);
    if (!isStarted) {
        std::fprintf(stderr, "[movie] %s: there is no thread for it\n", path);
        delete movie;
        return nullptr;
    }
    return movie;
}

static void CopyPlane(const uint8_t* pFrom, int fromPitch, uint8_t* pTo, uint32_t toPitch, uint32_t width, uint32_t height) {
    for (uint32_t y = 0; y < height; ++y) {
        std::memcpy(pTo + size_t{y} * toPitch, pFrom + static_cast<ptrdiff_t>(y) * fromPitch, width);
    }
}

bool hostMovie_ReadFrame(hostMovie* movie, const hostMoviePlanes& planes) {
    AVFrame* pFrame;
    {
        std::unique_lock<std::mutex> lock(movie->m_mutex);
        movie->m_changed.wait_for(lock, kMaxWait, [movie] { return movie->m_hasFailed || !movie->m_frames.empty(); });
        if (movie->m_frames.empty()) {
            return false;
        }
        pFrame = movie->m_frames.front();
        movie->m_frames.pop_front();
        movie->m_changed.notify_all();
    }
    const uint32_t width = movie->m_info.m_width, height = movie->m_info.m_height;
    CopyPlane(pFrame->data[0], pFrame->linesize[0], planes.m_pLuminance, planes.m_luminancePitch, width, height);
    CopyPlane(pFrame->data[1], pFrame->linesize[1], planes.m_pBlue, planes.m_bluePitch, width / 2, height / 2);
    CopyPlane(pFrame->data[2], pFrame->linesize[2], planes.m_pRed, planes.m_redPitch, width / 2, height / 2);
    av_frame_free(&pFrame);
    return true;
}

uint32_t hostMovie_ReadSound(hostMovie* movie, float* samples, uint32_t count) {
    const std::lock_guard<std::mutex> lock(movie->m_mutex);
    const hostMovieInfo& info = movie->m_info;
    size_t present = count, channelCount = 0;
    for (uint32_t i = 0; i < info.m_soundTrackCount; ++i) {
        const SoundTrack& sound = movie->m_sounds[i];
        present = std::min(present, sound.m_samples.size() / sound.m_channelCount);
        channelCount += sound.m_channelCount;
    }
    size_t first = 0;
    for (uint32_t i = 0; i < info.m_soundTrackCount; ++i) {
        SoundTrack& sound = movie->m_sounds[i];
        for (size_t at = 0; at < present * sound.m_channelCount; ++at) {
            samples[at / sound.m_channelCount * channelCount + first + at % sound.m_channelCount] = sound.m_samples[at];
        }
        sound.m_samples.erase(sound.m_samples.begin(),
                              sound.m_samples.begin() + static_cast<ptrdiff_t>(present * sound.m_channelCount));
        first += sound.m_channelCount;
    }
    return static_cast<uint32_t>(present);
}

void hostMovie_Close(hostMovie* movie) {
    {
        const std::lock_guard<std::mutex> lock(movie->m_mutex);
        movie->m_isClosing = true;
        movie->m_changed.notify_all();
    }
    pthread_join(movie->m_thread, nullptr);
    delete movie;
}

#else  // TT_HAS_LIBAVFORMAT

hostMovie* hostMovie_Open(const char* /*path*/, hostMovieInfo& /*info*/) {
    HOST_NOT_IMPLEMENTED("movies: the program was built without FFmpeg");
    return nullptr;
}

bool hostMovie_ReadFrame(hostMovie* /*movie*/, const hostMoviePlanes& /*planes*/) {
    return false;
}

uint32_t hostMovie_ReadSound(hostMovie* /*movie*/, float* /*samples*/, uint32_t /*count*/) {
    return 0;
}

void hostMovie_Close(hostMovie* /*movie*/) {}

#endif  // TT_HAS_LIBAVFORMAT

#endif  // TT_PLATFORM_DESKTOP
