/**
 * message_names.cpp - names and argument formats of the game messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The id of a message is its group in the bits from 11 up and, below that, its
 * number in the group, counted from 1. In the data files a message is written
 * as "msgGroup::Name". The format says what the message carries, a letter for
 * each argument: i an integer, f a float, s a string.
 */

#include "message_names.hpp"

#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);  // debug output, empty in this build

namespace {

struct MessageInfo {
    const char* m_name;    // +0x00
    const char* m_format;  // +0x04
};

/** msgBall @ 0x825C4960 */
const MessageInfo kBallMessages[] = {
    {"BounceTableA", ""},
    {"BounceTableB", ""},
    {"BouncePaddleA", ""},
    {"BouncePaddleB", ""},
    {"MissPaddleA", ""},
    {"MissPaddleB", ""},
    {"CollideNet", ""},
    {"CollidePlayerSoft", ""},
    {"CollidePlayerHard", ""},
    {"CollideUnknown", ""},
    {"AtApex", ""},
    {"BelowTable", ""},
    {"BeyondTableEnd", ""},
    {"PastPlayer", ""},
    {"DisableCollideAll", ""},
    {"EnableCollideAll", ""},
    {"DisableCollideTable", ""},
    {"EnableCollideTable", ""},
    {"DisableCollidePaddles", ""},
    {"EnableCollidePaddles", ""},
    {"HitSoft", ""},
    {"HitNormalTS", ""},
    {"HitHeavyTS", ""},
    {"HitNormalBS", ""},
    {"HitHeavyBS", ""},
    {"HitHeavySS", ""},
    {"HitPartialITZTS", ""},
    {"HitPartialITZBS", ""},
    {"HitITZTS", ""},
    {"HitITZBS", ""},
    {"HitMaxITZTS", ""},
    {"HitMaxITZBS", ""},
    {"HitBall", "i"},
    {"RecomputedPredictions", "i"},
    {"SetVisible", ""},
    {"SetInvisible", ""},
    {"BecomesPhysical", ""},
    {"HitApex", "fff"},
    {"HitTarget", ""},
    {"MissedTarget", ""},
    {"Fade", "ff"},
    {"DisableActivation", ""},
    {"EnableActivation", ""},
    {"FallingThroughFloorOfWorld", ""},
};

/** msgGame @ 0x825C5438 */
const MessageInfo kGameMessages[] = {
    {"EnterFrontend", ""},
    {"ExitFrontend", ""},
    {"EnterDialog", ""},
    {"ExitDialog", ""},
    {"EnterCredits", ""},
    {"ExitCredits", ""},
    {"EnterAttractState", ""},
    {"ExitAttractState", ""},
    {"EnterLoadingState", ""},
    {"ExitLoadingState", ""},
    {"EnterGameState", ""},
    {"ExitGameState", ""},
    {"GoToTrainingUIState", "f"},
    {"EnterTrainingUIState", ""},
    {"ExitTrainingUIState", ""},
    {"ExitLevel", ""},
    {"EnterCharViewState", ""},
    {"ExitCharViewState", ""},
    {"SetGameLogicType", "i"},
    {"LoadPlayerReq", "iii"},
    {"PlayerVarChanged", "i"},
    {"LoadPlayerDone", "i"},
    {"LoadingStateAlmostDone", ""},
    {"LoadingStateDone", ""},
    {"PauseGame", ""},
    {"ResumeGame", ""},
    {"SwitchSides", ""},
    {"ShotChange", ""},
    {"CamSwitchSides", ""},
    {"ReadyServeA", ""},
    {"ReadyServeB", ""},
    {"ServeToss", ""},
    {"ServeHit", ""},
    {"ServeTimeout", ""},
    {"ServeLet", ""},
    {"ServeFault", "i"},
    {"ServeSuccess", ""},
    {"ServeAce", ""},
    {"ReturnOutA", ""},
    {"ReturnOutB", ""},
    {"ReturnNetA", ""},
    {"ReturnNetB", ""},
    {"ReturnNetGrazeA", ""},
    {"ReturnNetGrazeB", ""},
    {"PointScoredA", ""},
    {"PointScoredB", ""},
    {"SetScores", "ii"},
    {"SetGames", "ii"},
    {"MidGame", ""},
    {"Deuce", ""},
    {"GamePointA", ""},
    {"GamePointB", ""},
    {"GameWinnerA", ""},
    {"GameWinnerB", ""},
    {"EnterSTInit", ""},
    {"EnterSTAim", ""},
    {"EnterCSTInit", ""},
    {"EnterNRInit", ""},
    {"EnterSwPInit", ""},
    {"EnterSwPAim", ""},
    {"EnterSwPShoot", ""},
    {"EnterSwPPostPoint", ""},
    {"EnterInit", ""},
    {"EnterPreMatch", ""},
    {"EnterPreGame", "i"},
    {"EnterAnticipationCam", ""},
    {"ExitAnticipationCam", ""},
    {"EnterPrePreServe", ""},
    {"EnterPreServe", ""},
    {"RallyCount", "i"},
    {"EnterPostPoint", ""},
    {"ExitPostPoint", "i"},
    {"EnterReplay", ""},
    {"RestartReplay", ""},
    {"ExitReplay", ""},
    {"RequestReplay", ""},
    {"RequestReplayBypass", ""},
    {"EnterPostPtCS", ""},
    {"ExitPostPtCS", ""},
    {"kEnterReplayState", ""},
    {"kExitReplayState", ""},
    {"EnterPostMatch", ""},
    {"ExitPostMatch", ""},
    {"MatchPointA", ""},
    {"MatchPointB", ""},
    {"MatchWinnerA", "i"},
    {"MatchWinnerB", "i"},
    {"MatchTie", "i"},
    {"TourneyWinner", ""},
    {"ShowHelpTips", ""},
    {"GameComplete", ""},
    {"MatchComplete", "i"},
    {"TourneyComplete", ""},
    {"kEnterTimeWarp", ""},
    {"kExitTimeWarp", ""},
    {"QuitMatch", ""},
    {"QuitSpectator", ""},
    {"StartServeMeter", ""},
    {"StopServeMeter", ""},
    {"ScoreUpdated", "i"},
    {"WaitingForPeerToFinishIntro", ""},
    {"DoneWaitingForPeerToFinishIntro", ""},
    {"TwoMinuteWarning", ""},
    {"TimeExpired", ""},
    {"RobotShotBall", ""},
    {"UpdateScoreCard", ""},
    {"EnterSpectatorMode", ""},
    {"kPostPointSequenceDecided", ""},
    {"SetNextLogic", "i"},
};

/** msgPlyr @ 0x825C5320 */
const MessageInfo kPlyrMessages[] = {
    {"SetServing", ""},
    {"ServeReady", ""},
    {"ServeChargeStart", ""},
    {"ServeAnimStart", ""},
    {"SetReceiving", ""},
    {"PreGameReady", ""},
    {"SwingStarting", "ffffs"},
    {"SwingAnimStart", "f"},
    {"SwingAnimSwing", ""},
    {"SwingAnimContact", ""},
    {"SwingAnimDone", ""},
    {"SwingMiss", "i"},
    {"SwingAbort", ""},
    {"SwingDebugModeExit", ""},
    {"StartingPostPoint", ""},
    {"EmoteAnimDone", ""},
    {"JunkSwingAnimStart", ""},
    {"JunkSwingAnimSwing", ""},
    {"JunkSwingAnimContact", ""},
    {"JunkSwingAnimDone", ""},
    {"BallHitDataDone", ""},
    {"AnimFrozenAtEnd", ""},
    {"Teleport", "fff"},
    {"ForceAlwaysITZ", ""},
    {"UnForceAlwaysITZ", ""},
    {"DoITZ", ""},
    {"EnterServeReady", "i"},
    {"ExitServeReady", "i"},
    {"ActivateReticle", ""},
    {"DeactivateReticle", ""},
    {"ServeReallyReady", ""},
    {"FocusMeterCharged", "i"},
    {"FocusMeterFilled", "i"},
    {"JustGotOnFire", "i"},
    {"JustLostOnFire", "i"},
};

/** msgAudio @ 0x825C4AC0 */
const MessageInfo kAudioMessages[] = {
    {"SetReverbMode", "i"},
    {"ReverbParamChange", ""},
    {"SetReverbVolume", "f"},
    {"LoadBank", ""},
    {"UnloadBank", ""},
    {"TimerBeep", ""},
    {"TimerWarning", ""},
    {"TimerExpired", ""},
    {"BoredomCallout", ""},
    {"NetBoredomCallout", "ii"},
    {"HeckleCallout", ""},
    {"NetHeckleCallout", "ii"},
    {"IKFanCallout", "fff"},
    {"FootContact", "ffff"},
    {"FootStep", "ffff"},
    {"FootStomp", "ffff"},
    {"FootScuff", "ffff"},
    {"FootSideStep", "ffff"},
    {"Idle", "s"},
    {"FoleyUpper", "s"},
    {"FoleyLower", "s"},
    {"FoleyPaddle", "s"},
    {"BodyFall", "s"},
};

/** msgUI @ 0x825C4D88 */
const MessageInfo kUIMessages[] = {
    {"ChallengeComplete", "i"},
    {"GameWonComplete", ""},
    {"ItemUnlocked", ""},
    {"kGamerPictureUnlocked", "i"},
    {"PostGameUIBegin", ""},
    {"PostMatchUIBegin", ""},
    {"PostTourneyUIBegin", ""},
    {"PostGameUIEnd", "i"},
    {"PostMatchUIEnd", ""},
    {"PostTourneyUIEnd", ""},
    {"LobbyToGameSignalled", ""},
    {"MediaCamOn", ""},
    {"MediaCamOff", ""},
    {"UserSignedIn", "i"},
    {"UserSignedOut", "i"},
    {"SaveGameLoaded", "i"},
    {"SettingsLoaded", ""},
    {"SettingsSaved", ""},
    {"ProfileLoaded", "i"},
    {"VibChangedInHUD", "i"},
    {"VibChangedInGame", "i"},
    {"AchievementsLoaded", "i"},
    {"FriendsLoaded", "i"},
    {"StatsLoaded", ""},
    {"JoinFromHudRequested", ""},
    {"JoinFromHudCanceled", ""},
    {"UserSignedOffline", "i"},
    {"TerminateAllDialogs", ""},
    {"TerminateDialog", "ii"},
    {"CheatEntered", "i"},
    {"StatsHitUpdated", ""},
    {"StatsPointUpdated", ""},
    {"StatsGameUpdated", ""},
    {"StatsMatchUpdated", ""},
    {"StatsCircuitUpdated", ""},
    {"CharactersSelected", "ii"},
    {"EnterMainMenu", ""},
    {"PostNetTourneyUIBegin", ""},
    {"PostNetTourneyUIEnd", ""},
    {"UnlocksChanged", "i"},
    {"StatsChanged", "i"},
    {"HelpTipDismissed", ""},
    {"JumpToPostNetTourney", ""},
};

/** msgCS @ 0x825C5140 */
const MessageInfo kCSMessages[] = {
    {"SceneStart", ""},
    {"SceneEnd", ""},
    {"SceneBypass", ""},
    {"CutSceneSkip", "i"},
    {"PlyrStartAnim", "i"},
    {"PlyrSetVisible", "i"},
    {"PlayCSMatchIntro", ""},
    {"PlayCSAnticipationCam", "ii"},
    {"PlayCSPostPoint", ""},
    {"PlayCSPostGame", ""},
    {"PlayCSPostMatch", ""},
    {"PlayCSPostGameUI", ""},
    {"PlayCSPostMatchUI", ""},
    {"EndCurCutScene", "i"},
};

/** msgCrowd @ 0x825C57A0 */
const MessageInfo kCrowdMessages[] = {
    {"Cheer", "s"},
    {"AnimClapSmall", ""},
    {"AnimClapMedium", ""},
    {"AnimClapLarge", ""},
    {"AnimCheerSmall", ""},
    {"AnimCheerMedium", ""},
    {"AnimCheerLarge", ""},
    {"AnimNegativeSmall", ""},
    {"AnimNegativeMedium", ""},
    {"AnimNegativeLarge", ""},
    {"AnimStop", ""},
    {"Compound", "ifff"},
};

/** msgNet @ 0x825C4EE0 */
const MessageInfo kNetMessages[] = {
    {"EnterSPFindHost", ""},
    {"EnterSPConnectHost", ""},
    {"EnterSPFindHostFailed", ""},
    {"RequestSyncState", "iif"},
    {"WaitForSyncState", ""},
    {"StateSynced", ""},
    {"SyncState", "iif"},
    {"RequestData", "i"},
    {"ServeReady", ""},
    {"ServeAbort", ""},
    {"ServeStarted", ""},
    {"ServeStartedResponse", ""},
    {"ServeAnimReady", ""},
    {"JunkSwingStarted", ""},
    {"SwingStarted", ""},
    {"SwingCharged", ""},
    {"SentSwingFinalized", ""},
    {"ReceivedSwingFinalized", ""},
    {"SendPlayerData", ""},
    {"LobbyToGame", ""},
    {"ScoreDataQuery", ""},
    {"ReplayStateQuery", ""},
    {"SinglesStateDataQuery", ""},
    {"BallOwnershipQuery", ""},
    {"RemoteSwingCharging", ""},
    {"RemoteStartSwing", ""},
    {"MergeIncoming", ""},
    {"SinglesPeerConnectionLost", ""},
    {"SkipReplay", ""},
    {"PointDeclared", "i"},
    {"PointDeclaredReceived", "i"},
    {"OpponentForfeit", ""},
    {"OpponentForfeitSpectatorMode", "i"},
    {"OpponentDropSpectatorMode", "ii"},
    {"PostSignalReadyToServeMessage", "i"},
    {"ResetMatchTimer", "i"},
    {"LockMatchTimer", ""},
    {"UnlockMatchTimer", ""},
    {"HostQuit", ""},
    {"SpectatorReceivedScoreData", ""},
    {"ServeStartReceived", ""},
    {"SendQueryResponse", ""},
    {"SpectatorPostGameUIEnd", ""},
    {"RequestInternalSpectatorJoin", "i"},
    {"InternalSpectatorJoinSucceeded", ""},
    {"InternalSpectatorJoinFailed", ""},
    {"ExitingSpectatorMode", ""},
    {"ExitingPostPoint", "i"},
    {"TourneyNextMatchReady", ""},
    {"TourneyFinished", "i"},
    {"SignalSpectatorSessionLeave", ""},
    {"SignalExternalSpectatorSessionJoin", ""},
    {"RequestExternalSpectatorJoin", "i"},
    {"ExternalSpectatorJoinFailed", ""},
    {"ExternalSpectatorJoinSucceeded", "i"},
    {"LocalGamerJoingingSpectatorSession", ""},
    {"SetSpectatorToFollow", "i"},
    {"SetSpectatorPlayerSides", ""},
    {"SpectatorCutOff", ""},
    {"StateTimeOut", ""},
    {"NetRebroadcast_ii", "iii"},
    {"EnableRemotePlyrPosUpdate", ""},
    {"DisableRemotePlyrPosUpdate", ""},
    {"UserReplayEnabled", ""},
    {"GamerAdded", "ii"},
    {"StartLobbyCountdown", "f"},
    {"CancelLobbyCountdown", ""},
    {"StartCharging", ""},
    {"NotifyEmoteReplayBehavior", "iii"},
    {"NotifyEmoteReplayBehaviorAcked", ""},
    {"NotifyEmoteReplayBehaviorReceived", ""},
    {"SpecHostExitingPostPointCS", ""},
    {"TerminateRally", ""},
    {"LocalPlayerMoved", ""},
    {"LocalPlayerStopped", ""},
    {"SwingStartMessageLost", ""},
};

/** msgIntensity @ 0x825C4B78 */
const MessageInfo kIntensityMessages[] = {
    {"ServiceAce", ""},
    {"ReturnNet", ""},
    {"ReturnOut", ""},
    {"HitNetRet", ""},
    {"HitNetNoRet", ""},
    {"PointScored", ""},
    {"GamePoint", ""},
    {"Deuce", ""},
    {"ServeLet", ""},
    {"ServeFault", ""},
    {"FarShot", ""},
    {"ExtremeAngle", ""},
    {"ExtremeAngleMiss", ""},
    {"ExtremeAngleRet", ""},
    {"EndOfTable", ""},
    {"SideOfTable", ""},
    {"EndOfTableGraze", ""},
    {"SideOfTableGraze", ""},
    {"EdgeOfTableMiss", ""},
    {"EdgeOfTableRet", ""},
    {"RallyThreshold", ""},
    {"RallyOffset", ""},
    {"DoubleBounce", ""},
    {"FocusShot", ""},
    {"FocusShotLanded", ""},
    {"FocusShotMissed", ""},
    {"LungeShotMiss", ""},
    {"LungeShotHit", ""},
    {"FarLungeShotMiss", ""},
    {"FarLungeShotHit", ""},
    {"Whiffer", ""},
    {"LobApex", ""},
    {"BallHitPlayer", ""},
    {"SlamShot", ""},
    {"SlamShotLanded", ""},
    {"SlamShotMissed", ""},
    {"SoftShot", ""},
    {"SoftShotLanded", ""},
    {"SoftShotMissed", ""},
    {"ShowReplay", ""},
    {"ShowCutscene", ""},
    {"ShowMiniEmote", ""},
    {"DeepRallyThresholdReached", ""},
    {"DeepRallyBeginDescent", ""},
    {"DeepRallyEndDescent", ""},
    {"DeepRallyEnd", ""},
    {"RallyMusicThresholdReached", ""},
};

/** msgInline @ 0x825C5218 */
const MessageInfo kInlineMessages[] = {
    {"EnterFocusShot", ""},
    {"ExitFocusShot", ""},
    {"EnterLunge", ""},
    {"ExitLunge", ""},
    {"EnterMiniEmote", ""},
    {"ExitMiniEmote", ""},
    {"EnterMiss", ""},
    {"ExitMiss", ""},
    {"EnterMissFar", ""},
    {"ExitMissFar", ""},
    {"EnterNetGlance", ""},
    {"ExitNetGlance", ""},
    {"EnterNetStop", ""},
    {"ExitNetStop", ""},
    {"EnterOut", ""},
    {"ExitOut", ""},
    {"EnterServe", ""},
    {"ExitServe", ""},
    {"EnterServeReady", ""},
    {"ExitServeReady", ""},
    {"EnterTableEdge", ""},
    {"ExitTableEdge", ""},
    {"EnvelopeStart", ""},
    {"EnvelopeStop", ""},
    {"EnvelopeAborted", ""},
    {"EnvelopeCutIn", ""},
    {"EnvelopeCutOut", ""},
    {"EnvelopeTransitionInStart", ""},
    {"EnvelopeTransitionInStop", ""},
    {"EnvelopeTransitionOutStart", ""},
    {"EnvelopeTransitionOutStop", ""},
    {"EnvelopeEvent", ""},
    {"SwingMissAndFall", ""},
};

/** msgTraining @ 0x825C51B0 */
const MessageInfo kTrainingMessages[] = {
    {"EnterTrainingMode", ""},
    {"ExitTrainingMode", ""},
    {"StartDrill", ""},
    {"EndDrill", ""},
    {"StartTry", ""},
    {"DrillSuccessful", ""},
    {"DrillFailed", ""},
    {"TrySuccessful", "i"},
    {"TryFailed", ""},
    {"RankIncreased", "i"},
    {"HigherRank", ""},
    {"RestartDrill", ""},
    {"ClearRestartDrill", ""},
};

/** msgFace @ 0x825C4CF0 */
const MessageInfo kFaceMessages[] = {
    {"softshot", ""},
    {"itz", ""},
    {"push", ""},
    {"jit", ""},
    {"ott", ""},
    {"lunge", ""},
    {"lunge far", ""},
    {"slam", ""},
    {"scoop", ""},
    {"sot", ""},
    {"hit", ""},
    {"abort", ""},
    {"miss", ""},
    {"face done", ""},
    {"face almost done", ""},
    {"swing anim start", "s"},
    {"emote anim start", "is"},
    {"serve anim start", "s"},
    {"end of point start", "is"},
};

template <int kCount>
uint16_t FindIn(const MessageInfo (&messages)[kCount], int group, const char* name) {
    for (int i = 0; i < kCount; ++i) {
        if (std::strcmp(name, messages[i].m_name) == 0) {
            return static_cast<uint16_t>(FirstMessageId(group) + i);
        }
    }
    return 0;
}

template <int kCount>
bool CheckIn(const MessageInfo (&messages)[kCount], int group, uint16_t id, const char* format,
             const char* complaint) {
    const int firstId = FirstMessageId(group);
    if (id < firstId || id >= firstId + kCount) {
        return false;
    }
    const MessageInfo& message = messages[id - firstId];
    if (std::strcmp(format, message.m_format) != 0) {
        rage_DebugLog(complaint, message.m_name, format, message.m_format);
    }
    return true;
}

}  // namespace

