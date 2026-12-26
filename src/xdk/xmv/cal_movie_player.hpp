/**
 * cal_movie_player.hpp — CCalMoviePlayer and the objects it drives
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The player moves samples from a CCalChannel's inputs to its outputs with
 * four worker threads, two per stream:
 *
 *   fill thread:   input  -> sample queue
 *   render thread: sample queue -> output
 *
 * Stream roles: the second stream's render thread owns the graphics device,
 * clears it and presents, and its output has a width and height, so it is
 * video. The first stream's output wraps an object that is reference counted
 * through the sound library (@ 0x82460850), so it is audio.
 *
 * Class and slot numbers were checked against the vtables @ 0x820092C0 (base)
 * and @ 0x82008B80 (derived). Method names are ours except Rewind and Seek,
 * which come from debug strings.
 */
#pragma once

#include <stdint.h>
#include "cal_object.hpp"
#include "xam/xapi.h"

struct CCalMoviePlayer;

// Callback invoked by a stream output; ctx is the player.
typedef int32_t (*CCalOutputCallback)(void* ctx);

// Kernel event as the player initialises it (0x10 bytes in the original).
struct CCalEvent {
    uint8_t m_type;                       // +0x00  0 = manual reset, 1 = auto reset
    int32_t m_signalState;                // +0x04
    void* m_pWaitListNext;                // +0x08
    void* m_pWaitListPrev;                // +0x0C
};

// What a decoder tells about its pictures.
struct CCalVideoFormat {
    uint8_t m_skippedBeforeWidth[0x38];   // +0x00  the part that CCalMediaInfo describes
    int32_t m_width;                      // +0x38  read through 0x824834D0
    int32_t m_height;                     // +0x3C  read through 0x820F0730
};

// Memory for one picture and what CCalMoviePlayer::StepIntoPicture tells about it.
struct CCalPicture {
    enum Format : int32_t {
        kPlanarYuv = 1,                   // a plane for Y, and two of half the width and height for U and V
        kRgb32 = 0xFF,                    // 0x00RRGGBB
    };

    int32_t m_format;                     // +0x00  Format
    uint32_t m_playFlags;                 // +0x04  CCalPlayFlag
    int32_t m_milliseconds;               // +0x08  out: until the picture is due
    union {
        struct {
            uint8_t* m_pPlanes[3];        // +0x0C  Y, U, V
            uint32_t m_reservedAfterPlanes[3];  // +0x18  not used, purpose unknown
            uint32_t m_pitches[3];        // +0x24  bytes
        } m_yuv;
        struct {
            uint32_t* m_pPixels;          // +0x0C
            uint32_t m_reservedAfterPixels;  // +0x10  not used, purpose unknown
            uint32_t m_pitch;             // +0x14  bytes
        } m_rgb;
    };
};

// How CCalStreamOutput::Stop ends the sound.
enum CCalStopMode : int32_t {
    kCalStopWhenPlayed = 2,               // marks the end and waits until everything has been heard
    kCalStopForPause = 3,                 // keeps what is still to be heard
    kCalStopAtOnce = 4,                   // drops it
};

// Decoder side of a stream (CCalChannel::GetInputs).
struct CCalStreamInput : CCalObject {
    virtual int32_t GetStreamType() = 0;                                // [9]  1 = audio, 2 = video
    virtual int32_t GetStreamFormat() = 0;                              // [10] 6 for audio, 8 for video, as CCalMediaInfo::m_format
    virtual int32_t Initialize(const void* params) = 0;                 // [11] source, sample and three values
    virtual int32_t InitializeWithSourceAndSample(CCalObject* source, CCalSample* sample) = 0;  // [12]
    virtual int32_t InitializeWithSource(CCalObject* source) = 0;       // [13]
    virtual int32_t InitializeDefault() = 0;                            // [14]
    virtual int32_t Shutdown() = 0;                                     // [15]
    virtual int32_t Rewind() = 0;                                       // [16] the source to its beginning
    virtual int32_t SetSource(CCalObject* source) = 0;                  // [17]
    virtual void SetSample(CCalSample* sample) = 0;                     // [18] receives the next read
    virtual int32_t ReleaseSource() = 0;                                // [19]
    virtual void ReleaseSample() = 0;                                   // [20] called when filling ends
    virtual int32_t NotImplementedAfterReleaseSample() = 0;             // [21] not implemented (E_NOTIMPL)
    virtual int32_t NotImplementedBeforeVideoFormat() = 0;              // [22] not implemented (E_NOTIMPL)
    virtual int32_t GetVideoFormat(CCalVideoFormat** outFormat) = 0;    // [23]
    virtual int32_t GetAudioFormat(void** outFormat) = 0;               // [24]
    virtual int32_t GetMediaInfo(void** outInfo) = 0;                   // [25] CCalMediaInfo
    virtual int32_t NotImplementedAfterMediaInfo() = 0;                 // [26] not implemented (E_NOTIMPL)
    virtual int32_t GetVideoMetadata(void** outMetadata) = 0;           // [27] not implemented for audio
    virtual int32_t GetAudioMetadata(void** outMetadata) = 0;           // [28] CCalMetadata; not implemented for video
    virtual uint32_t GetLastInitializeValue() = 0;                      // [29] returns the last value given to Initialize
    virtual int32_t Read(uint32_t maxBytes, uint32_t* outBytes) = 0;    // [30] outBytes 0 = end of stream
};

