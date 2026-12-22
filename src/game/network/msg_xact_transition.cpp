/**
 * msg_xact_transition.cpp — XACT cues that change sound with a variable
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The cue watches a variable. When its value moves to another entry of the
 * variation table, the transition table says how to leave the current sound
 * and enter the next one, optionally through a sound in between.
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_cue.hpp"

#include <initializer_list>

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

constexpr uint32_t kVtableTransitionCue     = 0x82004F60;
constexpr uint32_t kVtableTransitionCueLink = 0x82004F54;
constexpr uint32_t kVtableVariableObserver  = 0x82004F48;
constexpr uint32_t kVtableVariationCue      = 0x82004430;
constexpr uint32_t kVtableVariationCueLink  = 0x8200442C;
constexpr uint32_t kVtableCueObservable     = 0x82004F58;
constexpr uint32_t kVtableCueObserver       = 0x8200431C;
constexpr uint32_t kVtableCueFade           = 0x82004F4C;
constexpr uint32_t kVtableSelector          = 0x820054B8;
constexpr uint32_t kVtableTransitionTable   = 0x820054BC;

constexpr uint32_t kMemTagSelector        = 0x20848017;
constexpr uint32_t kMemTagTransitionTable = 0x2084802D;

constexpr uint32_t kSlotSoundDelete     = 0x04;
constexpr uint32_t kSlotSoundGetEndTime = 0x0C;

constexpr int32_t kNoEndTime = 0x7FFFFFFF;

// Fade used when the transition asks for none, to avoid a click.
constexpr uint16_t kDefaultFadeTime  = 60;
constexpr int32_t  kDefaultFadeCurve = 2;

bool IsPlaying(const Sound* sound) {
    return sound != nullptr && sound->IsPlaying();
}

void SetVtables(TransitionCue* cue, uint32_t main, uint32_t link) {
    cue->m_vtable = main;
    cue->m_observable = kVtableCueObservable;
    cue->m_observer = kVtableCueObserver;
    cue->m_link.m_vtable = link;
    cue->m_fade.m_vtable = kVtableCueFade;
}

}  // namespace

// ── playback ────────────────────────────────────────────────────────────────

/** TransitionCue::Play @ 0x82457B40 | size: 0xD0 */
Result TransitionCue::Play() {
    EngineLock lock(m_pEngine);
    if (m_state != kCuePrepared || m_isPaused != 0) {
        return kInvalidUsage;
    }
    const auto limit = CallSlot<LimitResult>(this, kSlotCheckInstanceLimit);
    if (limit == kLimitReject) {
        return kInstanceLimit;
    }
    if (limit != kLimitQueued) {
        m_playTick = static_cast<int32_t>(GetTickCountMs());
        ObserveVariable();
        m_state = kCuePlaying;
        CallSlot(this, kSlotOnStarted);
    }
    return kOk;
}

/** TransitionCue::Stop @ 0x824577D0 | size: 0x144 */
Result TransitionCue::Stop(uint32_t flags) {
    EngineLock lock(m_pEngine);
    if (m_state == kCueStopped) {
        return kOk;
    }
    if (m_state == kCueStopping &&
        (m_stopMode == kStopModeImmediate || (flags & kStopImmediate) == 0)) {
        return kOk;
    }
    SetStopMode(flags);
    const bool immediate = m_stopMode == kStopModeImmediate;
    Result result = kOk;
    for (Sound* sound : {m_pSound.Get(), m_pIntermediate.Get(), m_pNextSound.Get()}) {
        if (sound != nullptr) {
            result = sound->Stop(immediate);
            if (result < 0) {
                return result;
            }
        }
    }
    m_state = kCueStopping;
    ClearLeaveMarker();
    m_isPaused = 0;
    m_playTick = 0;
    m_pausedTime = 0;
    m_pauseTick = 0;
    m_variableChanged = 0;
    m_phase = kPhaseIdle;
    StopObservingVariable();
    return result;
}

/** TransitionCue::GetStateBits @ 0x824564C0 | size: 0x18 */
uint32_t TransitionCue::GetStateBits() {
    return m_isPaused != 0 ? m_state | kCuePaused : m_state;
}

/**
 * TransitionCue::GetPlayTime @ 0x824564D8 | size: 0x78
 * Milliseconds since Play, without the time spent paused.
 */
