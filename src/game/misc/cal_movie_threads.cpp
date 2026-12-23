/**
 * cal_movie_threads.cpp — CCalMoviePlayer worker threads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * All four workers are created suspended. Play() resumes them for one pass over
 * the channel; at the end of the pass each signals its "parked" event and
 * suspends itself. They leave for good once their stream has the terminate
 * request.
 */

#include "cal_movie_player.hpp"

#include "rage/audio/xaudio_api.hpp"

extern "C" {
void Sleep(int milliseconds);                                                       // @ 0x82566C80
uint32_t sysIpcThread_Suspend(void* threadHandle) __asm__("_SuspendThread");                      // @ 0x8242B850
uint32_t sysThread_WaitTimeout(void* handle, uint32_t milliseconds) __asm__("_sysThread_WaitTimeout");  // @ 0x8242C3B8
void sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");                       // @ 0x82566F10
void sysIpcHandle_Release(void* handle) __asm__("_ResumeThread");                                // @ 0x82566F48 - resumes a thread
void* sysThread_Create(void* attributes, uint32_t stackSize, uint32_t (*entry)(void*),
                       void* ctx, uint32_t flags, uint32_t* outId) __asm__("_CreateThread");   // @ 0x82566F88
int XSetThreadProcessor(void* threadHandle, uint32_t processor);                          // @ 0x8242B8A8
void grcDevice_Release(void* device) __asm__("_rage_EAD8");                                 // @ 0x8235EAD8
void grcDevice_Present(void* device) __asm__("_grc_BDC0");                                  // @ 0x8235BDC0
}

static const int32_t kResultPending = static_cast<int32_t>(0x8000000A);  // E_PENDING
static const uint32_t kWaitTimeout = 258;                                // WAIT_TIMEOUT
static const uint32_t kThreadStackSize = 0x10000;
static const uint32_t kCreateSuspended = 4;

typedef void (*CCalVideoDrainCallback)(void* ctx);

static void AtomicAdd(int32_t& value, int32_t amount) {
    __atomic_add_fetch(&value, amount, __ATOMIC_SEQ_CST);
}

// ─────────────────────────────────────────────────────────────────────────────
// Thread entry points and output callbacks
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x8248EC88 | size: 0x30 */
static uint32_t FillAudioEntry(void* player) {
    static_cast<CCalMoviePlayer*>(player)->FillAudioThread();
    return 0;
}

/** @ 0x8248ECB8 | size: 0x30 */
static uint32_t FillVideoEntry(void* player) {
    static_cast<CCalMoviePlayer*>(player)->FillVideoThread();
    return 0;
}

/** @ 0x8248ECE8 | size: 0x30 */
static uint32_t RenderAudioEntry(void* player) {
    static_cast<CCalMoviePlayer*>(player)->RenderAudioThread();
    return 0;
}

/** @ 0x8248ED18 | size: 0x30 */
static uint32_t RenderVideoEntry(void* player) {
    static_cast<CCalMoviePlayer*>(player)->RenderVideoThread();
    return 0;
}

/** @ 0x8248EC68 | size: 0x10 */
static void AudioSampleDoneCallback(void* player) {
    static_cast<CCalMoviePlayer*>(player)->OnAudioSampleDone();
}

/** @ 0x8248EC78 | size: 0x10 */
static void VideoSampleDoneCallback(void* player) {
    static_cast<CCalMoviePlayer*>(player)->OnVideoSampleDone();
}

// ─────────────────────────────────────────────────────────────────────────────
// Stream outputs
// ─────────────────────────────────────────────────────────────────────────────

/** CCalStreamOutput::GetUnk38 @ 0x82483AD8 | size: 0x48 — the caller owns the added reference. */
int32_t CCalStreamOutput::GetUnk38(void** outObject) {
    rage::xaudAddRefVoice(static_cast<rage::xaudVoice*>(m_pUnk38));
    *outObject = m_pUnk38;
    return 0;
}