// ── msgBall ────────────────────────────────────────────────────────────────────

/** @ 0x8225FE80 | size: 0x18 (was rage_LookupByIndex) */
const char* GetMsgBallName(uint16_t id) {
    return kBallMessages[id - FirstMessageId(kMsgBall)].m_name;
}

/** @ 0x8225FE98 | size: 0x20 */
const char* GetMsgBallFormat(uint16_t id) {
    return kBallMessages[id - FirstMessageId(kMsgBall)].m_format;
}

/** @ 0x8225FEB8 | size: 0xCC */
bool CheckMsgBallFormat(uint16_t id, const char* format) {
    return CheckIn(kBallMessages, kMsgBall, id, format,
                   "Incorrect message format for msgBall::%s\n(%s, should be %s)");
}

/** @ 0x8225FF88 | size: 0x70 */
uint16_t FindMsgBall(const char* name) {
    return FindIn(kBallMessages, kMsgBall, name);
}

// ── msgGame ────────────────────────────────────────────────────────────────────

/** @ 0x8225EFD0 | size: 0x20 */
const char* GetMsgGameName(uint16_t id) {
    return kGameMessages[id - FirstMessageId(kMsgGame)].m_name;
}

/** @ 0x8225EFF0 | size: 0x20 */
const char* GetMsgGameFormat(uint16_t id) {
    return kGameMessages[id - FirstMessageId(kMsgGame)].m_format;
}

