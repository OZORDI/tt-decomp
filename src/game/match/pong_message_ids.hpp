/**
 * pong_message_ids.hpp — the messages of the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the groups and messages are the original ones, from the tables at 0x825C4960 to 0x825C5830. The letters
 * are the format of the arguments, see pongMessage::ReadArguments. The number of a group is id >> 11.
 */
#pragma once

#include <cstdint>

/** Table @ 0x825C4960 */
namespace msgBall {
enum : uint16_t {
    kBounceTableA = 0x1,
    kBounceTableB = 0x2,
    kBouncePaddleA = 0x3,
    kBouncePaddleB = 0x4,
    kMissPaddleA = 0x5,
    kMissPaddleB = 0x6,
    kCollideNet = 0x7,
    kCollidePlayerSoft = 0x8,
    kCollidePlayerHard = 0x9,
    kCollideUnknown = 0xA,
    kAtApex = 0xB,
    kBelowTable = 0xC,
    kBeyondTableEnd = 0xD,
    kPastPlayer = 0xE,
    kDisableCollideAll = 0xF,
    kEnableCollideAll = 0x10,
    kDisableCollideTable = 0x11,
    kEnableCollideTable = 0x12,
    kDisableCollidePaddles = 0x13,
    kEnableCollidePaddles = 0x14,
    kHitSoft = 0x15,
    kHitNormalTS = 0x16,
    kHitHeavyTS = 0x17,
    kHitNormalBS = 0x18,
    kHitHeavyBS = 0x19,
    kHitHeavySS = 0x1A,
    kHitPartialITZTS = 0x1B,
    kHitPartialITZBS = 0x1C,
    kHitITZTS = 0x1D,
    kHitITZBS = 0x1E,
    kHitMaxITZTS = 0x1F,
    kHitMaxITZBS = 0x20,
    kHitBall = 0x21,                        // i
    kRecomputedPredictions = 0x22,          // i
    kSetVisible = 0x23,
    kSetInvisible = 0x24,
    kBecomesPhysical = 0x25,
    kHitApex = 0x26,                        // fff
    kHitTarget = 0x27,
    kMissedTarget = 0x28,
    kFade = 0x29,                           // ff
    kDisableActivation = 0x2A,
    kEnableActivation = 0x2B,
    kFallingThroughFloorOfWorld = 0x2C,
};
}  // namespace msgBall

