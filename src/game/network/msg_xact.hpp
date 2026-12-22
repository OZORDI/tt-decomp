/**
 * msg_xact.hpp — XACT audio engine internals (cues, sounds, waves, banks)
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions at 0x82447xxx–0x8245Bxxx were first catalogued as methods of
 * "msgMsgSink". They are Microsoft's XACT runtime, linked statically into the
 * game, and have nothing to do with network messages. Evidence:
 *   - the state values 1/2/4/8/0x10/0x20/0x40 match XACT_STATE_*;
 *   - the error codes 0x8AC700xx match XACTENGINE_E_*;
 *   - notification types 1..4, 6, 7 match XACTNOTIFICATIONTYPE_*;
 *   - allocations go through XMemAlloc with 0x2084xxxx attributes.
 * There is no RTTI for this code, so every class, field and method name below
 * is descriptive, or inferred from the public XACT API. Fields whose purpose
 * was not established are called m_unkXX.
 *
 * All structures use the guest layout: pointers are 32-bit addresses, and
 * virtual functions are reached through guest vtables with CallSlot().
 */
#pragma once

#include <cstddef>
#include <cstdint>

// Implemented elsewhere (kernel shim and the game's XMem overrides).
extern "C" void RtlEnterCriticalSection(void* criticalSection);  // @ 0x82585E0C
extern "C" void RtlLeaveCriticalSection(void* criticalSection);  // @ 0x82585DFC
extern "C" void* rage_01B8(uint32_t size, uint32_t attributes);             // @ 0x820C01B8
extern "C" void  _locale_register(void* memory, uint32_t attributes);       // @ 0x820C02D0

// Parts of the runtime that are not decompiled yet, under their catalogue names.
void*    _crt_tls_fiber_setup();                                 // @ 0x82566B78  GetCurrentThreadId
uint32_t util_8858(void* seed);                                  // @ 0x82568858  random number
void     atSingleton_9980(void* engine, uint64_t word0, uint64_t word1, uint64_t word2,
                          uint64_t word3);                       // @ 0x82449980  post notification
int32_t  RtlEnterCriticalSection_D310_fw(void* settings, void* sound);  // @ 0x8244D310
int32_t  RtlEnterCriticalSection_D6F0_fw(void* settings, void* cue);    // @ 0x8244D6F0
int32_t  RtlEnterCriticalSection_A158_h(void* engine, void* bank, uint16_t cueIndex,
                                        int32_t immediate, int32_t wait);  // @ 0x8244A158
void     atSingleton_0128_wrh(void* soundBank, void* waveBank);   // @ 0x82450128  forget a wave bank
void     snNotifyGamerAdded_5550_fw(void* memory, void* engine, void* cue,
                                    void* data);                  // @ 0x82455550  Sound constructor
void     snNotifyGamerAdded_5940_fw(void* memory, void* engine, void* cue,
                                    void* data);                  // @ 0x82455940  SimpleSound constructor
void     atSingleton_2EE0_h(void* rpcInstance);                   // @ 0x82452EE0  evaluate
void     rage_3098(void* rpcInstance);                            // @ 0x82453098  RpcInstance constructor
int32_t  rage_3198(void* rpcInstance, void* engine, void* sound,
                   void* rpcData);                                // @ 0x82453198
uint32_t msgMsgSink_40C8_p39(void* sound, uint8_t index);         // @ 0x824540C8  offset of an RPC
void*    rage_8D90(void* engine, uint32_t rpcOffset);             // @ 0x82448D90
extern "C" void*    xe_EC88(uint32_t size);                                  // @ 0x820DEC88  operator new
void     thunk_rage_free(void* memory);                           // @ 0x820C0120  operator delete
void     atSingleton_27C0(void* scheduledEvent);                  // @ 0x824527C0  cancel
void     atSingleton_28A8_g_28A8_1(void* scheduledEvent);         // @ 0x824528A8  schedule again
int32_t  game_A758_h(void* scheduledEvent);                       // @ 0x8245A758
int32_t  RtlEnterCriticalSection_B540_2h(void* transitionTable, uint16_t fromEntry, uint16_t toEntry,
                                         void* transitionData);   // @ 0x8245B540
