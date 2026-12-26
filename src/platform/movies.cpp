/**
 * movies.cpp — the two movie libraries for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces Bink and XMedia (see docs/LIBRARY_CODE.md). The pictures come from platform/host_movies.hpp. If a
 * movie cannot be opened the game goes on without it, and the functions that need an open movie are not called.
 */

#include <algorithm>
#include <atomic>
#include <cstring>
#include <numeric>

#include "platform/host_audio.h"
#include "platform/host_files.h"
#include "platform/host_frame_time.hpp"
#include "platform/host_log.h"
#include "platform/host_movies.hpp"
#include "ui/bink_player.hpp"

namespace {
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL

bool s_isSoundWanted = false;

constexpr uint32_t kSpeakerCount = 6;
constexpr uint32_t kMaxChannels = 8;        // of all sound tracks together
constexpr float    kFullVolume = 32768.0f;

struct Movie : BINK {
    hostMovie*        m_pSource;
    BINKFRAMEBUFFERS* m_pFrameBuffers;      // belong to the game

    // Sound: written before the output is opened, later read by its thread
    hostMovieInfo     m_info;
    uint32_t          m_channelCount;
    uint32_t          m_speakers[kMaxChannels];             // of each channel; kSpeakerCount: none
    std::atomic<float> m_volumes[kMaxChannels];
    std::atomic<uint64_t> m_shownSamples;                   // the sound that belongs to the pictures so far
    uint64_t          m_playedSamples;
    bool              m_isSoundOpen;
};

uint32_t FirstChannel(const Movie& movie, uint32_t track) {
    return std::accumulate(movie.m_info.m_soundChannelCounts, movie.m_info.m_soundChannelCounts + track, 0u);
}

/**
 * In the thread of the output. The sound follows the pictures: when the game shows none it stops, and when it is too late it
 * leaves something out. The lead covers what an output takes at a time.
 */
void FillSound(void* context, float* samples, uint32_t frameCount) {
    Movie& movie = *static_cast<Movie*>(context);
    const uint64_t lead = movie.m_info.m_soundRate / 10, maxLag = movie.m_info.m_soundRate / 4;
    std::memset(samples, 0, frameCount * kSpeakerCount * sizeof(float));
    const uint64_t shown = movie.m_shownSamples.load(std::memory_order_relaxed);
    if (shown == 0) {
        return;
    }
    float chunk[256 * kMaxChannels];
    while (frameCount != 0 && movie.m_playedSamples < shown + lead) {
        const bool isLate = movie.m_playedSamples + maxLag < shown;
        const uint32_t count = std::min({frameCount, 256u, static_cast<uint32_t>(shown + lead - movie.m_playedSamples)});
        const uint32_t read = hostMovie_ReadSound(movie.m_pSource, chunk, count);
        if (read == 0) {
            return;
        }
        movie.m_playedSamples += read;
        if (isLate) {
            continue;
        }
        for (uint32_t channel = 0; channel < movie.m_channelCount; ++channel) {
            const uint32_t speaker = movie.m_speakers[channel];
            const float volume = movie.m_volumes[channel].load(std::memory_order_relaxed);
            for (uint32_t i = 0; speaker < kSpeakerCount && i < read; ++i) {
                samples[i * kSpeakerCount + speaker] += volume * chunk[i * movie.m_channelCount + channel];
            }
        }
        samples += read * kSpeakerCount;
        frameCount -= read;
    }
}
}  // namespace

struct XMVPlayer;
struct XMVVideoDescriptor;