/** @ 0x8225F010 | size: 0xC8 */
bool CheckMsgGameFormat(uint16_t id, const char* format) {
    return CheckIn(kGameMessages, kMsgGame, id, format,
                   "Incorrect message format for msgGame::%s\n(%s, should be %s)");
}

/** @ 0x8225F0D8 | size: 0x70 */
uint16_t FindMsgGame(const char* name) {
    return FindIn(kGameMessages, kMsgGame, name);
}

// ── msgPlyr ────────────────────────────────────────────────────────────────────

/** @ 0x8225F148 | size: 0x20 */
const char* GetMsgPlyrName(uint16_t id) {
    return kPlyrMessages[id - FirstMessageId(kMsgPlyr)].m_name;
}

/** @ 0x8225F168 | size: 0x20 */
const char* GetMsgPlyrFormat(uint16_t id) {
    return kPlyrMessages[id - FirstMessageId(kMsgPlyr)].m_format;
}

/** @ 0x8225F188 | size: 0xC8 */
bool CheckMsgPlyrFormat(uint16_t id, const char* format) {
    return CheckIn(kPlyrMessages, kMsgPlyr, id, format,
                   "Incorrect message format for msgPlyr::%s\n(%s, should be %s)");
}

/** @ 0x8225F250 | size: 0x70 */
uint16_t FindMsgPlyr(const char* name) {
    return FindIn(kPlyrMessages, kMsgPlyr, name);
}

