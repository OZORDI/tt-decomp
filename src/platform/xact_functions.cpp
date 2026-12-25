/**
 * xact_functions.cpp — the function tables of XACT on a host
 * Rockstar Presents Table Tennis
 *
 * The objects of XACT hold the console's address of their function table. Here are the functions for these addresses, in the
 * order of the original tables. A null entry is a function that a derived class has to provide. The tables of Renderer, Voice
 * and SubmixVoice are in xact_voices.cpp: there the host's own mixer takes over.
 */
#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360

#include <array>
#include <cstdio>

#include "platform/xact_functions.hpp"
#include "xdk/xact/xact_memory_wave_bank.hpp"
#include "xdk/xact/xact_parameter_event.hpp"
#include "xdk/xact/xact_varied_play_event.hpp"
#include "xdk/xact/xact_voice.hpp"
#include "xdk/xact/xact_wave_events.hpp"

namespace xact {
namespace {

// ── functions that many tables share ────────────────────────────────────────

int32_t ReturnZeroFunction() { return 0; }
int32_t ReturnOneFunction() { return 1; }
void    DoNothingFunction() {}

void* const ReturnZero = reinterpret_cast<void*>(ReturnZeroFunction);
void* const ReturnOne = reinterpret_cast<void*>(ReturnOneFunction);
void* const DoNothing = reinterpret_cast<void*>(DoNothingFunction);

int32_t AddReference(RefCount* object) { return ++object->m_count; }
int32_t GetReferenceCount(RefCount* object) { return object->m_count; }

void DeleteReferenced(RefCount* object) {
    if (object != nullptr) {
        CallSlot(object, 0, 1u);
    }
}

// ── the tables ──────────────────────────────────────────────────────────────

void* const kRefCountBase[] = {  // 0x82003DB0
    Entry<DeleteRefCount>(), Entry<AddReference>(), Entry<&RefCount::Release>(), Entry<DeleteReferenced>(),
    Entry<GetReferenceCount>(),
};

void* const kCriticalSection[] = {  // 0x82003DC4
    Entry<DeleteCriticalSection>(),
};

void* const kListNode[] = {  // 0x82003DC8
    Entry<DeleteListNode>(),
};

void* const kRefCount[] = {  // 0x82003DCC
    Entry<DeleteEngineFromRefCount>(), Entry<AddRefFromRefCount>(), Entry<ReleaseFromRefCount>(),
    Entry<DeleteReferenced>(), Entry<GetReferenceCount>(),
};

void* const kEngine[] = {  // 0x82003DE0
    Entry<&Engine::AddRef>(), Entry<&Engine::Release>(), Entry<&Engine::Initialize>(), Entry<&Engine::ShutDown>(),
    Entry<&Engine::DoWork>(), Entry<&Engine::CreateSoundBank>(), Entry<&Engine::CreateInMemoryWaveBank>(),
    Entry<&Engine::CreateStreamingWaveBank>(), Entry<&Engine::RegisterNotification>(),
    Entry<&Engine::UnregisterNotification>(), Entry<&Engine::GetCategory>(), Entry<&Engine::StopCategory>(),
    Entry<&Engine::SetCategoryVolume>(), Entry<&Engine::PauseCategory>(), Entry<&Engine::GetVariableIndex>(),
    Entry<&Engine::SetVariable>(), Entry<&Engine::GetVariable>(), nullptr,
};

void* const kWaveInstanceObserver[] = {  // 0x82003E28
    Entry<WaveInstanceObserver_OnBankDestroyed>(),
};

void* const kWaveInstance[] = {  // 0x82003E2C
    Entry<&WaveInstanceBase::DeleteBase>(), nullptr, nullptr, nullptr, nullptr, nullptr,
    Entry<&WaveInstanceBase::UpdateBase>(), nullptr, nullptr, Entry<&WaveInstanceBase::Pause>(),
};

void* const kVariable[] = {  // 0x82003E54
    Entry<DeleteVariable>(),
};

void* const kGlobalSettings[] = {  // 0x82003E58
    Entry<&GlobalSettings::Delete>(), Entry<&GlobalSettings::GetCategory>(),
    Entry<&GlobalSettings::GetVariableData>(), Entry<&GlobalSettings::GetAt>(),
    Entry<&GlobalSettings::GetCategoryLimit>(), Entry<&GlobalSettings::GetLimitBehavior>(),
    Entry<&GlobalSettings::GetParentCategory>(), Entry<&GlobalSettings::GetCategoryFileVolume>(),
    Entry<&GlobalSettings::IsBackgroundMusic>(), Entry<&GlobalSettings::GetCategoryIndex>(),
    Entry<&GlobalSettings::GetVariableIndex>(), Entry<&GlobalSettings::GetHeader>(),
    Entry<&GlobalSettings::GetCategoryHashTable>(), Entry<&GlobalSettings::GetCategoryNameEntry>(),
    Entry<&GlobalSettings::GetAt>(), Entry<&GlobalSettings::GetVariableHashTable>(),
    Entry<&GlobalSettings::GetVariableNameEntry>(), Entry<&GlobalSettings::GetAt>(),
};

void* const kGlobalSettingsBase[] = {  // 0x820042C8
    Entry<&GlobalSettings::DeleteBase>(), nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};

void* const kObservableBase[] = {  // 0x82004310
    nullptr, nullptr,
};

void* const kCueBaseLink[] = {  // 0x82004318
    Entry<DeleteCueBaseFromLink>(),
};

void* const kCueObserver[] = {  // 0x8200431C
    Entry<CueObserver_OnSourceDestroyed>(),
};

void* const kCueBase[] = {  // 0x82004320
    Entry<&Cue::Play>(), Entry<&Cue::Stop>(), Entry<&Cue::GetState>(), Entry<&Cue::Destroy>(),
    Entry<&Cue::GetChannelMap>(), Entry<&Cue::SetChannelMap>(), Entry<&Cue::GetChannelVolume>(),
    Entry<&Cue::SetChannelVolume>(), Entry<&Cue::GetVariableIndex>(), Entry<&Cue::SetVariable>(),
    Entry<&Cue::GetVariable>(), Entry<&Cue::Pause>(), Entry<&Cue::SetChannelMatrix>(),
    Entry<&Cue::UpdateChannelMatrix>(), Entry<&Cue::GetProperties>(), Entry<&Cue::PlayAndRelease>(),
    Entry<&Cue::GetStateBits>(), Entry<&Cue::Update>(), Entry<&Cue::ReleaseFinished>(), nullptr,
    Entry<&Cue::PrepareVariables>(), Entry<&Cue::OnSoundDestroyed>(), DoNothing, DoNothing,
    Entry<&Cue::UsesWaveBank>(), ReturnZero, ReturnZero, Entry<&Cue::OnStopped>(), Entry<&Cue::OnStarted>(),
    ReturnZero, Entry<&Cue::StartFadeInInstant>(), ReturnZero, Entry<&Cue::GetReleaseWhenStopped>(),
};

void* const kSimpleCueLink[] = {  // 0x820043A4
    Entry<DeleteSimpleCueFromLink>(),
};

void* const kSimpleCue[] = {  // 0x820043A8
    Entry<&Cue::Play>(), Entry<&Cue::Stop>(), Entry<&Cue::GetState>(), Entry<&Cue::Destroy>(),
    Entry<&Cue::GetChannelMap>(), Entry<&Cue::SetChannelMap>(), Entry<&Cue::GetChannelVolume>(),
    Entry<&Cue::SetChannelVolume>(), Entry<&Cue::GetVariableIndex>(), Entry<&Cue::SetVariable>(),
    Entry<&Cue::GetVariable>(), Entry<&Cue::Pause>(), Entry<&Cue::SetChannelMatrix>(),
    Entry<&Cue::UpdateChannelMatrix>(), Entry<&Cue::GetProperties>(), Entry<&Cue::PlayAndRelease>(),
    Entry<&Cue::GetStateBits>(), Entry<&Cue::Update>(), Entry<&Cue::ReleaseFinished>(), Entry<&Cue::PrepareSimple>(),
    Entry<&Cue::PrepareVariables>(), Entry<&Cue::OnSoundDestroyed>(), DoNothing, DoNothing,
    Entry<&Cue::UsesWaveBank>(), ReturnZero, ReturnZero, Entry<&Cue::OnStopped>(), Entry<&Cue::OnStarted>(),
    ReturnZero, Entry<&Cue::StartFadeInInstant>(), ReturnZero, Entry<&Cue::GetReleaseWhenStopped>(),
};

void* const kVariationCueLink[] = {  // 0x8200442C
    Entry<DeleteVariationCueFromLink>(),
};

void* const kVariationCue[] = {  // 0x82004430
    Entry<&Cue::Play>(), Entry<&Cue::Stop>(), Entry<&Cue::GetState>(), Entry<&Cue::Destroy>(),
    Entry<&Cue::GetChannelMap>(), Entry<&Cue::SetChannelMap>(), Entry<&Cue::GetChannelVolume>(),
    Entry<&Cue::SetChannelVolume>(), Entry<&Cue::GetVariableIndex>(), Entry<&Cue::SetVariable>(),
    Entry<&Cue::GetVariable>(), Entry<&Cue::Pause>(), Entry<&Cue::SetChannelMatrix>(),
    Entry<&Cue::UpdateChannelMatrix>(), Entry<&Cue::GetProperties>(), Entry<&Cue::PlayAndRelease>(),
    Entry<&Cue::GetStateBits>(), Entry<&Cue::Update>(), Entry<&Cue::ReleaseFinished>(),
    Entry<&Cue::PrepareVariation>(), Entry<&Cue::PrepareVariables>(), Entry<&Cue::OnSoundDestroyed>(), DoNothing,
    DoNothing, Entry<&Cue::UsesWaveBank>(), Entry<&Cue::GetInstanceLimitData>(), Entry<&Cue::HasInstanceLimit>(),
    Entry<&Cue::OnStopped>(), Entry<&Cue::OnStarted>(), Entry<&Cue::CheckInstanceLimit>(), Entry<&Cue::StartFadeIn>(),
    ReturnZero, Entry<&Cue::GetReleaseWhenStopped>(),
};

void* const kSoundBankObserver[] = {  // 0x820044B4
    Entry<SoundBankObserver_OnWaveBankDestroyed>(),
};

void* const kSoundBankObservable[] = {  // 0x820044B8
    Entry<SoundBankObservable_Attach>(), Entry<SoundBankObservable_Detach>(),
};

void* const kSoundBank[] = {  // 0x820044C0
    Entry<&SoundBank::GetCueIndex>(), Entry<&SoundBank::PrepareCue>(), Entry<&SoundBank::Play>(),
    Entry<&SoundBank::Stop>(), Entry<&SoundBank::Destroy>(), Entry<&SoundBank::GetState>(), nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
};

void* const kSoundBankLink[] = {  // 0x82004514
    Entry<DeleteSoundBankFromLink>(),
};

void* const kMemorySoundBankLink[] = {  // 0x82004518
    Entry<DeleteMemorySoundBankFromLink>(),
};

void* const kMemorySoundBank[] = {  // 0x82004520
    Entry<&SoundBank::GetCueIndex>(), Entry<&SoundBank::PrepareCue>(), Entry<&SoundBank::Play>(),
    Entry<&SoundBank::Stop>(), Entry<&SoundBank::Destroy>(), Entry<&SoundBank::GetState>(),
    Entry<&MemorySoundBank::FirstEvent>(), Entry<&MemorySoundBank::NextEvent>(), Entry<&MemorySoundBank::GetData>(),
    Entry<&MemorySoundBank::GetData>(), Entry<&MemorySoundBank::GetData>(), Entry<&MemorySoundBank::GetTrack>(),
    Entry<&MemorySoundBank::GetData>(), Entry<&MemorySoundBank::GetNameOfCue>(),
    Entry<&MemorySoundBank::GetCueIndexOfName>(), Entry<&MemorySoundBank::IsValidNameEntry>(),
    Entry<&MemorySoundBank::GetBankHeader>(), Entry<&MemorySoundBank::GetCueHashTable>(),
    Entry<&MemorySoundBank::GetCueData>(), Entry<&MemorySoundBank::GetCueNameEntry>(),
    Entry<&MemorySoundBank::GetWaveBankNames>(),
};

void* const kInMemoryWaveBankLink[] = {  // 0x82004574
    Entry<DeleteInMemoryWaveBankFromLink>(),
};

void* const kInMemoryWaveBank[] = {  // 0x82004578
    Entry<&WaveBank::Destroy>(), Entry<&WaveBank::GetState>(), ReturnZero, ReturnOne,
    Entry<&InMemoryWaveBank::GetWaveEntry>(), Entry<&InMemoryWaveBank::GetName>(),
    Entry<&InMemoryWaveBank::GetWaveCount>(), Entry<&InMemoryWaveBank::GetVersion>(),
    Entry<&InMemoryWaveBank::GetSignature>(), Entry<&WaveBank::PrepareMemoryWave>(),
    Entry<&InMemoryWaveBank::GetBuildTime>(), Entry<&InMemoryWaveBank::GetFlags>(), Entry<&WaveBank::UpdateWaves>(),
    Entry<&WaveBank::CheckWaveEnds>(), Entry<&InMemoryWaveBank::ReadWaveData>(),
};

void* const kFileWaveBankLink[] = {  // 0x820045B4
    Entry<DeleteFileWaveBankFromLink>(),
};

void* const kFileWaveBank[] = {  // 0x820045B8
    Entry<&WaveBank::Destroy>(), Entry<&WaveBank::GetState>(), ReturnOne, ReturnZero,
    Entry<&FileWaveBank::GetWaveEntry>(), Entry<&FileWaveBank::GetName>(), Entry<&FileWaveBank::GetWaveCount>(),
    Entry<&FileWaveBank::GetVersion>(), Entry<&FileWaveBank::GetSignature>(), Entry<&WaveBank::PrepareWave>(),
    Entry<&FileWaveBank::GetBuildTime>(), Entry<&FileWaveBank::GetFlags>(), Entry<&WaveBank::UpdateStreaming>(),
    Entry<&WaveBank::CheckWaveEnds>(), Entry<&FileWaveBank::ReadWaveData>(), Entry<&FileWaveBank::GetReadResult>(),
    Entry<&FileWaveBank::GetSectorSize>(), Entry<&WaveBank::AllocateStreamBuffers>(),
    Entry<&WaveBank::GetLoopBuffer>(), Entry<&FileWaveBank::OnFileRead>(), Entry<&FileWaveBank::IsReadingHeader>(),
};

void* const kNotificationRequest[] = {  // 0x8200460C
    Entry<DeleteNotificationRequest>(),
};

void* const kScheduledEvent[] = {  // 0x82004A34
    Entry<&ScheduledEvent::Delete>(), Entry<&ScheduledEvent::Fire>(), Entry<&ScheduledEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kRpcLink[] = {  // 0x82004A48
    Entry<DeleteRpcInstanceFromLink>(),
};

void* const kRpc[] = {  // 0x82004A4C
    Entry<&RpcInstance::Apply>(),
};

void* const kFade[] = {  // 0x82004A94
    DoNothing, DoNothing,
};

void* const kSoundBase[] = {  // 0x82004EB0
    Entry<&Sound::OnSourceDestroyed>(), Entry<&Sound::DeleteBase>(), nullptr, Entry<&Sound::GetEndTimeTracked>(),
    nullptr, nullptr, nullptr,
};

void* const kTrackedSound[] = {  // 0x82004ECC
    Entry<&Sound::OnSourceDestroyed>(), Entry<&Sound::DeleteTracked>(), Entry<&Sound::PrepareTracks>(),
    Entry<&Sound::GetEndTimeTracked>(), Entry<&Sound::GetRpcTableTracked>(), Entry<&Sound::GetRpcTableSizeTracked>(),
    Entry<&Sound::GetDspTableSizeTracked>(),
};

void* const kSoundFade[] = {  // 0x82004EE8
    Entry<SoundFade_OnFadeOutFinished>(), DoNothing,
};

void* const kSimpleSound[] = {  // 0x82004EF0
    Entry<&Sound::OnSourceDestroyed>(), Entry<&Sound::DeleteSimple>(), Entry<&Sound::PrepareSimple>(),
    Entry<&Sound::GetEndTimeSimple>(), Entry<&Sound::GetRpcTableSimple>(), Entry<&Sound::GetRpcTableSizeSimple>(),
    Entry<&Sound::GetDspTableSizeSimple>(),
};

void* const kWaveBankLink[] = {  // 0x82004F0C
    Entry<DeleteWaveBankBaseFromLink>(),
};

void* const kWaveBank[] = {  // 0x82004F10
    Entry<&WaveBank::Destroy>(), Entry<&WaveBank::GetState>(), nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, Entry<&WaveBank::UpdateWaves>(), Entry<&WaveBank::CheckWaveEnds>(),
};

void* const kVariableObserver[] = {  // 0x82004F48
    Entry<TransitionCue_OnVariableChanged>(),
};

void* const kCueFade[] = {  // 0x82004F4C
    Entry<CueFade_OnFadeOutFinished>(), DoNothing,
};

void* const kTransitionCueLink[] = {  // 0x82004F54
    Entry<DeleteTransitionCueFromLink>(),
};

void* const kCueObservable[] = {  // 0x82004F58
    Entry<CueObservable_Attach>(), Entry<CueObservable_Detach>(),
};

void* const kTransitionCue[] = {  // 0x82004F60
    Entry<&TransitionCue::Play>(), Entry<&TransitionCue::Stop>(), Entry<&Cue::GetState>(), Entry<&Cue::Destroy>(),
    Entry<&Cue::GetChannelMap>(), Entry<&TransitionCue::SetChannelMap>(), Entry<&Cue::GetChannelVolume>(),
    Entry<&Cue::SetChannelVolume>(), Entry<&Cue::GetVariableIndex>(), Entry<&Cue::SetVariable>(),
    Entry<&Cue::GetVariable>(), Entry<&TransitionCue::Pause>(), Entry<&TransitionCue::SetChannelMatrix>(),
    Entry<&TransitionCue::UpdateChannelMatrix>(), Entry<&Cue::GetProperties>(),
    Entry<&TransitionCue::PlayAndRelease>(), Entry<&TransitionCue::GetStateBits>(), Entry<&TransitionCue::Update>(),
    Entry<&TransitionCue::ReleaseFinished>(), Entry<&TransitionCue::Prepare>(), Entry<&Cue::PrepareVariables>(),
    Entry<&TransitionCue::OnSoundDestroyed>(), Entry<&TransitionCue::OnSoundLooped>(),
    Entry<&TransitionCue::OnLeaveMarkerReached>(), Entry<&TransitionCue::UsesWaveBank>(),
    Entry<&Cue::GetInstanceLimitData>(), Entry<&Cue::HasInstanceLimit>(), Entry<&Cue::OnStopped>(),
    Entry<&Cue::OnStarted>(), Entry<&Cue::CheckInstanceLimit>(), Entry<&Cue::StartFadeIn>(), ReturnOne, ReturnZero,
};

void* const kMemoryWaveBankLink[] = {  // 0x82004FE4
    Entry<DeleteMemoryWaveBankFromLink>(),
};

void* const kWaveBankObservable[] = {  // 0x82004FE8
    Entry<WaveBankObservable_Attach>(), Entry<WaveBankObservable_Detach>(),
};

void* const kMemoryWaveBank[] = {  // 0x82004FF0
    Entry<&WaveBank::Destroy>(), Entry<&WaveBank::GetState>(), ReturnZero, ReturnOne, nullptr, nullptr, nullptr,
    nullptr, nullptr, Entry<&WaveBank::PrepareMemoryWave>(), nullptr, nullptr, Entry<&WaveBank::UpdateWaves>(),
    Entry<&WaveBank::CheckWaveEnds>(), nullptr,
};

void* const kStreamingWaveBankLink[] = {  // 0x8200502C
    Entry<DeleteStreamingWaveBankFromLink>(),
};

void* const kStreamingWaveBank[] = {  // 0x82005030
    Entry<&WaveBank::Destroy>(), Entry<&WaveBank::GetState>(), ReturnOne, ReturnZero, nullptr, nullptr, nullptr,
    nullptr, nullptr, Entry<&WaveBank::PrepareWave>(), nullptr, nullptr, Entry<&WaveBank::UpdateStreaming>(),
    Entry<&WaveBank::CheckWaveEnds>(), nullptr, nullptr, nullptr, Entry<&WaveBank::AllocateStreamBuffers>(),
    Entry<&WaveBank::GetLoopBuffer>(), DoNothing,
};

void* const kLoopBufferRef[] = {  // 0x82005080
    Entry<DeleteLoopBufferFromRef>(), Entry<AddReference>(), Entry<&RefCount::Release>(), Entry<DeleteReferenced>(),
    Entry<GetReferenceCount>(),
};

void* const kLoopBuffer[] = {  // 0x82005094
    Entry<DeleteLoopBuffer>(),
};

void* const kWave[] = {  // 0x82005098
    Entry<DeleteWave>(),
};

void* const kTrackLink[] = {  // 0x820054A0
    Entry<&Track::Delete>(),
};

void* const kNextWaveEvent[] = {  // 0x820054A4
    Entry<&NextWaveEvent::Delete>(), Entry<&NextWaveEvent::Fire>(), Entry<&ScheduledEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kSelector[] = {  // 0x820054B8
    Entry<&VariationSelector::Delete>(),
};

void* const kTransitionTable[] = {  // 0x820054BC
    Entry<DeleteTransitionTable>(),
};

void* const kMemoryWaveInstance[] = {  // 0x820054C0
    Entry<&MemoryWaveInstance::Delete>(), Entry<&MemoryWaveInstance::Prepare>(), Entry<&MemoryWaveInstance::Play>(),
    Entry<&MemoryWaveInstance::Stop>(), Entry<&WaveInstance::StopCue>(), ReturnZero,
    Entry<&MemoryWaveInstance::Update>(), Entry<&MemoryWaveInstance::GetLoopEndMs>(),
    Entry<&MemoryWaveInstance::GetDurationMs>(), Entry<&WaveInstanceBase::Pause>(),
};

void* const kStreamingWaveInstance[] = {  // 0x820054E8
    Entry<DeleteStreamingWave>(), Entry<&WaveInstance::PrepareStreaming>(), Entry<&WaveInstance::PlayStreaming>(),
    Entry<&WaveInstance::StopStreaming>(), Entry<&WaveInstance::StopCue>(), Entry<&WaveInstance::IsReading>(),
    Entry<&WaveInstance::UpdateStreaming>(), Entry<&WaveInstance::GetLoopEndTime>(),
    Entry<&WaveInstance::GetEndTime>(), Entry<&WaveInstanceBase::Pause>(),
};

void* const kPlayEventBase[] = {  // 0x82005510
    Entry<&PlayEvent::DeleteBase>(), Entry<&ScheduledEvent::Fire>(), Entry<&ScheduledEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(), nullptr, nullptr, DoNothing, DoNothing,
    Entry<&PlayEvent::SetNotifyOnLoop>(), ReturnZero, ReturnZero, ReturnZero, ReturnZero, ReturnZero,
    Entry<&PlayEvent::ChooseNextWave>(), DoNothing, DoNothing, DoNothing, DoNothing, DoNothing,
    Entry<&PlayEvent::ChooseNextWave>(), ReturnZero, DoNothing, DoNothing, DoNothing,
    Entry<&PlayEvent::ChooseNextWave>(), ReturnZero, ReturnZero, DoNothing, DoNothing,
};

void* const kPlayEvent[] = {  // 0x82005590
    Entry<&PlayEvent::Delete>(), Entry<&PlayEvent::Fire>(), Entry<&PlayEvent::Prepare>(),
    Entry<&PlayEvent::GetDuration>(), Entry<&PlayEvent::SetScheduled>(), Entry<&PlayEvent::IsPrepared>(),
    Entry<&PlayEvent::HasStarted>(), Entry<&PlayEvent::ForgetWaveInstance>(), Entry<&PlayEvent::OnWaveLooped>(),
    Entry<&PlayEvent::SetNotifyOnLoop>(), Entry<&PlayEvent::GetTimeToLoopEnd>(), Entry<&PlayEvent::IsBusy>(),
    Entry<&PlayEvent::GetLoopCount>(), Entry<&PlayEvent::GetWaveBank>(), Entry<&PlayEvent::GetWaveInstance>(),
    Entry<&PlayEvent::Stop>(), Entry<&PlayEvent::SetVolume>(), Entry<&PlayEvent::SetReverbSend>(),
    Entry<&PlayEvent::SetPitch>(), Entry<&PlayEvent::SetChannelMap>(), Entry<&PlayEvent::SetChannelVolumes>(),
    Entry<&PlayEvent::Pause>(), Entry<&PlayEvent::GetVariation>(), Entry<&PlayEvent::Vary>(), DoNothing,
    Entry<&PlayEvent::SetWaveInstance>(), Entry<&PlayEvent::ChooseNextWave>(), Entry<&PlayEvent::GetStartTick>(),
    Entry<&PlayEvent::GetReleaseTick>(), Entry<&PlayEvent::SetChannelMatrix>(),
    Entry<&PlayEvent::UpdateChannelMatrix>(),
};

void* const kEmptyEvent[] = {  // 0x8200560C
    Entry<&EmptyEvent::Delete>(), Entry<&ScheduledEvent::Fire>(), Entry<&ScheduledEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kScheduledMarker[] = {  // 0x82005624
    Entry<&ScheduledMarker::Delete>(), Entry<&ScheduledMarker::Fire>(), Entry<&RepeatingEvent::Prepare>(),
    Entry<&RepeatingEvent::GetDuration>(), Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kVolumeEvent[] = {  // 0x82005638
    Entry<&VolumeEvent::Delete>(), Entry<&VolumeEvent::Fire>(), Entry<&VolumeEvent::Prepare>(),
    Entry<&ParameterEvent::GetDuration>(), Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kPitchEvent[] = {  // 0x82005650
    Entry<&PitchEvent::Delete>(), Entry<&PitchEvent::Fire>(), Entry<&PitchEvent::Prepare>(),
    Entry<&ParameterEvent::GetDuration>(), Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kSetVariableEvent[] = {  // 0x82005664
    Entry<&SetVariableEvent::Delete>(), Entry<&SetVariableEvent::Fire>(), Entry<&SetVariableEvent::Prepare>(),
    Entry<&RepeatingEvent::GetDuration>(), Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kInstantEvent[] = {  // 0x82005678
    Entry<&InstantEvent::Delete>(), Entry<&InstantEvent::Fire>(), Entry<&ScheduledEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kCueEvent[] = {  // 0x82005690
    Entry<&CueEvent::Delete>(), Entry<&CueEvent::Fire>(), Entry<&CueEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(), Entry<&CueEvent::IsPrepared>(), ReturnZero, DoNothing, DoNothing,
    Entry<&PlayEvent::SetNotifyOnLoop>(), ReturnZero, ReturnZero, ReturnZero, ReturnZero, ReturnZero,
    Entry<&PlayEvent::ChooseNextWave>(), DoNothing, DoNothing, DoNothing, DoNothing, DoNothing,
    Entry<&PlayEvent::ChooseNextWave>(), ReturnZero, DoNothing, DoNothing, DoNothing,
    Entry<&PlayEvent::ChooseNextWave>(), ReturnZero, ReturnZero, DoNothing, DoNothing,
};

void* const kWaveEventLink[] = {  // 0x8200570C
    Entry<DeleteWaveEventLink>(),
};

void* const kVariedPlayEvent[] = {  // 0x82005710
    Entry<&VariedPlayEvent::Delete>(), Entry<&VariedPlayEvent::Fire>(), Entry<&VariedPlayEvent::Prepare>(),
    Entry<&VariedPlayEvent::GetDuration>(), Entry<&ScheduledEvent::SetScheduled>(), Entry<&PlayEvent::IsPrepared>(),
    Entry<&PlayEvent::HasStarted>(), Entry<&PlayEvent::ForgetWaveInstance>(), DoNothing,
    Entry<&PlayEvent::SetNotifyOnLoop>(), Entry<&VariedPlayEvent::GetTimeToLoopEnd>(), Entry<&PlayEvent::IsBusy>(),
    Entry<&VariedPlayEvent::GetLoopCount>(), Entry<&PlayEvent::GetWaveBank>(),
    Entry<&VariedPlayEvent::GetWaveInstance>(), Entry<&VariedPlayEvent::Stop>(), Entry<&PlayEvent::SetVolume>(),
    Entry<&PlayEvent::SetReverbSend>(), Entry<&PlayEvent::SetPitch>(), Entry<&PlayEvent::SetChannelMap>(),
    Entry<&PlayEvent::SetChannelVolumes>(), Entry<&VariedPlayEvent::Pause>(), Entry<&VariedPlayEvent::GetVariation>(),
    Entry<&PlayEvent::Vary>(), Entry<&VariedPlayEvent::BeforeNextWave>(), Entry<&VariedPlayEvent::SetWaveInstance>(),
    Entry<&VariedPlayEvent::ChooseNextWave>(), Entry<&VariedPlayEvent::GetStartTick>(),
    Entry<&VariedPlayEvent::GetReleaseTick>(), Entry<&PlayEvent::SetChannelMatrix>(),
    Entry<&PlayEvent::UpdateChannelMatrix>(), Entry<&VariedPlayEvent::ContinueWith>(),
};

void* const kStopEvent[] = {  // 0x82005790
    Entry<&StopEvent::Delete>(), Entry<&StopEvent::Fire>(), Entry<&ScheduledEvent::Prepare>(), ReturnZero,
    Entry<&ScheduledEvent::SetScheduled>(),
};

void* const kRepeatingEvent[] = {  // 0x820057A4
    Entry<&RepeatingEvent::Delete>(), Entry<&RepeatingEvent::Fire>(), Entry<&RepeatingEvent::Prepare>(),
    Entry<&RepeatingEvent::GetDuration>(), Entry<&ScheduledEvent::SetScheduled>(),
};

struct FunctionTable {
    uint32_t     m_address;
    void* const* m_functions;
    uint32_t     m_count;

    template <uint32_t Count>
    constexpr FunctionTable(uint32_t address, void* const (&functions)[Count])
        : m_address(address), m_functions(functions), m_count(Count) {}
};

const FunctionTable kTables[] = {
    {0x82003DB0, kRefCountBase},
    {0x82003DC4, kCriticalSection},
    {0x82003DC8, kListNode},
    {0x82003DCC, kRefCount},
    {0x82003DE0, kEngine},
    {0x82003E28, kWaveInstanceObserver},
    {0x82003E2C, kWaveInstance},
    {0x82003E54, kVariable},
    {0x82003E58, kGlobalSettings},
    {0x820042C8, kGlobalSettingsBase},
    {0x82004310, kObservableBase},
    {0x82004318, kCueBaseLink},
    {0x8200431C, kCueObserver},
    {0x82004320, kCueBase},
    {0x820043A4, kSimpleCueLink},
    {0x820043A8, kSimpleCue},
    {0x8200442C, kVariationCueLink},
    {0x82004430, kVariationCue},
    {0x820044B4, kSoundBankObserver},
    {0x820044B8, kSoundBankObservable},
    {0x820044C0, kSoundBank},
    {0x82004514, kSoundBankLink},
    {0x82004518, kMemorySoundBankLink},
    {0x82004520, kMemorySoundBank},
    {0x82004574, kInMemoryWaveBankLink},
    {0x82004578, kInMemoryWaveBank},
    {0x820045B4, kFileWaveBankLink},
    {0x820045B8, kFileWaveBank},
    {0x8200460C, kNotificationRequest},
    {0x82004A34, kScheduledEvent},
    {0x82004A48, kRpcLink},
    {0x82004A4C, kRpc},
    {0x82004A94, kFade},
    {0x82004EB0, kSoundBase},
    {0x82004ECC, kTrackedSound},
    {0x82004EE8, kSoundFade},
    {0x82004EF0, kSimpleSound},
    {0x82004F0C, kWaveBankLink},
    {0x82004F10, kWaveBank},
    {0x82004F48, kVariableObserver},
    {0x82004F4C, kCueFade},
    {0x82004F54, kTransitionCueLink},
    {0x82004F58, kCueObservable},
    {0x82004F60, kTransitionCue},
    {0x82004FE4, kMemoryWaveBankLink},
    {0x82004FE8, kWaveBankObservable},
    {0x82004FF0, kMemoryWaveBank},
    {0x8200502C, kStreamingWaveBankLink},
    {0x82005030, kStreamingWaveBank},
    {0x82005080, kLoopBufferRef},
    {0x82005094, kLoopBuffer},
    {0x82005098, kWave},
    {0x820054A0, kTrackLink},
    {0x820054A4, kNextWaveEvent},
    {0x820054B8, kSelector},
    {0x820054BC, kTransitionTable},
    {0x820054C0, kMemoryWaveInstance},
    {0x820054E8, kStreamingWaveInstance},
    {0x82005510, kPlayEventBase},
    {0x82005590, kPlayEvent},
    {0x8200560C, kEmptyEvent},
    {0x82005624, kScheduledMarker},
    {0x82005638, kVolumeEvent},
    {0x82005650, kPitchEvent},
    {0x82005664, kSetVariableEvent},
    {0x82005678, kInstantEvent},
    {0x82005690, kCueEvent},
    {0x8200570C, kWaveEventLink},
    {0x82005710, kVariedPlayEvent},
    {0x82005790, kStopEvent},
    {0x820057A4, kRepeatingEvent},
    {0x82003EA0, kRendererFunctions},
    {0x82004A50, kVoiceFunctions},
    {0x82004A88, kSubmixVoiceFunctions},
};

// The part of the console's memory in which all tables are, a pointer for each word.
constexpr uint32_t kFirstAddress = 0x82003DB0;
constexpr uint32_t kEndAddress = 0x820057B8;
using AllFunctions = std::array<void*, (kEndAddress - kFirstAddress) / sizeof(uint32_t)>;

AllFunctions CollectFunctions() {
    AllFunctions all = {};
    for (const FunctionTable& table : kTables) {
        for (uint32_t i = 0; i < table.m_count; ++i) {
            all[(table.m_address - kFirstAddress) / sizeof(uint32_t) + i] = table.m_functions[i];
        }
    }
    return all;
}

void ReportMissing(uint32_t table, uint32_t offset) {
    static std::array<uint8_t, kEndAddress - kFirstAddress> s_wasReported;
    const uint32_t place = table + offset - kFirstAddress;
    if (place >= s_wasReported.size() || __atomic_exchange_n(&s_wasReported[place], uint8_t{1}, __ATOMIC_RELAXED) == 0) {
        std::fprintf(stderr, "[host] not implemented: XACT function 0x%02X of the table 0x%08X\n", offset, table);
    }
}

}  // namespace
}  // namespace xact

void* FunctionInTable(uint32_t table, uint32_t offset) {
    using namespace xact;
    static const AllFunctions s_functions = CollectFunctions();
    const uint32_t index = (table + offset - kFirstAddress) / sizeof(uint32_t);
    if (index < s_functions.size() && s_functions[index] != nullptr) {
        return s_functions[index];
    }
    ReportMissing(table, offset);
    return DoNothing;
}

#endif  // !TT_PLATFORM_XBOX360
