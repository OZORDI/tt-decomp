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
 * was not established are called m_reserved...
 *
 * All structures use the guest layout: pointers are 32-bit addresses, and
 * virtual functions are reached through guest vtables with CallSlot().
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "xam/xapi.h"
#include "platform/big_endian.hpp"
#include "platform/function_table.hpp"
#include "platform/host_address.h"
#include "rage/rage_allocator.h"

// Implemented elsewhere (kernel shim and the game's XMem overrides).
extern "C" void RtlInitializeCriticalSection(void* criticalSection);  // @ 0x82585ECC
extern "C" void RtlEnterCriticalSection(void* criticalSection);  // @ 0x82585E0C
extern "C" void RtlLeaveCriticalSection(void* criticalSection);  // @ 0x82585DFC
extern "C" void* XMemAlloc(uint32_t size, uint32_t attributes);             // @ 0x820C01B8
extern "C" void  XMemFree(void* memory, uint32_t attributes);               // @ 0x820C02D0

// Parts of the runtime that are not decompiled yet, under their catalogue names.
extern "C" void* GetCurrentThreadId();                                   // @ 0x82566B78  GetCurrentThreadId
extern "C" void*    rage_Alloc(uint32_t size);                               // @ 0x820DEC88  operator new

namespace xact {

// ── guest memory helpers ────────────────────────────────────────────────────

template <typename T>
T* FromGuest(uint32_t address) {
    return static_cast<T*>(HostPointer(address));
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

// What a function expects for a value that comes out of a file or of guest memory.
template <typename T> T  PlainArgument(T value) { return value; }
#if !TT_PLATFORM_XBOX360 && !defined(__BIG_ENDIAN__)  // there BigEndian<T> is T itself
template <typename T> T  PlainArgument(BigEndian<T> value) { return value; }
#endif
template <typename T> T* PlainArgument(GuestPtr<T> value) { return value; }

// Calls the virtual function stored `slotOffset` bytes into the vtable of
// `object`.
template <typename Result = void, typename... Args>
Result CallSlot(void* object, uint32_t slotOffset, Args... args) {
    const uint32_t vtable = *static_cast<uint32_t*>(object);
    return reinterpret_cast<Result (*)(void*, decltype(PlainArgument(args))...)>(FunctionInTable(vtable, slotOffset))(
        object, PlainArgument(args)...);
}

// A function whose 32-bit address is stored in guest memory.
template <typename Function>
Function FunctionFromGuest(uint32_t address) {
    return reinterpret_cast<Function>(HostPointer(address));
}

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

// ── reference counts ────────────────────────────────────────────────────────

// Base class of the engine and of other objects of the runtime.
struct RefCount {
    uint32_t m_vtable;  // +0x00  slots: deleting destructor, AddRef, Release, called at zero
    int32_t  m_count;   // +0x04

    int32_t Release();  // @ 0x8246BC00
};
constexpr uint32_t kSlotRefCountOnZero = 0x0C;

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

// What to do with one instance too many. The names are those of the XACT tool.
enum LimitBehavior : uint32_t {
    kLimitFail                  = 0,
    kLimitQueue                 = 1,
    kLimitReplaceOldest         = 2,
    kLimitReplaceQuietest       = 3,
    kLimitReplaceLowestPriority = 4,
};

constexpr uint8_t kUnlimited = 0xFF;

// Limit for the instances of a cue or of a category.
struct InstanceLimit {
    uint8_t  m_limit;        // +0x00  kUnlimited for none
    BigEndian<uint16_t> m_fadeInTime;   // +0x01  ms, for the new instance
    BigEndian<uint16_t> m_fadeOutTime;  // +0x03  ms, for the one that it replaces
    uint8_t  m_flags;        // +0x05  bits 0..1 fade curve, bits 3..5 LimitBehavior

    int32_t  Curve() const { return m_flags & 3; }
    uint32_t Behavior() const { return m_flags >> 3 & 7; }
};

struct CueData {
    uint8_t  m_flags;             // +0x00  see kCue*
    BigEndian<uint32_t> m_soundOffset;       // +0x01  sound, or variation table
    BigEndian<uint32_t> m_transitionOffset;  // +0x05
    InstanceLimit m_limit;        // +0x09
};
constexpr uint8_t kCueLimitActive  = 0x01;
constexpr uint8_t kCueNotPlayable  = 0x02;  // rejected by SoundBank::PlayOrPrepare(play)
constexpr uint8_t kCueSimpleSound  = 0x04;

struct SoundData {
    uint8_t  m_flags;         // +0x00
    BigEndian<uint16_t> m_category;      // +0x01
    uint8_t  m_volume;        // +0x03  index into the table at 0x82004AB0
    BigEndian<int16_t>  m_pitch;         // +0x04
    uint8_t  m_priority;      // +0x06
    BigEndian<uint16_t> m_entryLength;   // +0x07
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
    BigEndian<float>   m_initial;  // +0x01
    BigEndian<float>   m_min;      // +0x05
    BigEndian<float>   m_max;      // +0x09
};
constexpr uint8_t kVariablePublic   = 0x01;
constexpr uint8_t kVariableReadOnly = 0x02;
constexpr uint8_t kVariablePerCue   = 0x04;

struct CategoryData {
    InstanceLimit m_limit;           // +0x00
    BigEndian<uint16_t>      m_parentCategory;  // +0x06  kInvalidIndex for none
    uint8_t       m_volume;          // +0x08
    uint8_t       m_flags;           // +0x09  bit 0: background music, bit 1: public
};
constexpr uint8_t kCategoryPublic = 0x02;

// Start of the settings file. The offsets count from here.
struct GlobalSettingsHeader {
    uint8_t  m_lastModified[8];        // +0x00
    uint8_t  m_flags;                  // +0x08  bit 0: has category names, bit 1: has variable names
    BigEndian<uint16_t> m_categoryCount;          // +0x09
    BigEndian<uint16_t> m_variableCount;          // +0x0B
    BigEndian<uint16_t> m_categoryHashSize;       // +0x0D
    BigEndian<uint16_t> m_nameHashSize;           // +0x0F  for the names of the variables
    BigEndian<uint16_t> m_rpcCount;               // +0x11
    BigEndian<uint16_t> m_dspPresetCount;         // +0x13
    BigEndian<uint16_t> m_dspParameterCount;      // +0x15
    BigEndian<uint32_t> m_categoriesOffset;       // +0x17  CategoryData
    BigEndian<uint32_t> m_variablesOffset;        // +0x1B  VariableData
    BigEndian<uint32_t> m_categoryHashOffset;     // +0x1F  uint16_t, then the NameEntry of the categories
    BigEndian<uint32_t> m_categoryNamesOffset;    // +0x23  NameEntry
    BigEndian<uint32_t> m_variableHashOffset;     // +0x27  uint16_t, then the NameEntry of the variables
    BigEndian<uint32_t> m_variableNamesOffset;    // +0x2B  NameEntry
    BigEndian<uint32_t> m_reservedAfterVariableNames[2];  // +0x2F  not read, purpose unknown
    BigEndian<uint32_t> m_rpcsOffset;             // +0x37  RpcData, one behind the other
    BigEndian<uint32_t> m_dspPresetsOffset;       // +0x3B  not read, named by its place
    BigEndian<uint32_t> m_dspParametersOffset;    // +0x3F  DspParameter
};

// A curve that sets a parameter from a variable (runtime parameter control).
struct RpcPoint {
    enum Shape : uint8_t { kLinear = 0, kEaseIn = 1, kEaseOut = 2 };  // any other value is linear too

    BigEndian<float> m_x;      // +0x00
    BigEndian<float> m_y;      // +0x04
    uint8_t          m_shape;  // +0x08  of the line to the next point
};
static_assert(sizeof(RpcPoint) == 9, "RpcPoint is read from the settings file");

struct RpcData {
    BigEndian<uint16_t> m_variable;    // +0x00
    uint8_t             m_pointCount;  // +0x02
    BigEndian<uint16_t> m_parameter;   // +0x03  RpcParameter, or kRpcFirstReverbParameter and more
    // m_pointCount RpcPoint follow, ordered by m_x.

    const RpcPoint* Points() const { return reinterpret_cast<const RpcPoint*>(this + 1); }
};
static_assert(sizeof(RpcData) == 5, "RpcData is read from the settings file");

// What a curve sets. The numbers above these are parameters of the reverb.
enum RpcParameter : uint16_t {
    kRpcVolume               = 0,  // in 1/100 dB
    kRpcPitch                = 1,  // in 1/100 semitones
    kRpcReverbSend           = 2,  // in 1/100 dB
    kRpcFirstReverbParameter = 3,
};

// Variables with these numbers hold a time that is measured for each wave.
constexpr uint16_t kVariableAttackTime  = 1;
constexpr uint16_t kVariableReleaseTime = 2;

// Start value of one parameter of the reverb.
struct DspParameter {
    uint8_t          m_type;          // +0x00  not read, named by the public description of the format
    BigEndian<float> m_value;         // +0x01
    uint8_t          m_reserved[10];  // +0x05  not read
};
static_assert(sizeof(DspParameter) == 15, "DspParameter is read from the settings file");

struct SoundBankHeader {
    uint8_t  m_lastModified[8];    // +0x00
    uint8_t  m_flags;              // +0x08  bit 0: has cue names
    BigEndian<uint16_t> m_simpleCueCount;     // +0x09
    BigEndian<uint16_t> m_complexCueCount;    // +0x0B
    uint8_t  m_reservedAfterCueCounts[2];  // +0x0D  not read, purpose unknown
    BigEndian<uint16_t> m_nameHashSize;       // +0x0F
    uint8_t  m_waveBankCount;      // +0x11
    BigEndian<uint16_t> m_soundCount;           // +0x12  not read, as the other fields without a use below
    uint8_t  m_reservedAfterSoundCount[6];      // +0x14
    BigEndian<uint32_t> m_simpleCuesOffset;     // +0x1A  the first two fields of CueData
    BigEndian<uint32_t> m_complexCuesOffset;    // +0x1E  CueData
    uint8_t  m_reservedAfterCues[0x10];         // +0x22
    BigEndian<uint32_t> m_waveBankNamesOffset;  // +0x32  64 characters each
    BigEndian<uint32_t> m_cueHashOffset;        // +0x36  uint16_t, then the NameEntry of the cues
    BigEndian<uint32_t> m_cueNamesOffset;       // +0x3A  NameEntry
    BigEndian<uint32_t> m_soundsOffset;         // +0x3E
};
static_assert(sizeof(SoundBankHeader) == 0x42, "SoundBankHeader is read from sound bank files");

struct NameEntry {
    BigEndian<uint32_t> m_nameOffset;  // +0x00
    BigEndian<uint16_t> m_next;        // +0x04  index of the next entry with the same hash
};

// Event descriptor. The low five bits of m_header give the type and the next
// 24 bits an offset whose meaning depends on it.
struct EventData {
    BigEndian<uint32_t> m_header;     // +0x00
    BigEndian<uint16_t> m_randomDelay;  // +0x04  ms, at most this much is added to the time
    uint8_t  m_separator;  // +0x06
    BigEndian<uint32_t> m_marker;     // +0x07
    BigEndian<uint16_t> m_repeatCount;     // +0x0B
    BigEndian<uint16_t> m_repeatInterval;  // +0x0D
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
        struct {
            uint32_t m_pWaveBank;  // +0x09
            uint16_t m_waveIndex;  // +0x0D
            uint16_t m_cueIndex;   // +0x0F
            uint32_t m_pSoundBank; // +0x11
            uint32_t m_pCue;       // +0x15
        } m_wave;
        struct {
            uint16_t m_cueIndex;   // +0x09
            uint32_t m_pBank;      // +0x0B
            uint32_t m_pCue;       // +0x0F
            uint32_t m_value;      // +0x13  from the marker's data
        } m_marker;
        uint32_t m_pBank;          // +0x09  bank notifications
    };
    uint8_t m_padding[3];
};
static_assert(sizeof(Notification) == 0x20, "Notification is passed in four registers");

// Which notifications the game wants, as in the public interface. 0 stands for every object.
struct NotificationDescription {
    uint8_t  m_type;        // +0x00
    uint8_t  m_flags;       // +0x01  see kNotificationPersists
    uint32_t m_pSoundBank;  // +0x02
    uint32_t m_pWaveBank;   // +0x06
    uint32_t m_pCue;        // +0x0A
    uint16_t m_cueIndex;    // +0x0E  kInvalidIndex for every cue
    uint32_t m_context;     // +0x10  given back in the notification
};
constexpr uint8_t kNotificationPersists = 0x01;  // the request stays after its first notification

struct NotificationRequest {
    ListNode                m_link;         // +0x00
    uint32_t                m_reservedAfterLink;  // +0x0C  purpose unknown
    NotificationDescription m_description;  // +0x10