int32_t  msgMsgSink_B1F0_w(void* selector);                       // @ 0x8245B1F0  choose an entry
int32_t  atSingleton_B0E8_sp(void* selector, void* soundBank,
                             const void* waveBank);               // @ 0x8245B0E8
uint32_t atSingleton_1FD0_p42(const void* waveEntry, void* reference);  // @ 0x82451FD0  samples in wave
uint32_t msgMsgSink_20F0(const void* waveEntry, void* reference);  // @ 0x824520F0  samples in loop
int32_t  msgMsgSink_1C40_wrh(const void* waveEntry, void* waveBuffer);  // @ 0x82451C40  set up loops
int32_t  rage_9F30(void* track);                                  // @ 0x82459F30  create RPC instances
void     atSingleton_A088_h(void* track);                         // @ 0x8245A088  evaluate RPC instances
void     game_A318_h(void* track, void* scheduledEvent);          // @ 0x8245A318  load the next wave
void*    msgMsgSink_8EB0_w(void* memory, void* engine, void* track,
                           int32_t argument);                     // @ 0x82458EB0  Wave constructor
int32_t  msgMsgSink_8AE0_w(void* wave, void* eventData, int32_t startTime);  // @ 0x82458AE0
int32_t  msgMsgSink_9AE0_w(void* track, uint32_t eventOffset, void* wave,
                           int32_t startTime);                    // @ 0x82459AE0
int32_t  game_9760(void* wave, int32_t immediate);                // @ 0x82459760  stop
int32_t  game_9D88(void* track);                                  // @ 0x82459D88
void     atSingleton_9B30_p42(void* engine, void* wave);          // @ 0x82449B30  release a wave
void     RtlLeaveCriticalSection_8F18_h(void* wave);              // @ 0x82458F18  Wave destructor
void     game_4698_h(void* sound, void* scheduledEvent);          // @ 0x82454698  add to the schedule

