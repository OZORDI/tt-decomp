/**
 * pong_message_sink.cpp — audMsgSink
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "pong_message_sink.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../match/pong_message_ids.hpp"
#include "../match/post_point_mgr.hpp"
#include "../pong_controls.hpp"
#include "game/ball/pong_ball.hpp"
#include "game/ball/pong_ball_audio.hpp"
#include "game/camera/inline_cinematics.hpp"
#include "game/cutscene/cutscene_manager.hpp"
#include "game/random_order.hpp"
#include "game/table_dims.hpp"
#include "pong_audio_data.hpp"
#include "pong_audio_effect_manager.hpp"
#include "pong_audio_manager.hpp"
#include "pong_audio_tuning.hpp"
#include "rage/audio/aud_driver.hpp"
#include "rage/debug_log.h"
#include "rage/game_loop_types.h"
#include "game/data/gd_game_data.hpp"
#include "game/match/event_targets.hpp"

extern "C" float g_cm_frameTime;                         // @ 0x825CAEC0
extern "C" uint32_t g_frameNumber;                       // @ 0x825CAEE0  number of the frame
extern "C" int32_t g_gameLogicType;                      // @ 0x825C9A2C
extern uint8_t g_cheatStates[];                          // @ 0x825C5EC8  options
extern float g_audRealFrameTime;                         // @ 0x825CAF0C
extern int32_t g_lastPointWinner;                 // @ 0x825C76B8  the player who won the last point
extern pongBallInstance** g_gameBallStatePtr;            // @ 0x8271A2F4  points to a pointer to the ball
extern pongTableDims* g_pTableDims;                      // @ 0x8271A304  measures of the table, despite the name
extern void* g_pInlineCinematics;                        // @ 0x82606424
extern postPointMgr* g_pPostPointMgr;                    // @ 0x8271A2FC
extern gameLoop* g_pShell;                               // @ 0x825EAB30
extern gdInputDataMgr* g_pInputDataMgr;               // @ 0x8271A31C

extern "C" int Message_GetPlayerID(void* message, uint32_t reportError);                    // @ 0x8225E408
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0

namespace {

constexpr float kSecondsPerMinute = 60.0f;  // @ 0x825C4948
constexpr float kNow = 0.0f;                // delays for pongAmbiencePlayer::React
constexpr float kDefaultDelay = pongAmbiencePlayer::kDefaultDelay;
constexpr int kCueNameSize = 0x80;

pongAudioManager& GetManager() {
    return *static_cast<pongAudioManager*>(g_pAudioManager);
}

pongAmbiencePlayer& GetAmbience() {
    return *GetManager().m_pAmbiencePlayer;
}

pongMusicPlayer& GetMusic() {
    return *GetManager().m_pMusicPlayer;
}

pongSpeechPlayer& GetSpeech() {
    return *GetManager().m_pSpeechPlayer;
}

pongAnnouncer& GetAnnouncer() {
    return *GetManager().m_pAnnouncer;
}

pongBallInstance* GetBall() {
    return *g_gameBallStatePtr;
}

int32_t GetInlineCinematic() {
    return static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->m_camera.m_request.m_type;
}

int32_t GetOther(int32_t player) {
    return player == 0 ? 1 : 0;
}

/** The player a message is about. */
int32_t GetPlayer(const pongMessage& message) {
    return Message_GetPlayerID(const_cast<pongMessage*>(&message), 1);
}

const char* ReadString(const pongMessage& message) {
    const char* pString = nullptr;
    Message_ReadArguments(&message, "s", &pString);
    return pString;
}

int32_t ReadInteger(const pongMessage& message, int32_t value = 0) {
    Message_ReadArguments(&message, "i", &value);
    return value;
}

/** Ends a string before the file name extension. */
void RemoveExtension(const char* pString) {
    if (char* const pExtension = std::strstr(const_cast<char*>(pString), ".")) {
        *pExtension = '\0';
    }
}

void PlayHudSound(const char* pName, uint32_t panTable, float reverbVolume = 0.0f) {
    GetManager().Play2dSound(pName, GetManager().m_pHudGroup, panTable, 1.0f, reverbVolume);
}

/** Plays a cue of the announcer. */
void Announce(const char* pFormat) {
    char aCue[kCueNameSize];
    snprintf(aCue, sizeof(aCue), pFormat, GetManager().m_announcerBankName);
    GetAnnouncer().Play(aCue);
}

/** A random value between two limits from the tuning. */
float GetRandomInterval(const float (&limits)[2], float scale = 1.0f) {
    float minimum;
    {
// The original rounds this product by itself, because it uses it twice.
#pragma clang fp contract(off)
        minimum = limits[0] * scale;
    }
    return (limits[1] * scale - minimum) * static_cast<float>(NextRandom() & 0x7FFFFF) * 1.1920929e-07f + minimum;
}

/** Counts down. Returns whether the time has passed. */
bool HasPassed(float& time, float frameTime) {
    time -= frameTime;
    return time < 0.0f;
}

/** For events that can repeat in the next frame. */
bool IsLongAgo(uint32_t lastFrame, float seconds) {
    return static_cast<float>(g_frameNumber - lastFrame) > seconds / g_audRealFrameTime;
}

}  // namespace

/** audMsgSink::audMsgSink @ 0x821BE828 | size: 0x26C */
audMsgSink::audMsgSink() {
    constexpr uint32_t kSelector = 0xF7F;

    RegisterMessageSink(this, kSelector);
    const pongAudioTuning& tuning = *g_pAudioTuning;
    m_noiseDelay = GetRandomInterval(tuning.m_fanNoizTimer);
    m_calloutDelay = GetRandomInterval(tuning.m_fanCalloutTimer);
    m_specialNoiseDelay = GetRandomInterval(tuning.m_noizSpecialTimer, kSecondsPerMinute);
    m_superSpecialNoiseDelay = GetRandomInterval(tuning.m_noizSuperTimer, kSecondsPerMinute);
}