    NotificationRequest* Construct(const NotificationDescription* description);  // @ 0x82451B58
};
NotificationRequest* DeleteNotificationRequest(NotificationRequest* request, uint32_t flags);  // table 0x8200460C [0] @ 0x82451B08

// One or two comparisons that decide whether an event happens.
struct Condition {
    enum OperandType : uint32_t { kVariable = 0, kConstant = 1 };  // otherwise a random number between the two values
    enum Comparison : uint32_t { kLess = 0, kLessOrEqual, kGreater, kGreaterOrEqual, kEqual };  // otherwise not equal
    enum Junction : uint32_t { kFirstOnly = 0, kAnd = 1, kOr = 2 };  // 3: exactly one of them

    union Operand {
        BigEndian<uint16_t> m_variable;
        BigEndian<float>    m_values[2];
    };

    uint8_t m_operandTypes;   // +0x00  two bits for each operand
    Operand m_operands[4];    // +0x01  left and right of the first, then of the second comparison
    uint8_t m_operators;      // +0x21  bits 0..1 Junction, 2..4 first and 5..7 second Comparison
};
static_assert(sizeof(Condition) == 0x22, "Condition is read from sound bank files");

// How an event changes a value.
struct ValueChange {
    enum Operation : uint32_t { kReplace = 0, kAdd = 1, kSubtract = 2, kScale = 3 };
    enum Source : uint32_t { kVariable = 0, kConstant = 1 };  // otherwise a random number between the two values

