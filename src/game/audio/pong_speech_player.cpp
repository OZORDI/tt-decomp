/**
 * pong_speech_player.cpp — pongSpeechPlayer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_speech_player.hpp"

#include <cmath>
#include <cstdio>

#include "../match/pong_context.hpp"
#include "pong_audio_data.hpp"
#include "pong_audio_manager.hpp"
#include "rage/audio/aud_control_pool.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build
extern "C" int io_Input_poll_9D68(void* pMatch);         // @ 0x821C9D68
extern "C" float g_audRealFrameTime;                     // @ 0x825CAF0C  not changed by slow motion

void PostGameMessagef(int messageId, int targets, const char* format, ...);          // @ 0x8225E480
void PostGameMessage(int messageId, int targets, int count, void* arguments);        // @ 0x8225E6E0
/** A value of the level for a character, from a list of names; 0 if the name is missing or there is no crowd. */
extern "C" int32_t gdLevelData_BCC0(const void* pLevel, const char* pName);          // @ 0x821DBCC0
extern "C" float pongIntensityMgr_A448(const void* pIntensityMgr);  // @ 0x8219A448  progress of the match, 0 to 1

namespace {

/** Percentages for the reasons of CalloutForPlayer; reason 0 uses the tuning instead @ 0x8202D098. */
constexpr int32_t kReasonPercentages[9] = {-1, 50, 70, 20, 40, 10, 20, 75, 50};
constexpr int32_t kReasonServe = 5;

const pongAudioManager* GetManager() {
    return static_cast<const pongAudioManager*>(g_pAudioManager);
}

const char* GetFansName(int32_t player) {
    return GetManager()->GetFansBankName(player);
}

/** Probability of a callout in this part of the match. */
float GetFanProbability() {
    constexpr float kSteps[4] = {0.2f, 0.4f, 0.6f, 0.8f};
    const float progress = pongIntensityMgr_A448(g_pIntensityMgr);
    int32_t step = 0;
    while (step < 4 && !(progress <= kSteps[step])) {
        ++step;
    }
    return g_pAudioTuning->m_fanProbability[step];
}

}  // namespace

/** pongSpeechPlayer::pongSpeechPlayer @ 0x821C34D8 | size: 0x310 */
pongSpeechPlayer::pongSpeechPlayer()
    : m_pCalloutControl(nullptr), m_isBoredomCallout(false), m_lastBoredomPosition(-1), m_calloutMessageDelay(0.0f) {
    m_fanDirections.Init(kNumFans, false, false);
    m_calloutPositions.Init(kNumFans, true, false);
    m_boredomPositions.Init(kNumFans, true, false);
    m_boredomCues.Init(15, true, false);
    m_hecklePositions.Init(kNumFans, true, false);
    m_heckleCues.Init(15, true, false);
    m_pFans = new Fan[kNumFans];

    for (rage::audControl3d*& pControl : m_apSwingControls) {
        pControl = new rage::audControl3d;
        audControl_SetGroup(pControl, GetManager()->m_pSpeechGroup);
        // For both controls the original sets the rolloff of the first one, which must be a mistake.
        m_apSwingControls[0]->SetRolloff(0.0f);
    }
    for (rage::audControl*& pControl : m_apEmoteControls) {
        pControl = new rage::audControl;
        audControl_SetGroup(pControl, GetManager()->m_pEmoteGroup);
        pControl->m_unk38 = 1;
    }
    PlaceFans();
}

/** pongSpeechPlayer::~pongSpeechPlayer @ 0x821C37E8 | size: 0x100 */
pongSpeechPlayer::~pongSpeechPlayer() {
    for (rage::audControl*& pControl : m_apEmoteControls) {
        delete pControl;
        pControl = nullptr;
    }
    for (rage::audControl3d*& pControl : m_apSwingControls) {
        delete pControl;
        pControl = nullptr;
    }
    delete[] m_pFans;
    m_pFans = nullptr;
}

/** pongSpeechPlayer::Stop @ 0x821C38E8 | size: 0xCC */
void pongSpeechPlayer::Stop() {
    StopEmotes();
    for (rage::audControl3d* const pControl : m_apSwingControls) {
        if (pControl->IsActive()) {
            pControl->Stop();
        }
    }
    if (m_pCalloutControl) {
        m_pCalloutControl->Stop();
        GetManager()->m_pControlPool->Release(m_pCalloutControl);
        m_pCalloutControl = nullptr;
    }
}