extern "C" {

// ── Bink ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

typedef void* (*BINKSNDOPEN)(void* param);

/** Only its address is used, see BinkSetSoundSystem. @ 0x8259F7A0 */
void* BinkOpenXAudio(void* /*param*/) {
    return nullptr;
}

/** The game calls it if it has sound at all. @ 0x8259C458 */
int32_t BinkSetSoundSystem(BINKSNDOPEN open, void* /*param*/) {
    s_isSoundWanted = open != nullptr;
    return s_isSoundWanted;
}

/** The game always asks for all tracks. @ 0x8259C998 */
void BinkSetSoundTrack(uint32_t /*trackCount*/, uint32_t* /*trackIds*/) {}

/** The movie is a file of the game that has been opened, see kBinkOpenFlags in bink_player.cpp. @ 0x8259CCE8 */
BINK* BinkOpen(const char* handle, uint32_t /*flags*/) {
    char path[1024];
    if (!hostFiles_GetPathOfHandle(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(handle)), path, sizeof(path))) {
        return nullptr;
    }
    hostMovieInfo info{};
    hostMovie* const source = hostMovie_Open(path, info);
    if (source == nullptr) {
        return nullptr;
    }
    Movie* const movie = new Movie{};
    movie->m_pSource = source;
    movie->Width = info.m_width;
    movie->Height = info.m_height;
    movie->Frames = info.m_frameCount;
    movie->FrameNum = 1;
    movie->FrameRate = info.m_frameRate;
    movie->NumTracks = static_cast<int32_t>(info.m_soundTrackCount);
    movie->m_info = info;
    movie->m_channelCount = FirstChannel(*movie, info.m_soundTrackCount);
    std::fill_n(movie->m_speakers, kMaxChannels, kSpeakerCount);
    if (movie->m_channelCount > kMaxChannels) {
        movie->NumTracks = 0;
        movie->m_channelCount = 0;
    }
    return movie;
}

/** @ 0x8259CBF0 */
void BinkGetFrameBuffersInfo(BINK* bink, BINKFRAMEBUFFERS* frameBuffers) {
    *frameBuffers = {};
    frameBuffers->TotalFrames = BINKFRAMEBUFFERS::MAX_FRAMES;
    frameBuffers->YABufferWidth = bink->Width;
    frameBuffers->YABufferHeight = bink->Height;
    frameBuffers->cRcBBufferWidth = bink->Width / 2;
    frameBuffers->cRcBBufferHeight = bink->Height / 2;
    for (BINKPLANE (&planes)[BINK_PLANE_COUNT] : frameBuffers->Frames) {
        planes[BINK_PLANE_Y].Allocate = planes[BINK_PLANE_CR].Allocate = planes[BINK_PLANE_CB].Allocate = 1;
    }
}

/** @ 0x8259CCD8 */
void BinkRegisterFrameBuffers(BINK* bink, BINKFRAMEBUFFERS* frameBuffers) {
    static_cast<Movie*>(bink)->m_pFrameBuffers = frameBuffers;
}

/** @ 0x8259DF80 */
void BinkSetMixBins(BINK* bink, uint32_t trackId, uint32_t* mixBins, uint32_t count) {
    Movie& movie = *static_cast<Movie*>(bink);
    if (trackId < static_cast<uint32_t>(bink->NumTracks)) {
        std::copy_n(mixBins, std::min(count, movie.m_info.m_soundChannelCounts[trackId]),
                    movie.m_speakers + FirstChannel(movie, trackId));
    }
}

/** @ 0x8259DEF0 */
void BinkSetVolume(BINK* bink, uint32_t trackId, int32_t volume) {
    Movie& movie = *static_cast<Movie*>(bink);
    if (trackId < static_cast<uint32_t>(bink->NumTracks)) {
        const uint32_t first = FirstChannel(movie, trackId);
        for (uint32_t i = 0; i < movie.m_info.m_soundChannelCounts[trackId]; ++i) {
            movie.m_volumes[first + i] = static_cast<float>(volume) / kFullVolume;
        }
    }
}

