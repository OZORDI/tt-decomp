/**
 * pong_audio_manager.cpp — pongAudioManager: start, end, banks and update
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions that play sounds are in pong_audio_play.cpp.
 */
#include "pong_audio_manager.hpp"

#include <cstdio>
#include <cstring>

#include "pong_audio_data.hpp"
#include "pong_audio_effect_manager.hpp"
#include "rage/audio/aud_text_file.hpp"
#include "rage/debug_log.h"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"
#include "game/data/gd_char_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "rage/audio/aud_control_mgr.hpp"
#include "rage/fiAssetManager.hpp"


/** _strupr @ 0x82433A98 */
static char* ConvertToUpper(char* pText) {
    for (char* pCharacter = pText; *pCharacter; ++pCharacter) {
        if (*pCharacter >= 'a' && *pCharacter <= 'z') {
            *pCharacter = static_cast<char>(*pCharacter - ('a' - 'A'));
        }
    }
    return pText;
}

static sysParam g_optionNoDynFx("nodynfx");  // @ 0x825CB0A0
int32_t     g_isAudioDriverSetUp = 0;              // @ 0x825EDD30  only written here

/** pongAudioManager::pongAudioManager @ 0x821B3DC8 | size: 0xFC — m_pMenuSongs and m_pSoundTracker are not set. */
pongAudioManager::pongAudioManager(bool isEnabled) : audControlMgr(isEnabled) {}

/** pongAudioManager::Init @ 0x821B3F18 | size: 0x72C */
void pongAudioManager::Init(rage::audHeap* pSampleHeap) {
    constexpr int32_t kPacketSize = 0x10000;
    constexpr uint16_t kNumBankBuckets = 101;
    constexpr int32_t kNum2dControls = 15;
    constexpr int32_t kNum3dControls = 25;
    constexpr uint32_t kReverbVolume = static_cast<uint32_t>(-5000);

    char aSettingsPath[256];
    snprintf(aSettingsPath, sizeof(aSettingsPath), "audio/TDFiles/PONG.xgs");
    Init(kPacketSize, aSettingsPath, pSampleHeap, nullptr);
    rage::g_pAudBankMgr->m_bucketCount = kNumBankBuckets;
    rage::g_pAudBankMgr->m_banks.Rehash(kNumBankBuckets);

    m_pMusicGroup = pongControlGroup::Create(true, "Music", kPongGroupMusic, kPongVolumeMusic);
    m_pAmbienceGroup = pongControlGroup::Create(true, "AMB", kPongGroupAmbience, kPongVolumeCrowd);
    m_pRoomToneGroup = pongControlGroup::Create(true, "ROOMTONE", kPongGroupRoomTone, kPongVolumeEffects);
    m_pSpeechGroup = pongControlGroup::Create(true, "SPEECH", kPongGroupSpeech, kPongVolumeSpeech);
    m_pEmoteGroup = pongControlGroup::Create(true, "EMOTE", kPongGroupEmote, kPongVolumeSpeech);
    m_pAnnouncerGroup = pongControlGroup::Create(true, "ANNOUNCER", kPongGroupAnnouncer, kPongVolumeAnnouncer);
    m_pNarratorGroup = pongControlGroup::Create(true, "NARRATOR", kPongGroupNarrator, kPongVolumeSpeech);
    m_pCrowdGroup = pongControlGroup::Create(true, "CROWD", kPongGroupCrowd, kPongVolumeCrowd);
    m_pCalloutGroup = pongControlGroup::Create(true, "CALLOUT", kPongGroupCallout, kPongVolumeCrowd);
    m_pBallGroup = pongControlGroup::Create(true, "BALL", kPongGroupBall, kPongVolumeEffects);
    m_pFootworkGroup = pongControlGroup::Create(true, "FOOTWORK", kPongGroupFootwork, kPongVolumeEffects);
    m_pUiGroup = pongControlGroup::Create(false, "UI", kPongGroupUi, kPongVolumeEffects);
    m_pHudGroup = pongControlGroup::Create(true, "HUD", kPongGroupHud, kPongVolumeEffects);
    m_pFoleyGroup = pongControlGroup::Create(true, "FOLEY", kPongGroupFoley, kPongVolumeEffects);
    m_pRallyEffectsGroup = pongControlGroup::Create(true, "RALLY_FX", kPongGroupRallyEffects, kPongVolumeEffects);
    m_pCrowdEffectsGroup = pongControlGroup::Create(true, "CROWD_FX", kPongGroupCrowdEffects, kPongVolumeCrowd);
    rage::g_audControlGroups->audControlGroup::Load();  // not a virtual call in the original

    g_pAudioTuning = new pongAudioTuning;
    g_pAudioTuning->Load();
    g_pAudioEffectManager = new pongAudioEffectManager;
    m_pSpeechPlayer = new pongSpeechPlayer;
    m_pAmbiencePlayer = new pongAmbiencePlayer;
    m_pMusicPlayer = new pongMusicPlayer;
    m_pAnnouncer = new pongAnnouncer;
    m_pMessageSink = new audMsgSink;
    m_pControlPool = new rage::audControlPool(kNum2dControls, kNum3dControls);
    m_pSoundTracker = new pongSoundTracker;

    if (m_isEnabled) {
        const uint32_t zero = 0;
        rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemIgnoredBeforeSetListener, &m_reservedDriverValue, 1);
        g_isAudioDriverSetUp = 1;
        rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemIgnoredBeforeAllocStreamBuffer, &zero, 1);
        rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemSetReverbPreset, &zero, 1);
        if (rage::g_audReverbVolume != 0.0f) {
            if (static_cast<const pongAudioManager*>(g_pAudioManager)->m_isEnabled) {
                rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemSetReverbVolume, &kReverbVolume, 1);
            }
            rage::g_audReverbVolume = 0.0f;
        }
        for (uint32_t i = 0; i < pongAudioTuning::kNumStreamBuffers; ++i) {
            const uint32_t params[2] = {i, static_cast<uint32_t>(g_pAudioTuning->m_bankSlotSizes[i])};
            rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemAllocStreamBuffer, params, 2);
        }
        if (rage::g_audDriverStarted) {
            rage::audDriver_Flush(false);
            rage::audDriver_UpdateVoiceStates();
        }
    }

    m_pMenuSongs = new aRandomizer(g_pAudioTuning->m_numFeMusicBanks, true);
    m_pMenuSongs->Shuffle();
    AddBanks();
    g_pAudioEffectManager->InitSounds();
}