/** pongSpeechPlayer::StopEmotes @ 0x821C39B8 | size: 0x90 */
void pongSpeechPlayer::StopEmotes() {
    for (rage::audControl* const pControl : m_apEmoteControls) {
        if (pControl->IsActive()) {
            pControl->Stop();
        }
    }
}

/** pongSpeechPlayer::SayShutUp @ 0x821C3A48 | size: 0xE8 — another fan answers the callout out of boredom. */
void pongSpeechPlayer::SayShutUp() {
    constexpr int32_t kFirstPosition = 2;
    constexpr int32_t kLastPosition = 6;

    if (!GetAudioLevel()->m_hasCrowd) {
        return;
    }
    int32_t position = (m_lastBoredomPosition + 3) % kNumFans;
    if (position < kFirstPosition) {
        position = kFirstPosition;
    } else if (position > kLastPosition) {
        position = kLastPosition;
    }
    char aSound[0x20];
    snprintf(aSound, sizeof(aSound), "%s:SHUT_UP_%02d", GetManager()->GetAmbienceBankName(), position - 1);
    Callout(position, aSound);
}

/**
 * pongSpeechPlayer::CalloutForPlayer @ 0x821C3B30 | size: 0x2F0
 *
 * A fan of the player admires or encourages him, with a probability that depends on the reason. At a game point before
 * a serve it is the player with fewer points.
 */
bool pongSpeechPlayer::CalloutForPlayer(int32_t player, FanCallout kind, int32_t reason) {
    const MatchScore* const pScore = GetAudioScore();
    int32_t ownPoints = player == 0 ? pScore->m_points[0] : pScore->m_points[1];
    int32_t otherPoints = player == 0 ? pScore->m_points[1] : pScore->m_points[0];

    float probability;
    if (reason == 0) {
        probability = GetFanProbability();
    } else {
        probability = static_cast<float>(kReasonPercentages[reason]) * 0.01f;
        if (reason == kReasonServe && pScore->IsGamePoint()) {
            probability *= 8.0f;
            if (ownPoints < otherPoints) {
                player = player == 0 ? 1 : 0;
                const int32_t points = ownPoints;
                ownPoints = otherPoints;
                otherPoints = points;
            }
        }
    }
    if (NextRandomFraction() > LimitToUnit(probability)) {
        return false;
    }

    const char* const pName = GetAudioCharacter(player)->m_pAudio->m_pName;
    const int32_t position = m_calloutPositions.Next();
    if (kind == kFanCalloutForScore) {
        kind = ownPoints < otherPoints ? kFanEncouragement : kFanAdmiration;
    }
    char aSound[0x40];
    aSound[0] = '\0';  // not set in the original, but there are no other kinds
    if (kind == kFanAdmiration) {
        snprintf(aSound, sizeof(aSound), "%s:ADM_%02d_%s", GetFansName(player), position, pName);
    } else if (kind == kFanEncouragement) {
        snprintf(aSound, sizeof(aSound), "%s:ENC_%02d_%s", GetFansName(player), position, pName);
    }
    return Callout(position, aSound);
}

/** pongSpeechPlayer::CalloutBoredom @ 0x821C3E20 | size: 0xBC — -1 stands for a random number. */
void pongSpeechPlayer::CalloutBoredom(int32_t position, int32_t cue) {
    if (m_pCalloutControl) {
        return;
    }
    if (position == -1) {
        position = m_boredomPositions.Next();
    }
    if (cue == -1) {
        cue = m_boredomCues.Next();
    }
    char aSound[0x40];
    snprintf(aSound, sizeof(aSound), "%s:BOREDOM_%02d_%02d", GetManager()->GetAmbienceBankName(), position, cue);
    if (Callout(position, aSound)) {
        m_lastBoredomPosition = position;
        m_isBoredomCallout = true;
    }
}

/**
 * pongSpeechPlayer::RequestHeckle @ 0x821C3EE0 | size: 0xC4
 *
 * Sends a message, which later leads to Heckle. In network games only one side chooses the cue.
 */
bool pongSpeechPlayer::RequestHeckle(int32_t player) {
    constexpr int kMessageHeckle = 0x180B;
    constexpr int kMessageNetHeckle = 0x180C;
    constexpr int kMessageSendToPeers = 0x383D;

    if (!CanHeckle(player)) {
        return false;
    }
    if ((io_Input_poll_9D68(g_pGameData) & 0xFF) == 0) {
        PostGameMessage(kMessageHeckle, 0x80, 0, nullptr);
    } else if (GetAudioMatch()->m_unk14D) {
        const int32_t position = m_hecklePositions.Next();
        const int32_t cue = m_heckleCues.Next();
        PostGameMessagef(kMessageSendToPeers, 0xC0, "iii", kMessageNetHeckle, position, cue);
    }
    return true;
}