// Renderer side of a stream (CCalChannel::GetOutputs).
struct CCalStreamOutput : CCalObject {
    virtual int32_t GetStreamType() = 0;                                // [9]  1 = audio, 2 = video
    virtual int32_t InitializeDefault() = 0;                            // [10]
    virtual int32_t Shutdown() = 0;                                     // [11]
    virtual void SetCallback(int32_t type, void* callback, void* ctx) = 0;  // [12] type 1 = sample finished
    virtual int32_t SetCallbackForSelf(int32_t type, void* callback) = 0;  // [13] the output itself is ctx
    virtual void SetSample(CCalSample* sample) = 0;                     // [14]
    virtual int32_t ReleaseSample() = 0;                                // [15] called when rendering ends
    virtual int32_t NotImplementedAfterReleaseSample() = 0;             // [16] not implemented (E_NOTIMPL)
    virtual int32_t SetSubtitleFormat(const void* format) = 0;          // [17] neither audio nor video implements it
    virtual int32_t SetVideoFormat(const CCalVideoFormat* format) = 0;  // [18]
    virtual int32_t SetAudioFormat(const void* format) = 0;             // [19]
    virtual int32_t Render(uint32_t bytes) = 0;                         // [20] 0x8000000A = no room yet
    virtual void Stop(int32_t mode) = 0;                                // [21] CCalStopMode, audio only

    int32_t GetVoice(void** outVoice);                                  // @ 0x82483AD8 (audio output)
    int32_t RenderWholeFrame();                                         // @ 0x82483F00 (video output)

    uint32_t m_sampleAndCallback[3];      // +0x2C  the sample; for audio also the callback of type 1 and its context
    void* m_pVoice;                       // +0x38  audio: object reference counted by the sound library
    uint32_t m_skippedBeforeWidth[16];    // +0x3C
    int32_t m_width;                      // +0x7C  video
    int32_t m_height;                     // +0x80  video
};

