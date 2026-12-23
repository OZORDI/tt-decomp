/**
 * xaudio_api.cpp — the entry points of XAudio that the game calls
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Microsoft's library, linked statically. Every function takes the lock of the library and passes
 * the call on. The objects behind it keep their original layout, with 32-bit addresses.
 */
#include "xact2_types.hpp"

#include <cstring>

#include "physics/ph_field_access.hpp"
#include "xaudio_api.hpp"

extern "C" {
void  RtlEnterCriticalSection(void* criticalSection);
void  RtlLeaveCriticalSection(void* criticalSection);
void* XMemAlloc(uint32_t size, uint32_t attributes);    // @ 0x820C01B8
void  XMemFree(void* memory, uint32_t attributes);      // @ 0x820C02D0
extern void* g_phGlobalState;                           // @ 0x825E788C  the XAudio engine
}
extern uint8_t g_audioCriticalSection[];                // @ 0x825B2320  vtable, then the critical section

extern "C" int xam_D760_sp(const void* format, uint32_t* size);                   // @ 0x8256D760  0x181C bytes
int phInst_9070_p42(const void* format, uint32_t* size);                          // @ 0x82469070
int phInst_0800_2h(void* unused0, void* unused1, void* params, void* allocator);  // @ 0x82460800  creates the engine