/** Table @ 0x825C5438 */
namespace msgGame {
enum : uint16_t {
    kEnterFrontend = 0x801,
    kExitFrontend = 0x802,
    kEnterDialog = 0x803,
    kExitDialog = 0x804,
    kEnterCredits = 0x805,
    kExitCredits = 0x806,
    kEnterAttractState = 0x807,
    kExitAttractState = 0x808,
    kEnterLoadingState = 0x809,
    kExitLoadingState = 0x80A,
    kEnterGameState = 0x80B,
    kExitGameState = 0x80C,
    kGoToTrainingUIState = 0x80D,           // f
    kEnterTrainingUIState = 0x80E,
    kExitTrainingUIState = 0x80F,
    kExitLevel = 0x810,
    kEnterCharViewState = 0x811,
    kExitCharViewState = 0x812,
    kSetGameLogicType = 0x813,              // i
    kLoadPlayerReq = 0x814,                 // iii
    kPlayerVarChanged = 0x815,              // i
    kLoadPlayerDone = 0x816,                // i
    kLoadingStateAlmostDone = 0x817,
    kLoadingStateDone = 0x818,
    kPauseGame = 0x819,
    kResumeGame = 0x81A,
    kSwitchSides = 0x81B,
    kShotChange = 0x81C,
    kCamSwitchSides = 0x81D,
    kReadyServeA = 0x81E,
    kReadyServeB = 0x81F,
    kServeToss = 0x820,
    kServeHit = 0x821,
    kServeTimeout = 0x822,
    kServeLet = 0x823,
    kServeFault = 0x824,                    // i
    kServeSuccess = 0x825,
    kServeAce = 0x826,
    kReturnOutA = 0x827,
    kReturnOutB = 0x828,
    kReturnNetA = 0x829,
    kReturnNetB = 0x82A,
    kReturnNetGrazeA = 0x82B,
    kReturnNetGrazeB = 0x82C,
    kPointScoredA = 0x82D,                  // the judge points to a side
    kPointScoredB = 0x82E,
    kSetScores = 0x82F,                     // ii
    kSetGames = 0x830,                      // ii
    kMidGame = 0x831,
    kDeuce = 0x832,
    kGamePointA = 0x833,
    kGamePointB = 0x834,
    kGameWinnerA = 0x835,
    kGameWinnerB = 0x836,
    kEnterSTInit = 0x837,
    kEnterSTAim = 0x838,
    kEnterCSTInit = 0x839,
    kEnterNRInit = 0x83A,
    kEnterSwPInit = 0x83B,
    kEnterSwPAim = 0x83C,
    kEnterSwPShoot = 0x83D,
    kEnterSwPPostPoint = 0x83E,
    kEnterInit = 0x83F,
    kEnterPreMatch = 0x840,
    kEnterPreGame = 0x841,                  // i
    kEnterAnticipationCam = 0x842,
    kExitAnticipationCam = 0x843,
    kEnterPrePreServe = 0x844,
    kEnterPreServe = 0x845,                 // the players take their places for a serve
    kRallyCount = 0x846,                    // i
    kEnterPostPoint = 0x847,
    kExitPostPoint = 0x848,                 // i
    kEnterReplay = 0x849,
    kRestartReplay = 0x84A,
    kExitReplay = 0x84B,
    kRequestReplay = 0x84C,
    kRequestReplayBypass = 0x84D,
    kEnterPostPtCS = 0x84E,
    kExitPostPtCS = 0x84F,
    kEnterReplayState = 0x850,
    kExitReplayState = 0x851,
    kEnterPostMatch = 0x852,
    kExitPostMatch = 0x853,
    kMatchPointA = 0x854,
    kMatchPointB = 0x855,
    kMatchWinnerA = 0x856,                  // i
    kMatchWinnerB = 0x857,                  // i
    kMatchTie = 0x858,                      // i
    kTourneyWinner = 0x859,
    kShowHelpTips = 0x85A,
    kGameComplete = 0x85B,
    kMatchComplete = 0x85C,                 // i
    kTourneyComplete = 0x85D,
    kEnterTimeWarp = 0x85E,
    kExitTimeWarp = 0x85F,
    kQuitMatch = 0x860,
    kQuitSpectator = 0x861,
    kStartServeMeter = 0x862,
    kStopServeMeter = 0x863,
    kScoreUpdated = 0x864,                  // i
    kWaitingForPeerToFinishIntro = 0x865,
    kDoneWaitingForPeerToFinishIntro = 0x866,
    kTwoMinuteWarning = 0x867,
    kTimeExpired = 0x868,
    kRobotShotBall = 0x869,
    kUpdateScoreCard = 0x86A,
    kEnterSpectatorMode = 0x86B,
    kPostPointSequenceDecided = 0x86C,
    kSetNextLogic = 0x86D,                  // i
};
}  // namespace msgGame