int32_t TransitionCue::GetPlayTime() {
    if (m_playTick == 0) {
        return 0;
    }
    const auto now = static_cast<int32_t>(GetTickCountMs());
    const int32_t currentPause = m_pauseTick > 0 ? now - m_pauseTick : 0;
    return now - m_pausedTime - currentPause - m_playTick;
}

/**
 * TransitionCue::GetNextUpdateTime @ 0x82456550 | size: 0x5C
 * Play time expected at the next engine update.
 */
int32_t TransitionCue::GetNextUpdateTime() {
    return m_playTick != 0 ? m_pEngine->m_updateInterval + GetPlayTime() : 0;
}

/**
 * TransitionCue::CanLeaveCurrentSound @ 0x824566B0 | size: 0x160
 * Whether it is time to start the transition that is waiting.
 */
bool TransitionCue::CanLeaveCurrentSound() {
    if (m_pPreviousSound != nullptr ||
        (m_state != kCuePlaying && m_stopMode != kStopModeAtRelease) ||
        m_phase != kPhaseWaiting) {
        return false;
    }
    bool canLeave = true;
    if (m_leaveTimeKnown != 0) {
        canLeave = m_leaveTime <= GetNextUpdateTime();
    } else {
        Sound* sound = m_pSound;
        const uint32_t leaveBits = m_pTransition->m_flags & 0xE0;
        if (sound != nullptr && leaveBits == 0x80 && sound->m_state != kPlaybackStopping &&
            sound->m_state != kPlaybackStopped && !sound->LoopsForever()) {
            canLeave = false;
        }
        if (m_pSound != nullptr && leaveBits == 0x60) {
            canLeave = false;
        }
        const uint32_t leaveMode = m_pTransition->LeaveMode();
        if ((leaveMode == kLeaveAtMarker || leaveMode == kLeaveAtRandomMarker) &&
            m_pLeaveMarker != nullptr) {
            canLeave = false;
        }
    }
    if (m_pNextSound != nullptr && m_pNextSound->m_state != kPlaybackPrepared) {
        canLeave = false;
    }
    if (m_pIntermediate != nullptr && m_pIntermediate->m_state != kPlaybackPrepared) {
        return false;
    }
    return canLeave;
}

/** TransitionCue::Update @ 0x82457130 | size: 0x410 */
void TransitionCue::Update() {
    switch (m_phase) {
        case kPhaseWaiting:
            if (CanLeaveCurrentSound()) {
                StartTransition();
            }
            break;

        case kPhaseIntermediate: {
            const TransitionData* transition = m_pTransition;
            if (m_fadeNext != 0) {
                const auto now = static_cast<int32_t>(GetTickCountMs());
                const auto endTime = CallSlot<int32_t>(m_pIntermediate, kSlotSoundGetEndTime);
                if (now >= endTime - transition->m_fadeInTime) {
                    m_pIntermediate->m_fade.Start(Fade::kOut, transition->m_fadeInTime,
                                                  transition->Curve());
                    m_pNextSound->m_fade.Start(Fade::kIn, transition->m_fadeInTime,
                                               transition->Curve());
                    m_pNextSound->Play();
                    m_phase = kPhaseFinishing;
                    break;
                }
            }
            if (!IsPlaying(m_pIntermediate)) {
                m_pNextSound->Play();
                m_phase = kPhaseFinishing;
            }
            break;
        }

        case kPhaseFinishing:
            if (!IsPlaying(m_pSound) && !IsPlaying(m_pIntermediate)) {
                m_pPreviousSound = m_pSound;
                m_pSound = m_pNextSound;
                m_currentEntry = m_nextEntry;
                m_phase = kPhaseIdle;
                m_nextEntry = kInvalidIndex;
                m_pNextSound = nullptr;
            }
            break;

        default:
            break;
    }

    Cue::Update();
    if (m_pIntermediate != nullptr) {
        m_pIntermediate->Update();
    }
    if (m_pNextSound != nullptr) {
        m_pNextSound->Update();
    }
    if (m_pPreviousSound != nullptr) {
        m_pPreviousSound->Update();
    }
    if (m_state == kCueStopping && m_pSound == nullptr && m_pNextSound == nullptr &&
        m_pIntermediate == nullptr && m_pPreviousSound == nullptr) {
        m_state = kCueStopped;
        CallSlot(this, kSlotOnStopped);
    }
}

