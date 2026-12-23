/**
 * pong_ambience_player.cpp — pongAmbiencePlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_ambience_player.hpp"

#include <algorithm>
#include <cstdio>

#include "../match/pong_message_ids.hpp"
#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "rage/audio/aud_bank.hpp"
#include "rage/audio/aud_control_pool.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
extern "C" int32_t gdLevelData_BCC0(const void* pLevel, const char* pName);  // @ 0x821DBCC0
extern "C" float pongIntensityMgr_A448(const void* pIntensityMgr);  // @ 0x8219A448  progress of the match, 0 to 1
extern "C" int32_t pongIntensityMgr_A328(const void* pIntensityMgr);  // @ 0x8219A328  0 to 4, for how close a match is
extern "C" int32_t pongIntensityMgr_A3B0(const void* pIntensityMgr);  // @ 0x8219A3B0  0 to 4, another such level
extern float g_audRealFrameTime;                         // @ 0x825CAF0C
extern void* g_pAmbientMgr;                              // @ 0x8260668C
extern void* g_pInlineCinematics;                        // @ 0x82606424
extern void* g_pTournamentData;                          // @ 0x8271A334
extern void* g_pongMatchTiming;                          // @ 0x8271A2E8
extern void* g_pShell;                                   // @ 0x825EAB30

bool pongInlineCinematics_IsRunning(const void* pInlineCinematics);                          // @ 0x8216EA00
int GetSlotCharacter(int slot);                                                              // @ 0x821C9B70
void* _crt_tls_fiber_setup(void);                                                            // @ 0x82566B78  thread id
extern void PostGameMessagef(int messageId, int targets, const char* format, ...);           // @ 0x8225E480
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);         // @ 0x8225E6E0

namespace {

struct AmbientManagerView {
    struct Settings {
        uint8_t m_unk00[0x29];
        bool    m_unk29;           // +0x29  the crowd prefers a character, see IsFavourite
        uint8_t m_unk2A[2];
        int32_t m_unk2C;           // +0x2C  1: full crowd, 0: small crowd
    };

    uint8_t   m_unk00[0x18];
    Settings* m_pSettings;         // +0x18
};

struct TournamentView {
    uint8_t m_unk00[0x2C];
    int32_t m_numRounds;           // +0x2C
    uint8_t m_unk30[0x50];
    int32_t m_round;               // +0x80
};

struct RoundRobinView {
    uint8_t m_unk000[0x39C];
    int32_t m_unk39C;              // +0x39C
    int32_t m_unk3A0;
    int32_t m_unk3A4;              // +0x3A4
};

struct MatchTimingView {
    uint8_t m_unk00[0x2C];
    float   m_time;                // +0x2C  seconds
};

struct ShellView {
    uint8_t  m_unk000[0x1ED];
    bool     m_unk1ED;             // +0x1ED
    bool     m_unk1EE;             // +0x1EE
    uint8_t  m_unk1EF[0x0D];
    uint32_t m_threadId;           // +0x1FC  of the main thread
};

struct CrowdCueInfo {
    const char* pName;
    int32_t     numFullCrowdSounds;
    int32_t     numSmallCrowdSounds;
    bool        unk;
    int32_t     movements;
    float       movementWeights[3];
};

/** The reactions from pongCrowdReaction @ 0x825C7708. */
constexpr CrowdCueInfo kCrowdCueInfos[kNumCrowdReactions] = {
    {"CHEER_MATCH", 6, 6, true, 0x58, {0.25f, 0.4f, 0.35f}},
    {"CHEER_GAME", 6, 6, true, 0x60, {0.25f, 0.75f, 0.0f}},
    {"CHEER_LG", 5, 7, true, 0x68, {0.2f, 0.5f, 0.3f}},
    {"CHEER_MD", 5, 4, true, 0x30, {0.25f, 0.75f, 0.0f}},
    {"CHEER_SM", 3, 4, true, 0x18, {0.35f, 0.65f, 0.0f}},
    {"APPLAUSE_LG", 5, 4, true, 0x1C, {0.25f, 0.6f, 0.15f}},
    {"APPLAUSE_MD", 5, 4, true, 0xC, {0.35f, 0.6f, 0.0f}},
    {"APPLAUSE_SM", 5, 5, true, 0x6, {0.5f, 0.25f, 0.0f}},
    {"MIXED_LG", 3, 3, true, 0x4004, {0.3f, 0.7f, 0.0f}},
    {"MIXED_MD", 3, 8, true, 0x4102, {0.2f, 0.2f, 0.55f}},
    {"MIXED_SM", 3, 4, true, 0x8082, {0.2f, 0.2f, 0.6f}},
    {"CONTROVERSIAL_LG", 1, 0, true, 0xA00, {0.75f, 0.25f, 0.0f}},
    {"CONTROVERSIAL_MD", 2, 0, true, 0xA00, {0.6f, 0.4f, 0.0f}},
    {"CONTROVERSIAL_SM", 3, 0, true, 0x880, {0.8f, 0.1f, 0.0f}},
    {"CONTROVERSIAL", 0, 6, true, 0x880, {0.6f, 0.4f, 0.0f}},
    {"SUBDUED", 9, 6, true, 0x6, {0.5f, 0.4f, 0.0f}},
    {"SYMPATHY", 3, 4, true, 0x8108, {0.25f, 0.5f, 0.25f}},
    {"MILDAWE", 5, 11, true, 0x11000, {0.5f, 0.5f, 0.0f}},
    {"MILDAWE_CLAP", 4, 4, true, 0x10002, {0.2f, 0.75f, 0.0f}},
    {"ANTICIPATE_RALLY", 3, 4, true, 0x40, {1.0f, 0.0f, 0.0f}},
    {"DEEPRALLY_CHEER", 4, 4, true, 0x40, {1.0f, 0.0f, 0.0f}},
    {"FAULT_OUT_NEG", 6, 9, true, 0x184, {0.3f, 0.5f, 0.2f}},
    {"FAULT_OUT_POS", 6, 9, true, 0x6, {0.8f, 0.15f, 0.0f}},
    {"FAULT_SHORT_NEG", 6, 9, true, 0x104, {0.6f, 0.35f, 0.0f}},
    {"FAULT_SHORT_POS", 6, 9, true, 0x6, {0.5f, 0.4f, 0.0f}},
    {"SHOCKED", 5, 6, true, 0x4002, {0.5f, 0.4f, 0.0f}},
    {"SLUG", 9, 5, true, 0x2, {0.8f, 0.0f, 0.0f}},
    {"EMOTE_WIN", 3, 3, true, 0xC, {0.3f, 0.7f, 0.0f}},
    {"EMOTE_LOSE", 3, 3, true, 0x104, {0.5f, 0.5f, 0.0f}},
    {"ANTICIPATE_FEET", 3, 3, true, 0x2000, {1.0f, 0.0f, 0.0f}},
    {"CHEER_BEERDRUNK", 8, 8, true, 0x42, {0.2f, 0.1f, 0.0f}},
    {"SPIKE_AH", 4, 4, true, 0x1002, {0.3f, 0.6f, 0.0f}},
    {"SPIKE_AH_SHORT", 4, 4, true, 0x1004, {0.3f, 0.7f, 0.0f}},
    {"SPIKE_AW", 4, 4, true, 0x1080, {0.4f, 0.4f, 0.0f}},
    {"SPIKE_AW_SHORT", 4, 4, true, 0x1000, {0.8f, 0.0f, 0.0f}},
    {"SPIKE_OH", 6, 6, true, 0x1002, {0.6f, 0.35f, 0.0f}},
    {"SPIKE_OH_SHORT", 3, 3, true, 0x1002, {0.25f, 0.7f, 0.0f}},
    {"SPIKE_OO", 4, 4, true, 0x1002, {0.6f, 0.35f, 0.0f}},
    {"SPIKE_OO_SHORT", 4, 4, true, 0x1002, {0.2f, 0.7f, 0.0f}},
    {"SPIKE_GASP", 7, 7, true, 0x1000, {0.8f, 0.0f, 0.0f}},
    {"BODYFALL", 6, 6, true, 0x1080, {0.2f, 0.6f, 0.0f}},
    {"ENDING_APPLAUSE", 5, 5, true, 0x0, {0.0f, 0.0f, 0.0f}},
    {"ENDING_CHEER", 5, 5, true, 0x0, {0.0f, 0.0f, 0.0f}},
    {"FAN_GENERIC", 3, 4, true, 0x2C, {0.2f, 0.3f, 0.5f}},
    {"FAN_FEMALE", 3, 0, true, 0x28, {0.4f, 0.5f, 0.0f}},
};