/** Writes the next picture into the other frame buffer. @ 0x8259E1D0 */
int32_t BinkDoFrame(BINK* bink) {
    Movie& movie = *static_cast<Movie*>(bink);
    if (s_isSoundWanted && movie.m_channelCount != 0 && !movie.m_isSoundOpen) {
        movie.m_isSoundOpen = hostAudio_Open(HOST_AUDIO_MOVIE, movie.m_info.m_soundRate, kSpeakerCount, FillSound, &movie);
        movie.m_channelCount = movie.m_isSoundOpen ? movie.m_channelCount : 0;      // not again for every picture
    }
    BINKFRAMEBUFFERS& buffers = *movie.m_pFrameBuffers;
    buffers.FrameNum = buffers.FrameNum + 1 < buffers.TotalFrames ? buffers.FrameNum + 1 : 0;
    const BINKPLANE* const planes = buffers.Frames[buffers.FrameNum];
    const hostMoviePlanes target = {
        static_cast<uint8_t*>(planes[BINK_PLANE_Y].Buffer),  planes[BINK_PLANE_Y].BufferPitch,
        static_cast<uint8_t*>(planes[BINK_PLANE_CR].Buffer), planes[BINK_PLANE_CR].BufferPitch,
        static_cast<uint8_t*>(planes[BINK_PLANE_CB].Buffer), planes[BINK_PLANE_CB].BufferPitch,
    };
    const auto readNext = [&] {
        hostMovie_ReadFrame(movie.m_pSource, target);
        movie.m_shownSamples += movie.m_info.m_soundRate / bink->FrameRate;
    };
    // Not past the last one: after it BinkNextFrame begins the movie again, and the game waits for its number.
    for (int missed = hostFrameTime_TakeMissedMoviePictures(); missed > 0 && bink->FrameNum + 1 < bink->Frames; --missed) {
        readNext();
        ++bink->FrameNum;
    }
    readNext();
    return 0;
}

/** @ 0x8259E770 */
void BinkNextFrame(BINK* bink) {
    bink->LastFrameNum = bink->FrameNum;
    bink->FrameNum = bink->FrameNum < bink->Frames ? bink->FrameNum + 1 : 1;
}

/** @ 0x8259E930 */
void BinkClose(BINK* bink) {
    Movie* const movie = static_cast<Movie*>(bink);
    if (movie->m_isSoundOpen) {
        hostAudio_Close(HOST_AUDIO_MOVIE);
    }
    hostMovie_Close(movie->m_pSource);
    delete movie;
}

// ── XMedia; the names of the symbols are those in src/ui/movie_players.cpp ───────────────────────────────────────────

int32_t XMVPlayer_CreateFromFile(D3DDevice* device, const char* fileName, XMVPlayer** player)
    __asm__("_XMVPlayer_CreateFromFile");
int32_t XMVPlayer_GetVideoDescriptor(XMVPlayer* player, XMVVideoDescriptor* descriptor) __asm__("_XMVPlayer_GetVideoDescriptor");
void XMVPlayer_Delete(XMVPlayer* player) __asm__("_XMVPlayer_Delete");
void XMVPlayer_SetRectangle(XMVPlayer* player, const int32_t (*rectangle)[4]) __asm__("_XMVPlayer_SetRectangle");

/** @ 0x824828B8 */
int32_t XMVPlayer_CreateFromFile(D3DDevice* /*device*/, const char* /*fileName*/, XMVPlayer** player) {
    HOST_NOT_IMPLEMENTED("WMV movies");
    *player = nullptr;
    return kNotImplemented;
}

/** @ 0x82481E38 */
int32_t XMVPlayer_GetVideoDescriptor(XMVPlayer* /*player*/, XMVVideoDescriptor* /*descriptor*/) {
    HOST_NOT_IMPLEMENTED("WMV movies");
    return kNotImplemented;
}

/** @ 0x82481D50 */
void XMVPlayer_Delete(XMVPlayer* /*player*/) {
    HOST_NOT_IMPLEMENTED("WMV movies");
}

/** @ 0x82481D60 */
void XMVPlayer_SetRectangle(XMVPlayer* /*player*/, const int32_t (*/*rectangle*/)[4]) {
    HOST_NOT_IMPLEMENTED("WMV movies");
}

}  // extern "C"