// The body of the first case above.
void TransitionCue::StartTransition() {
    const TransitionData* transition = m_pTransition;
    m_fadeCurrent = 0;
    m_fadeNext = 0;
    switch (transition->FadeMode()) {
        case 0:
        case 6:
            m_phase = kPhaseFinishing;
            break;
        case 2:
            m_phase = kPhaseIntermediate;
            break;
        case 3:
            m_phase = kPhaseIntermediate;
            m_fadeCurrent = 1;
            break;
        case 4:
            m_phase = kPhaseIntermediate;
            m_fadeNext = 1;
            break;
        case 5:
            m_phase = kPhaseIntermediate;
            m_fadeCurrent = 1;
            m_fadeNext = 1;
            break;
        default:  // 1 and 7
            m_phase = kPhaseFinishing;
            m_fadeCurrent = 1;
            m_fadeNext = 1;
            break;
    }

    uint16_t duration = kDefaultFadeTime;
    int32_t curve = kDefaultFadeCurve;
    if (IsPlaying(m_pSound)) {
        duration = m_pIntermediate != nullptr || m_pNextSound != nullptr ? kDefaultFadeTime : 0;
        if (m_fadeCurrent != 0) {
            duration = transition->m_fadeOutTime;
            curve = transition->Curve();
        }
        m_pSound->m_fade.Start(Fade::kOut, duration, curve);
    }
    if (m_pIntermediate != nullptr) {
        if (m_pSound == nullptr) {
            duration = 0;
        }
        if (m_fadeCurrent != 0) {
            duration = transition->m_fadeOutTime;
            curve = transition->Curve();
        }
        m_pIntermediate->m_fade.Start(Fade::kIn, duration, curve);
        m_pIntermediate->Play();
    }
    if (m_pNextSound != nullptr && m_phase == kPhaseFinishing) {
        if (m_pSound == nullptr && m_pIntermediate == nullptr) {
            duration = 0;
        }
        if (m_fadeNext != 0) {
            duration = transition->m_fadeInTime;
            curve = transition->Curve();
        }
        m_pNextSound->m_fade.Start(Fade::kIn, duration, curve);
        m_pNextSound->Play();
    }
    if (m_pNextSound == nullptr) {
        m_phase = kPhaseFinishing;
    }
}

/**
 * TransitionCue::ReleaseFinished @ 0x82457C10 | size: 0x140
 * Also reacts to a changed variable: sounds of an earlier choice that have not
 * started are dropped, then the next one is chosen.
 */
void TransitionCue::ReleaseFinished() {
    if ((m_variableChanged != 0 || m_stopMode == kStopModeAtRelease) && m_phase == kPhaseIdle) {
        ClearLeaveMarker();
        if (m_pIntermediate != nullptr && !m_pIntermediate->IsPlaying()) {
            CallSlot(m_pIntermediate, kSlotSoundDelete, 1u);
        }
        if (m_pNextSound != nullptr && !m_pNextSound->IsPlaying()) {
            CallSlot(m_pNextSound, kSlotSoundDelete, 1u);
        }
        int32_t found = 0;
        if (ChooseNextSound(m_variableValue, &found) >= 0 && found != 0) {
            m_phase = kPhaseWaiting;
        }
        m_variableChanged = 0;
    }
    if (m_pIntermediate != nullptr) {
        m_pIntermediate->ReleaseFinished();
    }
    if (m_pNextSound != nullptr) {
        m_pNextSound->ReleaseFinished();
    }
    if (m_pPreviousSound != nullptr) {
        m_pPreviousSound->ReleaseFinished();
    }
    Cue::ReleaseFinished();
}

// ── choosing the next sound ─────────────────────────────────────────────────