constexpr int kMessageTargets = 0x80;
constexpr int kCompoundTargets = 0x40;
constexpr float kCrowdMinimumDistance = 150.0f;
constexpr float kCrowdMaximumDistance = 151.0f;
constexpr int32_t kNumChantVariations = 2;

const pongAudioManager* GetManager() {
    return static_cast<const pongAudioManager*>(g_pAudioManager);
}

const AmbientManagerView::Settings* GetAmbientSettings() {
    return static_cast<const AmbientManagerView*>(g_pAmbientMgr)->m_pSettings;
}

const pongAudioIntensityView* GetIntensity() {
    return static_cast<const pongAudioIntensityView*>(g_pIntensityMgr);
}

float GetMatchTime() {
    return static_cast<const MatchTimingView*>(g_pongMatchTiming)->m_time;
}

bool IsCrowdFull() {
    return GetAmbientSettings()->m_unk2C == 1;
}

int32_t GetOther(int32_t player) {
    return player == 0 ? 1 : 0;
}

/** The bystanders stop what they are doing. */
void StopMovements() {
    PostGameMessage(msgCrowd::kAnimStop, kMessageTargets, 0, nullptr);
}

bool HaveCharactersBeenLoaded() {
    if (!g_pPlayerMgr) {
        rage_DebugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
        rage_DebugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
        return false;
    }
    return true;
}

/** Whether only the opponent is at his home level. Players with the same character are treated alike. */
bool IsAgainstHomePlayer(int32_t player) {
    const int32_t opponent = GetOther(player);
    return GetAudioCharacter(opponent)->m_homeLevel == GetAudioMatch()->m_level && HaveCharactersBeenLoaded() &&
           GetSlotCharacter(player) != GetSlotCharacter(opponent);
}

/** One of the two variations of a chant, if the character has only one of them. */
int32_t GetExistingChant(const pongAudioCharacterView& character, int32_t variation) {
    if (!character.m_pAudio->m_hasChant1) {
        return 2;
    }
    return character.m_pAudio->m_hasChant2 ? variation : 1;
}

rage::audControl3d* AllocateNoiseControl() {
    rage::audControlPool* const pPool = GetManager()->m_pControlPool;
    auto* const pControl = pPool ? static_cast<rage::audControl3d*>(pPool->Get(true, true)) : nullptr;
    if (!pControl) {
        rage_DebugLog("Unable to allocate 3d control for fan noiz!");
    }
    return pControl;
}

/** Prepares a sound that comes from the crowd. The distance does not change its volume. */
void PlaceInCrowd(rage::audControl3d* pControl, const rage::audVector& position) {
    audControl_SetGroup(pControl, GetManager()->m_pCrowdEffectsGroup);
    pControl->SetRolloff(0.0f);
    pControl->SetDistances(kCrowdMinimumDistance, kCrowdMaximumDistance);
    pControl->SetPosition(position);
}

/** Prepares one of the two sounds of a cue. */
void PrepareCue(rage::audControl* pControl, rage::audBankEntry* pEntry, uint32_t driverValue, int32_t effect) {
    pControl->SetEntry(pEntry);
    audControl_SetGroup(pControl, GetManager()->m_pCrowdGroup);
    pControl->m_unk38 = driverValue;
    pControl->SetEffect(effect);
}

void StopIfActive(rage::audControl& control) {
    if (control.IsActive()) {
        control.Stop();
    }
}

void ReleaseIfDone(rage::audControl*& pControl) {
    if (pControl && !pControl->IsActive()) {
        pControl = nullptr;
    }
}

}  // namespace

/**
 * @ 0x821B8890 | size: 0x88
 *
 * Another number from 1 to count: any except for the current one. The original also gets the generator as an argument.
 * It ignores minimum, which is 1 at every call.
 */
