/**
 * cal_movie_step.cpp — playing a movie frame by frame, without its render threads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cal_movie_player.hpp"

#include <cmath>
#include <cstring>

extern "C" void Sleep(int milliseconds);                                       // @ 0x82566C80
extern "C" void sysIpcHandle_Release(void* handle) __asm__("_ResumeThread");   // @ 0x82566F48 - resumes a thread

static const int32_t kResultPending = static_cast<int32_t>(0x8000000A);         // E_PENDING
static const int32_t kResultNotImplemented = static_cast<int32_t>(0x80004001);  // E_NOTIMPL
static const int32_t kResultEndOfMovie = 0x16660026;                            // also after a stop
static const int32_t kResultNoFrameYet = 0x166600E8;                            // only with kCalPlayNoFrameWait

typedef void (*CCalVideoDrainCallback)(void* ctx);

// ─────────────────────────────────────────────────────────────────────────────
// Copying a frame. Expanded inline in the original.
// ─────────────────────────────────────────────────────────────────────────────

static void CopyPlane(uint8_t* target, uint32_t pitch, const uint8_t* source, uint32_t width, uint32_t height) {
    if (pitch == width) {
        std::memcpy(target, source, width * height);
        return;
    }
    for (; height != 0; --height) {
        std::memcpy(target, source, width);
        source += width;
        target += pitch;
    }
}

static void CopyToPlanes(const CCalPicture& picture, const uint8_t* source, uint32_t width, uint32_t height) {
    const uint32_t chromaWidth = width / 2;
    const uint32_t chromaHeight = height / 2;
    const uint8_t* const sourceU = source + width * height;
    const uint8_t* const sourceV = sourceU + chromaWidth * chromaHeight;
    CopyPlane(picture.m_yuv.m_pPlanes[0], picture.m_yuv.m_pitches[0], source, width, height);
    CopyPlane(picture.m_yuv.m_pPlanes[1], picture.m_yuv.m_pitches[1], sourceU, chromaWidth, chromaHeight);
    CopyPlane(picture.m_yuv.m_pPlanes[2], picture.m_yuv.m_pitches[2], sourceV, chromaWidth, chromaHeight);
}

/** As the vector unit packs a color: 0 to 1 becomes 0 to 255, rounded to nearest. */
static uint32_t PackUnit(float value) {
    if (!(value > 0.0f)) {
        return 0;
    }
    return value >= 1.0f ? 255 : static_cast<uint32_t>(std::nearbyint(value * 255.0));
}

/** The original does this with the vector unit, one pixel at a time. */
static uint32_t YuvToRgb(uint8_t y, uint8_t u, uint8_t v) {
    constexpr float kByteToUnit = 8421505.0f / 2147483648.0f;    // 1 / 255, from the constant @ 0x82065DD0
    constexpr float kRedFromV = 1.37082422f;                     // @ 0x820093F0
    constexpr float kGreenFromU = -0.337796867f;                 // @ 0x820093EC
    constexpr float kGreenFromV = -0.698558569f;                 // @ 0x820093E8
    constexpr float kBlueFromU = 1.73159373f;                    // @ 0x820093E4

    const float luma = static_cast<float>(y) * kByteToUnit;
    const float chromaU = static_cast<float>(u) * kByteToUnit - 0.5f;
    const float chromaV = static_cast<float>(v) * kByteToUnit - 0.5f;
    const float red = luma + chromaV * kRedFromV;
    const float green = luma + (chromaU * kGreenFromU + chromaV * kGreenFromV);
    const float blue = luma + chromaU * kBlueFromU;
    return PackUnit(red) << 16 | PackUnit(green) << 8 | PackUnit(blue);
}