/** Table @ 0x825C5320 */
namespace msgPlyr {
enum : uint16_t {
    kSetServing = 0x1001,
    kServeReady = 0x1002,
    kServeChargeStart = 0x1003,
    kServeAnimStart = 0x1004,
    kSetReceiving = 0x1005,
    kPreGameReady = 0x1006,
    kSwingStarting = 0x1007,                // ffffs
    kSwingAnimStart = 0x1008,               // f  speed up to the contact, 1 is that of the clip
    kSwingAnimSwing = 0x1009,
    kSwingAnimContact = 0x100A,
    kSwingAnimDone = 0x100B,
    kSwingMiss = 0x100C,                    // i  1 for a backhand
    kSwingAbort = 0x100D,
    kSwingDebugModeExit = 0x100E,
    kStartingPostPoint = 0x100F,
    kEmoteAnimDone = 0x1010,
    kJunkSwingAnimStart = 0x1011,
    kJunkSwingAnimSwing = 0x1012,
    kJunkSwingAnimContact = 0x1013,
    kJunkSwingAnimDone = 0x1014,
    kBallHitDataDone = 0x1015,
    kAnimFrozenAtEnd = 0x1016,
    kTeleport = 0x1017,                     // fff
    kForceAlwaysITZ = 0x1018,
    kUnForceAlwaysITZ = 0x1019,
    kDoITZ = 0x101A,
    kEnterServeReady = 0x101B,              // i  the server crouches
    kExitServeReady = 0x101C,               // i
    kActivateReticle = 0x101D,
    kDeactivateReticle = 0x101E,
    kServeReallyReady = 0x101F,
    kFocusMeterCharged = 0x1020,            // i
    kFocusMeterFilled = 0x1021,             // i
    kJustGotOnFire = 0x1022,                // i
    kJustLostOnFire = 0x1023,               // i
};
}  // namespace msgPlyr

/** Table @ 0x825C4AC0 */
namespace msgAudio {
enum : uint16_t {
    kSetReverbMode = 0x1801,                // i
    kReverbParamChange = 0x1802,
    kSetReverbVolume = 0x1803,              // f
    kLoadBank = 0x1804,
    kUnloadBank = 0x1805,
    kTimerBeep = 0x1806,
    kTimerWarning = 0x1807,
    kTimerExpired = 0x1808,
    kBoredomCallout = 0x1809,
    kNetBoredomCallout = 0x180A,            // ii
    kHeckleCallout = 0x180B,
    kNetHeckleCallout = 0x180C,             // ii
    kIKFanCallout = 0x180D,                 // fff  where it comes from
    kFootContact = 0x180E,                  // ffff
    kFootStep = 0x180F,                     // ffff
    kFootStomp = 0x1810,                    // ffff
    kFootScuff = 0x1811,                    // ffff
    kFootSideStep = 0x1812,                 // ffff
    kIdle = 0x1813,                         // s
    kFoleyUpper = 0x1814,                   // s
    kFoleyLower = 0x1815,                   // s
    kFoleyPaddle = 0x1816,                  // s
    kBodyFall = 0x1817,                     // s
};
}  // namespace msgAudio

/** Table @ 0x825C4D88 */
namespace msgUI {
enum : uint16_t {
    kChallengeComplete = 0x2001,            // i
    kGameWonComplete = 0x2002,
    kItemUnlocked = 0x2003,
    kGamerPictureUnlocked = 0x2004,         // i
    kPostGameUIBegin = 0x2005,
    kPostMatchUIBegin = 0x2006,
    kPostTourneyUIBegin = 0x2007,
    kPostGameUIEnd = 0x2008,                // i
    kPostMatchUIEnd = 0x2009,
    kPostTourneyUIEnd = 0x200A,
    kLobbyToGameSignalled = 0x200B,
    kMediaCamOn = 0x200C,
    kMediaCamOff = 0x200D,
    kUserSignedIn = 0x200E,                 // i  the controller
    kUserSignedOut = 0x200F,                // i  the controller
    kSaveGameLoaded = 0x2010,               // i
    kSettingsLoaded = 0x2011,
    kSettingsSaved = 0x2012,
    kProfileLoaded = 0x2013,                // i
    kVibChangedInHUD = 0x2014,              // i  the controller
    kVibChangedInGame = 0x2015,             // i  the controller
    kAchievementsLoaded = 0x2016,           // i
    kFriendsLoaded = 0x2017,                // i
    kStatsLoaded = 0x2018,
    kJoinFromHudRequested = 0x2019,         // also closes most dialogs
    kJoinFromHudCanceled = 0x201A,
    kUserSignedOffline = 0x201B,            // i  the controller
    kTerminateAllDialogs = 0x201C,
    kTerminateDialog = 0x201D,              // ii  type and dialog id
    kCheatEntered = 0x201E,                 // i
    kStatsHitUpdated = 0x201F,
    kStatsPointUpdated = 0x2020,
    kStatsGameUpdated = 0x2021,
    kStatsMatchUpdated = 0x2022,
    kStatsCircuitUpdated = 0x2023,
    kCharactersSelected = 0x2024,           // ii
    kEnterMainMenu = 0x2025,
    kPostNetTourneyUIBegin = 0x2026,
    kPostNetTourneyUIEnd = 0x2027,
    kUnlocksChanged = 0x2028,               // i  the controller
    kStatsChanged = 0x2029,                 // i  the gamer
    kHelpTipDismissed = 0x202A,
    kJumpToPostNetTourney = 0x202B,
};
}  // namespace msgUI