/** audMsgSink::Process @ 0x821BEA98 | size: 0x3B44 */
void audMsgSink::Process(const pongMessage* pMessage) {
    constexpr int kGroupShift = 11;

    switch (pMessage->m_id >> kGroupShift) {
        case msgBall::kBounceTableA >> kGroupShift:
            OnBallMessage(*pMessage);
            break;
        case msgGame::kEnterFrontend >> kGroupShift:
            OnGameMessage(*pMessage);
            break;
        case msgPlyr::kSetServing >> kGroupShift:
            OnPlayerMessage(*pMessage);
            break;
        case msgAudio::kSetReverbMode >> kGroupShift:
            OnAudioMessage(*pMessage);
            break;
        case msgUI::kChallengeComplete >> kGroupShift:
            OnUiMessage(*pMessage);
            break;
        case msgCS::kSceneStart >> kGroupShift:
            OnSceneMessage(*pMessage);
            break;
        case msgIntensity::kServiceAce >> kGroupShift:
            OnIntensityMessage(*pMessage);
            break;
        case msgInline::kEnterFocusShot >> kGroupShift:
            OnInlineMessage(*pMessage);
            break;
        case msgTraining::kEnterTrainingMode >> kGroupShift:
            OnTrainingMessage(*pMessage);
            break;
        case msgFace::kSoftshot >> kGroupShift:
            OnFaceMessage(*pMessage);
            break;
    }
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnBallMessage(const pongMessage& message) {
    static uint32_t s_lastNetFrame = 0;  // @ 0x8271A7B8

    switch (message.m_id) {
        case msgBall::kBouncePaddleA:
        case msgBall::kBouncePaddleB: {
            const int32_t player = message.m_id == msgBall::kBouncePaddleA ? 0 : 1;
            const pongBallHitData& hit = g_playerShots[player].m_hit;
            if (hit.m_swingType >= 9 && hit.m_swingType <= 11) {
                const auto& position = reinterpret_cast<const rage::audVector&>(hit.m_ballPos);
                GetManager().Play3dSound("HUD:ITZ_CONTACT", GetManager().m_pHudGroup, position, 1.0f, player);
            }
            pongBallInstance* const pBall = GetBall();
            if (pBall->m_pAudio) {
                pBall->m_pAudio->PlayPaddle(&pBall->Position(), player);
            }
            m_reservedTime = 0.0f;
            m_quietTime = 0.0f;
            m_rally = {};
            break;
        }

        case msgBall::kCollideNet:
            if (IsLongAgo(s_lastNetFrame, 3.0f)) {
                m_rally.m_hasHitNet = true;
                s_lastNetFrame = g_frameNumber;
            }
            break;

        case msgBall::kBelowTable: {
            constexpr float kTolerance = 1.1f;  // @ 0x825C8050

            auto* const pInstance = dynamic_cast<pongBallInstance*>(static_cast<rage::phInst*>(GetBall()));
            const phVec4& position = pInstance->GetLastMatrix()->row[3];
            const pongTableDims& table = *g_pTableDims;
            const pongBallInstance* const pBall = GetBall();
            const float radius = pBall ? pBall->Bound()->m_radiusAboutCentroid : 0.0f;
            if (std::fabs(position.z) - table.m_extentZ * 0.5f <= radius * kTolerance ||
                std::fabs(position.x) - table.m_extentX * 0.5f <= radius * kTolerance) {
                m_rally.m_wasCloseToTable = true;
            }
            break;
        }
    }
}

/** The music for the state of the match in an unlockable level. */
static pongMusicType GetUnlockableMusic() {
    const float progress = GetIntensityMgr()->GetMatchProgress();
    const gdGameData* const pMatch = GetAudioMatch();
    if (!pMatch->m_bTimedPoints && pMatch->m_gamesSetting == 0) {
        return kPongMusicUnlockableMedium;
    }
    if (progress <= (pMatch->m_bTimedPoints ? 0.33f : 0.34f)) {
        return kPongMusicUnlockableLow;
    }
    return progress <= (pMatch->m_bTimedPoints ? 0.66f : 0.67f) ? kPongMusicUnlockableMedium : kPongMusicUnlockableHigh;
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnGameMessage(const pongMessage& message) {
    pongAudioManager& manager = GetManager();

    switch (message.m_id) {
        // The screens
        case msgGame::kEnterFrontend:
            GetSpeech().Stop();
            if (!manager.m_isInFrontend) {
                GetSpeech().Stop();
                GetAmbience().Stop();
                GetAnnouncer().Stop();
                manager.UnloadMatchBanks(false);
                manager.Update();
                manager.m_isInFrontend = true;
                if (!GetMusic().IsPlaying(kPongMusicFrontend)) {
                    GetMusic().Play(kPongMusicFrontend, -1);
                }
            }
            break;
        case msgGame::kExitFrontend:
            manager.m_isInFrontend = false;
            m_reservedTime = 0.0f;
            m_quietTime = 0.0f;
            break;
        case msgGame::kEnterAttractState:
            GetMusic().Stop();
            break;
        case msgGame::kEnterCharViewState:
            manager.m_isInCharacterView = true;
            break;
        case msgGame::kExitCharViewState:
            GetMusic().Stop();
            manager.m_isInCharacterView = false;
            break;
        case msgGame::kEnterCredits:
            manager.m_isInCredits = true;
            if (!GetMusic().IsPlaying(kPongMusicFrontend)) {
                GetMusic().Play(kPongMusicFrontend, -1);
            }
            break;
        case msgGame::kExitCredits:
            manager.m_isInCredits = false;
            break;
        case msgGame::kLoadingStateAlmostDone:
            GetMusic().Stop();
            if (manager.m_pMenuMusicBank) {
                manager.m_pMenuMusicBank->RemoveUser(false);
                manager.m_pMenuMusicBank = nullptr;
            }
            manager.Update();
            break;
        case msgGame::kExitLevel:
            manager.LoadMenuMusic(true, false);
            manager.Update();
            break;
        case msgGame::kEnterLoadingState:
            manager.m_isLoading = true;
            if (!GetMusic().IsPlaying(kPongMusicAny)) {
                GetMusic().Play(kPongMusicFrontend, -1);
            }
            break;
        case msgGame::kExitLoadingState:
            manager.m_isLoading = false;
            break;
        case msgGame::kEnterGameState: {
            if (!GetAmbience().m_isStarted) {
                GetAmbience().Start();
            }
            GetSpeech().PlaceFans();
            if (GetAudioMatch()->m_level == g_pLevelDataManager->m_trainingLevel) {
                if (!g_pPlayerMgr) {
                    rage_DebugLog("PLAYERMANAGER does not exist yet, there is no loaded character!");
                }
                GetMusic().Play(kPongMusicTraining, -1);
            }
            break;
        }
        case msgGame::kExitGameState:
            manager.Reset();
            break;
        case msgGame::kPauseGame:
            if (++m_pauseCount == 1) {
                manager.Play2dSound("HUD:MENU_PAUSE", manager.m_pUiGroup, 0, 1.0f, 0.0f);
                manager.PauseAll();
                m_reservedTime = 0.0f;
                m_quietTime = 0.0f;
            }
            break;
        case msgGame::kResumeGame:
            if (--m_pauseCount == 0) {
                manager.Play2dSound("HUD:MENU_RESUME", manager.m_pUiGroup, 0, 1.0f, 0.0f);
                manager.ResumeAll();
            }
            break;

        // The course of the match
        case msgGame::kEnterPreMatch:
            manager.m_isBeforeGame = true;
            GetAmbience().WelcomePlayers();
            if (GetAudioLevel()->m_bIsUnlockable) {
                GetMusic().m_lastUnlockableType = kPongMusicUnlockableLow;
            }
            break;
        case msgGame::kEnterPreGame: {
            const bool isUnlockable = GetAudioLevel()->m_bIsUnlockable;
            if (isUnlockable && !GetAmbience().m_isStarted) {
                GetAmbience().Start();
            }
            manager.m_isBeforeGame = false;
            manager.m_isInGame = true;
            const int32_t game = GetIntensityMgr()->m_gameNumber;
            if (g_gameLogicType != 2 && game >= 2) {
                const int32_t gamesSetting = GetAudioMatch()->m_gamesSetting;
                const bool isFinalGame = (game == 3 && gamesSetting == 1) || (game == 5 && gamesSetting == 2);
                char aCue[kCueNameSize];
                if (isFinalGame) {
                    snprintf(aCue, sizeof(aCue), "%s:FINALGAME", manager.m_announcerBankName);
                } else {
                    snprintf(aCue, sizeof(aCue), "%s:GAME%d", manager.m_announcerBankName, game);
                }
                GetAnnouncer().Play(aCue);
            }
            if (GetIntensityMgr()->m_gameNumber > 1) {
                GetAmbience().React(kCheerMedium, 3, kNow);
            }
            if (!isUnlockable) {
                GetMusic().Stop();
                break;
            }
            const pongMusicType music = GetUnlockableMusic();
            GetMusic().Play(GetMusic().m_lastUnlockableType == kPongMusicUnlockable ? kPongMusicUnlockable : music, -1);
            break;
        }
        case msgGame::kReadyServeA:
        case msgGame::kReadyServeB: {
            const int32_t player = message.m_id == msgGame::kReadyServeA ? 0 : 1;
            GetAnnouncer().SayBeforeServe(player, m_server != player);
            m_server = player;
            const MatchData* const pScore = GetAudioScore();
            if (pScore->IsMatchPoint()) {
                GetAmbience().OnMatchPoint(pScore->m_points[0] > pScore->m_points[1] ? 0 : 1);
            }
            m_canStartRallyMusic = true;
            break;
        }
        case msgGame::kServeToss:
            manager.PlayPlayerSound("HUD:SHIRT_SERVETOSS", GetPlayer(message), manager.m_pFoleyGroup,
                                    kPongSoundUpperBody, 1.0f);
            GetAnnouncer().m_pPendingEntry = nullptr;
            break;
        case msgGame::kReturnOutA:
        case msgGame::kReturnOutB:
            Announce("%s:Announcer_OUT");
            break;
        case msgGame::kReturnNetA:
        case msgGame::kReturnNetB:
            Announce("%s:Announcer_NET");
            break;

        // The results, for Update
        case msgGame::kServeLet:
            m_results.m_isServeLet = true;
            break;
        case msgGame::kServeFault:
            m_results.m_isServeFault = true;
            m_rally.m_isServeFault = true;
            break;
        case msgGame::kPointScoredA:
            m_results.m_hasScored[0] = true;
            m_canStartRallyMusic = false;
            break;
        case msgGame::kPointScoredB:
            m_results.m_hasScored[1] = true;
            m_canStartRallyMusic = false;
            break;
        case msgGame::kDeuce:
            m_results.m_isDeuce = true;
            break;
        case msgGame::kGameWinnerA:
            manager.m_isInGame = false;
            m_results.m_hasWonGame[0] = true;
            break;
        case msgGame::kGameWinnerB:
            manager.m_isInGame = false;
            m_results.m_hasWonGame[1] = true;
            break;
        case msgGame::kMatchWinnerA:
            manager.m_isInGame = false;
            m_results.m_hasWonGame[0] = true;
            m_results.m_isTie = false;
            m_results.m_isMatchOver = true;
            break;
        case msgGame::kMatchWinnerB:
            manager.m_isInGame = false;
            m_results.m_hasWonGame[1] = true;
            m_results.m_isTie = false;
            m_results.m_isMatchOver = true;
            break;
        case msgGame::kMatchTie:
            manager.m_isInGame = false;
            m_results.m_isTie = true;
            m_results.m_hasWonGame[0] = false;
            m_results.m_hasWonGame[1] = false;
            m_results.m_isMatchOver = true;
            break;

        // Scenes and replays
        case msgGame::kExitAnticipationCam:
            if (GetAmbience().m_reaction == kAnticipationChant) {
                GetAmbience().React(kCheerLarge, GetAmbience().m_priority, kDefaultDelay);
            }
            if (g_pAudioEffectManager->m_isHeartbeatOn) {
                g_pAudioEffectManager->m_heartbeat.Stop();
                g_pAudioEffectManager->m_isHeartbeatOn = false;
            }
            manager.m_isAnticipationCamera = false;
            manager.m_anticipatedPlayer = -1;
            break;
        case msgGame::kExitPostPoint:
            GetSpeech().StopEmotes();
            break;
        case msgGame::kExitPostPtCS:
            manager.m_onlyVisiblePlayers = false;
            if (m_isPostPointScene) {
                pongAmbiencePlayer& ambience = GetAmbience();
                if (!(ambience.IsCueActive() && ambience.m_isCueEnding) && ambience.m_isStarted) {
                    ambience.React(kApplauseSmall, 4, kDefaultDelay);
                }
                GetSpeech().StopEmotes();
                m_isPostPointScene = false;
            }
            break;
        case msgGame::kEnterReplay:
            manager.m_isInReplay = true;
            if (auto* const pBallAudio = GetBall()->m_pAudio) {
                static_cast<rage::audControl&>(pBallAudio->m_impactSound).Stop();
                static_cast<rage::audControl&>(pBallAudio->m_rollSound).Stop();
                static_cast<rage::audControl&>(pBallAudio->m_spinSound).Stop();
            }
            if (!GetMusic().IsPlaying(kPongMusicGameEnd) && !GetMusic().IsPlaying(kPongMusicMatchEnd)) {
                GetMusic().Play(kPongMusicReplay, -1);
            }
            break;
        case msgGame::kExitReplay:
            manager.m_isInReplay = false;
            GetAmbience().Applaud();
            if (GetMusic().IsPlaying(kPongMusicReplay)) {
                GetMusic().Play(kPongMusicReplayEnd, -1);
            }
            break;
        case msgGame::kEnterTimeWarp:
            manager.m_isTimeWarp = true;
            if (GetInlineCinematic() == 0) {
                manager.m_isTimeWarpWithoutCinematic = true;
            }
            break;
        case msgGame::kExitTimeWarp:
            if (manager.m_isTimeWarp) {
                manager.m_isTimeWarp = false;
                manager.m_isTimeWarpWithoutCinematic = false;
            }
            break;
    }
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnPlayerMessage(const pongMessage& message) {
    pongAudioManager& manager = GetManager();

    switch (message.m_id) {
        case msgPlyr::kServeAnimStart:
            GetSpeech().RequestHeckle(GetPlayer(message));
            break;
        case msgPlyr::kEnterServeReady:
            GetAmbience().EndCheering();
            GetSpeech().CalloutForPlayer(GetPlayer(message), pongSpeechPlayer::kFanEncouragement, 5);
            break;
        case msgPlyr::kFocusMeterCharged: {
            ReadInteger(message);  // not used
            const int32_t player = GetPlayer(message);
            const int32_t pad = g_pInputDataMgr->m_playerControllers[player == 0 ? 0 : 1];
            if (pad == -1 || !g_pOptionsData->m_profiles[pad].m_bAutoFocus ||
                GetAudioMatch()->m_trainingType > 0) {
                PlayHudSound(player == 0 ? "HUD:METER_FULL_L" : "HUD:METER_FULL_R", 8);
            }
            break;
        }
        case msgPlyr::kJustGotOnFire: {
            const int32_t level = ReadInteger(message);
            if (!manager.m_isInGame) {
                break;
            }
            const int32_t player = GetPlayer(message);
            if (level == 0) {
                PlayHudSound(player == 0 ? "HUD:METER_LEVEL1_L" : "HUD:METER_LEVEL1_R", 8);
            } else if (level == 1) {
                PlayHudSound(player == 0 ? "HUD:METER_LEVEL2_L" : "HUD:METER_LEVEL2_R", 9);
            } else if (level == 2) {
                g_pAudioEffectManager->m_deepRallyTones[player == 0 ? 0 : 1].Play();
                if (GetAudioMatch()->m_onFire[GetOther(player)][2].m_isSet) {
                    GetAmbience().ForcePriorityDrop(true);
                    GetAmbience().React(kDeepRallyCheer, 4, kNow);
                }
            }
            break;
        }
        case msgPlyr::kJustLostOnFire: {
            const int32_t reason = ReadInteger(message);
            if (manager.m_isInGame) {
                g_pAudioEffectManager->StopDeepRally(GetPlayer(message), reason);
            }
            break;
        }
    }
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnAudioMessage(const pongMessage& message) {
    pongAudioManager& manager = GetManager();

    switch (message.m_id) {
        case msgAudio::kSetReverbMode: {
            const uint32_t preset = static_cast<uint32_t>(ReadInteger(message));
            rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemSetReverbPreset, &preset, 1);
            break;
        }
        case msgAudio::kReverbParamChange:
            rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemSetReverb,
                                 reinterpret_cast<const uint32_t*>(&GetAudioLevel()->m_room), 12);
            break;
        case msgAudio::kSetReverbVolume: {
            constexpr float kMillibels = 5000.0f;

            float volume;
            Message_ReadArguments(&message, "f", &volume);
            const uint32_t level = static_cast<uint32_t>(static_cast<int32_t>((volume - 1.0f) * kMillibels));
            rage::audDriver_Send(rage::kAudCommandSystem, rage::kAudSystemSetReverbVolume, &level, 1);
            break;
        }

        case msgAudio::kTimerBeep:
            PlayHudSound("HUD:TIMER_BEEP", 0);
            break;
        case msgAudio::kTimerWarning:
            PlayHudSound("HUD:TIMER_WARNING", 0, 1.0f);
            break;
        case msgAudio::kTimerExpired:
            PlayHudSound("HUD:TIMER_EXPIRED", 0, 1.0f);
            break;

        case msgAudio::kBoredomCallout: {
            const pongAudioTuning& tuning = *g_pAudioTuning;
            if (!(NextRandomRanged(g_prngState, 0.0f, 1.0f) <= tuning.m_boredomCalloutProbability)) {
                break;
            }
            const MatchData* const pScore = GetAudioScore();
            if (pScore->m_points[0] + pScore->m_points[1] > 0 &&
                NextRandomRanged(g_prngState, 0.0f, 1.0f) <= tuning.m_announcerBoredomProbability) {
                GetAnnouncer().SayBoredom(-1);
            } else {
                GetSpeech().CalloutBoredom(-1, -1);
            }
            break;
        }
        case msgAudio::kNetBoredomCallout: {
            int32_t position = -1;  // -1: the announcer
            int32_t cue = -1;
            Message_ReadArguments(&message, "ii", &position, &cue);
            if (position == -1) {
                GetAnnouncer().SayBoredom(cue);
            } else {
                GetSpeech().CalloutBoredom(position, cue);
            }
            break;
        }
        case msgAudio::kHeckleCallout:
            GetSpeech().Heckle(-1, -1);
            break;
        case msgAudio::kNetHeckleCallout: {
            int32_t position = -1;
            int32_t cue = -1;
            Message_ReadArguments(&message, "ii", &position, &cue);
            GetSpeech().Heckle(position, cue);
            break;
        }

        // Movements of a player
        case msgAudio::kFootContact:
        case msgAudio::kFootStep:
        case msgAudio::kFootStomp:
        case msgAudio::kFootScuff:
        case msgAudio::kFootSideStep: {
            float volume;
            rage::audVector velocity;
            Message_ReadArguments(&message, "ffff", &volume, &velocity.x, &velocity.y, &velocity.z);
            manager.PlayFootstep(GetPlayer(message), volume, velocity, message.m_id);
            break;
        }
        case msgAudio::kIdle: {
            const int32_t player = GetPlayer(message);
            ReadString(message);  // not used
            manager.PlayFootstep(player, 1.0f, {}, message.m_id);
            break;
        }
        case msgAudio::kFoleyUpper:
        case msgAudio::kFoleyLower:
        case msgAudio::kFoleyPaddle: {
            const int32_t player = GetPlayer(message);
            char aSound[0x20];
            snprintf(aSound, sizeof(aSound), "HUD:%s", ReadString(message));
            if (message.m_id == msgAudio::kFoleyUpper) {
                if (GetAudioCharacter(player)->m_pAudio->m_bDoUpperBodyFoley) {
                    manager.PlayPlayerSound(aSound, player, manager.m_pFoleyGroup, kPongSoundUpperBody, 1.0f);
                }
            } else if (message.m_id == msgAudio::kFoleyLower) {
                if (GetAudioCharacter(player)->m_pAudio->m_bDoLowerBodyFoley) {
                    manager.PlayPlayerSound(aSound, player, manager.m_pFoleyGroup, kPongSoundCreature, 1.0f);
                }
            } else {
                manager.PlayPlayerSound(aSound, player, manager.m_pFoleyGroup, kPongSoundPaddle, 1.0f);
            }
            break;
        }
        case msgAudio::kBodyFall: {
            const int32_t player = GetPlayer(message);
            const char* const pCue = ReadString(message);
            char aSound[0x20];
            snprintf(aSound, sizeof(aSound), "%s:%s", manager.GetFootstepBankName(), pCue);
            manager.PlayPlayerSound(aSound, player, manager.m_pFootworkGroup, kPongSoundCreature, 1.0f);
            manager.Play2dSound(aSound, manager.m_pFootworkGroup, 3, 1.0f, 0.0f);
            if (GetAmbience().m_reaction != kCheerGame && GetAmbience().m_reaction != kCheerMatch) {
                GetAmbience().React(kBodyFall, 4, 0.5f);
            }
            break;
        }
    }
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnUiMessage(const pongMessage& message) {
    pongAudioManager& manager = GetManager();

    switch (message.m_id) {
        case msgUI::kPostGameUIBegin:
            manager.m_isPostGameUi = true;
            GetAmbience().React(kApplauseMedium, 3, kNow);
            break;
        case msgUI::kPostGameUIEnd:
            manager.m_isPostGameUi = false;
            break;
        case msgUI::kPostMatchUIBegin:
            manager.m_isPostMatchUi = true;
            break;
        case msgUI::kPostMatchUIEnd:
            manager.m_isPostMatchUi = false;
            break;
        case msgUI::kPostNetTourneyUIBegin:
            GetAnnouncer().SayTournamentResult();
            break;
        case msgUI::kHelpTipDismissed:
            GetAmbience().Applaud();
            break;
    }
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnSceneMessage(const pongMessage& message) {
    pongAudioManager& manager = GetManager();
    const pongAudioTuning& tuning = *g_pAudioTuning;

    switch (message.m_id) {
        case msgCS::kSceneStart:
            if (!GetAmbience().m_isStarted) {
                GetAmbience().Start();
            }
            break;
        case msgCS::kPlayCSAnticipationCam: {
            constexpr int32_t kMaximumLead = 2;
            constexpr float kNearEnd = 0.667f;  // of the points for a game

            int32_t player = 0;
            int32_t scene = 0;      // gmLogicSinglesMatch::m_anticipationScene, always 0
            Message_ReadArguments(&message, "ii", &player, &scene);
            manager.m_anticipatedPlayer = player;
            manager.m_isAnticipationCamera = true;
            m_hasAnticipationCallout = false;
            m_anticipationCalloutDelay = GetRandomInterval(tuning.m_antCamCalloutDelay);
            GetAmbience().OnAnticipationCamera(player, scene);
            if (scene != 0) {
                break;
            }
            const MatchData* const pScore = GetAudioScore();
            const int32_t points0 = pScore->m_points[0];
            const int32_t points1 = pScore->m_points[1];
            const int32_t threshold =
                static_cast<int32_t>(static_cast<float>(GetAudioMatch()->m_pointsToWin) * kNearEnd);
            if (std::abs(points0 - points1) <= kMaximumLead && points0 > threshold && points1 > threshold &&
                !GetAudioLevel()->m_bIsUnlockable) {
                g_pAudioEffectManager->m_heartbeat.Play();
                g_pAudioEffectManager->m_isHeartbeatOn = true;
            }
            break;
        }
        case msgCS::kPlayCSPostPoint:
        case msgCS::kPlayCSPostGame:
        case msgCS::kPlayCSPostMatch: {
            manager.m_onlyVisiblePlayers = true;
            m_isPostPointScene = true;
            m_hasPostPointCallout = false;
            m_postPointCalloutDelay = GetRandomInterval(tuning.m_emoteCalloutDelay);
            const int32_t shownPlayer = g_pCutScenePlayer->m_animatedPlayer;
            if (shownPlayer != -1) {
                GetAmbience().OnPostPointScene(message.m_id == msgCS::kPlayCSPostGame,
                                               message.m_id == msgCS::kPlayCSPostMatch, g_lastPointWinner,
                                               shownPlayer);
            }
            break;
        }
    }
}

/** Part of audMsgSink::Process. The events that decide a point are only recorded. */
void audMsgSink::OnIntensityMessage(const pongMessage& message) {
    static uint32_t s_lastLobFrame = 0;  // @ 0x8271A7BC

    pongAmbiencePlayer& ambience = GetAmbience();

    switch (message.m_id) {
        case msgIntensity::kServiceAce:
            m_results.m_isServiceAce = true;
            break;
        case msgIntensity::kHitNetRet:
            if (NextRandomFraction() <= 0.5f) {
                ambience.React(kMildAweClap, 2, kDefaultDelay);
            } else {
                ambience.React(kSlug, 1, kDefaultDelay);
            }
            break;
        case msgIntensity::kServeLet:
            if (NextRandomFraction() <= 0.8f) {
                ambience.React(kShocked, 1, kDefaultDelay);
            }
            break;
        case msgIntensity::kExtremeAngleMiss:
            m_rally.m_hasMissedExtremeAngle = true;
            break;
        case msgIntensity::kExtremeAngleRet: {
            constexpr int32_t kReactions[] = {kApplauseSmall, kCheerSmall, kApplauseMedium, kCheerMedium, kCheerLarge};
            const int32_t level = GetIntensityMgr()->GetGameLevel();
            if (level >= 0 && level <= 4) {
                ambience.React(kReactions[level], 2, kDefaultDelay);
            }
            break;
        }
        case msgIntensity::kEndOfTable:
        case msgIntensity::kSideOfTable:
            ambience.OnTableEdge();
            m_rally.m_hasHitTableEdge = true;
            break;
        case msgIntensity::kEdgeOfTableMiss:
            m_rally.m_hasMissedTableEdge = true;
            break;
        case msgIntensity::kEdgeOfTableRet:
            ambience.OnTableEdgeReturned(GetPlayer(message));
            break;
        case msgIntensity::kDoubleBounce:
            m_rally.m_isDoubleBounce = true;
            break;
        case msgIntensity::kFocusShotLanded:
            ambience.OnFocusShot(GetPlayer(message), true);
            GetSpeech().CalloutForPlayer(GetPlayer(message), pongSpeechPlayer::kFanAdmiration, 3);
            break;
        case msgIntensity::kFocusShotMissed:
            m_rally.m_hasMissedFocusShot = true;
            break;
        case msgIntensity::kLungeShotMiss:
            m_rally.m_hasMissedLunge = true;
            break;
        case msgIntensity::kLungeShotHit:
            ambience.OnLungeHit(GetPlayer(message), false);
            break;
        case msgIntensity::kFarLungeShotMiss:
            m_rally.m_hasMissedFarLunge = true;
            break;
        case msgIntensity::kFarLungeShotHit:
            ambience.OnLungeHit(GetPlayer(message), true);
            break;
        case msgIntensity::kWhiffer:
            m_rally.m_hasWhiffed = true;
            break;
        case msgIntensity::kLobApex:
            if (GetIntensityMgr()->m_isPointRunning) {
                if (IsLongAgo(s_lastLobFrame, 1.0f)) {
                    ambience.OnLobApex();
                }
                s_lastLobFrame = g_frameNumber;
            }
            break;
        case msgIntensity::kBallHitPlayer:
            m_rally.m_hasBallHitPlayer = true;
            break;
        case msgIntensity::kSlamShot:
            GetSpeech().CalloutForPlayer(GetPlayer(message), pongSpeechPlayer::kFanAdmiration, 4);
            break;
        case msgIntensity::kSlamShotLanded:
            m_rally.m_isSlamShotLanded = true;
            break;
        case msgIntensity::kSoftShotLanded:
            m_rally.m_isSoftShotLanded = true;
            ambience.OnSoftShot(GetPlayer(message), true);
            GetSpeech().CalloutForPlayer(GetPlayer(message), pongSpeechPlayer::kFanAdmiration, 3);
            break;
        case msgIntensity::kSoftShotMissed:
            m_rally.m_hasMissedSoftShot = true;
            break;
        case msgIntensity::kDeepRallyThresholdReached:
            if (!ambience.m_isDeepRally) {
                ambience.m_isDeepRally = true;
                if (ambience.m_hasCrowd) {
                    ambience.React(kAnticipateRally, 5, kDefaultDelay);
                }
            }
            break;
        case msgIntensity::kDeepRallyBeginDescent:
            ambience.ForcePriorityDrop(true);
            break;
        case msgIntensity::kRallyMusicThresholdReached:
            if (m_canStartRallyMusic) {
                GetMusic().Play(kPongMusicRally, -1);
            }
            break;
    }
}

/** Part of audMsgSink::Process: slow motion. */
void audMsgSink::OnInlineMessage(const pongMessage& message) {
    pongAudioManager& manager = GetManager();

    switch (message.m_id) {
        case msgInline::kEnvelopeCutIn:
            if (GetInlineCinematic() == 0) {
                PlayHudSound("HUD:ITZ_ENTER", 9);
            }
            break;
        case msgInline::kEnvelopeCutOut:
            if (manager.m_isTimeWarp) {
                manager.m_isTimeWarp = false;
                manager.m_isTimeWarpWithoutCinematic = false;
            }
            break;
        case msgInline::kEnvelopeTransitionInStart:
            switch (GetInlineCinematic()) {
                case 0:
                    PlayHudSound("HUD:ITZ_ENTER", 9);
                    break;
                case 1:
                case 3:
                case 4:
                    PlayHudSound("HUD:SLOMO_ENTER", 9);
                    break;
                case 5:
                case 6:
                case 7:
                case 8:
                case 9:
                case 12:
                case 13:
                    PlayHudSound("HUD:SLOMO_ENTER_GENERIC", 9);
                    break;
                case 11:
                    PlayHudSound("HUD:READY_STANCE_WHOOSH_IN", 0);
                    break;
            }
            break;
        case msgInline::kEnvelopeTransitionOutStart:
            switch (GetInlineCinematic()) {
                case 0:
                case 1:
                case 3:
                case 4:
                case 5:
                case 6:
                case 7:
                case 8:
                case 9:
                case 12:
                case 13:
                    PlayHudSound("HUD:SLOMO_EXIT", 9);
                    break;
                case 11:
                    PlayHudSound("HUD:READY_STANCE_WHOOSH_OUT", 0);
                    break;
            }
            break;
    }
}

/** Part of audMsgSink::Process. */
void audMsgSink::OnTrainingMessage(const pongMessage& message) {
    pongNarrator* const pNarrator = GetManager().m_pNarrator;

    switch (message.m_id) {
        case msgTraining::kDrillSuccessful:
        case msgTraining::kDrillFailed:
            if (pNarrator) {
                pNarrator->SayCompletion(message.m_id == msgTraining::kDrillSuccessful);
            }
            break;
        case msgTraining::kTrySuccessful:
            if (ReadInteger(message, 1) != 0) {
                PlayHudSound("LS_LVL_TRAINING:TRAINING_SUB_SUCCESS", 0);
            }
            if (pNarrator) {
                pNarrator->SayGoodProgress();
            }
            break;
        case msgTraining::kTryFailed:
            PlayHudSound("LS_LVL_TRAINING:TRAINING_SUB_FAIL", 0);
            if (pNarrator) {
                pNarrator->SayBadProgress();
            }
            break;
        case msgTraining::kRankIncreased:
            PlayHudSound("LS_LVL_TRAINING:TRAINING_RANK_UP", 0);
            break;
    }
}

/** Part of audMsgSink::Process. The speech belongs to the animations of the faces. */
void audMsgSink::OnFaceMessage(const pongMessage& message) {
    switch (message.m_id) {
        case msgFace::kSwingAnimStart: {
            const char* const pCue = ReadString(message);
            RemoveExtension(pCue);
            const int32_t player = GetPlayer(message);
            if (!GetManager().m_isTimeWarp) {
                GetSpeech().DoSwingSpeech(player, pCue);
            }
            break;
        }
        case msgFace::kEmoteAnimStart:
        case msgFace::kEndOfPointStart: {
            const int32_t player = GetPlayer(message);
            int32_t flags = 0;
            const char* pCue = nullptr;
            Message_ReadArguments(&message, "is", &flags, &pCue);
            RemoveExtension(pCue);

            const postPointDecision& decision =
                message.m_id == msgFace::kEmoteAnimStart ? g_pPostPointMgr->m_emote : g_pPostPointMgr->m_miniEmote;
            const int32_t expectedPlayer = decision.m_isMade && decision.m_isChosen ? decision.m_player : -1;
            if (expectedPlayer == -1) {
                rage_DebugLog("[audMsgSink] Got a face anim message for player %d, "
                              "but unable to determine camera subject!!", player);
            } else if (expectedPlayer != player) {
                rage_DebugLog("[audMsgSink] Got a face anim message for player %d "
                              "but ignoring because subject seems to be player %d", player, expectedPlayer);
            } else {
                GetSpeech().DoEmoteSpeech(player, pCue, static_cast<uint32_t>(flags));
            }
            break;
        }
    }
}

/** audMsgSink::Update @ 0x821C25E0 | size: 0xEF8 */
void audMsgSink::Update() {
    pongAudioManager& manager = GetManager();

    if (!m_results.m_hasWonGame[0] && !m_results.m_hasWonGame[1] && !m_results.m_isTie) {
        if (m_results.m_isServeLet) {
            Announce("%s:Announcer_LetServe");
        } else if (m_results.m_isServeFault) {
            char aCue[kCueNameSize];
            snprintf(aCue, sizeof(aCue), "%s:Announcer_Fault_%s", manager.m_announcerBankName,
                     GetAudioCharacter(m_server)->m_pAudio->m_pAudioSuffix);
            GetAnnouncer().Play(aCue);
        }
        if (m_results.m_hasScored[0] || m_results.m_hasScored[1]) {
            ReactToPoint();
        }
    } else {
        GetAmbience().OnPointScored();
        GetAnnouncer().SayGameWon(m_results.m_hasWonGame[0] ? 0 : 1, m_results.m_isMatchOver, m_results.m_isTie);
        GetAmbience().OnGameWon(m_results.m_isMatchOver);
        GetMusic().Play(m_results.m_isMatchOver ? kPongMusicMatchEnd : kPongMusicGameEnd, -1);
    }
    m_results = {};

    if (!manager.m_isInFrontend && !manager.m_isInCharacterView && !manager.m_isInReplay &&
        !manager.m_onlyVisiblePlayers && !manager.m_isPaused) {
        UpdateTimers();
    }
    if (!manager.m_isPaused) {
        UpdateSceneCallouts();
    }
}

/** Part of audMsgSink::Update. The most remarkable event decides what the crowd does. */
void audMsgSink::ReactToPoint() {
    pongAudioManager& manager = GetManager();
    pongAmbiencePlayer& ambience = GetAmbience();
    const int32_t winner = m_results.m_hasScored[0] ? 0 : 1;
    const int32_t loser = m_results.m_hasScored[0] ? 1 : 0;

    if (g_cheatStates[8]) {
        manager.Play2dSound("HUD:PONG_POINT_SCORE", manager.m_pHudGroup, 0, 1.0f, 0.0f);
    }
    if (GetMusic().IsPlaying(kPongMusicRally)) {
        m_canStartRallyMusic = false;
        GetMusic().Stop();
    }
    ambience.OnPointScored();

    const MatchData* const pScore = GetAudioScore();
    if (!pScore->IsGamePoint() && !pScore->IsMatchPoint()) {
        if (m_rally.m_hasHitTableEdge) {
            GetAnnouncer().SayPoint(winner);
        } else if (NextRandomFraction() <= g_pAudioTuning->m_announcerShortScoreProb) {
            GetAnnouncer().SayScore(m_server);
        }
    }

    if (m_rally.m_hasWhiffed) {
        ambience.OnWhiff(loser);
    } else if (m_rally.m_isSoftShotLanded || m_rally.m_isSlamShotLanded) {
        ambience.OnWinningShot(loser);
    } else if (m_rally.m_hasMissedExtremeAngle) {
        if (NextRandomFraction() <= 0.5f) {
            ambience.React(kMildAweClap, 4, kDefaultDelay);
        } else {
            ambience.Cheer();
        }
    } else if (m_rally.m_hasMissedTableEdge) {
        ambience.OnTableEdgeMissed(loser);
    } else if (m_rally.m_hasMissedSoftShot) {
        ambience.OnSoftShot(loser, false);
    } else if (m_rally.m_hasMissedLunge || m_rally.m_hasMissedFarLunge) {
        ambience.OnLungeMissed(loser, m_rally.m_hasMissedFarLunge);
    } else if (m_rally.m_hasBallHitPlayer) {
        ambience.OnBallHitPlayer(loser);
    } else if (m_rally.m_hasMissedFocusShot) {
        ambience.OnFocusShot(loser, false);
    } else if (m_results.m_isServiceAce) {
        ambience.OnServiceAce(winner);
    } else if (m_rally.m_isServeFault) {
        ambience.OnServeFault(loser);
    } else if (m_rally.m_hasHitNet) {
        ambience.OnNetBall(loser);
    } else if (m_rally.m_isDoubleBounce) {
        if (NextRandomFraction() <= 0.5f && GetIntensityMgr()->m_isGameOver) {
            ambience.React(kShocked, 2, kDefaultDelay);
        } else {
            ambience.React(kSlug, 1, kDefaultDelay);
        }
    } else if (m_rally.m_wasCloseToTable) {
        ambience.OnClosePoint(winner);
    } else if (m_results.m_isDeuce && NextRandomFraction() <= 0.75f) {
        ambience.React(kSubdued, 2, kDefaultDelay);
    } else {
        ambience.Cheer();
    }
    m_rally = {};
}

/** Part of audMsgSink::Update: sounds that start by themselves. */
void audMsgSink::UpdateTimers() {

    pongAudioManager& manager = GetManager();
    const pongAudioTuning& tuning = *g_pAudioTuning;
    const bool isHeldUp = g_pShell->m_bDialogOpen || g_pShell->m_bSystemUIOpen;
    const gdGameData* const pMatch = GetAudioMatch();

    if (!manager.m_isBeforeGame && !manager.m_isPostMatchUi && !isHeldUp && !GetIntensityMgr()->m_isPointRunning) {
        m_reservedTime += g_cm_frameTime;
        m_quietTime += g_cm_frameTime;
    }
    if (GetIntensityMgr()->m_isPointRunning && !isHeldUp && HasPassed(m_calloutDelay, g_cm_frameTime)) {
        GetSpeech().CalloutForPlayer(NextRandom() % 2, pongSpeechPlayer::kFanCalloutForScore, 0);
        m_calloutDelay = GetRandomInterval(tuning.m_fanCalloutTimer);
    }
    if (!manager.m_isInGame) {
        return;
    }

    if (g_gameLogicType == 0 && !g_pGameData->IsOnlineMatch() &&
        m_quietTime >= tuning.m_boredomCalloutTimerSeconds) {
        PostGameMessage(msgAudio::kBoredomCallout, kEventSendNow, 0, nullptr);
        m_quietTime = 0.0f;
    }
    if (HasPassed(m_noiseDelay, g_cm_frameTime)) {
        if (!pMatch->m_onFire[0][2].m_isSet && !pMatch->m_onFire[1][2].m_isSet) {
            GetAmbience().PlayNoise();
        }
        m_noiseDelay = GetRandomInterval(tuning.m_fanNoizTimer);
    }
    if (HasPassed(m_specialNoiseDelay, g_cm_frameTime)) {
        GetAmbience().PlaySpecialNoise(false);
        m_specialNoiseDelay = GetRandomInterval(tuning.m_noizSpecialTimer, kSecondsPerMinute);
    }
    if (HasPassed(m_superSpecialNoiseDelay, g_cm_frameTime)) {
        GetAmbience().PlaySpecialNoise(true);
        m_superSpecialNoiseDelay = GetRandomInterval(tuning.m_noizSuperTimer, kSecondsPerMinute);
    }
}

/** Part of audMsgSink::Update: one comment of a fan in each scene. */
void audMsgSink::UpdateSceneCallouts() {
    pongAudioManager& manager = GetManager();
    const pongAudioTuning& tuning = *g_pAudioTuning;

    if (manager.m_onlyVisiblePlayers && !m_hasPostPointCallout &&
        HasPassed(m_postPointCalloutDelay, g_audRealFrameTime)) {
        int32_t player = pongAudioManager::GetNearerVisiblePlayer();
        if (player == -1) {
            rage_DebugLog("[audMsgSink::Update] Want fan callout in post point CS, but no player visible?!?!  Picking random player :(");
            player = NextRandom() % 2;
        }
        if (!GetSpeech().RequestHeckle(player)) {
            GetSpeech().CalloutForPlayer(player, pongSpeechPlayer::kFanCalloutForScore, manager.m_isInGame ? 6 : 7);
        }
        m_hasPostPointCallout = true;
        m_postPointCalloutDelay = GetRandomInterval(tuning.m_emoteCalloutDelay);
    }
    if (manager.m_isAnticipationCamera && !m_hasAnticipationCallout &&
        HasPassed(m_anticipationCalloutDelay, g_audRealFrameTime)) {
        const int32_t player = manager.m_anticipatedPlayer;
        if (!GetSpeech().RequestHeckle(player)) {
            GetSpeech().CalloutForPlayer(player, pongSpeechPlayer::kFanCalloutForScore, 8);
        }
        m_hasAnticipationCallout = true;
        m_anticipationCalloutDelay = GetRandomInterval(tuning.m_antCamCalloutDelay);
    }
}