static void ConvertToRgb(const CCalPicture& picture, const uint8_t* source, uint32_t width, uint32_t height) {
    const uint8_t* const sourceU = source + width * height;
    const uint8_t* const sourceV = sourceU + width * height / 4;
    const uint32_t gap = picture.m_rgb.m_pitch / 4 - width;    // pixels
    uint32_t* target = picture.m_rgb.m_pPixels;
    for (uint32_t row = 0; row < height; ++row) {
        const uint32_t chromaRow = row / 2 * (width / 2);
        for (uint32_t column = 0; column < width; ++column) {
            const uint32_t chroma = chromaRow + column / 2;
            *target++ = YuvToRgb(*source++, sourceU[chroma], sourceV[chroma]);
        }
        target += gap;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Steps
// ─────────────────────────────────────────────────────────────────────────────

/** Starts the threads that decode. Part of Step. */
static int32_t StartFilling(CCalMoviePlayer* player, bool isIntoPicture) {
    const int32_t result = player->PreparePlayback();
    if (result < 0) {
        return result;
    }

    CCalStreamInput* input = nullptr;
    player->m_pChannel->GetInputs(nullptr, &input, nullptr);
    CCalVideoFormat* format = nullptr;
    input->GetFormat(&format);
    player->m_width = format->m_width;
    player->m_height = format->m_height;
    if (input != nullptr) {
        input->Release();
    }

    if (!isIntoPicture && (player->m_pOutput3Callback != nullptr || player->m_pOutput4Callback != nullptr)) {
        CCalStreamOutput* output = nullptr;
        player->m_pChannel->GetOutputs(nullptr, &output, nullptr);
        output->SetCallback(3, player->m_pOutput3Callback, player->m_pOutput3Context);
        output->SetCallback(4, player->m_pOutput4Callback, player->m_pOutput4Context);
        if (output != nullptr) {
            output->Release();
        }
    }

    player->Lock();
    player->SignalEvent7();
    player->SetAudioState(kCalStreamStarting);
    player->SetVideoState(kCalStreamStarting);
    sysIpcHandle_Release(player->m_hFillAudioThread);
    sysIpcHandle_Release(player->m_hFillVideoThread);
    player->m_bAudioRenderHeld = 1;
    player->Unlock();
    return result;
}

/** The sound starts with the first frame. Part of Step. */
static void ReleaseAudio(CCalMoviePlayer* player) {
    if (player->m_bAudioRenderHeld != 0) {
        sysIpcHandle_Release(player->m_hRenderAudioThread);
        player->m_bAudioRenderHeld = 0;
    }
}

/** Part of Step. */
static int32_t RenderToOutput(CCalMoviePlayer* player, CCalSample* sample) {
    CCalStreamOutput* output = nullptr;
    player->m_pChannel->GetOutputs(nullptr, &output, nullptr);
    output->SetSample(sample);
    while (output->RenderWholeFrame() == kResultPending) {
        player->WaitForEvent3();
    }
    const int32_t result = output->vfn_15();
    if (output != nullptr) {
        output->Release();
    }
    return result;
}

/** CCalMoviePlayer::StepIntoPicture @ 0x8248E418 | size: 0x1C */
int32_t CCalMoviePlayer::StepIntoPicture(CCalPicture* picture) {
    return Step(picture->m_playFlags, &picture->m_milliseconds, picture);
}

/** CCalMoviePlayer::StepIntoOutput @ 0x8248E438 | size: 0x14 */
int32_t CCalMoviePlayer::StepIntoOutput(uint32_t playFlags, int32_t* outMilliseconds) {
    return Step(playFlags, outMilliseconds, nullptr);
}

/** CCalMoviePlayer::Step @ 0x8248FF40 | size: 0xAD8 */
int32_t CCalMoviePlayer::Step(uint32_t playFlags, int32_t* outMilliseconds, CCalPicture* picture) {
    constexpr int32_t kPausedMilliseconds = 33;
    constexpr int32_t kSpareMilliseconds = 5;                // for the caller

    m_playFlags = playFlags;

    CCalSampleQueue* queue = nullptr;
    CCalSample* sample = nullptr;
    uint32_t requests;
    uint32_t size;
    bool isRestarted = false;
    for (;;) {
        if (GetVideoState() == kCalStreamIdle || GetVideoState() == kCalStreamStopped || isRestarted) {
            const int32_t result = StartFilling(this, picture != nullptr);
            if (result < 0) {
                return result;
            }
        }

        requests = GetVideoRequests();
        if ((requests & (kCalRequestStop | kCalRequestTerminate)) != 0) {
            SetVideoState(kCalStreamStopped);
            ReleaseAudio(this);
            return kResultEndOfMovie;
        }
        SetVideoState((requests & kCalRequestPause) != 0 ? kCalStreamPaused : kCalStreamPlaying);

        m_pChannel->GetQueues(nullptr, &queue, nullptr);
        while (queue->GetFilledCount() == 0) {
            if ((GetPlayFlags() & kCalPlayNoFrameWait) != 0) {
                queue->Release();
                return kResultNoFrameYet;
            }
            WaitForEvent3();
        }

        sample = queue->PeekReadSample();
        size = sample->GetSize();
        sample->MoveTo(CCalSample::kSampleBegin);
        if (size != 0) {
            break;
        }

        // The end of the movie.
        if ((GetPlayFlags() & kCalPlayLoop) == 0) {
            SetVideoState(kCalStreamStopped);
            ReleaseAudio(this);
            sample->Release();
            queue->Release();
            return kResultEndOfMovie;
        }
        sample->Release();
        if (queue != nullptr) {
            queue->Release();
            queue = nullptr;
        }
        isRestarted = true;
    }

    const uint32_t payload = size - CCalSample::kSampleHeaderSize;
    const int64_t timestamp = *static_cast<const int64_t*>(sample->GetData());
    int32_t result = sample->Skip(CCalSample::kSampleHeaderSize);

    if (picture == nullptr) {
        result = RenderToOutput(this, sample);
    } else if (picture->m_format == CCalPicture::kPlanarYuv || picture->m_format == CCalPicture::kRgb32) {
        if (m_width % 2 != 0 || m_height % 2 != 0) {
            ReleaseAudio(this);
            sample->Release();
            queue->Release();
            return kResultNotImplemented;
        }
        const uint8_t* const data = static_cast<const uint8_t*>(sample->GetData());
        if (picture->m_format == CCalPicture::kPlanarYuv) {
            CopyToPlanes(*picture, data, m_width, m_height);
        } else {
            ConvertToRgb(*picture, data, m_width, m_height);
        }
    }

    int32_t milliseconds;
    if ((requests & kCalRequestPause) != 0) {
        milliseconds = kPausedMilliseconds;
        result = sample->Skip(payload);
    } else {
        queue->AdvanceRead();
        PresentNow(timestamp, &milliseconds);
        SignalEvent1();
    }

    if ((GetPlayFlags() & kCalPlayNoFrameWait) == 0 && milliseconds > kSpareMilliseconds) {
        Sleep(milliseconds - kSpareMilliseconds);
        milliseconds = 0;
    }
    if (outMilliseconds != nullptr) {
        *outMilliseconds = milliseconds;
    }
    if (m_pVideoDrainCallback != nullptr) {
        reinterpret_cast<CCalVideoDrainCallback>(m_pVideoDrainCallback)(m_pVideoDrainContext);
    }
    sample->Release();
    queue->Release();
    return result;
}
