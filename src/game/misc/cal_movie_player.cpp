/**
 * cal_movie_player.cpp — CCalMoviePlayer construction, control and state
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The worker threads and their start-up and shutdown are in
 * cal_movie_threads.cpp. Not decompiled: slot 19 @ 0x8248FF40.
 */

#include "cal_movie_player.hpp"

extern "C" void DbgPrint(const char* format, ...);                             // @ 0x82585DCC
extern "C" void pg_SleepYield(int milliseconds);                               // @ 0x82566C80
extern "C" void sysIpcHandle_Release(void* handle) __asm__("_pg_6F48");        // @ 0x82566F48 - resumes a thread
extern "C" void grcDevice_Release(void* device) __asm__("_rage_EAD8");         // @ 0x8235EAD8

static const int32_t kResultFail = static_cast<int32_t>(0x80004005);            // E_FAIL
static const int32_t kResultNotImplemented = static_cast<int32_t>(0x80004001);  // E_NOTIMPL

typedef void (*CCalStateChangeCallback)(void* ctx, int32_t state);

// ─────────────────────────────────────────────────────────────────────────────
// Construction
// ─────────────────────────────────────────────────────────────────────────────

/** CCalMoviePlayer::CCalMoviePlayer @ 0x8248ED48 | size: 0x40 */
CCalMoviePlayer::CCalMoviePlayer() {
    CCalMoviePlayer::ResetMembers();
}

/**
 * CCalMoviePlayer::~CCalMoviePlayer @ 0x824915C8 | size: 0x40
 *
 * The deleting destructor @ 0x82491608 is this plus freeing the object.
 */
CCalMoviePlayer::~CCalMoviePlayer() {
    CCalMoviePlayer::Shutdown();
}

/** CCalMoviePlayerDerived::CCalMoviePlayerDerived @ 0x82487200 | size: 0x3C */
CCalMoviePlayerDerived::CCalMoviePlayerDerived() {}

/** CCalMoviePlayerDerived::~CCalMoviePlayerDerived @ 0x82487240 | size: 0x64 (deleting destructor) */
CCalMoviePlayerDerived::~CCalMoviePlayerDerived() {}

/**
 * CCalMoviePlayer::ResetMembers @ 0x8248E0E8 | size: 0xF4
 *
 * Clears every member after the base class, then marks both streams idle.
 */
void CCalMoviePlayer::ResetMembers() {
    m_pChannel = nullptr;
    m_pDevice = nullptr;
    m_pOutput3Callback = nullptr;
    m_pOutput4Callback = nullptr;
    m_pVideoDrainCallback = nullptr;
    m_pStateChangeCallback = nullptr;
    m_pOutput3Context = nullptr;
    m_pOutput4Context = nullptr;
    m_pVideoDrainContext = nullptr;
    m_pStateChangeContext = nullptr;
    for (CCalEvent& event : m_events) {
        event = CCalEvent();
    }
    m_audioState = kCalStreamIdle;
    m_videoState = kCalStreamIdle;
    m_playFlags = 0;
    m_audioRequests = 0;
    m_videoRequests = 0;
    m_unkE8 = 0;
    m_unkEC = 0;
    m_bAudioRenderHeld = 1;
    m_audioInFlight = 0;
    m_videoInFlight = 0;
    m_videoDrainPending = 0;
    m_audioDoneIndex = 0;
    m_hFillAudioThread = nullptr;
    m_hFillVideoThread = nullptr;
    m_hRenderAudioThread = nullptr;
    m_hRenderVideoThread = nullptr;
}

// ─────────────────────────────────────────────────────────────────────────────
// Set-up
// ─────────────────────────────────────────────────────────────────────────────

/** CCalMoviePlayer::InitializeWithChannel @ 0x8248E278 | size: 0x54 */
int32_t CCalMoviePlayer::InitializeWithChannel(void* device, CCalChannel* channel) {
    CCalPlayerParams params = {};
    params.m_pDevice = device;
    params.m_pChannel = channel;
    return Initialize(&params);
}

/** CCalMoviePlayer::InitializeWithDevice @ 0x8248E228 | size: 0x50 */
int32_t CCalMoviePlayer::InitializeWithDevice(void* device) {
    CCalPlayerParams params = {};
    params.m_pDevice = device;
    return Initialize(&params);
}