/** pongAudioManager::~pongAudioManager @ 0x821B4648, deleting destructor @ 0x821B3EC8 | size: 0x5DC */
pongAudioManager::~pongAudioManager() {
    RemoveBanks();
    if (m_isEnabled) {
        for (uint32_t i = pongAudioTuning::kNumStreamBuffers; i-- > 0;) {
            rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemFreeStreamBuffer, &i, 1);
        }
        if (rage::g_audDriverStarted) {
            rage::audDriver_Flush(false);
            rage::audDriver_UpdateVoiceStates();
        }
    }

    delete m_pMenuSongs;
    delete m_pSoundTracker;
    m_pSoundTracker = nullptr;
    delete m_pControlPool;
    m_pControlPool = nullptr;
    delete m_pMessageSink;
    delete m_pAnnouncer;
    delete m_pMusicPlayer;
    delete m_pAmbiencePlayer;
    delete m_pSpeechPlayer;
    delete g_pAudioEffectManager;
    g_pAudioEffectManager = nullptr;
    delete g_pAudioTuning;
    g_pAudioTuning = nullptr;

    m_pCrowdEffectsGroup->Release();
    m_pRallyEffectsGroup->Release();
    m_pFoleyGroup->Release();
    m_pHudGroup->Release();
    m_pUiGroup->Release();
    m_pFootworkGroup->Release();
    m_pBallGroup->Release();
    m_pCalloutGroup->Release();
    m_pCrowdGroup->Release();
    m_pNarratorGroup->Release();
    m_pAnnouncerGroup->Release();
    m_pEmoteGroup->Release();
    m_pSpeechGroup->Release();
    m_pRoomToneGroup->Release();
    m_pAmbienceGroup->Release();
    m_pMusicGroup->Release();
}

