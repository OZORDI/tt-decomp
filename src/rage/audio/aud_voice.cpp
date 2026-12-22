/**
 * aud_voice.cpp — Existing rage audio implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "rage_audio.hpp"
#include "game/pong_strings.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace rage {

namespace {

struct audCommandHeader {
    uint8_t m_class;
    uint8_t m_channel;
    uint16_t m_commandId;
};

class audSfxEntryView {
  public:
    explicit audSfxEntryView(const void* rawEntry) : m_pRaw(static_cast<const uint8_t*>(rawEntry)) {}

    bool IsNull() const { return m_pRaw == nullptr; }

    int32_t GetBankSlot() const { return Read<int32_t>(kBankSlotOffset); }

    void* GetBankEntryData() const { return Read<void*>(kBankEntryOffset); }

    bool ShouldEmitPlayEvent() const { return Read<uint8_t>(kEmitPlayEventOffset) != 0; }

  private:
    template <typename T> T Read(std::size_t offset) const {
        T value{};
        std::memcpy(&value, m_pRaw + offset, sizeof(value));
        return value;
    }

    static constexpr std::size_t kBankSlotOffset = 0x04;
    static constexpr std::size_t kBankEntryOffset = 0x08;
    static constexpr std::size_t kEmitPlayEventOffset = 0x0D;

    const uint8_t* m_pRaw;
};

} // namespace

} // namespace rage

// Dependencies used by this implementation group.

namespace rage {

extern "C" {
void audDebugLog(const char* fmt, ...);

float audRandom_Float(void* context);
}

extern void audVoiceSfx_PlayInternal(void* streamRef, int32_t bankSlot, void* bankEntryData, float volume, float pitch,
                                     float pan, float playVariance, uint32_t userParamA, uint32_t userParamB,
                                     uint8_t userParamC);

extern void audVoiceNonStream_Play(void* streamRef, int32_t bankSlot, uint32_t bankEntryData, float volume, float pitch,
                                   float pan, float playVariance, uint32_t userParamA, uint32_t userParamB,
                                   uint8_t userParamC);

extern void audVoiceSfx_SetPaused(void* sfxRef, int flag);

extern void audVoiceStream_SetPaused(void* streamRef, int flag);

extern const float g_audZeroConst;

extern const float g_audRandomConstants[3];

extern const float g_audVolumeScaleFactor;

extern const float g_audVolumeOffset;

extern uint32_t g_audCommandWriteIndex;

extern uint32_t* g_pAudCommandRingBuffer;

extern uint8_t g_audSfxVoiceFreeList[];

extern uint8_t g_audStreamVoiceFreeList[];

extern uint32_t* g_pAudSystemActiveFlag;

extern void* g_audVoiceStream_vtable_intermediate[];

extern void* g_audVoiceStream_vtable[];

namespace {

void PushSfxPlayCommand(uint32_t streamHandle);

void PushAudioCommand(uint8_t cmdClass, uint16_t cmdId, uint8_t paramCount, const uint32_t* params);

} // namespace

void* audVoiceFreeList_Dequeue(void* listHead);

void audCommand_Enqueue(uint8_t cmdClass, uint16_t cmdId, const uint32_t* params, uint8_t paramCount);

namespace {

constexpr int32_t kInvalidBankSlot = -1;

constexpr uint8_t kAudioCommandClass = 2;

constexpr uint16_t kSfxPlayCommandId = 16387;

const float& g_playVarianceThreshold = g_audZeroConst;

const float& g_playVarianceScale = g_audRandomConstants[1];

uint32_t& g_audioCommandWriteIndex = g_audCommandWriteIndex;

uint32_t*& g_pAudioCommandRing = g_pAudCommandRingBuffer;

void PushSfxPlayCommand(uint32_t streamHandle) {
    audCommandHeader* const header =
        reinterpret_cast<audCommandHeader*>(&g_pAudioCommandRing[g_audioCommandWriteIndex]);

    header->m_class = kAudioCommandClass;
    header->m_channel = kAudioCommandClass;
    header->m_commandId = kSfxPlayCommandId;

    g_pAudioCommandRing[g_audioCommandWriteIndex + 1] = streamHandle;
    g_audioCommandWriteIndex += 2;
}

} // namespace

// namespace
void audVoiceSfx::PlayByEntry(void* entry, float volume, float pitch, float pan, float playVariance,
                              uint32_t userParamA, uint32_t userParamB, uint8_t userParamC) {
    const audSfxEntryView bankEntry(entry);
    if (bankEntry.IsNull() || bankEntry.GetBankSlot() == kInvalidBankSlot) {
        audDebugLog("audVoiceSfx::PlayByEntry - invalid entry (%p)", entry);
        return;
    }

    if (playVariance > g_playVarianceThreshold) {
        const float randomSample = audRandom_Float(this);
        playVariance = randomSample * g_playVarianceScale;
    }

    if (bankEntry.ShouldEmitPlayEvent()) {
        uint32_t streamHandle = 0;
        std::memcpy(&streamHandle, m_pSfxRef, sizeof(streamHandle));
        PushSfxPlayCommand(streamHandle);
    }

    audVoiceSfx_PlayInternal(m_pSfxRef, bankEntry.GetBankSlot(), bankEntry.GetBankEntryData(), volume, pitch, pan,
                             playVariance, userParamA, userParamB, userParamC);
}

// ═════════════════════════════════════════════════════════════════════════════
// rage::audVoice — Audio Voice Base Class
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::~audVoice (vfn_0) @ 0x82163358 | size: 0x74
//
// Destructor for audVoice base class. Unlinks this voice from a doubly-linked
// list (likely a global voice manager list) and optionally frees the memory
// if the destructor flag indicates scalar deletion.
//
// The voice maintains prev/next pointers at offsets +4 and +8 for intrusive
// list management.
// ─────────────────────────────────────────────────────────────────────────────
audVoice::~audVoice() {
    // Update vtable to base audVoice vtable (for proper cleanup)
    // vtable = &audVoice_vtable; // Handled by compiler

    // Unlink from doubly-linked list
    // Structure: [vtable][prev*][next*]...

    void** prevNode = reinterpret_cast<void**>(*reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(this) + 4));
    void** nextNode = reinterpret_cast<void**>(*reinterpret_cast<uint32_t*>(reinterpret_cast<char*>(this) + 8));

    // If we have a previous node, update its next pointer
    if (prevNode) {
        prevNode[2] = nextNode; // prev->next = this->next
    }

    // If we have a next node, update its prev pointer
    if (nextNode) {
        nextNode[1] = prevNode; // next->prev = this->prev
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::Stop @ 0x82163190 | size: 0xC
//
// Unimplemented stub - logs a message and returns.
// ─────────────────────────────────────────────────────────────────────────────
void audVoice::Stop() {
    audDebugLog(reinterpret_cast<const char*>(0x82035770));
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::StopImmediate @ 0x821631A0 | size: 0xC
//
// Unimplemented stub - logs a message and returns.
// ─────────────────────────────────────────────────────────────────────────────
void audVoice::StopImmediate() {
    audDebugLog(reinterpret_cast<const char*>(0x82035794));
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::Play @ 0x821631B0 | size: 0xC
//
// Unimplemented stub - logs format string "char_%l_%s".
// ─────────────────────────────────────────────────────────────────────────────
void audVoice::Play() {
    audDebugLog(g_str_audVoiceSfx_formatChar);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::StopAndRelease @ 0x821631C0 | size: 0xC
//
// Unimplemented stub - logs format string "_%s".
// ─────────────────────────────────────────────────────────────────────────────
void audVoice::StopAndRelease() {
    audDebugLog(g_str_audVoiceSfx_formatSuffix);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::SetLooping @ 0x821631D0 | size: 0xC
//
// Unimplemented stub - logs format string "_%l".
// ─────────────────────────────────────────────────────────────────────────────
void audVoice::SetLooping(uint32_t handle, bool loop) {
    audDebugLog(g_str_audVoiceSfx_formatLevel);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoice::IsPlaying @ 0x821631E0 | size: 0x2C
//
// Unimplemented stub - logs a message and returns false.
// ─────────────────────────────────────────────────────────────────────────────
bool audVoice::IsPlaying() {
    audDebugLog(g_str_audVoiceSfx_ankle);
    return false;
}

namespace {

uint32_t& g_cmdWriteIndex = g_audCommandWriteIndex;

// reuses file-scope extern
uint32_t*& g_pCmdRing = g_pAudCommandRingBuffer;

// reuses file-scope extern

// Packed command header written into the ring buffer as a single uint32_t:
//   byte 0: command class (voice type)
//   byte 1: parameter count + 1
//   bytes 2-3: command ID
void PushAudioCommand(uint8_t cmdClass, uint16_t cmdId, uint8_t paramCount, const uint32_t* params) {
    uint32_t idx = g_cmdWriteIndex;
    uint32_t* slot = &g_pCmdRing[idx];

    // Write header: class | (paramCount+1) | cmdId
    uint8_t* hdr = reinterpret_cast<uint8_t*>(slot);
    hdr[0] = cmdClass;
    hdr[1] = paramCount + 1;
    *reinterpret_cast<uint16_t*>(hdr + 2) = cmdId;

    idx += 1;

    // Copy parameter words
    if (paramCount > 0) {
        uint32_t* dst = &g_pCmdRing[idx];
        for (uint8_t i = 0; i < paramCount; i++) {
            dst[i] = params[i];
        }
        idx += paramCount;
    }

    g_cmdWriteIndex = idx;
}

} // namespace

// namespace

// ═════════════════════════════════════════════════════════════════════════════
// audVoiceSfx — SFX Voice Functions
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceFreeList_Dequeue @ 0x821632F8 | size: 0x5C
//
// Dequeues the first voice node from an intrusive doubly-linked list (the
// voice free list), then re-links it into a second list (the active voice
// list sentinel at g_audSfxVoiceFreeList+4). Returns the dequeued node, or nullptr
// if the list is empty or points to itself (sentinel-only).
// ─────────────────────────────────────────────────────────────────────────────
void* audVoiceFreeList_Dequeue(void* listHead) // @ 0x821632F8
{
    uint32_t* head = static_cast<uint32_t*>(listHead);
    uint32_t* node = reinterpret_cast<uint32_t*>(head[2]); // head->next (+8)

    // If next points back to head, list is empty
    if (node == head) {
        return nullptr;
    }
    if (node == nullptr) {
        return nullptr;
    }

    // Unlink node from source list: head->next = node->next
    uint32_t* nodeNext = reinterpret_cast<uint32_t*>(node[2]);
    head[2] = reinterpret_cast<uintptr_t>(nodeNext);
    // nodeNext->prev = head
    nodeNext = reinterpret_cast<uint32_t*>(node[2]);
    nodeNext[1] = reinterpret_cast<uintptr_t>(head);

    // Insert into active list at g_audSfxVoiceFreeList+4 (sentinel)
    uint32_t* activeSentinel = reinterpret_cast<uint32_t*>(&g_audSfxVoiceFreeList[4]);
    uint32_t* activeTail = reinterpret_cast<uint32_t*>(activeSentinel[1]); // sentinel->prev

    if (activeTail != nullptr) {
        activeTail[2] = reinterpret_cast<uintptr_t>(node); // tail->next = node
        activeTail = reinterpret_cast<uint32_t*>(activeSentinel[1]);
    }

    node[1] = reinterpret_cast<uintptr_t>(activeTail);     // node->prev = tail
    node[2] = reinterpret_cast<uintptr_t>(activeSentinel); // node->next = sentinel
    activeSentinel[1] = reinterpret_cast<uintptr_t>(node); // sentinel->prev = node

    return node;
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceStream_GetStreamRef @ 0x82163D28 | size: 0x60
//
// Allocates a voice node from the stream free list by calling
// audVoiceFreeList_Dequeue. If allocation fails and the audio system is active,
// logs a warning. Returns the allocated node (or nullptr).
// ─────────────────────────────────────────────────────────────────────────────
void* audVoiceStream_GetStreamRef() // @ 0x82163D28
{
    void* node = audVoiceFreeList_Dequeue(&g_audStreamVoiceFreeList[0]);
    if (node == nullptr) {
        // Check if audio system is active (flag at offset +4 of the pointer)
        uint8_t* sysPtr = reinterpret_cast<uint8_t*>(g_pAudSystemActiveFlag);
        if (sysPtr != nullptr && sysPtr[4] != 0) {
            audDebugLog("audVoiceStream::GetStreamRef - no free stream voices");
        }
    }
    return node;
}

// ─────────────────────────────────────────────────────────────────────────────
// audCommand_Enqueue @ 0x821AAEE8 | size: 0x70
//
// Low-level audio command enqueue. Writes a command header (class, id,
// param count) and copies parameter words into the ring buffer.
// ─────────────────────────────────────────────────────────────────────────────
void audCommand_Enqueue(uint8_t cmdClass, uint16_t cmdId, // @ 0x821AAEE8
                        const uint32_t* params, uint8_t paramCount) {
    PushAudioCommand(cmdClass, cmdId, paramCount, params);
}

// ─────────────────────────────────────────────────────────────────────────────
// audCommand_SetEnabled @ 0x821AAF58 | size: 0x54
//
// Sends a boolean-valued audio command (cmdId 4124 = 0x101C).
// Packs {voiceHandle, boolValue} as two uint32_t params.
// Used to enable/disable a voice stream.
// ─────────────────────────────────────────────────────────────────────────────
void audCommand_SetEnabled(uint32_t voiceHandle, bool enabled) // @ 0x821AAF58
{
    uint32_t params[2];
    params[0] = voiceHandle;
    params[1] = enabled ? 1u : 0u;

    audCommand_Enqueue(1, 4124, params, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// audCommand_SetVolumePair @ 0x821AAFB0 | size: 0x6C
//
// Sends a volume-pair command (cmdId 4125 = 0x101D).
// Converts two float volumes (0.0..1.0 range) to integer scale and packs
// {voiceHandle, scaledVol1, scaledVol2} as three uint32_t params.
// ─────────────────────────────────────────────────────────────────────────────
void audCommand_SetVolumePair(uint32_t voiceHandle, float vol1, float vol2) // @ 0x821AAFB0
{
    uint32_t params[3];
    params[0] = voiceHandle;

    float offset = g_audVolumeOffset;
    float scale = g_audVolumeScaleFactor;
    params[1] = static_cast<uint32_t>(static_cast<int32_t>((vol1 - offset) * scale));
    params[2] = static_cast<uint32_t>(static_cast<int32_t>((vol2 - offset) * scale));

    audCommand_Enqueue(1, 4125, params, 3);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::SetReverbVolume @ 0x821639A0 | size: 0x88
//
// Sets reverb send volume on an SFX voice. Reads the bank entry from the
// voice's sfxRef, validates it, converts the float volume to integer scale,
// and enqueues a reverb volume command (cmdId 16398 = 0x400E).
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceSfx::SetReverbVolume(void* bankEntry, float volume) // @ 0x821639A0
{
    int32_t bankSlot = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 4);

    if (bankSlot == -1) {
        audDebugLog("audVoiceSfx::SetReverbVolume - bank not resident for SFX entry (%p)", bankEntry);
        return;
    }

    uint32_t* sfxData = static_cast<uint32_t*>(m_pSfxRef);
    uint32_t voiceHandle = sfxData[0];

    float offset = g_audVolumeOffset;
    float scale = g_audVolumeScaleFactor;
    uint32_t params[2];
    params[0] = voiceHandle;
    params[1] = static_cast<uint32_t>(static_cast<int32_t>((volume - offset) * scale));

    audCommand_Enqueue(2, 16398, params, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::SetEffectVolume @ 0x82163A28 | size: 0x88
//
// Sets effect send volume on an SFX voice. Same structure as SetReverbVolume
// but uses cmdId 16401 = 0x4011.
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceSfx::SetEffectVolume(void* bankEntry, float volume) // @ 0x82163A28
{
    int32_t bankSlot = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 4);

    if (bankSlot == -1) {
        audDebugLog("audVoiceSfx::SetEffectVolume - bank not resident for SFX entry (%p)", bankEntry);
        return;
    }

    uint32_t* sfxData = static_cast<uint32_t*>(m_pSfxRef);
    uint32_t voiceHandle = sfxData[0];

    float offset = g_audVolumeOffset;
    float scale = g_audVolumeScaleFactor;
    uint32_t params[2];
    params[0] = voiceHandle;
    params[1] = static_cast<uint32_t>(static_cast<int32_t>((volume - offset) * scale));

    audCommand_Enqueue(2, 16401, params, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceStream::SetReverbVolume @ 0x821643F0 | size: 0x88
//
// Sets reverb send volume on a stream voice. Same pattern as SFX version
// but uses cmdClass=3 and cmdId 8207 = 0x200F.
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceStream::SetReverbVolume(void* bankEntry, float volume) // @ 0x821643F0
{
    int32_t bankSlot = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 4);

    if (bankSlot == -1) {
        audDebugLog("audVoiceStream::SetReverbVolume - bank not resident for stream entry (%p)", bankEntry);
        return;
    }

    uint32_t* streamData = reinterpret_cast<uint32_t*>(m_pStreamRef);
    uint32_t voiceHandle = streamData[0];

    float offset = g_audVolumeOffset;
    float scale = g_audVolumeScaleFactor;
    uint32_t params[2];
    params[0] = voiceHandle;
    params[1] = static_cast<uint32_t>(static_cast<int32_t>((volume - offset) * scale));

    audCommand_Enqueue(3, 8207, params, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceStream::SetEffectVolume @ 0x82164478 | size: 0x88
//
// Sets effect send volume on a stream voice. Same pattern as SetReverbVolume
// but uses cmdId 8209 = 0x2011.
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceStream::SetEffectVolume(void* bankEntry, float volume) // @ 0x82164478
{
    int32_t bankSlot = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 4);

    if (bankSlot == -1) {
        audDebugLog("audVoiceStream::SetEffectVolume - bank not resident for stream entry (%p)", bankEntry);
        return;
    }

    uint32_t* streamData = reinterpret_cast<uint32_t*>(m_pStreamRef);
    uint32_t voiceHandle = streamData[0];

    float offset = g_audVolumeOffset;
    float scale = g_audVolumeScaleFactor;
    uint32_t params[2];
    params[0] = voiceHandle;
    params[1] = static_cast<uint32_t>(static_cast<int32_t>((volume - offset) * scale));

    audCommand_Enqueue(3, 8209, params, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceStream::Prime @ 0x82163E50 | size: 0x84
//
// Primes a stream voice for playback. Sends a prime command (cmdId 8194 =
// 0x2002) with the bank entry slot, data pointer, and voice handle.
// Then sets the stream state to 14 (primed).
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceStream::Prime(void* bankEntry) // @ 0x82163E50
{
    int32_t bankSlot = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 4);

    if (bankSlot == -1) {
        audDebugLog("audVoiceStream::Prime - bank not resident for audBankEntry (%p)", bankEntry);
        return;
    }

    uint32_t* streamData = reinterpret_cast<uint32_t*>(m_pStreamRef);
    uint8_t* entryBytes = static_cast<uint8_t*>(bankEntry);
    uint32_t entryDataPtr = *reinterpret_cast<uint32_t*>(entryBytes + 8);

    uint32_t params[3];
    params[0] = streamData[0]; // voice handle
    params[1] = static_cast<uint32_t>(bankSlot);
    params[2] = entryDataPtr;

    audCommand_Enqueue(3, 8194, params, 3);

    // Set stream state to primed
    streamData[1] = 14;
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceStream::PlayByEntry @ 0x82163ED8 | size: 0xC8
//
// Plays a stream voice using a bank entry. Validates the bank slot, applies
// play variance randomization if needed, then delegates to the internal
// stream play function.
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceStream::PlayByEntry(void* bankEntry, float volume, float pitch, // @ 0x82163ED8
                                 float pan, float playVariance, uint32_t userParamA, uint32_t userParamB,
                                 uint8_t userParamC) {
    int32_t bankSlot = *reinterpret_cast<int32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 4);

    if (bankSlot == -1) {
        audDebugLog("audVoiceStream::PlayByEntry - bank not resident for audBankEntry (%p)", bankEntry);
        return;
    }

    if (playVariance > g_audZeroConst) {
        float randomSample = audRandom_Float(this);
        playVariance = randomSample * g_audRandomConstants[1];
    }

    uint32_t bankEntryData = *reinterpret_cast<uint32_t*>(reinterpret_cast<uint8_t*>(bankEntry) + 8);

    audVoiceNonStream_Play(reinterpret_cast<void*>(m_pStreamRef), bankSlot, bankEntryData, volume, pitch, pan,
                           playVariance, userParamA, userParamB, userParamC);
}

// ═════════════════════════════════════════════════════════════════════════════
// audVoiceStream Constructor / audSystem Destructor / audBankMgr Destructor
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceStream_Construct @ 0x82163BA8 | size: 0xA0
//
// Constructor for audVoiceStream. Sets the vtable, enqueues an audio command
// to register the voice (cmdId 8199 = 0x2007), then re-links the node in
// the intrusive list to use the stream vtable.
// ─────────────────────────────────────────────────────────────────────────────
void audVoiceStream_Construct(void* self) // @ 0x82163BA8
{
    uint32_t* voice = static_cast<uint32_t*>(self);

    // Read the ref pointer at +12
    uint32_t* refPtr = reinterpret_cast<uint32_t*>(voice[3]);

    // Write intermediate vtable
    voice[0] = reinterpret_cast<uintptr_t>(g_audVoiceStream_vtable_intermediate);

    // Enqueue voice registration command
    uint32_t voiceHandle = refPtr[0];
    uint32_t params[2];
    params[0] = voiceHandle;

    // cmdClass=3, cmdId=8199, 2 params
    audCommand_Enqueue(3, 8199, params, 2);

    // Set final vtable
    voice[0] = reinterpret_cast<uintptr_t>(g_audVoiceStream_vtable);

    // Re-link prev/next in intrusive list
    uint32_t* prev = reinterpret_cast<uint32_t*>(voice[1]);
    if (prev != nullptr) {
        uint32_t* next = reinterpret_cast<uint32_t*>(voice[2]);
        prev[2] = reinterpret_cast<uintptr_t>(next);
    }
    uint32_t* next = reinterpret_cast<uint32_t*>(voice[2]);
    if (next != nullptr) {
        uint32_t* prevAgain = reinterpret_cast<uint32_t*>(voice[1]);
        next[1] = reinterpret_cast<uintptr_t>(prevAgain);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::audVoiceSfx — SFX voice pause/unpause delegation
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::Pause @ 0x82163918 | size: 0xC
 * Pauses the SFX voice by delegating to audVoiceSfx_SetPaused with flag=0.
 */