    uint8_t m_flags;  // +0x00  bits 0..1 Operation, bits 2..3 Source
    union {
        BigEndian<uint16_t> m_variable;
        BigEndian<float>    m_values[2];
    };                // +0x01

    uint32_t GetOperation() const { return m_flags & 3; }
    uint32_t GetSource() const { return m_flags >> 2 & 3; }
};
static_assert(sizeof(ValueChange) == 9, "ValueChange is read from sound bank files");
#pragma pack(pop)

enum NotificationType : uint8_t {
    kNotifyCuePrepared        = 1,
    kNotifyCuePlay            = 2,
    kNotifyCueStop            = 3,
    kNotifyCueDestroyed       = 4,
    kNotifyMarker             = 5,
    kNotifySoundBankDestroyed = 6,
    kNotifyWaveBankDestroyed  = 7,
    kNotifyLocalVariableChanged  = 8,
    kNotifyGlobalVariableChanged = 9,
    kNotifyWavePlay           = 12,
    kNotifyWaveStop           = 13,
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

// What the game gives to Engine::Initialize.
struct RuntimeParameters {
    uint32_t m_lookAheadTime;          // +0x00  ms
    uint32_t m_pSettings;              // +0x04  the settings file in memory, or null
    uint32_t m_settingsSize;           // +0x08
    uint32_t m_flags;                  // +0x0C  see kOwnsMemory
    uint32_t m_memoryAttributes;       // +0x10
    uint32_t m_pReadFile;              // +0x14  null for the default
    uint32_t m_pGetOverlappedResult;   // +0x18  null for the default
    uint32_t m_pNotificationCallback;  // +0x1C
};
constexpr uint32_t kOwnsMemory = 0x01;  // the library frees the file data; the same for the banks

struct Engine {
    uint32_t                        m_vtable;          // +0x00
    uint32_t                        m_refCountVtable;  // +0x04
    int32_t                         m_refCount;        // +0x08
    GuestPtr<struct Renderer>       m_pRenderer;       // +0x0C  see xdk/xact/xact_voice.hpp; deleted at the end of ShutDown
    uint32_t                        m_pNotificationCallback;  // +0x10
    volatile int32_t                m_callbackThread;  // +0x14  -1 outside the callback
    int32_t                         m_time;            // +0x18  ms, set once per update
    ListNode                        m_cues;            // +0x1C  linked through Cue::m_link
    int32_t                         m_updateInterval;  // +0x28  ms
    ListNode                        m_soundBanks;      // +0x2C  linked through SoundBank::m_link
    ListNode                        m_waveBanks;       // +0x38  linked through WaveBank::m_link
    int32_t                         m_isInitialized;   // +0x44
    uint32_t                        m_reservedAfterInitialized;  // +0x48  only cleared, purpose unknown
    ListNode                        m_releasedWaves;   // +0x4C  waves that a track no longer uses
    ListNode                        m_reservedList;    // +0x58  always empty, purpose unknown
    ListNode                        m_notifications;   // +0x64  NotificationRequest
    ListNode                        m_endedNotifications;  // +0x70  to be deleted in the next update
    GuestPtr<struct GlobalSettings> m_pSettings;       // +0x7C
    ListNode                        m_queuedCues;      // +0x80  they wait until a limit lets them play
    uint32_t                        m_lockVtable;      // +0x8C
    uint8_t                         m_lock[0x1C];      // +0x90  critical section
    uint32_t                        m_random;          // +0xAC  state of the random generator
    uint32_t                        m_randomRange;     // +0xB0
    int32_t                         m_isShutDown;      // +0xB4
    uint32_t                        m_pReadFile;       // +0xB8  file callback
    uint32_t                        m_pGetOverlappedResult;  // +0xBC  file callback