/**
 * Adds the banks of a list, audio/soundbanks.<extension>, and returns their names. A name stays null if the bank
 * cannot be added. The original has this twice in its caller.
 */
static char** AddListedBanks(const char* pExtension, const char* pListName, bool isStatic, int32_t* pNumBanks) {
    auto* const pStream =
        static_cast<fiStream*>(fiStream_OpenAll(&g_assetManager, "audio/soundbanks", pExtension, 0, 1));
    if (!pStream) {
        return nullptr;
    }

    rage::fiTokenizer tokenizer;
    rage::audOpenTokenizer(&tokenizer, pListName, pStream);
    rage::audSkipLabel(&tokenizer);
    *pNumBanks = tokenizer.GetInt();
    char** const ppNames = new char*[*pNumBanks];
    for (int32_t i = 0; i < *pNumBanks; ++i) {
        char aName[0x100];
        char aPath[0x100];
        rage::audSkipLabel(&tokenizer);
        tokenizer.rage::fiAsciiTokenizer::GetToken(aName, 0x7F);
        snprintf(aPath, sizeof(aPath), "%s", aName);
        ppNames[i] = nullptr;

        // The static banks are loaded at once, except that the bank of the HUD goes to a stream buffer.
        const bool isHud = std::strcmp("HUD", aName) == 0;
        rage::audBank* const pBank = rage::g_pAudBankMgr->AddBank(aPath, aName, !isStatic || isHud);
        if (pBank) {
            ppNames[i] = rage_strDuplicate(aName);
            if (isStatic && isHud) {
                pBank->LoadBank(true, 0, 1);
            }
        }
    }
    fiStream_Close(pStream);
    return ppNames;
}

/** pongAudioManager::AddBanks @ 0x821B4C28 | size: 0x40C */
void pongAudioManager::AddBanks() {
    if (char** const ppNames = AddListedBanks("static", "soundbanks.static", true, &m_numStaticBanks)) {
        m_ppStaticBankNames = ppNames;
        rage_DebugLog("\x1b[32mLoaded %d static sound banks.", m_numStaticBanks);
    }
    if (char** const ppNames = AddListedBanks("dynamic", "soundbanks.dynamic", false, &m_numDynamicBanks)) {
        m_ppDynamicBankNames = ppNames;
        rage_DebugLog("\x1b[32mLoaded %d dynamic sound banks.", m_numDynamicBanks);
    }
    LoadMenuMusic(true, true);
    m_pHudBankName = "HUD";
}

static void RemoveListedBanks(char** ppNames, int32_t numBanks) {
    for (int32_t i = 0; i < numBanks; ++i) {
        if (ppNames[i]) {
            rage::g_pAudBankMgr->RemoveBank(ppNames[i]);
            rage_free(ppNames[i]);
        }
    }
    delete[] ppNames;
}

/** pongAudioManager::RemoveBanks @ 0x821B5038 | size: 0x20C */
void pongAudioManager::RemoveBanks() {
    RemoveListedBanks(m_ppDynamicBankNames, m_numDynamicBanks);
    RemoveListedBanks(m_ppStaticBankNames, m_numStaticBanks);
}

/** pongAudioManager::PrepareMatch @ 0x821B5248 | size: 0xC8 — with music, because loading the banks takes a while. */
void pongAudioManager::PrepareMatch() {
    UnloadMatchBanks(true);
    Update();
    if (!m_pMusicPlayer->m_pControl || !m_pMusicPlayer->m_pControl->IsActive()) {
        m_pMusicPlayer->Play(kPongMusicFrontend, -1);
        Update();
    }
    LoadMatchBanks();
    pongAudioEffectManager* const pEffectManager = g_pAudioEffectManager;
    pEffectManager->SetAnnouncerEffect();
    pEffectManager->SetVoiceEffect();
}