// Media source. Its vtable (@ 0x82008B08) gives the slots; "CCalChannel" is
// named by debug strings.
struct CCalChannel : CCalObject {
    virtual int32_t InitializeWithStreams(CCalStreamInput* audioIn, CCalStreamOutput* audioOut, CCalStreamInput* videoIn,
                                          CCalStreamOutput* videoOut, void* subtitlesIn, void* subtitlesOut) = 0;  // [9]  @ 0x824865A0
    virtual int32_t InitializeDefault() = 0;                                                           // [10] @ 0x82228BD8
    virtual int32_t Shutdown() = 0;                                                                    // [11] @ 0x82486630
    virtual int32_t SetInputs(CCalStreamInput* audio, CCalStreamInput* video, void* subtitles) = 0;        // [12] @ 0x824866F0
    virtual int32_t SetOutputs(CCalStreamOutput* audio, CCalStreamOutput* video, void* subtitles) = 0;     // [13] @ 0x824867E0
    virtual int32_t SetMediaInfo(const void* audio, const CCalVideoFormat* video,
                                 const void* subtitles) = 0;  // [14] @ 0x824868D0
    virtual int32_t GetInputs(CCalStreamInput** audio, CCalStreamInput** video, void** subtitles) = 0;      // [15] @ 0x82486C90
    virtual int32_t GetOutputs(CCalStreamOutput** audio, CCalStreamOutput** video, void** subtitles) = 0;   // [16] @ 0x82486D48
    virtual int32_t GetQueues(CCalSampleQueue** audio, CCalSampleQueue** video, CCalSampleQueue** subtitles) = 0;  // [17] @ 0x82486E00
    virtual int32_t GetVideoLateness(int32_t* outLevel, int32_t* outMilliseconds) = 0;                 // [18] @ 0x82486E98
    virtual int32_t GetTimeUntil(int64_t timestamp, int32_t* outMilliseconds) = 0;                      // [19] @ 0x82486F40
    virtual int32_t Rewind() = 0;                                                                      // [20] @ 0x82486B10 resets inputs, queues and clocks
    virtual int32_t CountVideoFrame() = 0;                                                             // [21] @ 0x82486FC8
    virtual int32_t OnAudioTimestamp(int64_t timestamp) = 0;                                            // [22] @ 0x82486FE0
    virtual int32_t CountVideoSampleDone() = 0;                                                        // [23] @ 0x82487050
    virtual int32_t CountValue(int32_t value) = 0;                                                     // [24] @ 0x82487068 only counts
    virtual int32_t ResumeClock() = 0;                                                                 // [25] @ 0x82486BE0 forwards to its slot 28
};

// Argument of CCalMoviePlayer::Initialize (0x1C bytes in the original).
struct CCalPlayerParams {
    void* m_pDevice;                      // +0x00
    CCalChannel* m_pChannel;              // +0x04
    int32_t m_bUseProcessors;             // +0x08  0 = default processors
    uint32_t m_fillAudioProcessor;        // +0x0C
    uint32_t m_fillVideoProcessor;        // +0x10
    uint32_t m_renderAudioProcessor;      // +0x14
    uint32_t m_renderVideoProcessor;      // +0x18
};

// Per-stream state (m_audioState, m_videoState).
enum CCalStreamState {
    kCalStreamIdle = 1,
    kCalStreamStarting = 2,
    kCalStreamPlaying = 3,
    kCalStreamPausing = 4,
    kCalStreamPaused = 5,
    kCalStreamStopping = 6,
    kCalStreamStopped = 7,
    kCalStreamTerminated = 8,
};

// Per-stream requests (m_audioRequests, m_videoRequests).
enum CCalStreamRequest {
    kCalRequestPause = 1,
    kCalRequestStop = 2,
    kCalRequestTerminate = 4,
};

// Playback options (m_playFlags).
enum CCalPlayFlag {
    kCalPlayNoFrameWait = 1,              // present without waiting for the frame's time
    kCalPlayLoop = 2,
};

// Selector of CCalMoviePlayer::SetCallback.
enum CCalPlayerCallback {
    kCalCallbackVideoDrain = 1,           // once per video sample that has left the output
    kCalCallbackStateChange = 2,
    kCalCallbackBeforeDraw = 3,           // the video output calls it before it draws a picture
    kCalCallbackAfterDraw = 4,            // the video output calls it after it has drawn a picture
};

// Events 0-3 are auto-reset, events 4-7 manual-reset and initially signalled:
//   0/1  audio/video queue may have room       4/5  audio/video fill thread is parked
//   2/3  audio/video queue may have samples    6/7  audio/video render thread is parked
struct CCalMoviePlayer : CCalObject {
    CCalMoviePlayer();                                                        // @ 0x8248ED48
    ~CCalMoviePlayer() override;                                              // [0] @ 0x82491608 (base part @ 0x824915C8)

    // Part of the deleting destructor.
    static void operator delete(void* memory) { XMemFree(memory, 0x208C8032); }