/** TransitionCue::ChooseNextSound @ 0x824579C8 | size: 0x174 */
Result TransitionCue::ChooseNextSound(float value, int32_t* found) {
    EngineLock lock(m_pEngine);
    *found = 0;
    uint16_t nextEntry = kInvalidIndex;
    uint32_t nextSoundOffset = 0xFFFFFFFF;
    if (m_currentEntry != kInvalidIndex &&
        m_pVariation->EntryMatches(m_currentEntry, value)) {
        return kOk;  // the value still belongs to the current entry
    }
    Result result = kOk;
    if (m_stopMode != kStopModeAtRelease) {
        result = m_pVariation->SelectByValue(value, &nextEntry, &nextSoundOffset);
        if (result < 0) {
            return result;
        }
    }
    if (nextEntry == m_currentEntry) {
        return result;
    }
    result = RtlEnterCriticalSection_B540_2h(m_pTransitions, m_currentEntry, nextEntry,
                                             &m_pTransition);
    if (result < 0) {
        return result;
    }
    ComputeLeaveTime();
    Sound* nextSound = nullptr;
    if (nextEntry != kInvalidIndex) {
        result = CreateNextSound(nextSoundOffset, &nextSound);
        if (result < 0) {
            return result;
        }
    }
    m_nextEntry = nextEntry;
    m_pNextSound = nextSound;
    Sound* intermediate = nullptr;
    if (m_pTransition->m_soundOffset != 0xFFFFFFFF) {
        result = CreatePreparedSound(m_pTransition->m_soundOffset, &intermediate, 0);
        if (result < 0) {
            return result;
        }
    }
    m_pIntermediate = intermediate;
    *found = 1;
    return result;
}

/**
 * TransitionCue::ComputeLeaveTime @ 0x824569A8 | size: 0x1CC
 * Works out when the current sound may be left, or arranges to be told.
 */
void TransitionCue::ComputeLeaveTime() {
    const TransitionData* transition = m_pTransition;
    switch (transition->LeaveMode()) {
        case kLeaveImmediately:
            m_leaveTime = GetNextUpdateTime();
            m_leaveTimeKnown = 1;
            break;

        case kLeaveAtMarker:
        case kLeaveAtRandomMarker: {
            m_leaveTimeKnown = 1;
            m_leaveTime = GetNextUpdateTime();
            ScheduledMarker* marker = m_pSound->FindUpcomingMarker(
                transition->LeaveMode() == kLeaveAtMarker, transition->m_minMarker,
                transition->m_maxMarker);
            m_pLeaveMarker = marker;
            if (marker != nullptr) {
                marker->m_isWaitedFor = 1;
                const int32_t time = marker->m_unk38 != 0 ? marker->m_time : marker->m_endTime;
                m_leaveTimeKnown = 0;
                m_leaveTime = m_pEngine->m_updateInterval - m_playTick + time;
            }
            break;
        }

        case kLeaveAtSoundEnd4: {
            const auto endTime = CallSlot<int32_t>(m_pSound, kSlotSoundGetEndTime);
            if (endTime == kNoEndTime) {
                m_leaveTime = GetNextUpdateTime();
                m_leaveTimeKnown = 1;
            } else {
                m_leaveTimeKnown = 0;
                m_leaveTime = endTime - m_playTick;
            }
            break;
        }

        case kLeaveAtSoundEnd:
            m_leaveTimeKnown = 0;
            if (!m_pSound->IsLooping() && !m_pSound->PlaysEventType3()) {
                m_leaveTime = CallSlot<int32_t>(m_pSound, kSlotSoundGetEndTime) - m_playTick;
            } else {
                m_leaveTime = m_pSound->GetLoopEndTime();
                m_pSound->FirstPlayEventSlot24(1);
            }
            break;

        default:
            break;
    }
}

/**
 * TransitionCue::CreateNextSound @ 0x82457690 | size: 0x140
 * The enter mode decides where the next sound begins. Unknown modes succeed
 * without creating one.
 */
Result TransitionCue::CreateNextSound(uint32_t soundOffset, Sound** result) {
    const TransitionData* transition = m_pTransition;
    const uint32_t mode = transition->EnterMode();
    switch (mode) {
        case 0:  // from its beginning
            return CreatePreparedSound(soundOffset, result, 0);

        case 1: {  // at the position the current sound will have reached
            int32_t startTime = 0;
            if (IsPlaying(m_pSound)) {
                startTime = m_pSound->m_startTime - m_pEngine->m_updateInterval -
                            m_pSound->m_playTick + m_leaveTime + m_playTick;
            }
            return CreatePreparedSound(soundOffset, result, startTime);
        }

        case 2:
        case 3: {  // at the marker that ended the current sound
            const ScheduledMarker* marker = m_pLeaveMarker;
            if (marker == nullptr) {
                return CreatePreparedSound(soundOffset, result, 0);
            }
            const uint16_t repeatIndex = mode == 3 ? 0 : marker->m_repeatIndex;
            const uint32_t markerId = marker->m_pData->m_marker;
            return CreateSoundAtMarker(soundOffset, mode == 3, repeatIndex, markerId, markerId,
                                       result);
        }

        case 4:
        case 5:  // at a marker from the transition's own range
            return CreateSoundAtMarker(soundOffset, mode == 4, 0, transition->m_nextMinMarker,
                                       transition->m_nextMaxMarker, result);

        default:
            return kOk;
    }
}