// ── msgAudio ───────────────────────────────────────────────────────────────────

/** @ 0x8225FD08 | size: 0x20 */
const char* GetMsgAudioName(uint16_t id) {
    return kAudioMessages[id - FirstMessageId(kMsgAudio)].m_name;
}

/** @ 0x8225FD28 | size: 0x20 */
const char* GetMsgAudioFormat(uint16_t id) {
    return kAudioMessages[id - FirstMessageId(kMsgAudio)].m_format;
}

/** @ 0x8225FD48 | size: 0xC8 */
bool CheckMsgAudioFormat(uint16_t id, const char* format) {
    return CheckIn(kAudioMessages, kMsgAudio, id, format,
                   "Incorrect message format for msgAudio::%s\n(%s, should be %s)");
}

/** @ 0x8225FE10 | size: 0x70 */
uint16_t FindMsgAudio(const char* name) {
    return FindIn(kAudioMessages, kMsgAudio, name);
}

// ── msgUI ──────────────────────────────────────────────────────────────────────

/** @ 0x8225F8A0 | size: 0x20 */
const char* GetMsgUIName(uint16_t id) {
    return kUIMessages[id - FirstMessageId(kMsgUI)].m_name;
}

/** @ 0x8225F8C0 | size: 0x20 */
const char* GetMsgUIFormat(uint16_t id) {
    return kUIMessages[id - FirstMessageId(kMsgUI)].m_format;
}