    // ── public interface, with the places in the table at 0x82003DE0 from [2] on ──
    Result  Initialize(const struct RuntimeParameters* parameters);    // [2]  @ 0x82448558
    Result  CreateSoundBank(void* data, uint32_t size, uint32_t flags, uint32_t memoryAttributes,
                            GuestPtr<struct SoundBank>* result);       // [5]  @ 0x82449158
    Result  CreateInMemoryWaveBank(void* data, uint32_t size, uint32_t flags, uint32_t memoryAttributes,
                                   GuestPtr<struct WaveBank>* result);  // [6]  @ 0x82449280
    Result  CreateStreamingWaveBank(const struct StreamingParameters* parameters,
                                    GuestPtr<struct WaveBank>* result);  // [7]  @ 0x824493A8
    uint16_t GetCategory(const char* name);                            // [10] @ 0x82448728
    Result  StopCategory(uint16_t category, uint32_t flags);           // [11] @ 0x8244A020
    Result  SetCategoryVolume(uint16_t category, float volume);        // [12] @ 0x824487B0
    Result  PauseCategory(uint16_t category, int32_t isPaused);        // [13] @ 0x824496A8
    uint16_t GetVariableIndex(const char* name);                       // [14] @ 0x82449798
    Result  SetVariable(uint16_t index, float value);                  // [15] @ 0x82449830
    Result  GetVariable(uint16_t index, float* value);                 // [16] @ 0x824498E8
    int32_t AddRef();                                                  // @ 0x82448DB8
    int32_t Release();                                                 // @ 0x82448E10
    Result  ShutDown();                                                // @ 0x82449C98
    Result  DoWork();                                                  // @ 0x82449E28