/** VariationSelector::Construct @ 0x8245B110 | size: 0xE0 */
VariationSelector* VariationSelector::Construct(Engine* engine, void* table) {
    // The table starts with a word: entry count in the low half, selection
    // mode in bits 16..18 and entry layout in bits 19..21.
    const uint32_t header = *static_cast<const uint32_t*>(table);
    m_pEngine = engine;
    m_pTable = table;
    m_totalWeight = 0;
    m_vtable = kVtableSelector;
    const uint32_t layout = (header >> 19) & 7;
    const uint32_t mode = (header >> 16) & 7;
    if (layout == 3 || (mode != 2 && mode != 3)) {
        return this;
    }
    const auto* entries = static_cast<const uint8_t*>(table) + 8;
    const auto count = static_cast<uint16_t>(header);
    for (uint16_t i = 0; i < count; ++i) {
        const uint8_t weight = layout == 0 ? entries[i * 5 + 4] : entries[i * 6 + 5];
        m_totalWeight += weight + 1;
    }
    return this;
}

/**
 * VariationSelector::Select @ 0x8245B3E0 | size: 0x70
 * The original has an error path (0x8AC70014) for "nothing selected", but it
 * compares the zero-extended index with -1, so it is never taken.
 */
Result VariationSelector::Select(uint32_t* soundOffset) {
    const auto index = static_cast<uint16_t>(msgMsgSink_B1F0_w(this));
    const auto* entry = static_cast<const uint8_t*>(m_pTable.Get()) + 8 + index * 6;
    *soundOffset = *reinterpret_cast<const uint32_t*>(entry);
    return kOk;
}

/**
 * VariationSelector::EntryMatches @ 0x8245AC18 | size: 0x58
 * Whether an entry is still a valid choice for the value. Entries without
 * m_stayInRange always ask for a new choice.
 */
bool VariationSelector::EntryMatches(uint16_t index, float value) {
    const VariationRange& entry = Ranges()[index];
    return entry.m_stayInRange != 0 && value >= entry.m_min && value <= entry.m_max;
}

/**
 * VariationSelector::SelectByValue @ 0x8245AAC8 | size: 0x150
 * Picks one of the entries whose range contains the value at random. Without
 * a match both outputs are set to -1.
 */
Result VariationSelector::SelectByValue(float value, uint16_t* index, uint32_t* soundOffset) {
    *soundOffset = 0xFFFFFFFF;
    *index = kInvalidIndex;
    const auto count = static_cast<uint16_t>(*static_cast<const uint32_t*>(m_pTable.Get()));
    auto* matches = static_cast<uint16_t*>(rage_Alloc(count * sizeof(uint16_t)));
    if (matches == nullptr) {
        return kOutOfMemory;
    }
    const VariationRange* ranges = Ranges();
    uint16_t matchCount = 0;
    for (uint16_t i = 0; i < count; ++i) {
        if (ranges[i].m_min <= value && ranges[i].m_max >= value) {
            matches[matchCount++] = i;
        }
    }
    if (matchCount != 0) {
        const uint16_t chosen = matches[m_pEngine->Random(0, matchCount - 1)];
        *soundOffset = ranges[chosen].m_soundOffset;
        *index = chosen;
    }
    thunk_rage_free(matches);
    return kOk;
}

/** TransitionTable::Construct @ 0x8245B450 | size: 0x18 */
TransitionTable* TransitionTable::Construct(void* data, uint16_t rowCount) {
    m_pData = data;
    m_rowCount = rowCount;
    m_vtable = kVtableTransitionTable;
    return this;
}

/** DeleteTransitionTable @ 0x8245B468 | size: 0x50 */
TransitionTable* DeleteTransitionTable(TransitionTable* table, uint32_t flags) {
    table->m_vtable = kVtableTransitionTable;
    if ((flags & 1) != 0) {
        XMemFree(table, kMemTagTransitionTable);
    }
    return table;
}

// ── preparation ─────────────────────────────────────────────────────────────