/** @ 0x8225F8E0 | size: 0xC8 */
bool CheckMsgUIFormat(uint16_t id, const char* format) {
    return CheckIn(kUIMessages, kMsgUI, id, format,
                   "Incorrect message format for msgUI::%s\n(%s, should be %s)");
}

/** @ 0x8225F9A8 | size: 0x70 */
uint16_t FindMsgUI(const char* name) {
    return FindIn(kUIMessages, kMsgUI, name);
}

// ── msgCS ──────────────────────────────────────────────────────────────────────

/** @ 0x8225F5B0 | size: 0x20 */
const char* GetMsgCSName(uint16_t id) {
    return kCSMessages[id - FirstMessageId(kMsgCS)].m_name;
}

/** @ 0x8225F5D0 | size: 0x20 */
const char* GetMsgCSFormat(uint16_t id) {
    return kCSMessages[id - FirstMessageId(kMsgCS)].m_format;
}

/** @ 0x8225F5F0 | size: 0xC8 */
bool CheckMsgCSFormat(uint16_t id, const char* format) {
    return CheckIn(kCSMessages, kMsgCS, id, format,
                   "Incorrect message format for msgCS::%s\n(%s, should be %s)");
}

/** @ 0x8225F6B8 | size: 0x70 */
uint16_t FindMsgCS(const char* name) {
    return FindIn(kCSMessages, kMsgCS, name);
}