    // ── for the other objects ──
    Engine* Construct();                                               // @ 0x82449000
    void Destroy();                                                    // @ 0x8244A2A0
    void DestroyReleasedWaves();                                       // @ 0x82449B50
    void DeleteQueuedCues(struct GlobalSettings* settings, uint16_t category);  // @ 0x82449C20
    void UpdatePlayback();                                             // @ 0x82448878, called by the renderer
    void AddCue(struct Cue* cue);                                      // @ 0x82449B00
    void QueueCue(struct Cue* cue);                                    // @ 0x82449BD0
    Result StopCues(struct SoundBank* bank, uint16_t cueIndex, int32_t immediate, int32_t wait);  // @ 0x8244A158
    float RandomFloat(float minimum, float maximum);                   // @ 0x82447D48
    bool EvaluateCondition(const Condition* condition);                // @ 0x82447DD0
    void ChangeValue(float* value, const ValueChange* change, float unit);  // @ 0x82448170
    bool Matches(const Notification& notification, const NotificationDescription& description);  // @ 0x82448308
    bool IsValidDescription(const NotificationDescription* description);     // @ 0x82451988
    Result RegisterNotification(const NotificationDescription* description);    // [8] @ 0x824494A0
    Result UnregisterNotification(const NotificationDescription* description);  // [9] @ 0x824495A8
    uint16_t HashName(const char* name, uint16_t tableSize) const;     // @ 0x82448290
    Result CheckNotCallback();                                         // @ 0x824484C0
    void AddCategoryInstance(uint16_t category);                       // @ 0x82448B78
    void RemoveCategoryInstance(uint16_t category);                    // @ 0x82448B90
    LimitResult LimitCategoryInstances(struct Sound* sound);           // @ 0x82448A48
    LimitResult LimitCueInstances(struct Cue* cue);                    // @ 0x82448A60
    float GetCategoryVolume(uint16_t category);                        // @ 0x82448AB8
    bool IsBackgroundMusic(uint16_t category);                         // @ 0x82448CD0
    uint16_t FindVariable(const char* name);                           // @ 0x82448CF8
    VariableData* GetVariableData(uint16_t index);                     // @ 0x82448D10
    struct Variable* GetGlobalVariable(uint16_t index);                // @ 0x82448C60
    void DestroyCues(void* waveBank, struct SoundBank* bank, uint16_t cueIndex);  // @ 0x82448BA8
    void SetCueInstanceCount(struct SoundBank* bank, uint16_t cueIndex, int32_t count);  // @ 0x82448E88
    void DetachWaveBank(void* waveBank);                               // @ 0x824489F8
    int32_t Random(int32_t minimum, int32_t maximum);                  // @ 0x82447CE0
    uint32_t RandomUnsigned(uint32_t minimum, uint32_t maximum);       // @ 0x82447C78
    struct WaveBank* FindWaveBank(const char* name);                   // @ 0x82448950
    RpcData* GetRpcData(uint32_t offset);                              // @ 0x82448D90
    void ReleaseWave(struct Wave* wave);                               // @ 0x82449B30

private:
    void GetOperand(uint32_t type, const Condition::Operand& operand, float* value);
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

// Parameters of the reverb, with the names of the public XAudio2 reverb.
struct ReverbParameters {
    uint32_t m_reflectionsDelay;     // +0x00  ms
    uint32_t m_reverbDelay;          // +0x04  ms
    uint32_t m_positionLeft;         // +0x08
    uint32_t m_positionRight;        // +0x0C
    uint32_t m_positionMatrixLeft;   // +0x10
    uint32_t m_positionMatrixRight;  // +0x14
    uint32_t m_earlyDiffusion;       // +0x18
    uint32_t m_lateDiffusion;        // +0x1C
    uint32_t m_lowEqGain;            // +0x20
    uint32_t m_lowEqCutoff;          // +0x24
    uint32_t m_highEqGain;           // +0x28
    uint32_t m_highEqCutoff;         // +0x2C
    uint32_t m_rearDelay;            // +0x30  ms
    float    m_roomFilterFrequency;  // +0x34  Hz
    float    m_roomFilterMain;       // +0x38  dB
    float    m_roomFilterHighFrequency;  // +0x3C  dB
    float    m_reflectionsGain;      // +0x40  dB
    float    m_reverbGain;           // +0x44  dB
    float    m_decayTime;            // +0x48  s
    float    m_density;              // +0x4C  percent
    float    m_roomSize;             // +0x50  feet
    float    m_wetDryMix;            // +0x54  percent
};
static_assert(sizeof(ReverbParameters) == 0x58, "ReverbParameters is overlaid on guest memory");

// Parsed global settings file. Slots used here: 0x08 GetVariableData,
// 0x18 GetParentCategory, 0x2C GetHeader.
struct GlobalSettings {
    uint32_t                m_vtable;            // +0x00
    GuestPtr<Engine>        m_pEngine;           // +0x04
    GuestPtr<struct SubmixVoice> m_pEffect;      // +0x08  the reverb, made by the renderer when the settings have effect parameters
    ReverbParameters        m_reverbParameters;  // +0x0C
    uint16_t                m_effectRpcCount;    // +0x64  RPCs that set an effect parameter
    GuestPtr<int32_t>       m_pCategoryCounts;   // +0x68
    GuestPtr<int32_t>       m_pCategorySoloed;   // +0x6C
    GuestPtr<int32_t>       m_pCategoryMuted;    // +0x70
    int32_t                 m_hasSoloCategory;   // +0x74
    GuestPtr<float>         m_pCategoryVolumes;  // +0x78
    GuestPtr<struct Variable> m_pVariables;      // +0x7C  global variables
    GuestPtr<struct RpcInstance> m_pEffectRpcs;  // +0x80  the element count precedes them, as for m_pVariables
    GuestPtr<GlobalSettingsHeader> m_pHeader;    // +0x84
    uint32_t                m_memoryAttributes;  // +0x88  XMemFree attributes of the file data
    uint32_t                m_size;              // +0x8C
    int32_t                 m_ownsMemory;        // +0x90

