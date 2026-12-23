/**
 * msg_xact_bank.cpp — XACT sound banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_bank.hpp"

#include <cstring>

namespace xact {
namespace {

constexpr uint32_t kVtableListNode            = 0x82003DC8;
constexpr uint32_t kVtableSoundBank           = 0x820044C0;
constexpr uint32_t kVtableSoundBankLink       = 0x82004514;
constexpr uint32_t kVtableMemorySoundBank     = 0x82004520;
constexpr uint32_t kVtableMemorySoundBankLink = 0x82004518;
constexpr uint32_t kVtableSoundBankObservable = 0x820044B8;
constexpr uint32_t kVtableSoundBankObserver   = 0x820044B4;

void SetSoundBankVtables(SoundBank* bank, uint32_t main, uint32_t link) {
    bank->m_vtable = main;
    bank->m_observable = kVtableSoundBankObservable;
    bank->m_observer = kVtableSoundBankObserver;
    bank->m_link.m_vtable = link;
}

const SoundBankHeader* GetHeader(SoundBank* bank) {
    return CallSlot<const SoundBankHeader*>(bank, kSlotGetBankHeader);
}

}  // namespace

// ── public interface ────────────────────────────────────────────────────────

/** SoundBank::GetCueIndex @ 0x8244FF38 | size: 0x154 */
uint16_t SoundBank::GetCueIndex(const char* name) {
    EngineLock lock(m_pEngine);
    if ((GetHeader(this)->m_flags & 1) == 0) {
        return kInvalidIndex;
    }
    const auto* hashTable = CallSlot<const uint16_t*>(this, kSlotGetCueHashTable);
    uint16_t entryIndex = hashTable[m_pEngine->HashName(name, GetHeader(this)->m_nameHashSize)];
    while (entryIndex != kInvalidIndex) {
        auto* entry = CallSlot<NameEntry*>(this, kSlotGetCueNameEntry, entryIndex);
        if (NamesEqual(name, CallSlot<const char*>(this, kSlotGetCueName, entry->m_nameOffset))) {
            return CallSlot<uint16_t>(this, kSlotGetCueIndex, entry);
        }
        entryIndex = entry->m_next;
    }
    return kInvalidIndex;
}

/**
 * SoundBank::Play @ 0x8244FC80 | size: 0x200
 * Without `result` the cue deletes itself when it has stopped.
 */
Result SoundBank::Play(uint16_t cueIndex, uint32_t flags, GuestPtr<Cue>* result) {
    EngineLock lock(m_pEngine);
    const Result callbackCheck = m_pEngine->CheckNotCallback();
    const uint16_t simpleCueCount = GetHeader(this)->m_simpleCueCount;
    const uint16_t complexCueCount = GetHeader(this)->m_complexCueCount;
    if (cueIndex >= static_cast<uint16_t>(simpleCueCount + complexCueCount)) {
        return kInvalidCueIndex;
    }
    if (callbackCheck < 0) {
        return callbackCheck;
    }

    const int32_t releaseWhenStopped = result == nullptr ? 1 : 0;
    if (releaseWhenStopped != 0 &&
        (CallSlot<const CueData*>(this, kSlotGetCueData, cueIndex)->m_flags &
         kCueNotPlayable) != 0) {
        return kInvalidUsage;
    }
    const auto* data = CallSlot<const CueData*>(this, kSlotGetCueData, cueIndex);
    if ((data->m_flags & kCueLimitActive) != 0 && data->m_limit.m_limit != kUnlimited &&
        m_pInstanceCounts[cueIndex] >= data->m_limit.m_limit && data->m_limit.Behavior() == kLimitFail) {
        return kInstanceLimit;
    }

    GuestPtr<Cue> cue = {};
    Result status = CallSlot<Result>(this, kSlotPrepareCue, cueIndex, flags, &cue);
    if (status >= 0) {
        status = CallSlot<Result>(cue, kSlotPlayAndRelease, releaseWhenStopped);
        if (status >= 0) {
            if (result != nullptr) {
                *result = cue;
            }
            return status;
        }
    }
    if (cue != nullptr) {
        CallSlot(cue, kSlotDestroy);
    }
    return status;
}

/** SoundBank::Stop @ 0x8244FE80 | size: 0x68 */
Result SoundBank::Stop(uint16_t cueIndex, uint32_t flags) {
    EngineLock lock(m_pEngine);
    return m_pEngine->StopCues(this, cueIndex, flags & kStopImmediate, 0);
}

/** SoundBank::Destroy @ 0x8244F9E8 | size: 0xBC */
Result SoundBank::Destroy() {
    EngineLock lock(m_pEngine);
    const Result result = m_pEngine->CheckNotCallback();
    if (result < 0) {
        return result;
    }
    // Every cue detaches itself and is deleted.
    while (m_observers.m_count != 0) {
        CallSlot(m_observers.m_pHead->m_pObject, 0, static_cast<void*>(&m_observable));
    }
    CallSlot(&m_link, 0, 1u);
    return result;
}