static int32_t ChooseOther(uint32_t* pGenerator, int32_t current, int32_t minimum, int32_t count) {
    return (NextRandom() % (count - 1) + current) % count + 1;
}

/** pongAmbiencePlayer::pongAmbiencePlayer @ 0x821B8918 | size: 0x378 */
pongAmbiencePlayer::pongAmbiencePlayer()
    : m_priorityDropTime(g_pAudioTuning->m_priorityDropDelay), m_idleTime(g_pAudioTuning->m_idleNoiseDelay) {
    const pongAudioTuning& tuning = *g_pAudioTuning;

    audControl_SetGroup(&m_front, GetManager()->m_pAmbienceGroup);
    m_front.m_unk38 = 10;
    m_front.SetEffect(tuning.m_focusEffects[2]);
    audControl_SetGroup(&m_surround, GetManager()->m_pAmbienceGroup);
    m_surround.m_unk38 = 11;
    m_surround.SetEffect(tuning.m_focusEffects[3]);
    audControl_SetGroup(&m_roomTone, GetManager()->m_pRoomToneGroup);
    m_roomTone.m_unk38 = 7;
    m_roomTone.SetEffect(tuning.m_focusEffects[4]);

    for (int32_t i = 0; i < kNumCrowdReactions; ++i) {
        const CrowdCueInfo& info = kCrowdCueInfos[i];
        CrowdCue* const pCue = new CrowdCue;
        m_apCues[i] = pCue;
        snprintf(pCue->m_name, sizeof(pCue->m_name), "%s", info.pName);
        pCue->m_fullCrowdOrder.Init(info.numFullCrowdSounds, true, false);
        pCue->m_smallCrowdOrder.Init(info.numSmallCrowdSounds, true, false);
        std::copy_n(info.movementWeights, 3, pCue->m_movementWeights);
        pCue->m_unk48 = info.unk;
        pCue->m_movements = info.movements;
    }

    struct LevelListView {
        uint8_t m_unk00[0x14];
        int32_t m_count;  // +0x14
    };
    const int32_t numLevels = static_cast<const LevelListView*>(g_pLevelDataManager)->m_count;
    m_pLastSpecialNoises = new int32_t[numLevels];
    m_pLastSuperSpecialNoises = new int32_t[numLevels];
    for (int32_t i = 0; i < numLevels; ++i) {
        m_pLastSpecialNoises[i] = -1;
        m_pLastSuperSpecialNoises[i] = -1;
    }
}

/** pongAmbiencePlayer::~pongAmbiencePlayer @ 0x821B8C90 | size: 0xCC */
pongAmbiencePlayer::~pongAmbiencePlayer() {
    delete[] m_pLastSuperSpecialNoises;
    delete[] m_pLastSpecialNoises;
    for (CrowdCue* pCue : m_apCues) {
        delete pCue;
    }
}

/** pongAmbiencePlayer::Start @ 0x821B8D60 | size: 0x2C8 — for a new match. */
void pongAmbiencePlayer::Start() {
    const pongAudioLevelView* const pLevel = GetAudioLevel();
    m_unk06 = false;
    m_hasCrowd = pLevel->m_hasCrowd;
    if (m_hasCrowd) {
        const int32_t level = GetAudioMatch()->m_level;
        m_pLastSpecialNoises[level] = NextRandom() % (pLevel->m_numSpecialNoises + 1) - 1;
        m_pLastSuperSpecialNoises[level] = NextRandom() % (pLevel->m_numSuperSpecialNoises + 1) - 1;
    }
    const char* const pPrefix = m_hasCrowd && GetAmbientSettings()->m_unk2C == 0 ? "AMB_SM_" : "AMB_";

    char aSound[0x100];
    snprintf(aSound, sizeof(aSound), "%s:%sFRNT_LP", GetManager()->GetAmbienceBankName(), pPrefix);
    m_front.SetSound(aSound);
    snprintf(aSound, sizeof(aSound), "%s:%sSRND_LP", GetManager()->GetAmbienceBankName(), pPrefix);
    m_surround.SetSound(aSound);
    snprintf(aSound, sizeof(aSound), "%s:ROOMTONE_LP", GetManager()->GetLevelBankName());
    m_roomTone.SetSound(aSound);
    m_front.Play();
    m_surround.Play();
    m_roomTone.Play();

    m_isStarted = true;
    m_game = 1;
    m_numEmoteChants = 0;
    m_unk14 = 0;
    m_hasChantedAtMatchPoint = false;
    m_bigCheerTime = 0.0f;
    m_hasStampedFeet = false;
    m_isDeepRally = false;
    m_pendingReaction = kNoReaction;
    m_isPointAfterBigCheer = false;
    m_numAnticipationChants = 0;
}

/** pongAmbiencePlayer::Stop @ 0x821B9028 | size: 0x170 */
void pongAmbiencePlayer::Stop() {
    StopIfActive(m_front);
    StopIfActive(m_surround);
    StopIfActive(m_roomTone);
    if (m_pCueFront) {
        m_pCueFront->Stop();
    }
    if (m_pCueSurround) {
        m_pCueSurround->Stop();
    }
    m_pCueFront = nullptr;
    m_pCueSurround = nullptr;
    StopMovements();

    m_numEmoteChants = 0;
    m_unk14 = 0;
    m_hasChantedAtMatchPoint = false;
    m_hasStampedFeet = false;
    m_isDeepRally = false;
    m_isPointAfterBigCheer = false;
    m_bigCheerTime = 0.0f;
    m_game = 1;
    m_pendingReaction = kNoReaction;
    m_numAnticipationChants = 0;
    m_isStarted = false;
}

/** pongAmbiencePlayer::WelcomePlayers @ 0x821B9198 | size: 0xDC — before the match. */
void pongAmbiencePlayer::WelcomePlayers() {
    if (!m_hasCrowd) {
        return;
    }
    // TODO: what these characters have in common is not known; kFanFemale is only played if both are among them.
    constexpr auto isSpecial = [](int32_t character) { return character == 2 || character == 3 || character == 7; };
    bool areBothSpecial = false;
    if (HaveCharactersBeenLoaded()) {
        const int32_t character0 = GetSlotCharacter(0);
        const int32_t character1 = GetSlotCharacter(1);
        areBothSpecial = isSpecial(character0) && isSpecial(character1);
    }
    React(IsCrowdFull() && areBothSpecial ? kFanFemale : kFanGeneric, 4, 0.0f);
}