    GlobalSettings* ConstructBase(Engine* engine);                   // @ 0x8244C6D8
    GlobalSettings* Construct(Engine* engine);                       // @ 0x8244B330
    Result Load(void* data, uint32_t size, int32_t ownsMemory, uint32_t memoryAttributes);  // @ 0x8244B870
    Result CreateCategoriesAndVariables();                           // @ 0x8244CD40
    Result AttachEffectRpcs(void* data);                             // @ 0x8244BAA0
    void DestroyBase();                                              // @ 0x8244C980
    void Destroy();                                                  // @ 0x8244B7E0
    GlobalSettings* DeleteBase(uint32_t flags);                      // @ 0x8244D2B8

    // Virtual functions that read the settings file, with their places in the table at 0x82003E58.
    GlobalSettings*     Delete(uint32_t flags);                      // [0]  @ 0x8244BCF8
    const CategoryData* GetCategory(uint16_t category);              // [1]  @ 0x8244B508
    const VariableData* GetVariableData(uint16_t index);             // [2]  @ 0x8244B568
    const void*         GetAt(uint32_t offset);                      // [3], [14], [17] @ 0x8244B7A0
    uint8_t             GetCategoryLimit(uint16_t category);         // [4]  @ 0x8244B5C0
    uint8_t             GetLimitBehavior(uint16_t category);         // [5]  @ 0x8244B5F0
    uint16_t            GetParentCategory(uint16_t category);        // [6]  @ 0x8244B628
    uint8_t             GetCategoryFileVolume(uint16_t category);    // [7]  @ 0x8244B658
    bool                IsBackgroundMusic(uint16_t category);        // [8]  @ 0x8244B758
    uint16_t            GetCategoryIndex(const NameEntry* entry);    // [9]  @ 0x8244B688
    uint16_t            GetVariableIndex(const NameEntry* entry);    // [10] @ 0x8244B6F0
    const GlobalSettingsHeader* GetHeader();                         // [11] @ 0x8244B380
    const BigEndian<uint16_t>* GetCategoryHashTable();                      // [12] @ 0x8244B388
    const NameEntry*    GetCategoryNameEntry(uint16_t index);        // [13] @ 0x8244B3E8
    const BigEndian<uint16_t>* GetVariableHashTable();                      // [15] @ 0x8244B448
    const NameEntry*    GetVariableNameEntry(uint16_t index);        // [16] @ 0x8244B4A8

