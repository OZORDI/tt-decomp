/**
 * movies.cpp — the two movie libraries for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces Bink and XMedia (see docs/LIBRARY_CODE.md). The pictures come from platform/host_movies.hpp. If a
 * movie cannot be opened the game goes on without it, and the functions that need an open movie are not called.
 */

#include "platform/host_files.h"
#include "platform/host_log.h"
#include "platform/host_movies.hpp"
#include "ui/bink_player.hpp"

namespace {
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL

struct Movie : BINK {
    hostMovie*        m_pSource;
    BINKFRAMEBUFFERS* m_pFrameBuffers;      // belong to the game
};
}  // namespace

struct XMVPlayer;
struct XMVVideoDescriptor;

extern "C" {

// ── Bink ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

typedef void* (*BINKSNDOPEN)(void* param);

/** @ 0x8259F7A0 */
void* BinkOpenXAudio(void* /*param*/) {
    HOST_NOT_IMPLEMENTED("sound of movies");
    return nullptr;
}

/** @ 0x8259C458 */
int32_t BinkSetSoundSystem(BINKSNDOPEN /*open*/, void* /*param*/) {
    HOST_NOT_IMPLEMENTED("sound of movies");
    return 0;
}

/** @ 0x8259C998 */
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
    if (movie->NumTracks != 0) {
        HOST_NOT_IMPLEMENTED("sound of movies");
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
void BinkSetMixBins(BINK* /*bink*/, uint32_t /*trackId*/, uint32_t* /*mixBins*/, uint32_t /*count*/) {}

/** @ 0x8259DEF0 */
void BinkSetVolume(BINK* /*bink*/, uint32_t /*trackId*/, int32_t /*volume*/) {}

/** Writes the next picture into the other frame buffer. @ 0x8259E1D0 */
int32_t BinkDoFrame(BINK* bink) {
    BINKFRAMEBUFFERS& buffers = *static_cast<Movie*>(bink)->m_pFrameBuffers;
    buffers.FrameNum = buffers.FrameNum + 1 < buffers.TotalFrames ? buffers.FrameNum + 1 : 0;
    const BINKPLANE* const planes = buffers.Frames[buffers.FrameNum];
    hostMovie_ReadFrame(static_cast<Movie*>(bink)->m_pSource,
                        {static_cast<uint8_t*>(planes[BINK_PLANE_Y].Buffer), planes[BINK_PLANE_Y].BufferPitch,
                         static_cast<uint8_t*>(planes[BINK_PLANE_CR].Buffer), planes[BINK_PLANE_CR].BufferPitch,
                         static_cast<uint8_t*>(planes[BINK_PLANE_CB].Buffer), planes[BINK_PLANE_CB].BufferPitch});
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