/**
 * pongSpeechPlayer::CanHeckle @ 0x821C3FA8 | size: 0x20C
 *
 * The player has to be far behind. The random number is taken in any case.
 */
bool pongSpeechPlayer::CanHeckle(int32_t player) const {
    const pongAudioMatchView* const pMatch = GetAudioMatch();
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const int32_t points0 = GetAudioScore()->m_points[0];
    const int32_t points1 = GetAudioScore()->m_points[1];
    const int32_t lead = points0 >= points1 ? points0 - points1 : points1 - points0;
    const bool isBehind = player == 0 ? points0 < points1 : points1 < points0;

    const auto* const pCharacter = GetAudioCharacter(player);
    const int32_t support = gdLevelData_BCC0(GetAudioLevel(), pCharacter->m_pUnk2C->m_pName);
    const float probability =
        LimitToUnit(tuning.m_heckleProbability - static_cast<float>(support) * 0.2f * tuning.m_heckleSupportFactor);
    const bool isChosen = NextRandomFraction() <= probability;

    const int32_t setting = pMatch->m_pointsSetting;
    const bool isLeadLarge = lead >= tuning.m_heckleLeads[setting >= 0 && setting <= 2 ? setting : 3];
    return pMatch->m_unk38[0] == 1 && pMatch->m_unk38[1] == 1 && isLeadLarge && isBehind && isChosen;
}

/** pongSpeechPlayer::Heckle @ 0x821C41B8 | size: 0xA4 — -1 stands for a random number. */
void pongSpeechPlayer::Heckle(int32_t position, int32_t cue) {
    if (m_pCalloutControl) {
        return;
    }
    if (position == -1) {
        position = m_hecklePositions.Next();
    }
    if (cue == -1) {
        cue = m_heckleCues.Next();
    }
    char aSound[0x40];
    snprintf(aSound, sizeof(aSound), "%s:HECKLE_%02d_%02d", GetManager()->GetAmbienceBankName(), position, cue);
    Callout(position, aSound);
}

/**
 * pongSpeechPlayer::Callout @ 0x821C4260 | size: 0x1D4
 *
 * One callout at a time, and none while the announcer speaks or in unlockable levels.
 */
bool pongSpeechPlayer::Callout(int32_t position, const char* pSound) {
    const pongAudioLevelView* const pLevel = GetAudioLevel();
    if (m_pCalloutControl || GetManager()->m_pAnnouncer->IsBusy() || pLevel->m_isUnlockable) {
        return false;
    }

    rage::audControlPool* const pPool = GetManager()->m_pControlPool;
    m_pCalloutControl = pPool ? static_cast<rage::audControl3d*>(pPool->Get(true, false)) : nullptr;
    if (!m_pCalloutControl) {
        rage_DebugLog("Unable to get 3d sound control for fan callout!");
        return false;
    }
    if (!m_pCalloutControl->SetSound(pSound)) {
        rage_DebugLog("[pongSpeechPlayer::Callout] Unable to find fan callout: %s", pSound);
        return false;
    }

    const Fan& fan = m_pFans[position - 1];
    const rage::audVector place = {fan.x, fan.y, fan.z, fan.m_volume};
    const float volume = fan.m_volume;
    audControl_SetGroup(m_pCalloutControl, GetManager()->m_pCalloutGroup);
    m_pCalloutControl->SetDistances(150.0f, 151.0f);
    m_pCalloutControl->SetRolloff(0.0f);
    m_pCalloutControl->SetPosition(place);
    audControl_SetVolume(m_pCalloutControl, volume);
    m_pCalloutControl->Play();
    m_calloutPosition = place;
    m_calloutMessageDelay = g_pAudioTuning->m_calloutMessageDelay;
    return true;
}

/** pongSpeechPlayer::DoSwingSpeech @ 0x821C4438 | size: 0x17C */
void pongSpeechPlayer::DoSwingSpeech(int32_t player, const char* pCue) {
    constexpr float kVolume = 0.7f;

    rage::audControl3d* const pControl = player == 0 ? m_apSwingControls[0] : m_apSwingControls[1];
    if (pControl->IsActive()) {
        rage_DebugLog("[pongSpeechPlayer::DoSwingSpeech] Rejecting swing speech '%s' because player %d is already "
                      "talking!", pCue, player);
        return;
    }

    const pongAudioLevelView* const pLevel = GetAudioLevel();
    pControl->SetDistances(pLevel->m_speechMinimumDistance, pLevel->m_speechMaximumDistance);
    pControl->SetPosition(GetAudioPlayer(player)->m_mouth);
    char aSound[0x40];
    snprintf(aSound, sizeof(aSound), "%s:%s", GetManager()->GetVoiceBankName(player), pCue);
    if (pControl->SetSound(aSound)) {
        audControl_SetVolume(pControl, kVolume);
        pControl->Play();
    }
}