/** CCalMoviePlayer::InitializeDefault @ 0x8248E1E0 | size: 0x48 */
int32_t CCalMoviePlayer::InitializeDefault() {
    CCalPlayerParams params = {};
    return Initialize(&params);
}

/**
 * CCalMoviePlayer::SetCallback @ 0x8248E2E8 | size: 0xAC
 *
 * Any type other than 1, 2 and 4 sets the type 3 callback.
 */
int32_t CCalMoviePlayer::SetCallback(uint32_t type, void* callback, void* ctx) {
    Lock();
    switch (type) {
    case kCalCallbackVideoDrain:
        m_pVideoDrainCallback = callback;
        m_pVideoDrainContext = ctx;
        break;
    case kCalCallbackStateChange:
        m_pStateChangeCallback = callback;
        m_pStateChangeContext = ctx;
        break;
    case kCalCallbackOutput4:
        m_pOutput4Callback = callback;
        m_pOutput4Context = ctx;
        break;
    default:
        m_pOutput3Callback = callback;
        m_pOutput3Context = ctx;
        break;
    }
    Unlock();
    return 0;
}

/** CCalMoviePlayer::SetCallbackForSelf @ 0x8248E2D0 | size: 0x14 — the player itself is the context. */
int32_t CCalMoviePlayer::SetCallbackForSelf(uint32_t type, void* callback) {
    return SetCallback(type, callback, this);
}

/** CCalMoviePlayer::SetDevice @ 0x8248FCF0 | size: 0x64 */
int32_t CCalMoviePlayer::SetDevice(void* device) {
    if (device != nullptr) {
        grcDevice_AddRef(device);
    }
    if (m_pDevice != nullptr) {
        grcDevice_Release(m_pDevice);
        m_pDevice = nullptr;
    }
    m_pDevice = device;
    return 0;
}

/** CCalMoviePlayer::SetChannel @ 0x8248E398 | size: 0x7C */
int32_t CCalMoviePlayer::SetChannel(CCalChannel* channel) {
    if (channel != nullptr) {
        channel->AddRef();
    }
    if (m_pChannel != nullptr) {
        m_pChannel->Release();
        m_pChannel = nullptr;
    }
    m_pChannel = channel;
    return 0;
}

/** CCalMoviePlayer::vfn_18 @ 0x8248E418 | size: 0x1C — unpacks args for slot 19. */
int32_t CCalMoviePlayer::vfn_18(const void* args) {
    const uint32_t playFlags = static_cast<const uint32_t*>(args)[1];
    return vfn_19(playFlags, static_cast<const uint8_t*>(args) + 8, args);
}

/** CCalMoviePlayer::vfn_20 @ 0x8248E438 | size: 0x14 */
int32_t CCalMoviePlayer::vfn_20(uint32_t playFlags, const void* arg1) {
    return vfn_19(playFlags, arg1, nullptr);
}

/**
 * CCalMoviePlayer::GetChannel @ 0x8248E868 | size: 0x60
 *
 * Adds a reference that the caller must release.
 */
int32_t CCalMoviePlayer::GetChannel(CCalChannel** outChannel) {
    if (m_pChannel != nullptr) {
        m_pChannel->AddRef();
    }
    *outChannel = m_pChannel;
    return 0;
}

/**
 * CCalMoviePlayer::GetAudioOutputObject @ 0x8248E8C8 | size: 0x9C
 *
 * Stores null if the channel has no audio output.
 */