/**
 * SoundBank::GetState @ 0x8244FEE8 | size: 0x50
 * 1 while the bank still has cues.
 */
Result SoundBank::GetState(uint32_t* isInUse) {
    EngineLock lock(m_pEngine);
    *isInUse = m_observers.m_count != 0 ? 1 : 0;
    return kOk;
}

// ── engine side ─────────────────────────────────────────────────────────────

/** SoundBank::AddCueInstance @ 0x82450388 | size: 0x30 */
void SoundBank::AddCueInstance(uint16_t cueIndex) {
    ++m_pInstanceCounts[cueIndex];
    m_pEngine->SetCueInstanceCount(this, cueIndex, m_pInstanceCounts[cueIndex]);
}

/** SoundBank::RemoveCueInstance @ 0x824503B8 | size: 0x30 */
void SoundBank::RemoveCueInstance(uint16_t cueIndex) {
    --m_pInstanceCounts[cueIndex];
    m_pEngine->SetCueInstanceCount(this, cueIndex, m_pInstanceCounts[cueIndex]);
}

/**
 * SoundBank::FindMarker @ 0x8244F518 | size: 0x170
 * Marker event of the first track of a sound whose id lies in the given range:
 * the first, or a random one of up to 256. The third parameter is not read.
 */
EventData* SoundBank::FindMarker(uint32_t soundOffset, bool takeFirst, uint16_t /*repeatIndex*/,
                                 uint32_t minMarker, uint32_t maxMarker) {
    const auto* sound = CallSlot<const SoundData*>(this, kSlotGetSound, soundOffset);
    if ((sound->m_flags & kSoundHasTracks) == 0) {
        return nullptr;
    }
    const auto* track = CallSlot<const TrackData*>(this, kSlotGetTrack, soundOffset, 0);
    EventIterator iterator = {track->m_eventOffset, 0, 0};
    EventData* markers[256];
    int32_t count = 0;
    for (auto* event = CallSlot<EventData*>(this, kSlotFirstEvent, &iterator); event != nullptr;
         event = CallSlot<EventData*>(this, kSlotNextEvent, &iterator)) {
        if ((event->Type() != kEventMarker && event->Type() != kEventMarkerRepeated) ||
            event->m_marker < minMarker || event->m_marker > maxMarker) {
            continue;
        }
        markers[count++] = event;
        if (takeFirst || count == 256) {
            break;
        }
    }
    if (count == 0) {
        return nullptr;
    }
    return markers[takeFirst ? 0 : m_pEngine->Random(0, count - 1)];
}

/** SoundBank::GetSoundDspTableSize @ 0x8244F490 | size: 0x88 */
uint16_t SoundBank::GetSoundDspTableSize(const uint8_t* soundData) {
    const uint8_t flags = soundData[0];
    if ((flags & kSoundHasDsp) == 0) {
        return 0;
    }
    const uint8_t* tables = soundData + ((flags & kSoundHasTracks) != 0 ? 0x0A : 0x0C);
    uint16_t rpcTableSize = 0;
    if ((flags & (kSoundHasSoundRpc | kSoundHasTrackRpc)) != 0) {
        rpcTableSize = *reinterpret_cast<const uint16_t*>(tables);
    }
    return *reinterpret_cast<const uint16_t*>(tables + rpcTableSize);
}

/** SoundBank::PostNotification @ 0x8244F828 | size: 0x7C */
void SoundBank::PostNotification(NotificationType type) {
    Notification notification = {};
    notification.m_type = type;
    notification.m_pBank = ToGuest(this);
    xact::PostNotification(m_pEngine, notification);
}

// ── observers ───────────────────────────────────────────────────────────────

/** SoundBankObservable_Attach @ 0x824506D0 | size: 0x8 */
void SoundBankObservable_Attach(void* observable, void* observer) {
    auto* bank = reinterpret_cast<SoundBank*>(static_cast<uint8_t*>(observable) -
                                              offsetof(SoundBank, m_observable));
    bank->m_observers.PushBack(observer);
}

/** SoundBankObservable_Detach @ 0x824505D0 | size: 0x40 */
void SoundBankObservable_Detach(void* observable, void* observer) {
    auto* bank = reinterpret_cast<SoundBank*>(static_cast<uint8_t*>(observable) -
                                              offsetof(SoundBank, m_observable));
    if (ObserverNode* node = bank->m_observers.Find(observer)) {
        bank->m_observers.Remove(node);
    }
}

/**
 * SoundBankObserver_OnWaveBankDestroyed @ 0x82450610 | size: 0xC0
 * Deletes the cues that play from the wave bank, then detaches from it.
 */