/** pongSpeechPlayer::DoEmoteSpeech @ 0x821C45B8 | size: 0x130 — without reverb if bit 0 of the flags is set. */
void pongSpeechPlayer::DoEmoteSpeech(int32_t player, const char* pCue, uint32_t flags) {
    rage::audControl* const pControl = player == 0 ? m_apEmoteControls[0] : m_apEmoteControls[1];
    char aSound[0x40];
    snprintf(aSound, sizeof(aSound), "%s:%s", GetManager()->GetVoiceBankName(player), pCue);
    if (!pControl->SetSound(aSound)) {
        rage_DebugLog("[pongSpeechPlayer::DoEmoteSpeech] Unable to find speech sound '%s' for player %d!", aSound,
                      player);
        return;
    }
    const float reverbVolume = (flags & 1) ? 0.0f : g_pAudioTuning->m_emoteReverbVolume;
    rage_DebugLog("[pongSpeechPlayer::DoEmoteSpeech] Playing speech sound '%s' for player %d (reverb volume %f)",
                  aSound, player, reverbVolume);
    pControl->SetReverbVolume(reverbVolume);
    pControl->Play();
}

/** pongSpeechPlayer::Update @ 0x821C46E8 | size: 0x28C */
void pongSpeechPlayer::Update() {
    constexpr int kMessageCallout = 0x180D;

    for (int32_t i = 0; i < 2; ++i) {
        if (m_apSwingControls[i]->IsActive()) {
            m_apSwingControls[i]->SetPosition(GetAudioPlayer(i)->m_mouth);
        }
    }

    if (m_apEmoteControls[0]->IsActive() || m_apEmoteControls[1]->IsActive()) {
        g_audIsEmoteActive = true;
        if (m_apEmoteControls[0]->IsActive() && m_apEmoteControls[1]->IsActive()) {
            rage_DebugLog("[pongSpeechPlayer] Playing emote/post point speech for both characters this frame!");
        }
    }

    if (m_pCalloutControl && !m_pCalloutControl->IsActive()) {
        GetManager()->m_pControlPool->Release(m_pCalloutControl);
        m_pCalloutControl = nullptr;
        if (m_isBoredomCallout) {
            m_isBoredomCallout = false;
            if (!GetManager()->m_isPaused && NextRandomFraction() <= g_pAudioTuning->m_shutUpProbability) {
                SayShutUp();
            }
        }
    }

    if (m_calloutMessageDelay > 0.0f) {
        m_calloutMessageDelay -= g_audRealFrameTime;
        if (m_calloutMessageDelay <= 0.0f) {
            PostGameMessagef(kMessageCallout, 0x80, "fff", m_calloutPosition.x, m_calloutPosition.y,
                             m_calloutPosition.z);
        }
    }
}

/** pongSpeechPlayer::PlaceFans @ 0x821C4978 | size: 0x1E0 — on a circle, except for the side of the camera. */
void pongSpeechPlayer::PlaceFans() {
    constexpr int32_t kDirections[kNumFans] = {55, 97, 139, 181, 223, 265, 307};  // degrees @ 0x8202D0BC
    constexpr int32_t kVariation = 10;                                             // degrees
    constexpr float kDegree = 0.0174532924f;
    constexpr float kDistance = 10.0f;

    for (int32_t i = 0; i < kNumFans; ++i) {
        const int32_t direction = kDirections[m_fanDirections.Next()];
        const int32_t offset = NextRandom() % (2 * kVariation + 1) - kVariation;
        const float angle = static_cast<float>(direction + offset) * kDegree;
        const float x = static_cast<float>(std::sin(static_cast<double>(angle)));
        const float z = -static_cast<float>(std::cos(static_cast<double>(angle)));
        const float distance = static_cast<float>(NextRandom() & 0x7FFFFF) * 4.17232506e-08f + 0.4f;  // 0.4 to 0.75
        m_pFans[i] = {x * kDistance, 0.0f * kDistance, z * kDistance, LimitToUnit(1.0f - distance)};
    }
}