// ── msgCrowd ───────────────────────────────────────────────────────────────────

/** @ 0x8225EE58 | size: 0x20 */
const char* GetMsgCrowdName(uint16_t id) {
    return kCrowdMessages[id - FirstMessageId(kMsgCrowd)].m_name;
}

/** @ 0x8225EE78 | size: 0x20 */
const char* GetMsgCrowdFormat(uint16_t id) {
    return kCrowdMessages[id - FirstMessageId(kMsgCrowd)].m_format;
}

/** @ 0x8225EE98 | size: 0xC8 */
bool CheckMsgCrowdFormat(uint16_t id, const char* format) {
    return CheckIn(kCrowdMessages, kMsgCrowd, id, format,
                   "Incorrect message format for msgCrowd::%s\n(%s, should be %s)");
}

/** @ 0x8225EF60 | size: 0x70 */
uint16_t FindMsgCrowd(const char* name) {
    return FindIn(kCrowdMessages, kMsgCrowd, name);
}

// ── msgNet ─────────────────────────────────────────────────────────────────────

/** @ 0x8225F728 | size: 0x20 */
const char* GetMsgNetName(uint16_t id) {
    return kNetMessages[id - FirstMessageId(kMsgNet)].m_name;
}

/** @ 0x8225F748 | size: 0x20 */
const char* GetMsgNetFormat(uint16_t id) {
    return kNetMessages[id - FirstMessageId(kMsgNet)].m_format;
}