/** Loads a bank that has been added before. Inlined in the original. */
static rage::audBank* LoadAddedBank(const char* pName, int32_t streamBuffer) {
    rage::audBank** const ppBank = rage::g_pAudBankMgr->m_banks.Find(pName);
    rage::audBank* const pBank = ppBank ? *ppBank : nullptr;
    if (pBank) {
        pBank->LoadBank(true, 0, streamBuffer);
    }
    return pBank;
}

/** pongAudioManager::LoadMatchBanks @ 0x821B5310 | size: 0x3E8 */
void pongAudioManager::LoadMatchBanks() {
    constexpr int32_t kNoStreamBuffer = -1;
    constexpr int32_t kStageStreamBuffer = 2;
    constexpr int32_t kVoiceStreamBuffer = 3;  // and the next one
    constexpr int32_t kLevelStreamBuffer = 5;
    constexpr int32_t kFootstepStreamBuffer = 6;

    const gdCharData* const* const ppCharacters =
        g_pCharDataMgr->m_ppCharacters;
    const gdAudData* const apCharacters[2] = {
        ppCharacters[GetAudioMatch()->m_players[0].m_character]->m_pAudio, ppCharacters[GetAudioMatch()->m_players[1].m_character]->m_pAudio};
    const gdLevelData* const pLevel = GetAudioLevel();
    char aLevelName[kBankNameSize];
    snprintf(aLevelName, sizeof(aLevelName), "%s", pLevel->m_pLevelName);

    snprintf(m_stageBankName, sizeof(m_stageBankName), "%s", pLevel->m_pBallBankName);
    m_pStageBank = LoadAddedBank(m_stageBankName, kStageStreamBuffer);
    for (int32_t i = 0; i < 2; ++i) {
        const auto* const pCharacter = apCharacters[i];
        snprintf(m_voiceBankNames[i], kBankNameSize, "VO_%s",
                 pCharacter->m_bUseNewVO ? pCharacter->m_pAudioName : pCharacter->m_pAudioSuffix);
        m_apVoiceBanks[i] = LoadAddedBank(m_voiceBankNames[i], kVoiceStreamBuffer + i);
    }
    for (int32_t i = 0; i < 2; ++i) {
        const auto* const pCharacter = apCharacters[i];
        snprintf(m_fansBankNames[i], kBankNameSize, "FANS_%s",
                 pCharacter->m_bHasNewFans ? pCharacter->m_pAudioName : pCharacter->m_pAudioSuffix);
        m_apFansBanks[i] = LoadAddedBank(m_fansBankNames[i], kNoStreamBuffer);
    }

    snprintf(m_ambienceBankName, sizeof(m_ambienceBankName), "AMB_%s", ConvertToUpper(aLevelName));
    m_pAmbienceBank = LoadAddedBank(m_ambienceBankName, kNoStreamBuffer);
    snprintf(m_levelBankName, sizeof(m_levelBankName), "LS_%s", ConvertToUpper(aLevelName));
    m_pLevelBank = LoadAddedBank(m_levelBankName, kLevelStreamBuffer);
    snprintf(m_footstepBankName, sizeof(m_footstepBankName), "FS_%s", ConvertToUpper(aLevelName));
    m_pFootstepBank = LoadAddedBank(m_footstepBankName, kFootstepStreamBuffer);
    if (pLevel->m_bHasCrowd) {
        snprintf(m_announcerBankName, sizeof(m_announcerBankName), "%s", "ANNOUNCER");
    }
}

/** Inlined in the original. */
static void ReleaseBank(rage::audBank*& pBank, bool wait) {
    if (pBank) {
        pBank->RemoveUser(wait);
        pBank = nullptr;
    }
}