/** Table @ 0x825C5140 */
namespace msgCS {
enum : uint16_t {
    kSceneStart = 0x2801,
    kSceneEnd = 0x2802,
    kSceneBypass = 0x2803,
    kCutSceneSkip = 0x2804,                 // i
    kPlyrStartAnim = 0x2805,                // i
    kPlyrSetVisible = 0x2806,               // i
    kPlayCSMatchIntro = 0x2807,
    kPlayCSAnticipationCam = 0x2808,        // ii
    kPlayCSPostPoint = 0x2809,
    kPlayCSPostGame = 0x280A,
    kPlayCSPostMatch = 0x280B,
    kPlayCSPostGameUI = 0x280C,
    kPlayCSPostMatchUI = 0x280D,
    kEndCurCutScene = 0x280E,               // i
};
}  // namespace msgCS

/** Table @ 0x825C57A0 */
namespace msgCrowd {
enum : uint16_t {
    kCheer = 0x3001,                        // s
    kAnimClapSmall = 0x3002,
    kAnimClapMedium = 0x3003,
    kAnimClapLarge = 0x3004,
    kAnimCheerSmall = 0x3005,
    kAnimCheerMedium = 0x3006,
    kAnimCheerLarge = 0x3007,
    kAnimNegativeSmall = 0x3008,
    kAnimNegativeMedium = 0x3009,
    kAnimNegativeLarge = 0x300A,
    kAnimStop = 0x300B,
    kCompound = 0x300C,                     // ifff
};
}  // namespace msgCrowd