namespace rage {

// Library functions that are not decompiled.
int32_t xaudCreateSourceVoiceObject(const xaudSourceDesc* desc, void* allocator, xaudVoice** voice);  // TODO @ 0x8246D138
int32_t xaudCreateSubmixVoiceObject(const xaudSubmixDesc* desc, void* allocator, xaudVoice** voice);  // TODO @ 0x8246D720
int32_t xaudSourceVoice_Start(xaudVoice* voice, uint32_t flags, uint32_t operationSet);               // TODO @ 0x8246D238

static constexpr int32_t kErrorNotInitialized = static_cast<int32_t>(0x80004005);  // E_FAIL
static constexpr int32_t kErrorOutOfMemory = static_cast<int32_t>(0x8007000E);
static constexpr uint32_t kEffectListAttributes = 0x608A2002;

namespace {

class LibraryLock {
public:
    LibraryLock() { RtlEnterCriticalSection(g_audioCriticalSection + 4); }
    ~LibraryLock() { RtlLeaveCriticalSection(g_audioCriticalSection + 4); }
    LibraryLock(const LibraryLock&) = delete;
    LibraryLock& operator=(const LibraryLock&) = delete;
};

/** Calls a virtual function of a voice. */
template <typename... Args>
int32_t CallVoice(void* voice, uint32_t slot, Args... args) {
    using Method = int32_t (*)(void*, Args...);
    return VirtualSlot<Method>(voice, slot)(voice, args...);
}

}  // namespace

// ── Voices ───────────────────────────────────────────────────────────────────────────────────────

/** xaudAddRefVoice @ 0x82460850 | size: 0x68 */
int32_t xaudAddRefVoice(xaudVoice* voice) {
    LibraryLock lock;
    return CallVoice(voice, 1);
}

/** xaudReleaseVoice @ 0x824608B8 | size: 0x68 */
int32_t xaudReleaseVoice(xaudVoice* voice) {
    LibraryLock lock;
    return CallVoice(voice, 2);
}

/** xaudEnableEffect @ 0x82460920 | size: 0x60 */
int32_t xaudEnableEffect(xaudVoice* voice, uint8_t effect, bool enable) {
    LibraryLock lock;
    return CallVoice(voice, 6, effect, enable);
}

/** xaudSetEffectParam @ 0x82460980 | size: 0x70 */
int32_t xaudSetEffectParam(xaudVoice* voice, uint8_t effect, uint8_t param, uint8_t type,
                           const xaudParamValue* value) {
    LibraryLock lock;
    return CallVoice(voice, 8, effect, param, type, value);
}

/** xaudSetOutputVolumes @ 0x82460A48 | size: 0x58 */
int32_t xaudSetOutputVolumes(xaudVoice* voice, const xaudOutputVolumeList* volumes) {
    LibraryLock lock;
    return CallVoice(voice, 10, volumes);
}

/** xaudSubmitPacket @ 0x82460B50 | size: 0x60 — the packet goes to the first effect of the voice. */
int32_t xaudSubmitPacket(xaudVoice* voice, const xaudPacket* packet, uint32_t flags) {
    LibraryLock lock;
    return CallVoice(PointerAt(voice, 0x4C), 7, packet, flags);
}

/** xaudStartVoice @ 0x82460C08 | size: 0x50 */
int32_t xaudStartVoice(xaudVoice* voice, uint32_t flags) {
    LibraryLock lock;
    return xaudSourceVoice_Start(voice, flags, 0);
}

/** xaudStopVoice @ 0x82460C58 | size: 0x58 */
int32_t xaudStopVoice(xaudVoice* voice, uint32_t flags) {
    LibraryLock lock;
    return CallVoice(voice, 15, flags, 0u);
}

/** xaudSetVoiceVolume @ 0x82460E20 | size: 0x78 */
int32_t xaudSetVoiceVolume(xaudVoice* voice, float volume) {
    LibraryLock lock;
    FieldAt<float>(voice, 0x8C) = volume;
    return CallVoice(voice, 22);
}

/** xaudGetMasteringVoice @ 0x82461068 | size: 0x7C — does not add a reference. */
int32_t xaudGetMasteringVoice(xaudVoice** voice) {
    LibraryLock lock;
    void* const masteringVoice = g_phGlobalState != nullptr ? PointerAt(g_phGlobalState, 0x18) : nullptr;
    if (masteringVoice == nullptr) {
        return kErrorNotInitialized;
    }
    *voice = static_cast<xaudVoice*>(masteringVoice);
    return 0;
}

/** xaudCreateSourceVoice @ 0x82461278 | size: 0x5C */
int32_t xaudCreateSourceVoice(const xaudSourceDesc* desc, xaudVoice** voice) {
    LibraryLock lock;
    xaudVoice* newVoice;
    const int32_t result = xaudCreateSourceVoiceObject(desc, nullptr, &newVoice);
    if (result >= 0) {
        *voice = newVoice;
    }
    return result;
}

/** xaudCreateSubmixVoice @ 0x824612D8 | size: 0x5C */
int32_t xaudCreateSubmixVoice(const xaudSubmixDesc* desc, xaudVoice** voice) {
    LibraryLock lock;
    xaudVoice* newVoice;
    const int32_t result = xaudCreateSubmixVoiceObject(desc, nullptr, &newVoice);
    if (result >= 0) {
        *voice = newVoice;
    }
    return result;
}

// ── Effects ──────────────────────────────────────────────────────────────────────────────────────

/** RegisterEffects @ 0x8246BB60 | size: 0x20 — the engine keeps the address of the second base of the registry. */
static int32_t RegisterEffects(void* registryInterface, xaudEffectRegistrations* effects) {
    void* const registry = registryInterface != nullptr ? SubObject(registryInterface, -8) : nullptr;
    return CallVoice(registry, 7, effects);
}

/** xaudRegisterEffects @ 0x824611E8 | size: 0x88 */
int32_t xaudRegisterEffects(xaudEffectRegistrations* effects) {
    LibraryLock lock;
    void* const registry = g_phGlobalState != nullptr ? PointerAt(g_phGlobalState, 0x14) : nullptr;
    if (registry == nullptr) {
        return kErrorNotInitialized;
    }
    return RegisterEffects(registry, effects);
}

/** VoiceChatEffect_Create @ 0x8256D830 | size: 0x78 */
static int32_t VoiceChatEffect_Create(const audEffectFormat* format, audEffectAllocator* allocator,
                                      IXAudioEffect** effect) {
    using AllocateMethod = void* (*)(void*, uint32_t);
    void* const object = VirtualSlot<AllocateMethod>(allocator, 5)(allocator, 0x181C);
    *effect = static_cast<IXAudioEffect*>(object);
    if (object == nullptr) {
        return kErrorOutOfMemory;
    }
    FieldAt<uint32_t>(object, 0x0) = 0x825C2650;  // guest vtable
    FieldAt<uint32_t>(object, 0x4) = 1;           // reference count
    FieldAt<uint32_t>(object, 0x8) = FieldAt<uint32_t>(format, 4);
    return 0;
}

static int32_t VoiceChatEffect_GetSize(const audEffectFormat* format, uint32_t* size) {
    return xam_D760_sp(format, size);
}

static xaudEffectRegistration s_aChatEffects[] = {  // @ 0x825C25D8
    {0, xaudEffect0_GetSize, xaudEffect0_Create},
    {1, xaudEffect1_GetSize, xaudEffect1_Create},
    {2, xaudEffect2_GetSize, xaudEffect2_Create},
    {0x7F, VoiceChatEffect_GetSize, VoiceChatEffect_Create},
};
static const xaudEffectRegistrations s_chatEffects = {4, s_aChatEffects};  // @ 0x825C2608

static bool HasEffect(const xaudEffectRegistrations& effects, uint8_t id) {
    for (uint8_t i = 0; i < effects.m_count; i++) {
        if (effects.m_pEntries[i].m_id == id) {
            return true;
        }
    }
    return false;
}

/**
 * MergeEffectLists @ 0x8256B638 | size: 0x240
 *
 * New list with the given effects and those of the voice chat that they do not contain. The caller
 * frees the list and its entries. Returns null if there is no memory.
 */
static xaudEffectRegistrations* MergeEffectLists(const xaudEffectRegistrations* effects) {
    const xaudEffectRegistrations& chatEffects = s_chatEffects;
    uint8_t numNew = 0;
    for (uint8_t i = 0; i < chatEffects.m_count; i++) {
        if (effects == nullptr || !HasEffect(*effects, chatEffects.m_pEntries[i].m_id)) {
            numNew++;
        }
    }

    auto* const list =
        static_cast<xaudEffectRegistrations*>(XMemAlloc(sizeof(xaudEffectRegistrations), kEffectListAttributes));
    if (list == nullptr) {
        return nullptr;
    }
    // The original does not set the count without a list from the game.
    list->m_count = static_cast<uint8_t>((effects != nullptr ? effects->m_count : 0) + numNew);
    list->m_pEntries = static_cast<xaudEffectRegistration*>(
        XMemAlloc(list->m_count * static_cast<uint32_t>(sizeof(xaudEffectRegistration)), kEffectListAttributes));
    if (list->m_pEntries == nullptr) {
        XMemFree(list, kEffectListAttributes);
        return nullptr;
    }

    uint8_t count = 0;
    if (effects != nullptr) {
        count = effects->m_count;
        if (effects->m_pEntries != nullptr) {
            memcpy(list->m_pEntries, effects->m_pEntries, count * sizeof(xaudEffectRegistration));
        }
    }
    for (uint8_t i = 0; i < chatEffects.m_count; i++) {
        if (effects == nullptr || !HasEffect(*effects, chatEffects.m_pEntries[i].m_id)) {
            list->m_pEntries[count++] = chatEffects.m_pEntries[i];
        }
    }
    return list;
}

// ── Start ────────────────────────────────────────────────────────────────────────────────────────

/**
 * One step of the start of the library. It finds the next step between itself and the end of the
 * table, and calls it with parameters it may have changed. The last one creates the engine.
 */
using xaudStartStep = int32_t (*)(const void* step, const void* last, const xaudInitParams* params, void* allocator);

static int32_t StartVoiceChat(const void* step, const void* last, const xaudInitParams* params, void* allocator);

static int32_t CreateEngine(const void* step, const void* last, const xaudInitParams* params, void* allocator) {
    return phInst_0800_2h(const_cast<void*>(step), const_cast<void*>(last), const_cast<xaudInitParams*>(params),
                          allocator);
}

static const xaudStartStep s_aStartSteps[] = {StartVoiceChat, CreateEngine};  // @ 0x825B0A24
static const xaudStartStep* const s_pLastStep = &s_aStartSteps[1];

/** Runs the first step from `step` on that is not null. Inlined in the original. */
static int32_t RunStep(const xaudStartStep* step, const xaudStartStep* last, const xaudInitParams* params,
                       void* allocator) {
    while (step < last && *step == nullptr) {
        step++;
    }
    return (*step)(step, last, params, allocator);
}

/** StartVoiceChat @ 0x8256B878 | size: 0x108 — adds what the voice chat needs. */
static int32_t StartVoiceChat(const void* step, const void* last, const xaudInitParams* params, void* allocator) {
    xaudInitParams changed = *params;
    xaudEffectRegistrations* const effects = MergeEffectLists(params->m_pEffectTypes);
    changed.m_pEffectTypes = effects;
    if (effects == nullptr) {
        return kErrorOutOfMemory;
    }
    if (changed.m_unk00 < 4) {
        changed.m_unk00 = 4;
    }
    if (changed.m_unk01 < 3) {
        changed.m_unk01 = 3;
    }

    const int32_t result = RunStep(static_cast<const xaudStartStep*>(step) + 1,
                                   static_cast<const xaudStartStep*>(last), &changed, allocator);
    // The engine keeps the list, unless it failed.
    if (result < 0) {
        if (effects->m_pEntries != nullptr) {
            XMemFree(effects->m_pEntries, kEffectListAttributes);
            effects->m_pEntries = nullptr;
        }
        XMemFree(effects, kEffectListAttributes);
    }
    return result;
}

/** xaudInitializeEx @ 0x82460F10 | size: 0xD8 — the second call only adds a reference to the engine. */
int32_t xaudInitializeEx(const xaudInitParams* params, void* allocator) {
    LibraryLock lock;
    if (g_phGlobalState != nullptr) {
        CallVoice(g_phGlobalState, 1);
        return 0;
    }
    const xaudInitParams defaults = {};
    return RunStep(s_aStartSteps, s_pLastStep, params != nullptr ? params : &defaults, allocator);
}

/** xaudInitialize @ 0x82461270 | size: 0x8 */
int32_t xaudInitialize(const xaudInitParams* params) {
    return xaudInitializeEx(params, nullptr);
}

}  // namespace rage