/** pongAudioManager::UnloadMatchBanks @ 0x821B56F8 | size: 0xDC — wait only concerns the bank of the ambience. */
void pongAudioManager::UnloadMatchBanks(bool wait) {
    ReleaseBank(m_pFootstepBank, false);
    ReleaseBank(m_pLevelBank, false);
    ReleaseBank(m_pAmbienceBank, wait);
    ReleaseBank(m_apFansBanks[1], false);
    ReleaseBank(m_apFansBanks[0], false);
    ReleaseBank(m_apVoiceBanks[1], false);
    ReleaseBank(m_apVoiceBanks[0], false);
    ReleaseBank(m_pStageBank, false);
}

/** pongAudioManager::LoadMenuMusic @ 0x821B57D8 | size: 0xC4 — the next song; the numbers 1 and 7 can be left out. */
void pongAudioManager::LoadMenuMusic(bool unused, bool skipSomeSongs) {
    int32_t song = m_pMenuSongs->Next();
    while (skipSomeSongs && (song == 1 || song == 7)) {
        song = m_pMenuSongs->Next();
    }
    snprintf(m_menuMusicBankName, sizeof(m_menuMusicBankName), "FEMUSIC_%02d", song);
    m_pMenuMusicBank = LoadAddedBank(m_menuMusicBankName, 0);
}

/** pongAudioManager::Update @ 0x821B58A0 | size: 0x1C4 */
void pongAudioManager::Update() {
    m_pSpeechPlayer->Update();
    m_pAmbiencePlayer->Update();
    m_pMusicPlayer->Update();
    m_pAnnouncer->Update();
    m_pControlPool->Update();
    m_pSoundTracker->Update();
    m_pMessageSink->Update();

    if (m_isTimeWarp) {
        if (g_timeManager.m_timeScale != 1.0f) {
            g_audIsSlowMotion = true;
        } else {
            rage_DebugLog("[pongAudioManager] In slow mo, but GetTimeWarp() == 1.0f!");
        }
    }
    if (m_isInReplay) {
        g_audIsReplayMix = true;
    }
    if (m_onlyVisiblePlayers) {
        g_audIsPostPointMix = true;
    }
    if (m_isInGame && !m_isInReplay) {
        g_audIsGameMix = true;
    }
    pongControlGroup::UpdateAll(false);

    pongAudioEffectManager* const pEffectManager = g_pAudioEffectManager;
    if (!g_optionNoDynFx.IsSet()) {
        pEffectManager->Update();
    }
    const int32_t masteringOption = g_pOptionsData->m_values.m_speakers;
    if (masteringOption != pEffectManager->m_masteringOption) {
        pEffectManager->m_masteringOption = masteringOption;
        pEffectManager->SetMasteringEffect();
    }
    audControlMgr::Update();
}

/** pongAudioManager::PauseAll @ 0x821B5C78 | size: 0xC */
void pongAudioManager::PauseAll() {
    m_isPaused = true;
    audControlMgr::PauseAll();
}

/** pongAudioManager::ResumeAll @ 0x821B5C88 | size: 0xC */
void pongAudioManager::ResumeAll() {
    m_isPaused = false;
    audControlMgr::ResumeAll();
}

/** pongAudioManager::Reset @ 0x821B5C98 | size: 0xBC — stops everything but the sounds of the user interface. */
void pongAudioManager::Reset() {
    m_pAmbiencePlayer->Stop();
    m_pSpeechPlayer->Stop();
    m_pAnnouncer->Stop();
    m_pMusicPlayer->Stop();
    m_pMusicPlayer->m_lastUnlockableType = kPongMusicUnlockableLow;
    StopExcept(m_pUiGroup);

    m_isInReplay = false;
    m_onlyVisiblePlayers = false;
    m_isAnticipationCamera = false;
    m_anticipatedPlayer = -1;
    m_isInGame = false;
    m_isBeforeGame = false;
    m_isPostMatchUi = false;
    m_isPostGameUi = false;
    if (m_isTimeWarp) {
        m_isTimeWarp = false;
        m_isTimeWarpWithoutCinematic = false;
    }
    Update();
}