namespace xact {

// ── guest memory helpers ────────────────────────────────────────────────────

template <typename T>
T* FromGuest(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

inline uint32_t ToGuest(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

// A 32-bit pointer stored in guest memory.
template <typename T>
struct GuestPtr {
    uint32_t m_address;

    T* Get() const { return FromGuest<T>(m_address); }
    operator T*() const { return Get(); }
    T* operator->() const { return Get(); }
    GuestPtr& operator=(T* pointer) {
        m_address = ToGuest(pointer);
        return *this;
    }
};

// Calls the virtual function stored `slotOffset` bytes into the vtable of
// `object`.
template <typename Result = void, typename... Args>
Result CallSlot(void* object, uint32_t slotOffset, Args... args) {
    const uint32_t vtable = *static_cast<uint32_t*>(object);
    const uint32_t method = *FromGuest<uint32_t>(vtable + slotOffset);
    return reinterpret_cast<Result (*)(void*, Args...)>(static_cast<uintptr_t>(method))(object,
                                                                                        args...);
}

// The names of the two functions above are historic: they are the game's
// XMemAlloc and XMemFree.
inline void* XMemAlloc(uint32_t size, uint32_t attributes) { return rage_01B8(size, attributes); }
inline void XMemFree(void* memory, uint32_t attributes) { _locale_register(memory, attributes); }

constexpr uint32_t kMemTagGeneral = 0x20840001;

// ── result codes ────────────────────────────────────────────────────────────
// The symbolic names follow the behaviour of the code that returns them.

using Result = int32_t;
constexpr Result kOk               = 0;
constexpr Result kOutOfMemory      = static_cast<Result>(0x8007000E);  // E_OUTOFMEMORY
constexpr Result kInvalidArg       = static_cast<Result>(0x80070057);  // E_INVALIDARG
constexpr Result kInvalidUsage     = static_cast<Result>(0x8AC70006);
constexpr Result kInstanceLimit    = static_cast<Result>(0x8AC70008);
constexpr Result kInvalidVariable  = static_cast<Result>(0x8AC7000A);
constexpr Result kInvalidCueIndex  = static_cast<Result>(0x8AC7000C);
constexpr Result kInvalidWaveIndex = static_cast<Result>(0x8AC7000D);
constexpr Result kBankNotPrepared  = static_cast<Result>(0x8AC70016);
constexpr Result kCalledFromNotification = static_cast<Result>(0x8AC70012);

constexpr uint16_t kInvalidIndex = 0xFFFF;

// Cue states as reported to the game (XACT_STATE_*).
enum CueState : uint32_t {
    kCueCreated   = 0x01,
    kCuePreparing = 0x02,
    kCuePrepared  = 0x04,
    kCuePlaying   = 0x08,
    kCueStopping  = 0x10,
    kCueStopped   = 0x20,
    kCuePaused    = 0x40,
};

// Progress of a sound or wave instance.
enum PlaybackState : int32_t {
    kPlaybackCreated   = 1,
    kPlaybackPreparing = 2,
    kPlaybackPrepared  = 3,
    kPlaybackPlaying   = 4,
    kPlaybackStopping  = 5,
    kPlaybackStopped   = 6,
};

enum StopFlags : uint32_t {
    kStopImmediate = 1,
};

// How a cue is being stopped, Cue::m_stopMode.
enum StopMode : int32_t {
    kStopModeNone       = 0,
    kStopModeAtRelease  = 1,  // only reached with flags value 2
    kStopModeImmediate  = 3,
};

// ── intrusive lists ─────────────────────────────────────────────────────────

struct ListNode {
    uint32_t           m_vtable;  // +0x00
    GuestPtr<ListNode> m_pNext;   // +0x04
    GuestPtr<ListNode> m_pPrev;   // +0x08

    void Unlink();                 // inlined everywhere in the original
    void InsertBefore(ListNode* position);
    bool IsLinked() const { return m_pNext != this && m_pPrev != this; }
};

struct ObserverNode {
    GuestPtr<void>         m_pObject;  // +0x00
    GuestPtr<ObserverNode> m_pNext;    // +0x04
    GuestPtr<ObserverNode> m_pPrev;    // +0x08
};

struct ObserverBlock {
    GuestPtr<ObserverBlock> m_pNext;      // +0x00
    ObserverNode            m_nodes[16];  // +0x04
};

// List of object pointers whose nodes come from blocks of 16. The first block
// is part of the list itself.
struct ObserverList {
    GuestPtr<ObserverNode>  m_pFree;        // +0x00
    GuestPtr<ObserverBlock> m_pBlocks;      // +0x04
    ObserverBlock           m_firstBlock;   // +0x08
    GuestPtr<ObserverNode>  m_pHead;        // +0xCC
    GuestPtr<ObserverNode>  m_pTail;        // +0xD0
    int32_t                 m_count;        // +0xD4

    void Construct();                         // @ 0x8244C158
    ObserverNode* AllocateNode();             // @ 0x8244BDE0
    void PushBack(void* object);              // @ 0x8244C1A8
    void Remove(ObserverNode* node);          // @ 0x8244EF40
    void FreeBlocks();                        // @ 0x8244EA00
    ObserverNode* Find(const void* object);
    void Destroy();
};
static_assert(sizeof(ObserverList) == 0xD8, "ObserverList is overlaid on guest memory");

// ── content structures (packed, as stored in the bank files) ────────────────

#pragma pack(push, 1)

struct CueData {
    uint8_t  m_flags;             // +0x00  see kCue*
    uint32_t m_soundOffset;       // +0x01  sound, or variation table
    uint32_t m_transitionOffset;  // +0x05
    uint8_t  m_instanceLimit;     // +0x09  0xFF when unlimited
    uint16_t m_fadeInTime;        // +0x0A
    uint16_t m_unk0C;             // +0x0C
    uint8_t  m_limitFlags;        // +0x0E  bits 0..1 fade curve, bits 3..5 limit behaviour
};
constexpr uint8_t kCueLimitActive  = 0x01;
constexpr uint8_t kCueNotPlayable  = 0x02;  // rejected by SoundBank::PlayOrPrepare(play)
constexpr uint8_t kCueSimpleSound  = 0x04;

struct SoundData {
    uint8_t  m_flags;         // +0x00
    uint16_t m_category;      // +0x01
    uint8_t  m_unk03[3];      // +0x03
    uint8_t  m_priority;      // +0x06
    uint16_t m_unk07;         // +0x07
    uint8_t  m_trackCount;    // +0x09  simple sounds: low byte of the wave index
    uint8_t  m_waveBank;      // +0x0A
    // Tables follow. A simple sound stores {u16 wave, u8 bank} at +0x09.
};
constexpr uint8_t kSoundHasTracks    = 0x01;
constexpr uint8_t kSoundHasRpcMask   = 0x0E;
constexpr uint8_t kSoundHasSoundRpc  = 0x02;
constexpr uint8_t kSoundHasTrackRpc  = 0x04;
constexpr uint8_t kSoundHasEffectRpc = 0x08;
constexpr uint8_t kSoundHasDsp       = 0x10;

struct VariableData {
    uint8_t m_flags;    // +0x00
    float   m_initial;  // +0x01
    float   m_min;      // +0x05
    float   m_max;      // +0x09
};
constexpr uint8_t kVariablePublic   = 0x01;
constexpr uint8_t kVariableReadOnly = 0x02;
constexpr uint8_t kVariablePerCue   = 0x04;

struct GlobalSettingsHeader {
    uint8_t  m_unk00[8];
    uint8_t  m_flags;              // +0x08  bit 1: has variable names
    uint8_t  m_unk09[2];
    uint16_t m_variableCount;      // +0x0B
    uint8_t  m_unk0D[2];
    uint16_t m_nameHashSize;       // +0x0F
};

struct SoundBankHeader {
    uint8_t  m_unk00[8];
    uint8_t  m_flags;              // +0x08  bit 0: has cue names
    uint16_t m_simpleCueCount;     // +0x09
    uint16_t m_complexCueCount;    // +0x0B
    uint8_t  m_unk0D[2];
    uint16_t m_nameHashSize;       // +0x0F
    uint8_t  m_waveBankCount;      // +0x11
};

struct NameEntry {
    uint32_t m_nameOffset;  // +0x00
    uint16_t m_next;        // +0x04  index of the next entry with the same hash
};

// Event descriptor. The low five bits of m_header give the type and the next
// 24 bits an offset whose meaning depends on it.
struct EventData {
    uint32_t m_header;     // +0x00
    uint8_t  m_unk04[3];
    uint32_t m_marker;     // +0x07
    uint16_t m_repeatCount;     // +0x0B
    uint16_t m_repeatInterval;  // +0x0D
    uint32_t Type() const { return m_header & 0x1F; }
    uint32_t Offset() const { return (m_header >> 5) & 0xFFFFFF; }
};
constexpr uint32_t kEventMarker         = 9;
constexpr uint32_t kEventMarkerRepeated = 0x12;

// Passed by value to the engine; the whole structure is 29 bytes plus padding.
struct Notification {
    uint8_t  m_type;         // +0x00
    uint32_t m_timeStamp;    // +0x01  filled in by the engine
    uint32_t m_context;      // +0x05  filled in by the engine
    union {
        struct {
            uint16_t m_cueIndex;   // +0x09
            uint32_t m_pBank;      // +0x0B
            uint32_t m_pCue;       // +0x0F
            uint16_t m_variableIndex;  // +0x13  variable notifications only
            float    m_value;          // +0x15
            uint32_t m_isLocal;        // +0x19
        } m_cue;
        uint32_t m_pBank;          // +0x09  bank notifications
    };
    uint8_t m_padding[3];
};
static_assert(sizeof(Notification) == 0x20, "Notification is passed in four registers");
#pragma pack(pop)

enum NotificationType : uint8_t {
    kNotifyCuePrepared        = 1,
    kNotifyCuePlay            = 2,
    kNotifyCueStop            = 3,
    kNotifyCueDestroyed       = 4,
    kNotifySoundBankDestroyed = 6,
    kNotifyWaveBankDestroyed  = 7,
    kNotifyLocalVariableChanged  = 8,
    kNotifyGlobalVariableChanged = 9,
    kNotifyWaveBankPrepared   = 14,
};

// ── parameters of the public interface ──────────────────────────────────────

struct ChannelVolumeEntry {
    uint8_t m_channel;  // +0x00
    float   m_volume;   // +0x04
};

struct ChannelVolumes {
    uint8_t                      m_count;     // +0x00
    GuestPtr<ChannelVolumeEntry> m_pEntries;  // +0x04
};

struct ChannelMatrixEntry {
    uint8_t                  m_channel;   // +0x00
    GuestPtr<ChannelVolumes> m_pVolumes;  // +0x04
};

struct ChannelMatrix {
    uint8_t                      m_count;     // +0x00
    GuestPtr<ChannelMatrixEntry> m_pEntries;  // +0x04
};

struct CueProperties {
    uint16_t m_category;      // +0x00
    uint8_t  m_trackCount;    // +0x02
    uint8_t  m_priority;      // +0x03
    uint16_t m_waveIndex;     // +0x04  of the first track that has a wave
    uint32_t m_durationMs;    // +0x08
    uint8_t  m_channelCount;  // +0x0C
    uint8_t  m_loopCount;     // +0x0D  largest over all tracks
};

// Outcome of an instance limit check.
enum LimitResult : int32_t {
    kLimitPass   = 0,
    kLimitReject = 1,  // the new instance must not play
    kLimitQueued = 2,  // nothing to start now, but not an error
};

// ── shared parts ────────────────────────────────────────────────────────────

struct Engine {
    uint8_t                         m_unk00[0x10];
    uint32_t                        m_pNotificationCallback;  // +0x10
    volatile int32_t                m_callbackThread;  // +0x14  -1 outside the callback
    int32_t                         m_time;            // +0x18  ms, set once per update
    ListNode                        m_cues;            // +0x1C  linked through Cue::m_link
    int32_t                         m_updateInterval;  // +0x28  ms
    ListNode                        m_soundBanks;      // +0x2C  linked through SoundBank::m_link
    uint8_t                         m_unk38[0x44];
    GuestPtr<struct GlobalSettings> m_pSettings;       // +0x7C
    ListNode                        m_cueList80;       // +0x80  cues as well; why they are kept
                                                       //        apart from m_cues is unknown
    uint8_t                         m_unk8C[4];
    uint8_t                         m_lock[0x1C];      // +0x90  critical section
    uint8_t                         m_random[4];       // +0xAC
    uint8_t                         m_unkB0[0xC];
    uint32_t                        m_pGetOverlappedResult;  // +0xBC  file callback

    Result CheckNotCallback();                                         // @ 0x824484C0
    void AddCategoryInstance(uint16_t category);                       // @ 0x82448B78
    void RemoveCategoryInstance(uint16_t category);                    // @ 0x82448B90
    LimitResult LimitCategoryInstances(struct Sound* sound);           // @ 0x82448A48
    LimitResult LimitCueInstances(struct Cue* cue);                    // @ 0x82448A60
    float GetCategoryVolume(uint16_t category);                        // @ 0x82448AB8
    uint16_t FindVariable(const char* name);                           // @ 0x82448CF8
    VariableData* GetVariableData(uint16_t index);                     // @ 0x82448D10
    struct Variable* GetGlobalVariable(uint16_t index);                // @ 0x82448C60
    void DestroyCues(void* waveBank, struct SoundBank* bank, uint16_t cueIndex);  // @ 0x82448BA8
    void SetCueInstanceCount(struct SoundBank* bank, uint16_t cueIndex, int32_t count);  // @ 0x82448E88
    void DetachWaveBank(void* waveBank);                               // @ 0x824489F8
    int32_t Random(int32_t minimum, int32_t maximum);                  // @ 0x82447CE0
};

class EngineLock {
public:
    explicit EngineLock(Engine* engine) : m_section(engine->m_lock) {
        RtlEnterCriticalSection(m_section);
    }
    ~EngineLock() { RtlLeaveCriticalSection(m_section); }
    EngineLock(const EngineLock&) = delete;
    EngineLock& operator=(const EngineLock&) = delete;

private:
    void* m_section;
};

// Parsed global settings file. Slots used here: 0x08 GetVariableData,
// 0x18 GetParentCategory, 0x2C GetHeader.
struct GlobalSettings {
    uint32_t                m_vtable;            // +0x00
    GuestPtr<Engine>        m_pEngine;           // +0x04
    uint8_t                 m_unk08[0x60];
    GuestPtr<int32_t>       m_pCategoryCounts;   // +0x68
    GuestPtr<int32_t>       m_pCategorySoloed;   // +0x6C
    GuestPtr<int32_t>       m_pCategoryMuted;    // +0x70
    int32_t                 m_hasSoloCategory;   // +0x74
    GuestPtr<float>         m_pCategoryVolumes;  // +0x78
    GuestPtr<struct Variable> m_pVariables;      // +0x7C  global variables

    void AddCategoryInstance(uint16_t category);     // @ 0x8244D168
    void RemoveCategoryInstance(uint16_t category);  // @ 0x8244D1D8
    uint16_t FindVariable(const char* name);         // @ 0x8244CBD0
};

// Volume ramp used for fade-in and fade-out.
struct Fade {
    enum Direction : int32_t { kIdle = 0, kOut = 1, kIn = 2 };

    uint32_t m_vtable;     // +0x00  slot 0x00: fade-out finished, slot 0x04: fade-in finished
    float    m_gain;       // +0x04
    uint16_t m_duration;   // +0x08  ms
    int32_t  m_curve;      // +0x0C  1 logarithmic, 2 sine, otherwise linear
    int32_t  m_direction;  // +0x10
    float    m_position;   // +0x14

    void DestroyBase();                                            // @ 0x82453A38
    void Start(int32_t direction, uint16_t duration, int32_t curve);  // @ 0x82453A48
    void ApplyCurve();                                             // @ 0x82453A98
    bool Update();                                                 // @ 0x82453B48
};
static_assert(offsetof(Engine, m_pSettings) == 0x7C && offsetof(Engine, m_lock) == 0x90 &&
                  offsetof(Engine, m_random) == 0xAC,
              "Engine is overlaid on guest memory");
static_assert(sizeof(Fade) == 0x18, "Fade is overlaid on guest memory");

// A cue-local or global variable.
struct Variable {
    ListNode               m_link;        // +0x00  its vtable is the variable's
    GuestPtr<Engine>       m_pEngine;     // +0x0C
    GuestPtr<VariableData> m_pData;       // +0x10
    float                  m_value;       // +0x14
    ObserverList           m_observers;   // +0x18
    uint32_t               m_unkF0;       // +0xF0
    uint16_t               m_index;       // +0xF4
    GuestPtr<struct Cue>   m_pCue;        // +0xF8  null for global variables

    Variable* Construct();                                          // @ 0x8244B230
    void Init(Engine* engine, struct Cue* cue, uint16_t index, VariableData* data,
              uint32_t unkF0);                                      // @ 0x8244B008
    void Set(float value, bool force);                              // @ 0x8244B158
    void NotifyChanged();                                           // @ 0x8244B030
};
static_assert(offsetof(Variable, m_index) == 0xF4 && sizeof(Variable) == 0xFC,
              "Variable is overlaid on guest memory");

uint32_t GetTickCountMs();                                           // @ 0x82566F98
uint16_t HashName(const char* name, uint16_t tableSize);             // @ 0x82448290
void PostNotification(Engine* engine, Notification notification);    // forwards to 0x82449980

bool NamesEqual(const char* left, const char* right);

}  // namespace xact