/** Table @ 0x825C4EE0 */
namespace msgNet {
enum : uint16_t {
    kEnterSPFindHost = 0x3801,
    kEnterSPConnectHost = 0x3802,
    kEnterSPFindHostFailed = 0x3803,
    kRequestSyncState = 0x3804,             // iif
    kWaitForSyncState = 0x3805,
    kStateSynced = 0x3806,
    kSyncState = 0x3807,                    // iif
    kRequestData = 0x3808,                  // i  the message that fills the data on the other machine
    kServeReady = 0x3809,
    kServeAbort = 0x380A,
    kServeStarted = 0x380B,
    kServeStartedResponse = 0x380C,
    kServeAnimReady = 0x380D,
    kJunkSwingStarted = 0x380E,
    kSwingStarted = 0x380F,
    kSwingCharged = 0x3810,
    kSentSwingFinalized = 0x3811,
    kReceivedSwingFinalized = 0x3812,
    kSendPlayerData = 0x3813,
    kLobbyToGame = 0x3814,
    kScoreDataQuery = 0x3815,               // an id of requested data, see NetDataRequestQueue
    kReplayStateQuery = 0x3816,             // as kScoreDataQuery
    kSinglesStateDataQuery = 0x3817,        // as kScoreDataQuery
    kBallOwnershipQuery = 0x3818,
    kRemoteSwingCharging = 0x3819,
    kRemoteStartSwing = 0x381A,
    kMergeIncoming = 0x381B,
    kSinglesPeerConnectionLost = 0x381C,
    kSkipReplay = 0x381D,
    kPointDeclared = 0x381E,                // i
    kPointDeclaredReceived = 0x381F,        // i
    kOpponentForfeit = 0x3820,
    kOpponentForfeitSpectatorMode = 0x3821, // i
    kOpponentDropSpectatorMode = 0x3822,    // ii  the connection was lost; by forfeit
    kPostSignalReadyToServeMessage = 0x3823, // i
    kResetMatchTimer = 0x3824,              // i  not 0: locks the match time, 0: unlocks it
    kLockMatchTimer = 0x3825,
    kUnlockMatchTimer = 0x3826,
    kHostQuit = 0x3827,
    kSpectatorReceivedScoreData = 0x3828,
    kServeStartReceived = 0x3829,
    kSendQueryResponse = 0x382A,
    kSpectatorPostGameUIEnd = 0x382B,
    kRequestInternalSpectatorJoin = 0x382C, // i
    kInternalSpectatorJoinSucceeded = 0x382D,
    kInternalSpectatorJoinFailed = 0x382E,
    kExitingSpectatorMode = 0x382F,
    kExitingPostPoint = 0x3830,             // i
    kTourneyNextMatchReady = 0x3831,
    kTourneyFinished = 0x3832,              // i
    kSignalSpectatorSessionLeave = 0x3833,
    kSignalExternalSpectatorSessionJoin = 0x3834,
    kRequestExternalSpectatorJoin = 0x3835, // i
    kExternalSpectatorJoinFailed = 0x3836,
    kExternalSpectatorJoinSucceeded = 0x3837, // i
    kLocalGamerJoingingSpectatorSession = 0x3838,
    kSetSpectatorToFollow = 0x3839,         // i
    kSetSpectatorPlayerSides = 0x383A,
    kSpectatorCutOff = 0x383B,
    kStateTimeOut = 0x383C,
    kNetRebroadcast_ii = 0x383D,            // iii
    kEnableRemotePlyrPosUpdate = 0x383E,
    kDisableRemotePlyrPosUpdate = 0x383F,
    kUserReplayEnabled = 0x3840,
    kGamerAdded = 0x3841,                   // ii
    kStartLobbyCountdown = 0x3842,          // f
    kCancelLobbyCountdown = 0x3843,
    kStartCharging = 0x3844,
    kNotifyEmoteReplayBehavior = 0x3845,    // iii
    kNotifyEmoteReplayBehaviorAcked = 0x3846,
    kNotifyEmoteReplayBehaviorReceived = 0x3847,
    kSpecHostExitingPostPointCS = 0x3848,
    kTerminateRally = 0x3849,
    kLocalPlayerMoved = 0x384A,
    kLocalPlayerStopped = 0x384B,
    kSwingStartMessageLost = 0x384C,
};
}  // namespace msgNet

/** Table @ 0x825C4B78 */
namespace msgIntensity {
enum : uint16_t {
    kServiceAce = 0x4001,
    kReturnNet = 0x4002,
    kReturnOut = 0x4003,
    kHitNetRet = 0x4004,
    kHitNetNoRet = 0x4005,
    kPointScored = 0x4006,
    kGamePoint = 0x4007,
    kDeuce = 0x4008,
    kServeLet = 0x4009,
    kServeFault = 0x400A,
    kFarShot = 0x400B,
    kExtremeAngle = 0x400C,
    kExtremeAngleMiss = 0x400D,
    kExtremeAngleRet = 0x400E,
    kEndOfTable = 0x400F,
    kSideOfTable = 0x4010,
    kEndOfTableGraze = 0x4011,
    kSideOfTableGraze = 0x4012,
    kEdgeOfTableMiss = 0x4013,
    kEdgeOfTableRet = 0x4014,
    kRallyThreshold = 0x4015,
    kRallyOffset = 0x4016,
    kDoubleBounce = 0x4017,
    kFocusShot = 0x4018,
    kFocusShotLanded = 0x4019,
    kFocusShotMissed = 0x401A,
    kLungeShotMiss = 0x401B,
    kLungeShotHit = 0x401C,
    kFarLungeShotMiss = 0x401D,
    kFarLungeShotHit = 0x401E,
    kWhiffer = 0x401F,
    kLobApex = 0x4020,
    kBallHitPlayer = 0x4021,
    kSlamShot = 0x4022,
    kSlamShotLanded = 0x4023,
    kSlamShotMissed = 0x4024,
    kSoftShot = 0x4025,
    kSoftShotLanded = 0x4026,
    kSoftShotMissed = 0x4027,
    kShowReplay = 0x4028,
    kShowCutscene = 0x4029,
    kShowMiniEmote = 0x402A,
    kDeepRallyThresholdReached = 0x402B,
    kDeepRallyBeginDescent = 0x402C,
    kDeepRallyEndDescent = 0x402D,
    kDeepRallyEnd = 0x402E,
    kRallyMusicThresholdReached = 0x402F,
};
}  // namespace msgIntensity