    virtual int32_t Initialize(const CCalPlayerParams* params);               // [9]  @ 0x8248F758
    virtual int32_t InitializeWithChannel(void* device, CCalChannel* channel); // [10] @ 0x8248E278
    virtual int32_t InitializeWithDevice(void* device);                       // [11] @ 0x8248E228
    virtual int32_t InitializeDefault();                                      // [12] @ 0x8248E1E0
    virtual int32_t Shutdown();                                               // [13] @ 0x8248FA48
    virtual int32_t SetCallback(uint32_t type, void* callback, void* ctx);    // [14] @ 0x8248E2E8
    virtual int32_t SetCallbackForSelf(uint32_t type, void* callback);        // [15] @ 0x8248E2D0
    virtual int32_t SetDevice(void* device);                                  // [16] @ 0x8248FCF0
    virtual int32_t SetChannel(CCalChannel* channel);                         // [17] @ 0x8248E398
    virtual int32_t StepIntoPicture(CCalPicture* picture);                    // [18] @ 0x8248E418
    // Shows one frame, in the video output or, if there is a picture, there. The first call starts the
    // threads that fill the queues. The caller has to wait outMilliseconds before the next step.
    virtual int32_t Step(uint32_t playFlags, int32_t* outMilliseconds, CCalPicture* picture);  // [19] @ 0x8248FF40
    virtual int32_t StepIntoOutput(uint32_t playFlags, int32_t* outMilliseconds);  // [20] @ 0x8248E438
    virtual int32_t Play(uint32_t playFlags);                                 // [21] @ 0x8248FD58
    virtual int32_t Pause();                                                  // [22] @ 0x8248E450
    virtual int32_t Resume();                                                 // [23] @ 0x8248E520
    virtual int32_t Stop();                                                   // [24] @ 0x8248E658
    virtual int32_t Rewind();                                                 // [25] @ 0x8248E758
    virtual int32_t Seek();                                                   // [26] @ 0x8248E790
    virtual int32_t GetStates(int32_t* outAudio, int32_t* outVideo, int32_t* outSubtitles);  // [27] @ 0x8248E7C8
    virtual int32_t GetChannel(CCalChannel** outChannel);                     // [28] @ 0x8248E868
    virtual int32_t GetAudioOutputObject(void** outObject);                   // [29] @ 0x8248E8C8
    virtual void PresentNow(int64_t timestamp, int32_t* outMilliseconds);     // [30] @ 0x8248EBF0
    virtual void PresentAt(int64_t timestamp);                                // [31] @ 0x8248EB40
    virtual void OnAudioSampleDone();                                         // [32] @ 0x82490A18
    virtual void OnVideoSampleDone();                                         // [33] @ 0x8248F1E0
    virtual void FillAudioThread();                                           // [34] @ 0x8248F268
    virtual void FillVideoThread();                                           // [35] @ 0x8248F4E0
    virtual void RenderAudioThread();                                         // [36] @ 0x82490B48
    virtual void RenderVideoThread();                                         // [37] @ 0x82490FA8
    virtual void ResetMembers();                                              // [38] @ 0x8248E0E8
    virtual int32_t PreparePlayback();                                        // [39] @ 0x8248E968

    virtual void WaitForAudioRoom();                                          // [40] @ 0x8248ED88
    virtual void WaitForVideoRoom();                                          // [41] @ 0x8248EDA0
    virtual void WaitForAudioSamples();                                       // [42] @ 0x8248EDB8
    virtual void WaitForVideoSamples();                                       // [43] @ 0x8248EDD0
    virtual void WaitForAudioFillParked();                                    // [44] @ 0x8248EDE8
    virtual void WaitForVideoFillParked();                                    // [45] @ 0x8248EE00
    virtual void WaitForAudioRenderParked();                                  // [46] @ 0x8248EE18
    virtual void WaitForVideoRenderParked();                                  // [47] @ 0x8248EE30
    virtual void SignalAudioRoom();                                           // [48] @ 0x8248EE48
    virtual void SignalVideoRoom();                                           // [49] @ 0x8248EE58
    virtual void SignalAudioSamples();                                        // [50] @ 0x8248EE68
    virtual void SignalVideoSamples();                                        // [51] @ 0x8248EE78
    virtual void SignalAudioFillParked();                                     // [52] @ 0x8248EE88
    virtual void SignalVideoFillParked();                                     // [53] @ 0x8248EE98
    virtual void SignalAudioRenderParked();                                   // [54] @ 0x8248EEA8
    virtual void SignalVideoRenderParked();                                   // [55] @ 0x8248EEB8
    virtual void ResetAudioFillParked();                                      // [56] @ 0x8248EEC8
    virtual void ResetVideoFillParked();                                      // [57] @ 0x8248EED0
    virtual void ResetAudioRenderParked();                                    // [58] @ 0x8248EED8
    virtual void ResetVideoRenderParked();                                    // [59] @ 0x8248EEE0