/** @ 0x8225F768 | size: 0xC8 */
bool CheckMsgNetFormat(uint16_t id, const char* format) {
    return CheckIn(kNetMessages, kMsgNet, id, format,
                   "Incorrect message format for msgCS::%s\n(%s, should be %s)");  // the original names this group too
}

/** @ 0x8225F830 | size: 0x70 */
uint16_t FindMsgNet(const char* name) {
    return FindIn(kNetMessages, kMsgNet, name);
}

// ── msgIntensity ───────────────────────────────────────────────────────────────

/** @ 0x8225FB90 | size: 0x20 */
const char* GetMsgIntensityName(uint16_t id) {
    return kIntensityMessages[id - FirstMessageId(kMsgIntensity)].m_name;
}

/** @ 0x8225FBB0 | size: 0x20 */
const char* GetMsgIntensityFormat(uint16_t id) {
    return kIntensityMessages[id - FirstMessageId(kMsgIntensity)].m_format;
}

/** @ 0x8225FBD0 | size: 0xC8 */
bool CheckMsgIntensityFormat(uint16_t id, const char* format) {
    return CheckIn(kIntensityMessages, kMsgIntensity, id, format,
                   "Incorrect message format for msgIntensity::%s\n(%s, should be %s)");
}

/** @ 0x8225FC98 | size: 0x70 */
uint16_t FindMsgIntensity(const char* name) {
    return FindIn(kIntensityMessages, kMsgIntensity, name);
}

// ── msgInline ──────────────────────────────────────────────────────────────────

/** @ 0x8225F2C0 | size: 0x20 */
const char* GetMsgInlineName(uint16_t id) {
    return kInlineMessages[id - FirstMessageId(kMsgInline)].m_name;
}

/** @ 0x8225F2E0 | size: 0x20 */
const char* GetMsgInlineFormat(uint16_t id) {
    return kInlineMessages[id - FirstMessageId(kMsgInline)].m_format;
}

/** @ 0x8225F300 | size: 0xC8 */
bool CheckMsgInlineFormat(uint16_t id, const char* format) {
    return CheckIn(kInlineMessages, kMsgInline, id, format,
                   "Incorrect message format for msgInline::%s\n(%s, should be %s)");
}

/** @ 0x8225F3C8 | size: 0x70 */
uint16_t FindMsgInline(const char* name) {
    return FindIn(kInlineMessages, kMsgInline, name);
}

// ── msgTraining ────────────────────────────────────────────────────────────────

/** @ 0x8225F438 | size: 0x20 */
const char* GetMsgTrainingName(uint16_t id) {
    return kTrainingMessages[id - FirstMessageId(kMsgTraining)].m_name;
}

/** @ 0x8225F458 | size: 0x20 */
const char* GetMsgTrainingFormat(uint16_t id) {
    return kTrainingMessages[id - FirstMessageId(kMsgTraining)].m_format;
}