/** Table @ 0x825C5218 */
namespace msgInline {
enum : uint16_t {
    kEnterFocusShot = 0x4801,
    kExitFocusShot = 0x4802,
    kEnterLunge = 0x4803,
    kExitLunge = 0x4804,
    kEnterMiniEmote = 0x4805,               // counts one more play of the clip after a point
    kExitMiniEmote = 0x4806,
    kEnterMiss = 0x4807,
    kExitMiss = 0x4808,
    kEnterMissFar = 0x4809,
    kExitMissFar = 0x480A,
    kEnterNetGlance = 0x480B,
    kExitNetGlance = 0x480C,
    kEnterNetStop = 0x480D,
    kExitNetStop = 0x480E,
    kEnterOut = 0x480F,
    kExitOut = 0x4810,
    kEnterServe = 0x4811,
    kExitServe = 0x4812,
    kEnterServeReady = 0x4813,
    kExitServeReady = 0x4814,
    kEnterTableEdge = 0x4815,
    kExitTableEdge = 0x4816,
    kEnvelopeStart = 0x4817,
    kEnvelopeStop = 0x4818,
    kEnvelopeAborted = 0x4819,
    kEnvelopeCutIn = 0x481A,
    kEnvelopeCutOut = 0x481B,
    kEnvelopeTransitionInStart = 0x481C,
    kEnvelopeTransitionInStop = 0x481D,
    kEnvelopeTransitionOutStart = 0x481E,
    kEnvelopeTransitionOutStop = 0x481F,
    kEnvelopeEvent = 0x4820,
    kSwingMissAndFall = 0x4821,
};
}  // namespace msgInline

/** Table @ 0x825C51B0 */
namespace msgTraining {
enum : uint16_t {
    kEnterTrainingMode = 0x5001,
    kExitTrainingMode = 0x5002,
    kStartDrill = 0x5003,
    kEndDrill = 0x5004,
    kStartTry = 0x5005,
    kDrillSuccessful = 0x5006,
    kDrillFailed = 0x5007,
    kTrySuccessful = 0x5008,                // i
    kTryFailed = 0x5009,
    kRankIncreased = 0x500A,                // i
    kHigherRank = 0x500B,
    kRestartDrill = 0x500C,
    kClearRestartDrill = 0x500D,
};
}  // namespace msgTraining

/** Table @ 0x825C4CF0 */
namespace msgFace {
enum : uint16_t {
    kSoftshot = 0x5801,
    kItz = 0x5802,
    kPush = 0x5803,
    kJit = 0x5804,
    kOtt = 0x5805,
    kLunge = 0x5806,
    kLungeFar = 0x5807,
    kSlam = 0x5808,
    kScoop = 0x5809,
    kSot = 0x580A,
    kHit = 0x580B,
    kAbort = 0x580C,
    kMiss = 0x580D,
    kFaceDone = 0x580E,
    kFaceAlmostDone = 0x580F,
    kSwingAnimStart = 0x5810,               // s  name of the clip
    kEmoteAnimStart = 0x5811,               // is  the flags of the emote (1 = speech without reverb) and the name of the clip
    kServeAnimStart = 0x5812,               // s  name of the clip
    kEndOfPointStart = 0x5813,              // is
};
}  // namespace msgFace