/** TransitionCue::Prepare @ 0x82457540 | size: 0x150 */
Result TransitionCue::Prepare() {
    EngineLock lock(m_pEngine);
    m_state = kCuePreparing;
    auto* variations = CallSlot<uint32_t*>(m_pBank, kSlotGetVariationTable, m_pData->m_soundOffset);
    void* transitions = CallSlot<void*>(m_pBank, kSlotGetTransitions, m_pData->m_transitionOffset);
    Result result = CallSlot<Result>(this, kSlotPrepareVariables);
    if (result < 0) {
        return result;
    }
    auto* selector =
        static_cast<VariationSelector*>(XMemAlloc(sizeof(VariationSelector), kMemTagSelector));
    if (selector == nullptr) {
        return kOutOfMemory;
    }
    m_pVariation = selector->Construct(m_pEngine, variations);
    auto* table =
        static_cast<TransitionTable*>(XMemAlloc(sizeof(TransitionTable), kMemTagTransitionTable));
    if (table == nullptr) {
        return kOutOfMemory;
    }
    m_pTransitions = table->Construct(transitions, static_cast<uint16_t>(*variations));
    result = AttachVariable();
    if (result >= 0) {
        m_state = kCuePrepared;
        PostNotification(kNotifyCuePrepared);
    }
    return result;
}

/**
 * TransitionCue::AttachVariable @ 0x82456D70 | size: 0xC8
 * Finds the variable named by the variation table: a global one, or this cue's
 * own copy.
 */
Result TransitionCue::AttachVariable() {
    EngineLock lock(m_pEngine);
    const auto* table = static_cast<const uint8_t*>(m_pVariation->m_pTable.Get());
    const uint16_t index = *reinterpret_cast<const uint16_t*>(table + 6);
    GlobalSettings* settings = m_pEngine->m_pSettings;
    if (settings != nullptr) {
        const auto* data = CallSlot<const VariableData*>(settings, 0x08, index);
        if ((data->m_flags & kVariablePerCue) == 0) {
            m_pVariable = m_pEngine->GetGlobalVariable(index);
            return m_pVariable != nullptr ? kOk : kInvalidVariable;
        }
    }
    Variable* variable = nullptr;
    const Result result = GetOrCreateVariable(index, &variable);
    m_pVariable = variable;
    return result;
}

/** TransitionCue::ObserveVariable @ 0x82457918 | size: 0x58 */
void TransitionCue::ObserveVariable() {
    m_pVariable->m_observers.PushBack(&m_variableObserver);
    m_variableValue = m_pVariable->m_value;
    m_variableChanged = 1;
}

/** TransitionCue::StopObservingVariable @ 0x82456F40 | size: 0x50 */
void TransitionCue::StopObservingVariable() {
    ObserverList& observers = m_pVariable->m_observers;
    if (ObserverNode* node = observers.Find(&m_variableObserver)) {
        observers.Remove(node);
    }
}

/** TransitionCue_OnVariableChanged @ 0x82456690 | size: 0x20 */
void TransitionCue_OnVariableChanged(void* observer, float value) {
    auto* cue = reinterpret_cast<TransitionCue*>(static_cast<uint8_t*>(observer) - sizeof(Cue));
    if (cue->m_variableValue != value) {
        cue->m_variableValue = value;
        cue->m_variableChanged = 1;
    }
}

// ── forwarding to every sound ───────────────────────────────────────────────

/** TransitionCue::SetChannelMatrix @ 0x82456E38 | size: 0x74 */
Result TransitionCue::SetChannelMatrix(ChannelMatrix* matrix) {
    EngineLock lock(m_pEngine);
    const Result result = Cue::SetChannelMatrix(matrix);
    if (m_pIntermediate != nullptr) {
        m_pIntermediate->SetChannelMatrix(&m_channelMatrix);
    }
    if (m_pNextSound != nullptr) {
        m_pNextSound->SetChannelMatrix(&m_channelMatrix);
    }
    return result;
}

/** TransitionCue::UpdateChannelMatrix @ 0x82456EB0 | size: 0x74 */
Result TransitionCue::UpdateChannelMatrix(ChannelMatrix* matrix) {
    EngineLock lock(m_pEngine);
    const Result result = Cue::UpdateChannelMatrix(matrix);
    if (m_pIntermediate != nullptr) {
        m_pIntermediate->UpdateChannelMatrix(matrix);
    }
    if (m_pNextSound != nullptr) {
        m_pNextSound->UpdateChannelMatrix(matrix);
    }
    return result;
}