void audVoiceSfx::Pause() {
    audVoiceSfx_SetPaused(m_pSfxRef, 0);
}

/**
 * audVoiceSfx::Unpause @ 0x82163928 | size: 0xC
 * Unpauses the SFX voice by delegating to audVoiceSfx_SetPaused with flag=1.
 */
void audVoiceSfx::Unpause() {
    audVoiceSfx_SetPaused(m_pSfxRef, 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::audVoiceStream — Stream voice pause/unpause delegation
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceStream::Pause @ 0x821643D0 | size: 0xC
 * Pauses the stream voice by delegating to audVoiceStream_SetPaused with flag=0.
 */
void audVoiceStream::Pause() {
    audVoiceStream_SetPaused(reinterpret_cast<void*>(m_pStreamRef), 0);
}

/**
 * audVoiceStream::Unpause @ 0x821643E0 | size: 0xC
 * Unpauses the stream voice by delegating to audVoiceStream_SetPaused with flag=1.
 */
void audVoiceStream::Unpause() {
    audVoiceStream_SetPaused(reinterpret_cast<void*>(m_pStreamRef), 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// rage::audVoiceStream — Stream state query functions
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceStream::IsPrimed @ 0x821645B8 | size: 0x20
 * Returns true if the stream state (at streamRef+4) equals 14 (primed).
 */
bool audVoiceStream::IsPrimed() {
    uint32_t* streamData = reinterpret_cast<uint32_t*>(m_pStreamRef);
    return streamData[1] == 14;
}

/**
 * audVoiceStream::IsReady @ 0x821645D8 | size: 0x20
 * Returns true if the stream state (at streamRef+4) equals 15 (ready).
 */
bool audVoiceStream::IsReady() {
    uint32_t* streamData = reinterpret_cast<uint32_t*>(m_pStreamRef);
    return streamData[1] == 15;
}

// ═════════════════════════════════════════════════════════════════════════════
// rage::audVoiceSfx — Command-Ring Voice Functions
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::Stop  [vtable slot 5 @ 0x821635B8]
// Enqueues a Stop command (cmdId 16388) for this voice.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::Stop @ 0x821635B8 | size: 0x50
 *
 * Sends a stop command to the audio thread via the command ring buffer.
 */
void audVoiceSfx::Stop() {
    uint32_t voiceHandle = *static_cast<uint32_t*>(m_pSfxRef);
    PushAudioCommand(2, 16388, 1, &voiceHandle);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::StopImmediate  [vtable slot 6 @ 0x82163608]
// Enqueues a StopImmediate command (cmdId 16389) for this voice.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::StopImmediate @ 0x82163608 | size: 0x4C
 *
 * Sends an immediate stop command to the audio thread.
 */
void audVoiceSfx::StopImmediate() {
    uint32_t voiceHandle = *static_cast<uint32_t*>(m_pSfxRef);
    PushAudioCommand(2, 16389, 1, &voiceHandle);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::Play  [vtable slot 7 @ 0x82163658]
// Enqueues a Play command (cmdId 16387) for this voice.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::Play @ 0x82163658 | size: 0x4C
 *
 * Sends a play command to the audio thread.
 */
void audVoiceSfx::Play() {
    uint32_t voiceHandle = *static_cast<uint32_t*>(m_pSfxRef);
    PushAudioCommand(2, 16387, 1, &voiceHandle);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::SetVolume  [vtable slot 9 @ 0x82163778]
// Scales the volume to integer and enqueues a SetVolume command (cmdId 16390).
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::SetVolume @ 0x82163778 | size: 0x60
 *
 * Converts a [0..1] volume to the internal integer scale and sends a
 * volume-change command to the audio thread.
 */
void audVoiceSfx::SetVolume(float vol) {
    uint32_t voiceHandle = *static_cast<uint32_t*>(m_pSfxRef);

    float offset = g_audVolumeOffset;
    float scale = g_audVolumeScaleFactor;
    int32_t scaledVol = static_cast<int32_t>((vol - offset) * scale);

    uint32_t params[2];
    params[0] = voiceHandle;
    params[1] = static_cast<uint32_t>(scaledVol);
    audCommand_Enqueue(2, 16390, params, 2);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::SetLooping  [vtable slot 17 @ 0x82163AB0]
// Enqueues a SetLooping command (cmdId 16400) with handle and loop flag.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::SetLooping @ 0x82163AB0 | size: 0x60
 *
 * Sends a looping state change to the audio thread.
 */
void audVoiceSfx::SetLooping(uint32_t handle, bool loop) {
    uint32_t voiceHandle = *static_cast<uint32_t*>(m_pSfxRef);

    uint32_t params[3];
    params[0] = voiceHandle;
    params[1] = handle;
    params[2] = loop ? 1u : 0u;
    audCommand_Enqueue(2, 16400, params, 3);
}

// ─────────────────────────────────────────────────────────────────────────────
// audVoiceSfx::IsPlaying  [vtable slot 18 @ 0x82163B10]
// Returns true if the voice is in a playing state (17, 18, 20, 21, 22).
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audVoiceSfx::IsPlaying @ 0x82163B10 | size: 0x44
 *
 * Checks the SFX reference's playback state to determine if the voice is
 * currently playing or queued for playback.
 */
bool audVoiceSfx::IsPlaying() {
    uint32_t state = static_cast<uint32_t*>(m_pSfxRef)[1]; // state at sfxRef+4
    switch (state) {
    case 17:
    case 18:
    case 20:
    case 21:
    case 22:
        return true;
    default:
        return false;
    }
}

} // namespace rage
