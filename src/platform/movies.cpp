/**
 * movies.cpp — the two movie libraries for the host
 * Rockstar Presents Table Tennis
 *
 * Not decompiled: replaces Bink and XMedia (see docs/LIBRARY_CODE.md). There is no decoder. Opening a movie fails, which
 * the game handles, and so the functions that need an open movie are never called.
 */

#include "platform/host_log.h"
#include "ui/bink_player.hpp"

namespace {
constexpr int32_t kNotImplemented = static_cast<int32_t>(0x80004001);    // E_NOTIMPL
}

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

/** Null: the movie cannot be opened. @ 0x8259CCE8 */
BINK* BinkOpen(const char* /*nameOrHandle*/, uint32_t /*flags*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
    return nullptr;
}

/** @ 0x8259CBF0 */
void BinkGetFrameBuffersInfo(BINK* /*bink*/, BINKFRAMEBUFFERS* /*frameBuffers*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
}

/** @ 0x8259CCD8 */
void BinkRegisterFrameBuffers(BINK* /*bink*/, BINKFRAMEBUFFERS* /*frameBuffers*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
}

/** @ 0x8259DF80 */
void BinkSetMixBins(BINK* /*bink*/, uint32_t /*trackId*/, uint32_t* /*mixBins*/, uint32_t /*count*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
}

/** @ 0x8259DEF0 */
void BinkSetVolume(BINK* /*bink*/, uint32_t /*trackId*/, int32_t /*volume*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
}

/** @ 0x8259E1D0 */
int32_t BinkDoFrame(BINK* /*bink*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
    return 0;
}

/** @ 0x8259E770 */
void BinkNextFrame(BINK* /*bink*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
}

/** @ 0x8259E930 */
void BinkClose(BINK* /*bink*/) {
    HOST_NOT_IMPLEMENTED("Bink movies");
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