/** pongAmbiencePlayer::PlayNoise @ 0x821B9278 | size: 0x198 — one member of the crowd. */
void pongAmbiencePlayer::PlayNoise() {
    rage::audControl3d* const pControl = AllocateNoiseControl();
    if (!pControl) {
        return;
    }

    char aSound[0x20];
    float volume = 1.0f;
    if (GetIntensity()->m_unk9D && GetIntensity()->m_unk9C) {
        snprintf(aSound, sizeof(aSound), "%s:NOIZ_GAME", GetManager()->GetLevelBankName());
    } else {
        volume = GetIntensity()->m_unk9D ? 0.5f : 1.0f;
        snprintf(aSound, sizeof(aSound), "%s:NOIZ_IDLE", GetManager()->GetLevelBankName());
    }
    if (!pControl->SetSound(aSound)) {
        return;
    }

    rage::audVector position;
    float placeVolume, unk, distance;
    pongAudio_ChooseCrowdPlace(&position, &placeVolume, &unk, &distance);
    PlaceInCrowd(pControl, position);
    audControl_SetVolume(pControl, placeVolume * volume);
    pControl->Play();
}

/** pongAmbiencePlayer::PlaySpecialNoise @ 0x821B9410 | size: 0x23C — a rare sound of the level; they take turns. */
void pongAmbiencePlayer::PlaySpecialNoise(bool isSuperSpecial) {
    const pongAudioLevelView* const pLevel = GetAudioLevel();
    if (pLevel->m_isUnlockable) {
        return;
    }
    rage::audControl3d* const pControl = AllocateNoiseControl();
    if (!pControl) {
        return;
    }

    int32_t& last = (isSuperSpecial ? m_pLastSuperSpecialNoises : m_pLastSpecialNoises)[GetAudioMatch()->m_level];
    last = (last + 1) % (isSuperSpecial ? pLevel->m_numSuperSpecialNoises : pLevel->m_numSpecialNoises);
    const char* const pName = isSuperSpecial ? "NOIZ_SUPER_SPECIAL" : "NOIZ_SPECIAL";
    char aSound[0x40];
    snprintf(aSound, sizeof(aSound), "%s:%s%02d", GetManager()->GetLevelBankName(), pName, last + 1);
    if (!pControl->SetSound(aSound)) {
        return;
    }

    rage::audVector position;
    float placeVolume, unk, distance;
    pongAudio_ChooseCrowdPlace(&position, &placeVolume, &unk, &distance);
    PlaceInCrowd(pControl, position);
    audControl_SetVolume(pControl, static_cast<float>(NextRandom() & 0x7FFFFF) * 5.96046448e-08f + 0.5f);  // up to 1
    pControl->Play();
}

/** pongAmbiencePlayer::OnGameWon @ 0x821B9650 | size: 0x1A0 */
void pongAmbiencePlayer::OnGameWon(bool isMatch) {
    React(isMatch ? kCheerMatch : kCheerGame, 4, 0.0f);

    char aSound[0x80];
    snprintf(aSound, sizeof(aSound), "%s:WIN", GetManager()->GetLevelBankName());
    rage::audBankEntry* const pEntry = rage::g_pAudBankMgr->FindEntry(aSound);
    rage::audControlPool* const pPool = GetManager()->m_pControlPool;
    auto* const pControl = pEntry && pPool ? static_cast<rage::audControl3d*>(pPool->Get(true, true)) : nullptr;
    if (pControl) {
        rage::audVector position;
        float placeVolume, unk, distance;
        pongAudio_ChooseCrowdPlace(&position, &placeVolume, &unk, &distance);
        pControl->SetEntry(pEntry);
        PlaceInCrowd(pControl, position);
        pControl->Play();
    }

    m_numAnticipationChants = 0;
    if (!isMatch) {
        ++m_game;
        return;
    }
    m_bigCheerTime = 0.0f;
    m_numEmoteChants = 0;
    m_unk14 = 0;
    m_hasChantedAtMatchPoint = false;
    m_hasStampedFeet = false;
    m_game = 1;
    m_isDeepRally = false;
    m_pendingReaction = kNoReaction;
    m_isPointAfterBigCheer = false;
}