    void AddCategoryInstance(uint16_t category);     // @ 0x8244D168
    void RemoveCategoryInstance(uint16_t category);  // @ 0x8244D1D8
    uint16_t FindCategory(const char* name);         // @ 0x8244CA80
    void SetCategoryVolume(uint16_t category, float volume);  // @ 0x8244D248
    uint16_t FindVariable(const char* name);         // @ 0x8244CBD0
    bool IsCategoryWithin(uint16_t category, uint16_t ancestor);  // @ 0x8244C718
    LimitResult LimitCategoryInstances(struct Sound* sound);      // @ 0x8244D310
    LimitResult LimitCueInstances(struct Cue* cue);               // @ 0x8244D6F0
    bool CanStart(struct Cue* cue);                               // @ 0x8244DA40
    Result CreateReverb();                                        // @ 0x8244B950
    void StoreReverbParameter(uint16_t index, float value);       // @ 0x8244C790
    Result SetReverbParameter(uint16_t index, float value);       // @ 0x8244C928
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

    void ConstructBase();                                          // @ 0x82453A08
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
    uint32_t               m_reservedAfterObservers;  // +0xF0  always 0, purpose unknown
    uint16_t               m_index;       // +0xF4
    GuestPtr<struct Cue>   m_pCue;        // +0xF8  null for global variables