/** @ 0x8225F478 | size: 0xC8 */
bool CheckMsgTrainingFormat(uint16_t id, const char* format) {
    return CheckIn(kTrainingMessages, kMsgTraining, id, format,
                   "Incorrect message format for msgTraining::%s\n(%s, should be %s)");
}

/** @ 0x8225F540 | size: 0x70 */
uint16_t FindMsgTraining(const char* name) {
    return FindIn(kTrainingMessages, kMsgTraining, name);
}

// ── msgFace ────────────────────────────────────────────────────────────────────

/** @ 0x8225FA18 | size: 0x20 */
const char* GetMsgFaceName(uint16_t id) {
    return kFaceMessages[id - FirstMessageId(kMsgFace)].m_name;
}

/** @ 0x8225FA38 | size: 0x20 */
const char* GetMsgFaceFormat(uint16_t id) {
    return kFaceMessages[id - FirstMessageId(kMsgFace)].m_format;
}

/** @ 0x8225FA58 | size: 0xC8 */
bool CheckMsgFaceFormat(uint16_t id, const char* format) {
    return CheckIn(kFaceMessages, kMsgFace, id, format,
                   "Incorrect message format for msgFace::%s\n(%s, should be %s)");
}

/** @ 0x8225FB20 | size: 0x70 */
uint16_t FindMsgFace(const char* name) {
    return FindIn(kFaceMessages, kMsgFace, name);
}

// ── All groups ──────────────────────────────────────────────────────────────────

namespace {

/** A callback object: m_invoke is called with the object itself. */
struct FindMessageCallback {
    uint16_t (*m_function)(const char* name);                               // +0x00
    uint32_t m_unk04;                                                       // +0x04
    void*    m_object;                                                      // +0x08  null for a plain function
    uint16_t (*m_invoke)(FindMessageCallback* callback, const char* name);  // +0x0C
};

uint16_t InvokeFind(FindMessageCallback* callback, const char* name) {
    return callback->m_function(name);
}

/** @ 0x825C5804 */
const char* const kGroupNames[kMessageGroupCount] = {
    "msgBall",
    "msgGame",
    "msgPlyr",
    "msgAudio",
    "msgUI",
    "msgCS",
    "msgCrowd",
    "msgNet",
    "msgIntensity",
    "msgInline",
    "msgTraining",
    "msgFace",
};

/** Filled in at the start of the program by 0x8257E700. @ 0x82619F40 */
FindMessageCallback g_findMessage[kMessageGroupCount] = {
    {FindMsgBall, 0, nullptr, InvokeFind},
    {FindMsgGame, 0, nullptr, InvokeFind},
    {FindMsgPlyr, 0, nullptr, InvokeFind},
    {FindMsgAudio, 0, nullptr, InvokeFind},
    {FindMsgUI, 0, nullptr, InvokeFind},
    {FindMsgCS, 0, nullptr, InvokeFind},
    {FindMsgCrowd, 0, nullptr, InvokeFind},
    {FindMsgNet, 0, nullptr, InvokeFind},
    {FindMsgIntensity, 0, nullptr, InvokeFind},
    {FindMsgInline, 0, nullptr, InvokeFind},
    {FindMsgTraining, 0, nullptr, InvokeFind},
    {FindMsgFace, 0, nullptr, InvokeFind},
};

}  // namespace

/** Expanded inline in the original, which has the functions in callback objects @ 0x82619E80. */
const char* GetMessageName(uint16_t id) {
    static const char* (*const kGetName[kMessageGroupCount])(uint16_t) = {
        GetMsgBallName,  GetMsgGameName, GetMsgPlyrName,      GetMsgAudioName,  GetMsgUIName,       GetMsgCSName,
        GetMsgCrowdName, GetMsgNetName,  GetMsgIntensityName, GetMsgInlineName, GetMsgTrainingName, GetMsgFaceName,
    };
    const int group = id >> 11;
    return group < kMessageGroupCount ? kGetName[group](id) : "UNKNOWN_MESSAGE";
}

/**
 * GetMessageIdFromName @ 0x8225EA68 | size: 0xD0
 *
 * Finds "msgGroup::Name". Returns 0 for an unknown name. The first group whose
 * name the text begins with decides.
 */
uint16_t GetMessageIdFromName(const char* messageName) {
    for (int group = 0; group < kMessageGroupCount; ++group) {
        const size_t length = std::strlen(kGroupNames[group]);
        if (std::strncmp(messageName, kGroupNames[group], length) == 0) {
            FindMessageCallback* const find = &g_findMessage[group];
            return find->m_invoke(find, messageName + length + 2);  // without the "::"
        }
    }
    return 0;
}