/** pongAmbiencePlayer::OnClosePoint @ 0x821B97F0 | size: 0x1E8 — the ball has hardly missed the table. */
void pongAmbiencePlayer::OnClosePoint(int32_t winner) {
    const int32_t level = pongIntensityMgr_A3B0(g_pIntensityMgr);
    const bool isAtHome = IsHomeLevel(winner);
    const bool isOpponentAtHome = IsHomeLevel(GetOther(winner));
    if (isAtHome || NextRandomFraction() > (isOpponentAtHome ? 0.4f : 0.2f)) {
        Cheer();
    } else if (m_hasCrowd && IsCrowdFull()) {
        React(level < 2 ? kControversialSmall : level < 4 ? kControversialMedium : kControversialLarge, 4,
              kDefaultDelay);
    } else {
        React(kControversial, 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::EndCheering @ 0x821B99D8 | size: 0xE8 — a sound for the end of the current cue. */
void pongAmbiencePlayer::EndCheering() {
    if (!IsCueActive() || m_isCueEnding) {
        return;
    }
    switch (m_reaction) {
        case kEndingApplause:
        case kEndingCheer:
        case kMatchPointChant:
        case kAnticipateFeet:
        case kSpikeAh:
        case kSpikeAhShort:
        case kSpikeAw:
        case kSpikeAwShort:
        case kSpikeOh:
        case kSpikeOhShort:
        case kSpikeOo:
        case kSpikeOoShort:
        case kSpikeGasp:
            return;
        case kCheerGame:
        case kCheerLarge:
        case kCheerMedium:
        case kCheerSmall:
            React(kEndingCheer, m_priority, kDefaultDelay);
            return;
        default:
            React(kEndingApplause, m_priority, kDefaultDelay);
            return;
    }
}

/** pongAmbiencePlayer::Cheer @ 0x821B9AC0 | size: 0xB0 */
void pongAmbiencePlayer::Cheer() {
    constexpr int32_t kReactions[] = {kApplauseSmall, kApplauseMedium, kApplauseLarge, kCheerSmall, kCheerMedium};

    const int32_t level = pongIntensityMgr_A328(g_pIntensityMgr);
    if (m_isDeepRally) {
        React(kCheerLarge, 4, kDefaultDelay);
    } else if (level >= 0 && level <= 4) {
        React(kReactions[level], 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnPointScored @ 0x821B9B70 | size: 0x18C */
void pongAmbiencePlayer::OnPointScored() {
    constexpr float kLongestTime = 5.0f;  // seconds

    if (m_hasCrowd) {
        rage::audControlPool* const pPool = GetManager()->m_pControlPool;
        if (auto* const pControl = pPool ? static_cast<rage::audControl3d*>(pPool->Get(true, true)) : nullptr) {
            char aSound[0x80];
            snprintf(aSound, sizeof(aSound), "%s:POINT", GetManager()->GetLevelBankName());
            if (pControl->SetSound(aSound)) {
                rage::audVector position;
                float placeVolume, unk, distance;
                pongAudio_ChooseCrowdPlace(&position, &placeVolume, &unk, &distance);
                PlaceInCrowd(pControl, position);
                pControl->Play();
            } else {
                rage_DebugLog("[amb player] Unable to find POINT sound: '%s'", aSound);
            }
        }
    }

    m_priority = 0;
    m_isDeepRally = false;
    const float timeSinceBigCheer = GetMatchTime() - m_bigCheerTime;
    if (timeSinceBigCheer >= 0.0f && timeSinceBigCheer <= kLongestTime) {
        m_isPointAfterBigCheer = true;
    }
    m_unk08 = GetIntensity()->m_unk8C;
}

/** pongAmbiencePlayer::OnServeFault @ 0x821B9D00 | size: 0x110 */
void pongAmbiencePlayer::OnServeFault(int32_t loser) {
    if (IsHomeLevel(loser)) {
        React(NextRandomFraction() > 0.5f ? kFaultOutNegative : kShocked, 4, kDefaultDelay);
    } else {
        React(IsHomeLevel(GetOther(loser)) ? kFaultOutPositive : kMixedSmall, 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnServiceAce @ 0x821B9E10 | size: 0x12C */
void pongAmbiencePlayer::OnServiceAce(int32_t winner) {
    if (NextRandomFraction() > 0.5f) {
        Cheer();
    } else if (IsFavourite(GetOther(winner))) {
        React(kCheerBeerDrunk, 2, kDefaultDelay);
    } else {
        React(GetIntensity()->m_unk9C ? kCheerSmall : kMildAweClap, 2, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnNetBall @ 0x821B9F40 | size: 0x140 */
void pongAmbiencePlayer::OnNetBall(int32_t loser) {
    if (IsHomeLevel(loser) || NextRandomFraction() <= 0.5f) {
        React(kSympathy, 4, kDefaultDelay);
    } else if (NextRandomFraction() > 0.5f) {
        Cheer();
    } else {
        React(kFaultOutPositive, 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnLungeMissed @ 0x821BA080 | size: 0x210 */
void pongAmbiencePlayer::OnLungeMissed(int32_t loser, bool isFar) {
    const float random = NextRandomFraction();
    int32_t reaction;
    if (isFar) {
        reaction = random > 0.5f ? kSympathy : IsHomeLevel(GetOther(loser)) ? kFaultOutPositive : kFaultOutNegative;
    } else {
        if (random > 0.5f) {
            Cheer();
            return;
        }
        const int32_t level = pongIntensityMgr_A328(g_pIntensityMgr);
        reaction = level < 2 ? kMixedSmall : level < 4 ? kMixedMedium : kMixedLarge;
    }
    React(reaction, 4, kDefaultDelay);
}

/** pongAmbiencePlayer::OnLungeHit @ 0x821BA290 | size: 0xD0 */
void pongAmbiencePlayer::OnLungeHit(int32_t player, bool isFar) {
    if (isFar) {
        React(NextRandomFraction() > 0.5f ? kApplauseMedium : kCheerMedium, 2, kDefaultDelay);
    } else {
        React(pongIntensityMgr_A3B0(g_pIntensityMgr) < 2 ? kCheerSmall : kCheerMedium, 2, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnWinningShot @ 0x821BA360 | size: 0x1A8 — after a slam or a soft shot. */
void pongAmbiencePlayer::OnWinningShot(int32_t loser) {
    if (IsFavourite(loser) && NextRandomFraction() <= 0.5f) {
        React(kCheerBeerDrunk, 4, kDefaultDelay);
    } else if (NextRandomFraction() > 0.5f) {
        Cheer();
    } else {
        const int32_t level = pongIntensityMgr_A328(g_pIntensityMgr);
        React(level < 2 ? kMixedSmall : level < 4 ? kMixedMedium : kMixedLarge, 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnWhiff @ 0x821BA508 | size: 0xF0 */
void pongAmbiencePlayer::OnWhiff(int32_t loser) {
    if (!IsHomeLevel(loser) && NextRandomFraction() > 0.5f) {
        Cheer();
    } else {
        React(kSympathy, 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnTableEdge @ 0x821BA5F8 | size: 0xC8 */
void pongAmbiencePlayer::OnTableEdge() {
    if (pongInlineCinematics_IsRunning(g_pInlineCinematics)) {
        React(NextRandomFraction() > 0.5f ? kApplauseSmall : kMildAwe, 2, kDefaultDelay);
        m_hasTouchedTableEdge = true;
    }
}

/** pongAmbiencePlayer::OnTableEdgeMissed @ 0x821BA6C0 | size: 0x148 */
void pongAmbiencePlayer::OnTableEdgeMissed(int32_t loser) {
    const int32_t level = pongIntensityMgr_A3B0(g_pIntensityMgr);
    if (NextRandomFraction() <= 0.5f && m_hasTouchedTableEdge) {
        React(level < 2 ? kSubdued : level < 4 ? kSympathy : kShocked, 4, kDefaultDelay);
    } else {
        Cheer();
    }
    m_hasTouchedTableEdge = false;
}

/** pongAmbiencePlayer::OnTableEdgeReturned @ 0x821BA808 | size: 0x178 */
void pongAmbiencePlayer::OnTableEdgeReturned(int32_t player) {
    constexpr float kAlways = 50.0f;  // @ 0x8202D340  meant as a percentage?

    if (!m_hasTouchedTableEdge) {
        if (NextRandomFraction() <= (GetIntensity()->m_unk9C ? kAlways : 0.25f)) {
            React(kMildAweClap, 1, kDefaultDelay);
        } else if (NextRandomFraction() <= 0.5f) {
            React(kSlug, 1, kDefaultDelay);
        }
    }
    m_hasTouchedTableEdge = false;
}

/** pongAmbiencePlayer::OnFocusShot @ 0x821BA980 | size: 0x198 */
void pongAmbiencePlayer::OnFocusShot(int32_t player, bool isLanded) {
    if (NextRandomFraction() > (GetIntensity()->m_unk9C ? 0.75f : 0.25f)) {
        React(kSlug, 1, kDefaultDelay);
    } else if (isLanded) {
        React(NextRandomFraction() > 0.5f ? kCheerMedium : kMildAwe, 3, kDefaultDelay);
    } else {
        React(kSympathy, 3, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnSoftShot @ 0x821BAB18 | size: 0x220 */
void pongAmbiencePlayer::OnSoftShot(int32_t player, bool isLanded) {
    if (NextRandomFraction() > (GetIntensity()->m_unk9C ? 0.75f : 0.5f)) {
        React(kSlug, 1, kDefaultDelay);
    } else if (isLanded) {
        React(NextRandomFraction() > 0.5f ? kMildAweClap : kMildAwe, 3, kDefaultDelay);
    } else if (NextRandomFraction() <= 0.5f) {
        React(kSympathy, 3, kDefaultDelay);
    } else {
        React(IsHomeLevel(GetOther(player)) ? kFaultOutPositive : kFaultOutNegative, 3, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnBallHitPlayer @ 0x821BAD38 | size: 0x194 */
void pongAmbiencePlayer::OnBallHitPlayer(int32_t loser) {
    if (NextRandomFraction() > 0.5f) {
        Cheer();
    } else if (IsFavourite(loser)) {
        React(kCheerBeerDrunk, 4, kDefaultDelay);
    } else if (NextRandomFraction() <= 0.5f) {
        React(kSympathy, 4, kDefaultDelay);
    } else {
        React(IsHomeLevel(GetOther(loser)) ? kFaultOutPositive : kFaultOutNegative, 4, kDefaultDelay);
    }
}

/** pongAmbiencePlayer::OnLobApex @ 0x821BAED0 | size: 0x10C */
void pongAmbiencePlayer::OnLobApex() {
    static int32_t s_variation = 1;  // @ 0x825D73E4
    constexpr float kDelay = 0.15f;  // @ 0x825C89EC
    constexpr int32_t kReactions[] = {kSpikeAh, kSpikeGasp, kMildAwe, kSpikeOh};

    if (NextRandomFraction() <= 0.7f) {
        s_variation = ChooseOther(g_prngState, s_variation, 1, 4);
        React(kReactions[s_variation - 1], 3, kDelay);
    }
}

/** pongAmbiencePlayer::Applaud @ 0x821BAFE0 | size: 0x7C — unless there is a reaction. */
void pongAmbiencePlayer::Applaud() {
    if (!IsCueActive() || m_isCueEnding) {
        React(kApplauseSmall, 3, 0.0f);
    }
}

/** The probability of a chant, which rises towards the end of the match. */
static float GetEmoteChantProbability() {
    const float progress = pongIntensityMgr_A448(g_pIntensityMgr);
    if (progress <= 0.2f) {
        return 0.05f;
    }
    const bool unk = GetIntensity()->m_unk9C;
    if (progress <= 0.4f) {
        return unk ? 0.2f : 0.1f;
    }
    if (progress <= 0.6f) {
        return unk ? 0.3f : 0.2f;
    }
    if (progress <= 0.8f) {
        return unk ? 0.4f : 0.3f;
    }
    return unk ? 0.5f : 0.4f;
}

/**
 * pongAmbiencePlayer::OnPostPointScene @ 0x821BB060 | size: 0x75C
 *
 * The scene after a point shows one of the players. Only the crowd at his home level chants his name.
 */
void pongAmbiencePlayer::OnPostPointScene(bool isGame, bool isMatch, int32_t winner, int32_t shownPlayer) {
    if (isGame || isMatch) {
        return;
    }
    const bool isWinnerShown = winner == shownPlayer;
    const pongAudioCharacterView& winnerCharacter = *GetAudioCharacter(winner);
    const pongAudioCharacterView& loserCharacter = *GetAudioCharacter(GetOther(winner));

    bool isChant = m_numEmoteChants < g_pAudioTuning->m_maxEmoteChants &&
                   NextRandomFraction() <= GetEmoteChantProbability();
    if (isChant && !IsTournamentFinal() && IsAgainstHomePlayer(shownPlayer)) {
        isChant = false;
    }
    if (!isChant) {
        React(isWinnerShown ? kEmoteWin : kEmoteLose, 4, kDefaultDelay);
        return;
    }

    char aName[0x40];
    if (isWinnerShown) {
        static int32_t s_variation = NextRandom() % kNumChantVariations + 1;  // @ 0x8271B2A8
        snprintf(aName, sizeof(aName), "EMOTE_%s_WIN", winnerCharacter.m_pAudio->m_pName);
        s_variation = ChooseOther(g_prngState, s_variation, 1, kNumChantVariations);
        PlayCue(aName, GetExistingChant(winnerCharacter, s_variation), true, 0x400, 1.0f, 0.0f, 0.0f, 4);
    } else {
        static int32_t s_variation = NextRandom() % kNumChantVariations + 1;  // @ 0x8271B2A4
        snprintf(aName, sizeof(aName), "EMOTE_%s_LOSE", loserCharacter.m_pAudio->m_pName);
        s_variation = ChooseOther(g_prngState, s_variation, 1, kNumChantVariations);
        PlayCue(aName, GetExistingChant(loserCharacter, s_variation), true, 0x400, 1.0f, 0.0f, 0.0f, 4);
    }
    ++m_numEmoteChants;
}

/** pongAmbiencePlayer::OnMatchPoint @ 0x821BB7C0 | size: 0x2D0 — player may win the match. */
void pongAmbiencePlayer::OnMatchPoint(int32_t player) {
    if (IsAgainstHomePlayer(player) && !IsTournamentFinal()) {
        return;
    }

    if (!m_hasChantedAtMatchPoint && NextRandomFraction() <= g_pAudioTuning->m_matchPointChantPercent * 0.01f) {
        const pongAudioCharacterView& character = *GetAudioCharacter(player);
        char aName[0x20];
        snprintf(aName, sizeof(aName), "CHANT_%s", character.m_pAudio->m_pName);
        const int32_t variation = GetExistingChant(character, NextRandom() % kNumChantVariations + 1);
        if (PlayCue(aName, variation, true, 0x400, 1.0f, 0.0f, 0.0f, 5)) {
            m_reaction = kMatchPointChant;
        }
        m_hasChantedAtMatchPoint = true;
        m_pendingReaction = kNoReaction;
        return;
    }
    if (m_hasChantedAtMatchPoint && !m_hasStampedFeet && NextRandomFraction() <= 0.75f) {
        React(kAnticipateFeet, 5, kDefaultDelay);
        m_hasStampedFeet = true;
    }
}

/** pongAmbiencePlayer::OnAnticipationCamera @ 0x821BBA90 | size: 0x1D4 — the camera shows player before the serve. */
void pongAmbiencePlayer::OnAnticipationCamera(int32_t player, int32_t unk) {
    static int32_t s_variation = 2;  // @ 0x825D73E8

    bool isChant = unk == 0 && m_numAnticipationChants < g_pAudioTuning->m_maxAnticipationChants;
    if (isChant && !IsTournamentFinal() && IsAgainstHomePlayer(player)) {
        isChant = false;
    }
    if (!isChant) {
        React(kCheerMedium, 4, kDefaultDelay);
        return;
    }

    const pongAudioCharacterView& character = *GetAudioCharacter(player);
    char aName[0x40];
    snprintf(aName, sizeof(aName), "ANTICIPATION_CHANT_%s", character.m_pAudio->m_pName);
    s_variation = ChooseOther(g_prngState, s_variation, 1, kNumChantVariations);
    if (PlayCue(aName, GetExistingChant(character, s_variation), true, 0x400, 1.0f, 0.0f, 0.0f, 4)) {
        ++m_numAnticipationChants;
        m_reaction = kAnticipationChant;
    }
    m_pendingReaction = kNoReaction;
}

/** pongAmbiencePlayer::Update @ 0x821BBC68 | size: 0x42C */
void pongAmbiencePlayer::Update() {
    constexpr float kFocusIdleFactor = 0.33f;  // @ 0x825C76F4

    const pongAudioManager* const pManager = GetManager();
    const ShellView* const pShell = static_cast<const ShellView*>(g_pShell);
    const uint32_t threadId = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(_crt_tls_fiber_setup()));
    if (pManager->m_isPaused || pManager->m_isInFrontend || pManager->m_isInCharacterView ||
        pShell->m_threadId != threadId) {
        return;
    }
    const pongAudioTuning& tuning = *g_pAudioTuning;

    if (IsCueActive()) {
        ReleaseIfDone(m_pCueFront);
        ReleaseIfDone(m_pCueSurround);
        if (IsCueActive()) {
            m_cueTime += g_audRealFrameTime;
            if (!m_isCueEnding && m_cueLength - m_cueTime < tuning.m_cueEndingTime) {
                if (m_reaction == kMatchPointChant) {
                    React(kCheerLarge, 4, 0.0f);
                } else {
                    m_isCueEnding = true;
                    StopMovements();
                }
            } else if (m_isShortCueMoving && m_cueTime > tuning.m_shortCueMoveTime) {
                StopMovements();
                m_isShortCueMoving = false;
            }
        } else {
            m_idleTime = tuning.m_idleNoiseDelay *
                         (LimitToUnit(GetIntensity()->m_focus) > 0.0f ? kFocusIdleFactor : 1.0f);
            m_priority = 0;
            StopMovements();
        }

        m_priorityDropTime -= g_audRealFrameTime;
        if (m_priorityDropTime < 0.0f) {
            rage_DebugLog("[pongAmbiencePlayer] Cheer timer expired.  Requesting priority drop.");
            ForcePriorityDrop(false);
            m_priorityDropTime = tuning.m_priorityDropDelay;
        }
        if (m_reaction == kMatchPointChant || m_reaction == kAnticipateFeet || m_reaction == kAnticipateRally ||
            m_reaction == kCheerLarge || m_reaction == kCheerMedium) {
            m_bigCheerTime = GetMatchTime();
        }
    } else if (GetIntensity()->m_unk9D && !pShell->m_unk1ED && !pShell->m_unk1EE) {
        m_idleTime -= g_audRealFrameTime;
        if (m_idleTime < 0.0f) {
            React(kSlug, 1, 0.0f);
        }
    }

    if (m_pendingReaction != kNoReaction) {
        m_pendingDelay -= g_audRealFrameTime;
        if (m_pendingDelay <= 0.0f) {
            CrowdCue& cue = *m_apCues[m_pendingReaction];
            randomOrder& order = m_hasCrowd && IsCrowdFull() ? cue.m_fullCrowdOrder : cue.m_smallCrowdOrder;
            if (PlayCue(cue.m_name, order.Next(), cue.m_unk48, cue.m_movements, cue.m_movementWeights[0],
                        cue.m_movementWeights[1], cue.m_movementWeights[2], m_pendingPriority)) {
                m_reaction = m_pendingReaction;
            }
            m_pendingReaction = kNoReaction;
        }
    }
}

/** pongAmbiencePlayer::ForcePriorityDrop @ 0x821BC098 | size: 0x74 */
void pongAmbiencePlayer::ForcePriorityDrop(bool evenInAnticipateRally) {
    if (!evenInAnticipateRally && m_reaction == kAnticipateRally) {
        rage_DebugLog("[pongAmbiencePlayer::ForcePriorityDrop] NOT dropping cheer priority since we're in "
                      "kAnticipateRally!");
        return;
    }
    rage_DebugLog("[pongAmbiencePlayer::ForcePriorityDrop] Reducing current cheer priority to minimum.");
    m_priority = 0;
}

/** pongAmbiencePlayer::IsHomeLevel @ 0x821BC110 | size: 0x4C — whether the match is where the player comes from. */
bool pongAmbiencePlayer::IsHomeLevel(int32_t player) const {
    return GetAudioCharacter(player)->m_homeLevel == GetAudioMatch()->m_level;
}

/** pongAmbiencePlayer::IsFavourite @ 0x821BC160 | size: 0xC0 — whether the crowd prefers this character. */
bool pongAmbiencePlayer::IsFavourite(int32_t player) const {
    const AmbientManagerView::Settings* const pSettings = GetAmbientSettings();
    if (!pSettings || !pSettings->m_unk29) {
        return false;
    }
    const pongAudioLevelView* const pLevel = GetAudioLevel();
    const int32_t support0 = gdLevelData_BCC0(pLevel, GetAudioCharacter(0)->m_pUnk2C->m_pName);
    const int32_t support1 = gdLevelData_BCC0(pLevel, GetAudioCharacter(1)->m_pUnk2C->m_pName);
    return (support0 < support1 ? 0 : 1) == player;
}

/** pongAmbiencePlayer::IsTournamentFinal @ 0x821BC220 | size: 0xD8 */
bool pongAmbiencePlayer::IsTournamentFinal() const {
    constexpr int32_t kModeTournament = 3;
    constexpr int32_t kModeNetTournament = 5;

    const int32_t mode = GetAudioMatch()->m_mode;
    if (mode == kModeNetTournament) {
        const auto* const pRoundRobin = static_cast<const RoundRobinView*>(GetAudioRoundRobin());
        return pRoundRobin->m_unk3A4 == pRoundRobin->m_unk39C;
    }
    if (mode == kModeTournament) {
        const auto* const pTournament = static_cast<const TournamentView*>(g_pTournamentData);
        return pTournament->m_round == pTournament->m_numRounds - 1;
    }
    return false;
}

/**
 * pongAmbiencePlayer::React @ 0x821BC2F8 | size: 0x144
 *
 * Plays a cue at once or after a delay. After a long rally or a big cheer the reaction to the point becomes another
 * one.
 */
void pongAmbiencePlayer::React(int32_t reaction, int32_t priority, float delay) {
    if (!m_hasCrowd) {
        return;
    }
    if (m_unk08 > 0.5f) {
        m_unk08 = 0.0f;
        reaction = kDeepRallyCheer;
    } else if (reaction > kCheerMedium && reaction != kDeepRallyCheer && m_isPointAfterBigCheer) {
        m_isPointAfterBigCheer = false;
        reaction = kCheerLarge;
    }

    if (delay != 0.0f) {
        m_pendingReaction = reaction;
        m_pendingPriority = priority;
        m_pendingDelay = delay < 0.0f ? g_pAudioTuning->m_reactionDelay : delay;
        return;
    }
    CrowdCue& cue = *m_apCues[reaction];
    randomOrder& order = m_hasCrowd && IsCrowdFull() ? cue.m_fullCrowdOrder : cue.m_smallCrowdOrder;
    if (PlayCue(cue.m_name, order.Next(), cue.m_unk48, cue.m_movements, cue.m_movementWeights[0],
                cue.m_movementWeights[1], cue.m_movementWeights[2], priority)) {
        m_reaction = reaction;
    }
    m_pendingReaction = kNoReaction;
}

/**
 * pongAmbiencePlayer::PlayCue @ 0x821BC440 | size: 0x400
 *
 * number is that of the sound, or 0 if there is only one. Returns whether the reaction was accepted, even if there were
 * no controls for it.
 */
bool pongAmbiencePlayer::PlayCue(const char* pName, int32_t number, bool unk, int32_t movements, float weight0,
                                 float weight1, float weight2, int32_t priority) {
    constexpr float kMillisecond = 0.001f;

    if (!m_hasCrowd || (IsCueActive() && priority < m_priority)) {
        return false;
    }

    const char* const pBankName = IsCrowdFull() ? "CROWD_RS" : "SM_CROWD_RS";
    char aFront[0x40];
    char aSurround[0x40];
    if (number > 0) {
        snprintf(aFront, sizeof(aFront), "%s:%s_FRNT%02d", pBankName, pName, number);
        snprintf(aSurround, sizeof(aSurround), "%s:%s_SRND%02d", pBankName, pName, number);
    } else {
        snprintf(aFront, sizeof(aFront), "%s:%s_FRNT", pBankName, pName);
        snprintf(aSurround, sizeof(aSurround), "%s:%s_SRND", pBankName, pName);
    }
    rage::audBankEntry* const pFrontEntry = rage::g_pAudBankMgr->FindEntry(aFront);
    rage::audBankEntry* const pSurroundEntry = rage::g_pAudBankMgr->FindEntry(aSurround);
    if (!pFrontEntry || !pSurroundEntry) {
        return false;
    }

    rage::audControlPool* const pPool = GetManager()->m_pControlPool;
    rage::audControl* const pFront = pPool ? pPool->Get(false, true) : nullptr;
    rage::audControl* const pSurround = GetManager()->m_pControlPool ? pPool->Get(false, true) : nullptr;
    if (!pFront || !pSurround) {
        return true;
    }
    const pongAudioTuning& tuning = *g_pAudioTuning;
    PrepareCue(pFront, pFrontEntry, 10, tuning.m_focusEffects[0]);
    PrepareCue(pSurround, pSurroundEntry, unk ? 12 : 11, tuning.m_focusEffects[1]);
    pFront->Play();
    pSurround->Play();
    if (movements != 0) {
        PostGameMessagef(msgCrowd::kCompound, kCompoundTargets, "ifff", movements, weight0, weight1, weight2);
    } else {
        StopMovements();
    }

    m_pCueFront = pFront;
    m_pCueSurround = pSurround;
    m_priority = priority == 4 ? 3 : priority;
    m_cueLength = static_cast<float>(std::max(pFrontEntry->m_length, pSurroundEntry->m_length)) * kMillisecond;
    m_cueTime = 0.0f;
    m_isCueEnding = m_isShortCueMoving = !(m_cueLength > tuning.m_cueEndingTime);
    m_priorityDropTime = tuning.m_priorityDropDelay;
    return true;
}