    Variable* Construct();                                          // @ 0x8244B230
    void Init(Engine* engine, struct Cue* cue, uint16_t index, VariableData* data,
              uint32_t reservedAfterObservers);                                      // @ 0x8244B008
    void Set(float value, bool force);                              // @ 0x8244B158
    void NotifyChanged();                                           // @ 0x8244B030
    void Destroy();                                                 // @ 0x8244B2A8
};
void* DeleteVariable(Variable* variable, uint32_t flags);           // @ 0x8244D0B8
static_assert(offsetof(Variable, m_index) == 0xF4 && sizeof(Variable) == 0xFC,
              "Variable is overlaid on guest memory");

void PostNotification(Engine* engine, Notification notification);    // @ 0x82449980
Engine* DeleteEngine(Engine* engine, uint32_t flags);                // @ 0x8244A330
RefCount* DeleteRefCount(RefCount* object, uint32_t flags);          // @ 0x82448F20
uint32_t* DeleteCriticalSection(uint32_t* section, uint32_t flags);  // @ 0x82448F68
ListNode* DeleteListNode(ListNode* node, uint32_t flags);            // @ 0x82448FB0
Engine* DeleteEngineFromRefCount(void* refCount, uint32_t flags);    // @ 0x82449140
int32_t AddRefFromRefCount(void* refCount);                          // @ 0x82449148
int32_t ReleaseFromRefCount(void* refCount);                         // @ 0x82449150
uint32_t NextShuffledRandom(uint32_t* seed);                         // @ 0x82568858

bool NamesEqual(const char* left, const char* right);

}  // namespace xact