/**
 * CCalStreamOutput::RenderWholeFrame @ 0x82483F00 | size: 0x28
 *
 * Renders one frame's worth of data: 12 bits per pixel.
 */
int32_t CCalStreamOutput::RenderWholeFrame() {
    const uint32_t pixels = static_cast<uint32_t>(m_width) * static_cast<uint32_t>(m_height);
    return Render(pixels * 12 / 8);
}

// ─────────────────────────────────────────────────────────────────────────────
// Start-up and shutdown
// ─────────────────────────────────────────────────────────────────────────────

static void InitializeEvent(CCalEvent& event, uint8_t type, int32_t signalState) {
    event.m_type = type;
    event.m_signalState = signalState;
    event.m_pWaitListNext = &event.m_pWaitListNext;
    event.m_pWaitListPrev = &event.m_pWaitListNext;
}

/**
 * CCalMoviePlayer::Initialize @ 0x8248F758 | size: 0x2F0
 *
 * Shuts down any previous session, then creates the events and the suspended
 * worker threads and takes the device and channel from params. Shuts down again
 * and returns the error if any step fails.
 */
int32_t CCalMoviePlayer::Initialize(const CCalPlayerParams* params) {
    int32_t result = Shutdown();
    if (result >= 0) {
        for (int i = 0; i < 4; ++i) {
            InitializeEvent(m_events[i], 1, 0);
        }
        for (int i = 4; i < 8; ++i) {
            InitializeEvent(m_events[i], 0, 1);
        }

        struct Worker {
            void** m_ppHandle;
            uint32_t (*m_pEntry)(void*);
        };
        const Worker workers[4] = {
            {&m_hFillAudioThread, FillAudioEntry},
            {&m_hFillVideoThread, FillVideoEntry},
            {&m_hRenderAudioThread, RenderAudioEntry},
            {&m_hRenderVideoThread, RenderVideoEntry},
        };
        for (const Worker& worker : workers) {
            *worker.m_ppHandle =
                sysThread_Create(nullptr, kThreadStackSize, worker.m_pEntry, this, kCreateSuspended, nullptr);
            if (*worker.m_ppHandle == nullptr) {
                result = GetLastErrorAsResult();
            }
            if (result < 0) {
                break;
            }
        }
    }

    if (result >= 0) {
        uint32_t fillAudio = 3;
        uint32_t fillVideo = 1;
        uint32_t renderAudio = 3;
        uint32_t renderVideo = 2;
        if (params->m_bUseProcessors != 0) {
            fillAudio = params->m_fillAudioProcessor;
            fillVideo = params->m_fillVideoProcessor;
            renderAudio = params->m_renderAudioProcessor;
            renderVideo = params->m_renderVideoProcessor;
        }
        XSetThreadProcessor(m_hFillVideoThread, fillVideo);
        XSetThreadProcessor(m_hRenderVideoThread, renderVideo);
        XSetThreadProcessor(m_hFillAudioThread, fillAudio);
        XSetThreadProcessor(m_hRenderAudioThread, renderAudio);

        result = SetDevice(params->m_pDevice);
        if (result >= 0) {
            result = SetChannel(params->m_pChannel);
        }
    }

    if (result < 0) {
        Shutdown();
    }
    return result;
}

/**
 * CCalMoviePlayer::Shutdown @ 0x8248FA48 | size: 0x284
 *
 * Ends the worker threads, releases the device and channel, and clears all
 * members. Always returns 0. A worker may be suspended or waiting, so each is
 * resumed and signalled every millisecond until its handle is signalled.
 */