// ── Effects of the library ───────────────────────────────────────────────────────────────────────

static constexpr int32_t kErrorNotImplemented = static_cast<int32_t>(0x80004001);  // E_NOTIMPL

/** Codec 3. @ 0x82467250 | size: 0x28 */
static int32_t GetXmaDecoderSize(const void* format, uint32_t* size) {
    *size = FieldAt<uint8_t>(format, 0x44) * 100u + FieldAt<uint8_t>(format, 0xC) * 88u + 280u;
    return 0;
}

/** xaudEffect0_GetSize @ 0x8245FEA8 | size: 0x28 — the source of a voice; the byte at +8 is the kind of data. */
int32_t xaudEffect0_GetSize(const audEffectFormat* format, uint32_t* size) {
    const uint8_t kind = FieldAt<uint8_t>(format, 8);
    if (kind <= 2) {
        return phInst_9070_p42(format, size);
    }
    if (kind == 3) {
        return GetXmaDecoderSize(format, size);
    }
    return kErrorNotImplemented;
}

/** xaudEffect2_GetSize @ 0x82461488 | size: 0x10 */
int32_t xaudEffect2_GetSize(const audEffectFormat* /*format*/, uint32_t* size) {
    *size = 20;
    return 0;
}

/** xaudEffect2_Create @ 0x82461540 | size: 0xD8 */
int32_t xaudEffect2_Create(const audEffectFormat* format, audEffectAllocator* allocator, IXAudioEffect** effect) {
    using AllocateMethod = void* (*)(void*, uint32_t);
    void* const object = VirtualSlot<AllocateMethod>(allocator, 5)(allocator, 20);
    if (object == nullptr) {
        return static_cast<int32_t>(0x8007000E);
    }
    FieldAt<uint32_t>(object, 0x00) = 0x8200586C;
    FieldAt<uint32_t>(object, 0x04) = 0x82005850;
    FieldAt<uint32_t>(object, 0x08) = 1;  // reference count
    FieldAt<uint32_t>(object, 0x0C) = FieldAt<uint32_t>(format, 4);

    using InitializeMethod = int32_t (*)(void*, const audEffectFormat*, audEffectAllocator*);
    const int32_t result = VirtualSlot<InitializeMethod>(object, 8)(object, format, allocator);
    if (result < 0) {
        void* const interface4 = SubObject(object, 4);
        VirtualSlot<void (*)(void*)>(interface4, 3)(interface4);
        return result;
    }
    *effect = static_cast<IXAudioEffect*>(object);
    return result;
}

/** xaudReverb_GetSize @ 0x824631A0 | size: 0x14 */
int32_t xaudReverb_GetSize(const audEffectFormat* /*format*/, uint32_t* size) {
    *size = 0x4BA24;
    return 0;
}