void SoundBankObserver_OnWaveBankDestroyed(void* observer, void* source) {
    auto* bank = reinterpret_cast<SoundBank*>(static_cast<uint8_t*>(observer) -
                                              offsetof(SoundBank, m_observer));
    WaveBank* waveBank = nullptr;
    if (source != nullptr) {
        waveBank = reinterpret_cast<WaveBank*>(static_cast<uint8_t*>(source) -
                                               offsetof(WaveBank, m_observable));
    }
    ObserverNode* node = bank->m_observers.m_pHead;
    while (node != nullptr) {
        auto* cueObserver = static_cast<uint8_t*>(node->m_pObject.Get());
        node = node->m_pNext;
        auto* cue = reinterpret_cast<Cue*>(cueObserver - offsetof(Cue, m_observer));
        if (CallSlot<int32_t>(cue, kSlotUsesWaveBank, waveBank) != 0) {
            CallSlot(cueObserver, 0, static_cast<void*>(&bank->m_observable));
        }
    }
    CallSlot(source, 4, observer);
}

// ── destruction ─────────────────────────────────────────────────────────────

/** SoundBank::ForgetWaveBank @ 0x82450128 | size: 0xA8 (was atSingleton_0128_wrh) */
void SoundBank::ForgetWaveBank(const WaveBank* bank) {
    if (m_pWaveBanks == nullptr) {
        return;
    }
    for (uint16_t i = 0; i < GetHeader(this)->m_waveBankCount; ++i) {
        if (m_pWaveBanks[i] == bank) {
            m_pWaveBanks[i] = nullptr;
            return;
        }
    }
}

/** SoundBank::DestroyBase @ 0x8244F8B8 | size: 0x12C */
void SoundBank::DestroyBase() {
    if (m_pWaveBanks != nullptr) {
        for (uint16_t i = 0; i < GetHeader(this)->m_waveBankCount; ++i) {
            if (WaveBank* waveBank = m_pWaveBanks[i]) {
                CallSlot(&waveBank->m_observable, 4, static_cast<void*>(&m_observer));
            }
        }
        XMemFree(m_pWaveBanks, kMemTagGeneral);
        m_pWaveBanks = nullptr;
    }
    while (m_observers.m_count != 0) {
        CallSlot(m_observers.m_pHead->m_pObject, 0, static_cast<void*>(&m_observable));
    }
    if (m_pInstanceCounts != nullptr) {
        XMemFree(m_pInstanceCounts, kMemTagGeneral);
        m_pInstanceCounts = nullptr;
    }
}

/** SoundBank::Destruct @ 0x824506D8 | size: 0x100 */
void SoundBank::Destruct() {
    SetSoundBankVtables(this, kVtableSoundBank, kVtableSoundBankLink);
    if (m_link.IsLinked()) {
        m_link.Unlink();
    }
    DestroyBase();
    PostNotification(kNotifySoundBankDestroyed);
    m_observers.Destroy();
    m_link.m_vtable = kVtableListNode;
}

/** DeleteSoundBank @ 0x824507D8 | size: 0x58 */
SoundBank* DeleteSoundBank(SoundBank* bank, uint32_t flags) {
    bank->Destruct();
    if ((flags & 1) != 0) {
        XMemFree(bank, 0x2084805D);
    }
    return bank;
}

/** DeleteSoundBankFromLink @ 0x824505C8 | size: 0x8 */
SoundBank* DeleteSoundBankFromLink(ListNode* link, uint32_t flags) {
    return DeleteSoundBank(SoundBankFromLink(link), flags);
}

/** MemorySoundBank::DestroyMemory @ 0x82450BE0 | size: 0x98 */
void MemorySoundBank::DestroyMemory() {
    SetSoundBankVtables(this, kVtableMemorySoundBank, kVtableMemorySoundBankLink);
    DestroyBase();
    if (m_ownsMemory != 0) {
        XMemFree(CallSlot<void*>(this, kSlotGetBankHeader), m_memoryAttributes);
    }
    Destruct();
}

/** DeleteMemorySoundBank @ 0x824511B0 | size: 0x58 */
MemorySoundBank* DeleteMemorySoundBank(MemorySoundBank* bank, uint32_t flags) {
    bank->DestroyMemory();
    if ((flags & 1) != 0) {
        XMemFree(bank, 0x20848019);
    }
    return bank;
}

/** DeleteMemorySoundBankFromLink @ 0x824508A8 | size: 0x8 */
MemorySoundBank* DeleteMemorySoundBankFromLink(ListNode* link, uint32_t flags) {
    return DeleteMemorySoundBank(static_cast<MemorySoundBank*>(SoundBankFromLink(link)), flags);
}

}  // namespace xact