int32_t CCalMoviePlayer::Shutdown() {
    SetAudioRequests(kCalRequestTerminate);
    SetVideoRequests(kCalRequestTerminate);

    if (GetAudioState() != kCalStreamIdle || GetVideoState() != kCalStreamIdle) {
        Stop();
        if (m_hFillAudioThread != nullptr) {
            sysIpcHandle_Release(m_hFillAudioThread);
            WaitForEvent4();
        }
        if (m_hFillVideoThread != nullptr) {
            sysIpcHandle_Release(m_hFillVideoThread);
            WaitForEvent5();
        }
        if (m_hRenderAudioThread != nullptr) {
            sysIpcHandle_Release(m_hRenderAudioThread);
            WaitForEvent6();
        }
        if (m_hRenderVideoThread != nullptr) {
            sysIpcHandle_Release(m_hRenderVideoThread);
            WaitForEvent7();
        }
    }

    if (m_hFillAudioThread != nullptr) {
        do {
            sysIpcHandle_Release(m_hFillAudioThread);
            SignalEvent0();
        } while (sysThread_WaitTimeout(m_hFillAudioThread, 1) == kWaitTimeout);
        sysIpcHandle_Close(m_hFillAudioThread);
        m_hFillAudioThread = nullptr;
    }
    if (m_hFillVideoThread != nullptr) {
        do {
            sysIpcHandle_Release(m_hFillVideoThread);
            SignalEvent1();
        } while (sysThread_WaitTimeout(m_hFillVideoThread, 1) == kWaitTimeout);
        sysIpcHandle_Close(m_hFillVideoThread);
        m_hFillVideoThread = nullptr;
    }
    if (m_hRenderAudioThread != nullptr) {
        do {
            sysIpcHandle_Release(m_hRenderAudioThread);
            SignalEvent2();
        } while (sysThread_WaitTimeout(m_hRenderAudioThread, 1) == kWaitTimeout);
        sysIpcHandle_Close(m_hRenderAudioThread);
        m_hRenderAudioThread = nullptr;
    }
    if (m_hRenderVideoThread != nullptr) {
        do {
            sysIpcHandle_Release(m_hRenderVideoThread);
            SignalEvent3();
        } while (sysThread_WaitTimeout(m_hRenderVideoThread, 1) == kWaitTimeout);
        sysIpcHandle_Close(m_hRenderVideoThread);
        m_hRenderVideoThread = nullptr;
    }

    if (m_pDevice != nullptr) {
        grcDevice_Release(m_pDevice);
        m_pDevice = nullptr;
    }
    if (m_pChannel != nullptr) {
        m_pChannel->Release();
        m_pChannel = nullptr;
    }
    ResetMembers();
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Fill threads
// ─────────────────────────────────────────────────────────────────────────────

/**
 * CCalMoviePlayer::FillAudioThread @ 0x8248F268 | size: 0x278
 *
 * Reads from the audio input into the queue until the input ends or a stop is
 * requested. A sample stays in use while the output plays it, so there is room
 * only when the queue has more free entries than samples in flight.
 */
void CCalMoviePlayer::FillAudioThread() {
    while ((GetAudioRequests() & kCalRequestTerminate) == 0) {
        CCalStreamInput* input = nullptr;
        m_pChannel->GetInputs(&input, nullptr, nullptr);
        if (input != nullptr) {
            CCalSampleQueue* queue = nullptr;
            m_pChannel->GetQueues(&queue, nullptr, nullptr);

            while ((GetAudioRequests() & (kCalRequestStop | kCalRequestTerminate)) == 0) {
                if (queue->GetFreeCount() <= static_cast<uint32_t>(m_audioInFlight)) {
                    WaitForEvent0();
                    continue;
                }

                CCalSample* sample = queue->PeekWriteSample();
                sample->MoveTo(CCalSample::kSampleBegin);
                input->SetSample(sample);
                uint32_t bytesRead = 0;
                if (input->Read(sample->GetCapacity() - CCalSample::kSampleHeaderSize, &bytesRead) < 0) {
                    Stop();
                }
                sample->Release();
                queue->AdvanceWrite();
                SignalEvent2();
                if (bytesRead == 0) {
                    break;
                }
            }

            input->vfn_20();
            input->Release();
            if (queue != nullptr) {
                queue->Release();
            }
        }

        if ((GetAudioRequests() & kCalRequestTerminate) != 0) {
            break;
        }
        SignalEvent4();
        sysIpcThread_Suspend(m_hFillAudioThread);
    }
    SignalEvent4();
}

/**
 * CCalMoviePlayer::FillVideoThread @ 0x8248F4E0 | size: 0x278
 *
 * The video counterpart of FillAudioThread.
 */
void CCalMoviePlayer::FillVideoThread() {
    while ((GetVideoRequests() & kCalRequestTerminate) == 0) {
        CCalStreamInput* input = nullptr;
        m_pChannel->GetInputs(nullptr, &input, nullptr);
        if (input != nullptr) {
            CCalSampleQueue* queue = nullptr;
            m_pChannel->GetQueues(nullptr, &queue, nullptr);

            while ((GetVideoRequests() & (kCalRequestStop | kCalRequestTerminate)) == 0) {
                if (queue->GetFreeCount() <= static_cast<uint32_t>(m_videoInFlight)) {
                    WaitForEvent1();
                    continue;
                }

                CCalSample* sample = queue->PeekWriteSample();
                sample->MoveTo(CCalSample::kSampleBegin);
                input->SetSample(sample);
                uint32_t bytesRead = 0;
                if (input->Read(sample->GetCapacity() - CCalSample::kSampleHeaderSize, &bytesRead) < 0) {
                    Stop();
                }
                sample->Release();
                queue->AdvanceWrite();
                SignalEvent3();
                if (bytesRead == 0) {
                    break;
                }
            }

            input->vfn_20();
            input->Release();
            if (queue != nullptr) {
                queue->Release();
            }
        }

        if ((GetVideoRequests() & kCalRequestTerminate) != 0) {
            break;
        }
        SignalEvent5();
        sysIpcThread_Suspend(m_hFillVideoThread);
    }
    SignalEvent5();
}

// ─────────────────────────────────────────────────────────────────────────────
// Audio rendering
// ─────────────────────────────────────────────────────────────────────────────

/**
 * CCalMoviePlayer::OnAudioSampleDone @ 0x82490A18 | size: 0x12C
 *
 * Called by the audio output when a sample has finished playing. Passes the
 * sample's timestamp to the channel's clock and wakes both audio threads.
 */
void CCalMoviePlayer::OnAudioSampleDone() {
    CCalSampleQueue* queue = nullptr;
    m_pChannel->GetQueues(&queue, nullptr, nullptr);
    const uint32_t capacity = queue->m_capacity;

    CCalSample* sample = queue->GetSample(m_audioDoneIndex);
    sample->MoveTo(CCalSample::kSampleBegin);
    const int64_t timestamp = *static_cast<const int64_t*>(sample->GetData());
    sample->Release();
    if (queue != nullptr) {
        queue->Release();
    }

    AtomicAdd(m_audioInFlight, -1);
    if (++m_audioDoneIndex >= capacity) {
        m_audioDoneIndex = 0;
    }

    m_pChannel->OnAudioTimestamp(timestamp);
    SignalEvent0();
    SignalEvent2();
}

/**
 * Plays queued audio samples until a stop is requested or an empty sample marks
 * the end of the stream. Part of RenderAudioThread.
 */
static void RenderAudioSamples(CCalMoviePlayer* player, CCalStreamOutput* output, CCalSampleQueue* queue) {
    for (;;) {
        const uint32_t requests = player->GetAudioRequests();
        if ((requests & (kCalRequestStop | kCalRequestTerminate)) != 0) {
            player->SetAudioState(kCalStreamStopping);
            output->vfn_21(4);
            return;
        }
        if ((requests & kCalRequestPause) != 0) {
            if (player->GetAudioState() != kCalStreamPaused) {
                player->SetAudioState(kCalStreamPausing);
                output->vfn_21(3);
                player->SetAudioState(kCalStreamPaused);
            }
            player->WaitForEvent2();
            continue;
        }

        player->SetAudioState(kCalStreamPlaying);
        if (queue->GetFilledCount() == 0) {
            player->WaitForEvent2();
            continue;
        }

        CCalSample* sample = queue->PeekReadSample();
        const uint32_t size = sample->GetSize();
        if (size == 0) {
            sample->Release();
            return;
        }

        const uint32_t payload = size - CCalSample::kSampleHeaderSize;
        sample->MoveTo(CCalSample::kSampleBegin);
        AtomicAdd(player->m_audioInFlight, 1);
        output->SetSample(sample);
        sample->Skip(CCalSample::kSampleHeaderSize);
        const int32_t result = output->Render(payload);
        if (result >= 0) {
            queue->AdvanceRead();
        } else if (result == kResultPending) {
            sample->Skip(payload);
            AtomicAdd(player->m_audioInFlight, -1);
            player->WaitForEvent2();
        }
        sample->Release();
    }
}

/** CCalMoviePlayer::RenderAudioThread @ 0x82490B48 | size: 0x460 */
void CCalMoviePlayer::RenderAudioThread() {
    while ((GetAudioRequests() & kCalRequestTerminate) == 0) {
        CCalStreamOutput* output = nullptr;
        m_pChannel->GetOutputs(&output, nullptr, nullptr);
        if (output != nullptr) {
            CCalSampleQueue* queue = nullptr;
            m_pChannel->GetQueues(&queue, nullptr, nullptr);
            output->SetCallback(1, reinterpret_cast<void*>(AudioSampleDoneCallback), this);

            RenderAudioSamples(this, output, queue);

            if (GetAudioState() != kCalStreamStopping) {
                SetAudioState(kCalStreamStopping);
                output->vfn_21(2);
            }
            output->vfn_15();
            output->Release();
            if (queue != nullptr) {
                queue->Release();
            }
        }

        WaitForEvent4();
        if ((GetAudioRequests() & kCalRequestTerminate) != 0) {
            break;
        }
        SetAudioState(kCalStreamStopped);
        SignalEvent6();
        sysIpcThread_Suspend(m_hRenderAudioThread);
    }
    SetAudioState(kCalStreamTerminated);
    SignalEvent6();
}

// ─────────────────────────────────────────────────────────────────────────────
// Video rendering
// ─────────────────────────────────────────────────────────────────────────────

/**
 * CCalMoviePlayer::OnVideoSampleDone @ 0x8248F1E0 | size: 0x84
 *
 * Called by the video output when it has finished with a sample.
 */
void CCalMoviePlayer::OnVideoSampleDone() {
    AtomicAdd(m_videoInFlight, -1);
    m_pChannel->CountVideoSampleDone();
    SignalEvent1();
    SignalEvent3();
}

// Reports rendered samples to the drain callback until no more than `remaining`
// are outstanding. Both limits are read afresh each time round.
static void DrainVideoSamples(CCalMoviePlayer* player, const int32_t* remaining) {
    if (player->m_pVideoDrainCallback == nullptr) {
        return;
    }
    while (static_cast<uint32_t>(__atomic_load_n(&player->m_videoDrainPending, __ATOMIC_SEQ_CST)) >
           static_cast<uint32_t>(remaining != nullptr ? __atomic_load_n(remaining, __ATOMIC_SEQ_CST) : 0)) {
        reinterpret_cast<CCalVideoDrainCallback>(player->m_pVideoDrainCallback)(player->m_pVideoDrainContext);
        AtomicAdd(player->m_videoDrainPending, -1);
    }
}

/**
 * Draws queued video samples until a stop is requested or an empty sample marks
 * the end of the stream. While paused it keeps drawing the current sample.
 * Part of RenderVideoThread.
 */
static void RenderVideoSamples(CCalMoviePlayer* player, CCalStreamOutput* output, CCalSampleQueue* queue) {
    for (;;) {
        DrainVideoSamples(player, &player->m_videoInFlight);

        const uint32_t requests = player->GetVideoRequests();
        if ((requests & (kCalRequestStop | kCalRequestTerminate)) != 0) {
            player->SetVideoState(kCalStreamStopping);
            output->vfn_21(4);
            return;
        }
        player->SetVideoState((requests & kCalRequestPause) != 0 ? kCalStreamPaused : kCalStreamPlaying);

        if (queue->GetFilledCount() == 0) {
            player->WaitForEvent3();
            continue;
        }

        CCalSample* sample = queue->PeekReadSample();
        const uint32_t size = sample->GetSize();
        if (size == 0) {
            sample->Release();
            return;
        }

        const uint32_t payload = size - CCalSample::kSampleHeaderSize;
        sample->MoveTo(CCalSample::kSampleBegin);
        const int64_t timestamp = *static_cast<const int64_t*>(sample->GetData());
        AtomicAdd(player->m_videoInFlight, 1);
        output->SetSample(sample);
        sample->Skip(CCalSample::kSampleHeaderSize);
        grcDevice_Clear(player->m_pDevice, 0, nullptr, 0xF, 0, 0.0f, 0, 0);
        const int32_t result = output->Render(payload);
        if (result >= 0) {
            AtomicAdd(player->m_videoDrainPending, 1);
            if (player->GetVideoState() == kCalStreamPaused) {
                sample->Skip(payload);
                Sleep(33);
            } else {
                queue->AdvanceRead();
                player->PresentAt(timestamp);
            }
            grcDevice_Present(player->m_pDevice);
        } else if (result == kResultPending) {
            sample->Skip(payload);
            AtomicAdd(player->m_videoInFlight, -1);
            player->WaitForEvent3();
        }
        sample->Release();
    }
}

/**
 * CCalMoviePlayer::RenderVideoThread @ 0x82490FA8 | size: 0x61C
 *
 * If there is no video at all, or no frame was ever shown, this thread releases
 * the held render-audio thread itself.
 */
void CCalMoviePlayer::RenderVideoThread() {
    while ((GetVideoRequests() & kCalRequestTerminate) == 0) {
        CCalStreamOutput* output = nullptr;
        m_pChannel->GetOutputs(nullptr, &output, nullptr);
        if (output == nullptr) {
            sysIpcHandle_Release(m_hRenderAudioThread);
            m_bAudioRenderHeld = 0;
        } else {
            CCalSampleQueue* queue = nullptr;
            m_pChannel->GetQueues(nullptr, &queue, nullptr);
            output->SetCallback(1, reinterpret_cast<void*>(VideoSampleDoneCallback), this);
            if (m_pOutput3Callback != nullptr) {
                output->SetCallback(3, m_pOutput3Callback, m_pOutput3Context);
            }
            if (m_pOutput4Callback != nullptr) {
                output->SetCallback(4, m_pOutput4Callback, m_pOutput4Context);
            }
            grcDevice_AcquireThreadOwnership(m_pDevice);

            RenderVideoSamples(this, output, queue);

            if (m_bAudioRenderHeld != 0) {
                sysIpcHandle_Release(m_hRenderAudioThread);
                m_bAudioRenderHeld = 0;
            }
            if (GetVideoState() != kCalStreamStopping) {
                SetVideoState(kCalStreamStopping);
                output->vfn_21(2);
            }
            DrainVideoSamples(this, nullptr);
            grcDevice_ReleaseThreadOwnership(m_pDevice);
            output->vfn_15();
            output->Release();
            if (queue != nullptr) {
                queue->Release();
            }
        }

        WaitForEvent5();
        if ((GetVideoRequests() & kCalRequestTerminate) != 0) {
            break;
        }
        SetVideoState(kCalStreamStopped);
        SignalEvent7();
        sysIpcThread_Suspend(m_hRenderVideoThread);
    }
    SetVideoState(kCalStreamTerminated);
    SignalEvent7();
}