// ── callbacks ───────────────────────────────────────────────────────────────

/**
 * TransitionCue::OnSoundDestroyed @ 0x82456810 | size: 0x110
 * If the cue was waiting for the end of the current sound, this is it.
 */
void TransitionCue::OnSoundDestroyed(Sound* sound) {
    if (sound == m_pSound) {
        m_pSound = nullptr;
        m_currentEntry = kInvalidIndex;
        m_fade.m_direction = Fade::kIdle;
        if (m_phase == kPhaseWaiting && m_leaveTimeKnown == 0) {
            const uint32_t leaveMode = m_pTransition->LeaveMode();
            if (leaveMode == kLeaveAtSoundEnd4 || leaveMode == kLeaveAtSoundEnd) {
                m_leaveTime = GetPlayTime();
                m_leaveTimeKnown = 1;
            }
        }
    } else if (sound == m_pNextSound) {
        m_nextEntry = kInvalidIndex;
        m_pNextSound = nullptr;
    } else if (sound == m_pIntermediate) {
        m_pIntermediate = nullptr;
    } else if (sound == m_pPreviousSound) {
        m_pPreviousSound = nullptr;
    }
}

/** TransitionCue::OnSoundLooped @ 0x82456920 | size: 0x48 */
void TransitionCue::OnSoundLooped(Sound* sound) {
    sound->FirstPlayEventSlot24(0);
    m_leaveTime = GetPlayTime();
    m_leaveTimeKnown = 1;
}

/** TransitionCue::OnLeaveMarkerReached @ 0x82456968 | size: 0x40 */
void TransitionCue::OnLeaveMarkerReached() {
    m_pLeaveMarker = nullptr;
    m_leaveTime = GetPlayTime();
    m_leaveTimeKnown = 1;
}

/** TransitionCue::UsesWaveBank @ 0x82456F28 | size: 0x18 */
bool TransitionCue::UsesWaveBank(const WaveBank* bank) {
    return atSingleton_B0E8_sp(m_pVariation, m_pBank, bank) != 0;
}

// Inlined in Stop and ReleaseFinished.
void TransitionCue::ClearLeaveMarker() {
    if (m_pLeaveMarker != nullptr) {
        m_pLeaveMarker->m_isWaitedFor = 0;
        m_pLeaveMarker = nullptr;
    }
}

// ── destruction ─────────────────────────────────────────────────────────────

/** TransitionCue::DestroyTransition @ 0x82456F90 | size: 0x1A0 */
void TransitionCue::DestroyTransition() {
    SetVtables(this, kVtableTransitionCue, kVtableTransitionCueLink);
    m_variableObserver = kVtableVariableObserver;
    if (m_state == kCueStopping || m_state == kCuePlaying) {
        m_state = kCueStopped;
        OnStopped();
    }
    StopObservingVariable();
    if (m_pTransitions != nullptr) {
        CallSlot(m_pTransitions, 0, 1u);
    }
    if (m_pNextSound != nullptr) {
        CallSlot(m_pNextSound, kSlotSoundDelete, 1u);
    }
    if (m_pIntermediate != nullptr) {
        CallSlot(m_pIntermediate, kSlotSoundDelete, 1u);
    }
    if (m_pPreviousSound != nullptr) {
        CallSlot(m_pPreviousSound, kSlotSoundDelete, 1u);
    }
    // Continues as the destructor of the variation cue it derives from.
    SetVtables(this, kVtableVariationCue, kVtableVariationCueLink);
    DestroyBase();
}

/** DeleteTransitionCue @ 0x82457970 | size: 0x58 */
TransitionCue* DeleteTransitionCue(TransitionCue* cue, uint32_t flags) {
    cue->DestroyTransition();
    if ((flags & 1) != 0) {
        XMemFree(cue, 0x20848007);
    }
    return cue;
}

/** DeleteTransitionCueFromLink @ 0x82456688 | size: 0x8 */
TransitionCue* DeleteTransitionCueFromLink(ListNode* link, uint32_t flags) {
    return DeleteTransitionCue(
        reinterpret_cast<TransitionCue*>(reinterpret_cast<uint8_t*>(link) - offsetof(Cue, m_link)),
        flags);
}

}  // namespace xact