    virtual int32_t GetAudioState();                                          // [60] @ 0x8248EEE8
    virtual int32_t GetVideoState();                                          // [61] @ 0x8248EEF0
    virtual uint32_t GetPlayFlags();                                          // [62] @ 0x8248EEF8
    virtual uint32_t GetAudioRequests();                                      // [63] @ 0x8248EF00
    virtual uint32_t GetVideoRequests();                                      // [64] @ 0x8248EF08
    virtual void SetAudioState(int32_t state);                                // [65] @ 0x8248EF10
    virtual void SetVideoState(int32_t state);                                // [66] @ 0x8248EF40
    virtual void SetPlayFlags(uint32_t mask);                                 // [67] @ 0x8248EF70
    virtual void SetAudioRequests(uint32_t mask);                             // [68] @ 0x8248EFD8
    virtual void SetVideoRequests(uint32_t mask);                             // [69] @ 0x8248F040
    virtual void ClearPlayFlags(uint32_t mask);                               // [70] @ 0x8248F0A8
    virtual void ClearAudioRequests(uint32_t mask);                           // [71] @ 0x8248F110
    virtual void ClearVideoRequests(uint32_t mask);                           // [72] @ 0x8248F178

    CCalChannel* m_pChannel;              // +0x2C
    void* m_pDevice;                      // +0x30  graphics device
    void* m_pBeforeDrawCallback;          // +0x34
    void* m_pAfterDrawCallback;           // +0x38
    void* m_pVideoDrainCallback;          // +0x3C
    void* m_pStateChangeCallback;         // +0x40
    void* m_pBeforeDrawContext;           // +0x44
    void* m_pAfterDrawContext;            // +0x48
    void* m_pVideoDrainContext;           // +0x4C
    void* m_pStateChangeContext;          // +0x50
    CCalEvent m_events[8];                // +0x54
    int32_t m_audioState;                 // +0xD4  CCalStreamState
    int32_t m_videoState;                 // +0xD8  CCalStreamState
    uint32_t m_playFlags;                 // +0xDC  CCalPlayFlag
    uint32_t m_audioRequests;             // +0xE0  CCalStreamRequest
    uint32_t m_videoRequests;             // +0xE4  CCalStreamRequest
    uint32_t m_width;                     // +0xE8  of the video, only known to Step
    uint32_t m_height;                    // +0xEC
    int32_t m_bAudioRenderHeld;           // +0xF0  render-audio thread waits for the first video frame
    int32_t m_audioInFlight;              // +0xF4  samples handed to the audio output
    int32_t m_videoInFlight;              // +0xF8  samples handed to the video output
    int32_t m_videoDrainPending;          // +0xFC  rendered video samples, drain callback not yet made
    uint32_t m_audioDoneIndex;            // +0x100 queue index of the next audio sample to finish
    void* m_hFillAudioThread;             // +0x104
    void* m_hFillVideoThread;             // +0x108
    void* m_hRenderAudioThread;           // +0x10C
    void* m_hRenderVideoThread;           // +0x110
};

// The class the game instantiates (constructed @ 0x82481FB4). It overrides
// nothing but the destructor; the binary does not give its name.
struct CCalMoviePlayerDerived : CCalMoviePlayer {
    CCalMoviePlayerDerived();                                                 // @ 0x82487200
    ~CCalMoviePlayerDerived() override;                                       // [0] @ 0x82487240

    // Part of the deleting destructor.
    static void operator delete(void* memory) { XMemFree(memory, 0x208C8033); }
};

// Graphics-device helpers (d3d_device_access.cpp).
uint32_t grcDevice_AddRef(void* device);                                      // @ 0x8235EAC0
void grcDevice_AcquireThreadOwnership(void* device);                          // @ 0x8235EB30
void grcDevice_ReleaseThreadOwnership(void* device);                          // @ 0x8235EB70
void grcDevice_EmitCornerRect(void* device);                                  // @ 0x8235CD88
void grcDevice_Clear(void* device, uint32_t rectCount, const void* rects, uint32_t flags,
                     uint32_t color, float depth, uint32_t stencil, uint32_t unused);  // @ 0x8235CF28
void grcDevice_SetClearDepthStencil(void* device, uint32_t unused, float depth, uint32_t stencil);  // @ 0x8235D700