int32_t CCalMoviePlayer::GetAudioOutputObject(void** outObject) {
    CCalStreamOutput* output = nullptr;
    const int32_t channelResult = m_pChannel->GetOutputs(&output, nullptr, nullptr);
    if (output == nullptr) {
        *outObject = nullptr;
        return channelResult;
    }
    const int32_t result = output->GetUnk38(outObject);
    output->Release();
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Playback control
// ─────────────────────────────────────────────────────────────────────────────

/**
 * CCalMoviePlayer::PreparePlayback @ 0x8248E968 | size: 0x1D4
 *
 * Stops and rewinds unless both streams are idle, then clears all requests and
 * counters and marks both streams as starting.
 */
int32_t CCalMoviePlayer::PreparePlayback() {
    int32_t result = 0;

    if (GetAudioState() != kCalStreamIdle || GetVideoState() != kCalStreamIdle) {
        Stop();
        WaitForEvent4();
        WaitForEvent5();
        WaitForEvent6();
        WaitForEvent7();
        result = m_pChannel->Rewind();
        if (result < 0) {
            return result;
        }
    }

    Lock();
    ClearAudioRequests(0xFFFFFFFF);
    ClearVideoRequests(0xFFFFFFFF);
    SetAudioState(kCalStreamIdle);
    SetVideoState(kCalStreamIdle);

    m_audioInFlight = 0;
    m_videoInFlight = 0;
    m_videoDrainPending = 0;
    m_unkE8 = 0;
    m_unkEC = 0;
    m_bAudioRenderHeld = 1;
    m_audioDoneIndex = 0;

    ResetEvent4();
    ResetEvent5();
    ResetEvent6();
    ResetEvent7();
    Unlock();
    return result;
}

/**
 * CCalMoviePlayer::Play @ 0x8248FD58 | size: 0x1E4
 *
 * Plays the channel to its end on the worker threads and returns when all four
 * have parked. With kCalPlayLoop it starts over until a stream is asked to
 * stop. The render-audio thread is not resumed here: the first video frame
 * releases it. The device belongs to the video thread meanwhile.
 */
int32_t CCalMoviePlayer::Play(uint32_t playFlags) {
    m_playFlags = playFlags;

    int32_t result = PreparePlayback();
    while (result >= 0) {
        grcDevice_ReleaseThreadOwnership(m_pDevice);

        Lock();
        SetAudioState(kCalStreamStarting);
        SetVideoState(kCalStreamStarting);
        sysIpcHandle_Release(m_hFillAudioThread);
        sysIpcHandle_Release(m_hFillVideoThread);
        sysIpcHandle_Release(m_hRenderVideoThread);
        Unlock();

        WaitForEvent4();
        WaitForEvent5();
        WaitForEvent6();
        WaitForEvent7();

        grcDevice_AcquireThreadOwnership(m_pDevice);

        Lock();
        const bool again = (GetPlayFlags() & kCalPlayLoop) != 0 &&
                           (GetAudioRequests() & kCalRequestStop) == 0 &&
                           (GetVideoRequests() & kCalRequestStop) == 0;
        Unlock();
        if (!again) {
            break;
        }
        result = PreparePlayback();
    }
    return result;
}

/**
 * CCalMoviePlayer::Pause @ 0x8248E450 | size: 0xD0
 *
 * Fails unless both streams are playing.
 */
int32_t CCalMoviePlayer::Pause() {
    int32_t result = kResultFail;
    Lock();
    if (GetAudioState() == kCalStreamPlaying && GetVideoState() == kCalStreamPlaying) {
        SetAudioRequests(kCalRequestPause);
        SetVideoRequests(kCalRequestPause);
        result = 0;
    }
    Unlock();
    return result;
}

/**
 * CCalMoviePlayer::Resume @ 0x8248E520 | size: 0x134
 *
 * Fails unless both streams are paused.
 */
int32_t CCalMoviePlayer::Resume() {
    int32_t result = kResultFail;
    Lock();
    if (GetAudioState() == kCalStreamPaused && GetVideoState() == kCalStreamPaused) {
        result = m_pChannel->ResumeClock();
        ClearAudioRequests(kCalRequestPause);
        ClearVideoRequests(kCalRequestPause);
        SignalEvent0();
        SignalEvent1();
        SignalEvent2();
        SignalEvent3();
    }
    Unlock();
    return result;
}

/**
 * CCalMoviePlayer::Stop @ 0x8248E658 | size: 0x100
 *
 * Asks both streams to stop and wakes every waiting worker. Does not wait for
 * them to finish.
 */
int32_t CCalMoviePlayer::Stop() {
    Lock();
    ClearAudioRequests(kCalRequestPause);
    ClearVideoRequests(kCalRequestPause);
    SetAudioRequests(kCalRequestStop);
    SetVideoRequests(kCalRequestStop);
    SignalEvent0();
    SignalEvent1();
    SignalEvent2();
    SignalEvent3();
    Unlock();
    return 0;
}

/** CCalMoviePlayer::Rewind @ 0x8248E758 | size: 0x38 — never implemented in the game. */
int32_t CCalMoviePlayer::Rewind() {
    DbgPrint("CAL: NYI %s\n", "CCalMoviePlayer::Rewind");
    return kResultNotImplemented;
}

/** CCalMoviePlayer::Seek @ 0x8248E790 | size: 0x38 — never implemented in the game. */
int32_t CCalMoviePlayer::Seek() {
    DbgPrint("CAL: NYI %s\n", "CCalMoviePlayer::Seek");
    return kResultNotImplemented;
}

// ─────────────────────────────────────────────────────────────────────────────
// Presentation
// ─────────────────────────────────────────────────────────────────────────────

// Lets the render-audio thread go once there is something on screen.
static void ReleaseHeldAudioThread(CCalMoviePlayer* player) {
    if (player->m_bAudioRenderHeld != 0) {
        sysIpcHandle_Release(player->m_hRenderAudioThread);
        player->m_bAudioRenderHeld = 0;
    }
}

/**
 * CCalMoviePlayer::PresentNow @ 0x8248EBF0 | size: 0x74
 *
 * Counts a video frame without waiting for its time. If outMilliseconds is
 * given it receives how far off that time is.
 */
void CCalMoviePlayer::PresentNow(int64_t timestamp, int32_t* outMilliseconds) {
    if (outMilliseconds != nullptr) {
        m_pChannel->GetTimeUntil(timestamp, outMilliseconds);
    }
    m_pChannel->CountVideoFrame();
    ReleaseHeldAudioThread(this);
}

/**
 * CCalMoviePlayer::PresentAt @ 0x8248EB40 | size: 0xB0
 *
 * Sleeps until 5 ms before the frame is due, unless kCalPlayNoFrameWait is set,
 * then counts the frame.
 */
void CCalMoviePlayer::PresentAt(int64_t timestamp) {
    if ((GetPlayFlags() & kCalPlayNoFrameWait) == 0) {
        int32_t milliseconds = 0;
        m_pChannel->GetTimeUntil(timestamp, &milliseconds);
        if (milliseconds > 5) {
            pg_SleepYield(milliseconds - 5);
        }
    }
    m_pChannel->CountVideoFrame();
    ReleaseHeldAudioThread(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// Events
// ─────────────────────────────────────────────────────────────────────────────

static void WaitForEvent(CCalEvent& event) {
    KeWaitForSingleObject(&event, 3, 1, 0, nullptr);
}

static void SignalEvent(CCalEvent& event) {
    KeSetEvent(&event, 1, 0);
}

void CCalMoviePlayer::WaitForEvent0() { WaitForEvent(m_events[0]); }   // @ 0x8248ED88 | size: 0x18
void CCalMoviePlayer::WaitForEvent1() { WaitForEvent(m_events[1]); }   // @ 0x8248EDA0 | size: 0x18
void CCalMoviePlayer::WaitForEvent2() { WaitForEvent(m_events[2]); }   // @ 0x8248EDB8 | size: 0x18
void CCalMoviePlayer::WaitForEvent3() { WaitForEvent(m_events[3]); }   // @ 0x8248EDD0 | size: 0x18
void CCalMoviePlayer::WaitForEvent4() { WaitForEvent(m_events[4]); }   // @ 0x8248EDE8 | size: 0x18
void CCalMoviePlayer::WaitForEvent5() { WaitForEvent(m_events[5]); }   // @ 0x8248EE00 | size: 0x18
void CCalMoviePlayer::WaitForEvent6() { WaitForEvent(m_events[6]); }   // @ 0x8248EE18 | size: 0x18
void CCalMoviePlayer::WaitForEvent7() { WaitForEvent(m_events[7]); }   // @ 0x8248EE30 | size: 0x18

void CCalMoviePlayer::SignalEvent0() { SignalEvent(m_events[0]); }     // @ 0x8248EE48 | size: 0x10
void CCalMoviePlayer::SignalEvent1() { SignalEvent(m_events[1]); }     // @ 0x8248EE58 | size: 0x10
void CCalMoviePlayer::SignalEvent2() { SignalEvent(m_events[2]); }     // @ 0x8248EE68 | size: 0x10
void CCalMoviePlayer::SignalEvent3() { SignalEvent(m_events[3]); }     // @ 0x8248EE78 | size: 0x10
void CCalMoviePlayer::SignalEvent4() { SignalEvent(m_events[4]); }     // @ 0x8248EE88 | size: 0x10
void CCalMoviePlayer::SignalEvent5() { SignalEvent(m_events[5]); }     // @ 0x8248EE98 | size: 0x10
void CCalMoviePlayer::SignalEvent6() { SignalEvent(m_events[6]); }     // @ 0x8248EEA8 | size: 0x10
void CCalMoviePlayer::SignalEvent7() { SignalEvent(m_events[7]); }     // @ 0x8248EEB8 | size: 0x10

void CCalMoviePlayer::ResetEvent4() { KeResetEvent(&m_events[4]); }    // @ 0x8248EEC8 | size: 0x8
void CCalMoviePlayer::ResetEvent5() { KeResetEvent(&m_events[5]); }    // @ 0x8248EED0 | size: 0x8
void CCalMoviePlayer::ResetEvent6() { KeResetEvent(&m_events[6]); }    // @ 0x8248EED8 | size: 0x8
void CCalMoviePlayer::ResetEvent7() { KeResetEvent(&m_events[7]); }    // @ 0x8248EEE0 | size: 0x8

// ─────────────────────────────────────────────────────────────────────────────
// State and requests
// ─────────────────────────────────────────────────────────────────────────────

int32_t CCalMoviePlayer::GetAudioState() { return m_audioState; }          // @ 0x8248EEE8 | size: 0x8
int32_t CCalMoviePlayer::GetVideoState() { return m_videoState; }          // @ 0x8248EEF0 | size: 0x8
uint32_t CCalMoviePlayer::GetPlayFlags() { return m_playFlags; }           // @ 0x8248EEF8 | size: 0x8
uint32_t CCalMoviePlayer::GetAudioRequests() { return m_audioRequests; }   // @ 0x8248EF00 | size: 0x8
uint32_t CCalMoviePlayer::GetVideoRequests() { return m_videoRequests; }   // @ 0x8248EF08 | size: 0x8

/**
 * CCalMoviePlayer::GetStates @ 0x8248E7C8 | size: 0x9C
 *
 * Every output is optional. The third is always zero.
 */
int32_t CCalMoviePlayer::GetStates(int32_t* outAudio, int32_t* outVideo, int32_t* outThird) {
    Lock();
    if (outAudio != nullptr) {
        *outAudio = GetAudioState();
    }
    if (outVideo != nullptr) {
        *outVideo = GetVideoState();
    }
    Unlock();
    if (outThird != nullptr) {
        *outThird = 0;
    }
    return 0;
}

static void ChangeState(CCalMoviePlayer* player, int32_t& state, int32_t value) {
    const int32_t previous = state;
    state = value;
    if (previous != value && player->m_pStateChangeCallback != nullptr) {
        reinterpret_cast<CCalStateChangeCallback>(player->m_pStateChangeCallback)(player->m_pStateChangeContext, value);
    }
}

/** CCalMoviePlayer::SetAudioState @ 0x8248EF10 | size: 0x2C — reports a change to the state callback. */
void CCalMoviePlayer::SetAudioState(int32_t state) {
    ChangeState(this, m_audioState, state);
}

/** CCalMoviePlayer::SetVideoState @ 0x8248EF40 | size: 0x2C — reports a change to the state callback. */
void CCalMoviePlayer::SetVideoState(int32_t state) {
    ChangeState(this, m_videoState, state);
}

/** CCalMoviePlayer::SetPlayFlags @ 0x8248EF70 | size: 0x64 */
void CCalMoviePlayer::SetPlayFlags(uint32_t mask) {
    Lock();
    m_playFlags |= mask;
    Unlock();
}

/** CCalMoviePlayer::SetAudioRequests @ 0x8248EFD8 | size: 0x64 */
void CCalMoviePlayer::SetAudioRequests(uint32_t mask) {
    Lock();
    m_audioRequests |= mask;
    Unlock();
}

/** CCalMoviePlayer::SetVideoRequests @ 0x8248F040 | size: 0x64 */
void CCalMoviePlayer::SetVideoRequests(uint32_t mask) {
    Lock();
    m_videoRequests |= mask;
    Unlock();
}

/** CCalMoviePlayer::ClearPlayFlags @ 0x8248F0A8 | size: 0x64 */
void CCalMoviePlayer::ClearPlayFlags(uint32_t mask) {
    Lock();
    m_playFlags &= ~mask;
    Unlock();
}

/** CCalMoviePlayer::ClearAudioRequests @ 0x8248F110 | size: 0x64 */
void CCalMoviePlayer::ClearAudioRequests(uint32_t mask) {
    Lock();
    m_audioRequests &= ~mask;
    Unlock();
}

/** CCalMoviePlayer::ClearVideoRequests @ 0x8248F178 | size: 0x64 */
void CCalMoviePlayer::ClearVideoRequests(uint32_t mask) {
    Lock();
    m_videoRequests &= ~mask;
    Unlock();
}
