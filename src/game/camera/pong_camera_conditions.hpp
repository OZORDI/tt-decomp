/**
 * pong_camera_conditions.hpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The named conditions that camera scripts test against the match event timeline.
 *
 * Names come from the strings registered beside each function by 0x821F9EA8,
 * 0x821FD648, 0x822024A0 and 0x82206D60 ("WindowScoreA" / "MatchWindowScoreA").
 * Where only the bare condition name is registered, the "Match" prefix is added.
 *
 * Naming scheme:
 *   MatchX        the event lies inside [query.time, query.time + query.window)
 *   MatchWindowX  the event lies between query.time and the look-ahead limit
 *   ...A / ...B   restricted to player A (0) or player B (1)
 *   ...PZ / ...NZ restricted to the +Z (0) or -Z (1) end of the table
 */
#pragma once

#include "gd_timeline.hpp"

// All conditions share this signature so they can be registered in one table.
// `param` and `tolerance` are script arguments that most conditions ignore.
using CameraConditionFn = bool(EventQuery* query, gdTimeline* timeline, float param, float tolerance);

// Serves, lets and paddle hits
CameraConditionFn MatchService;                                  // @ 0x821F3780
CameraConditionFn MatchServeHit;                                 // @ 0x821F3800
CameraConditionFn MatchServeHitA;                                // @ 0x821F3850
CameraConditionFn MatchServeHitB;                                // @ 0x821F38B0
CameraConditionFn MatchWindowServeHit;                           // @ 0x821F3910
CameraConditionFn MatchWindowServeHitA;                          // @ 0x821F3948
CameraConditionFn MatchWindowServeHitB;                          // @ 0x821F3980
CameraConditionFn MatchLetA;                                     // @ 0x821F39B8
CameraConditionFn MatchLetB;                                     // @ 0x821F3A18
CameraConditionFn MatchPaddleHit;                                // @ 0x821F3A78
CameraConditionFn MatchPaddleHitA;                               // @ 0x821F3AC8
CameraConditionFn MatchPaddleHitB;                               // @ 0x821F3B28
CameraConditionFn MatchWindowPaddleHit;                          // @ 0x821F3B88
CameraConditionFn MatchWindowPaddleHitA;                         // @ 0x821F3BC0
CameraConditionFn MatchWindowPaddleHitB;                         // @ 0x821F3BF8
CameraConditionFn MatchPaddleHitDisplaced;                       // @ 0x821F3C30
CameraConditionFn MatchPaddleHitDisplacedA;                      // @ 0x821F3D08
CameraConditionFn MatchPaddleHitDisplacedB;                      // @ 0x821F3DF0

// Points
CameraConditionFn MatchWindowPaddleHitThenScore;                 // @ 0x821F4000
CameraConditionFn MatchPaddleHitThenScoreA;                      // @ 0x821F4080
CameraConditionFn MatchPaddleHitThenScoreB;                      // @ 0x821F4180
CameraConditionFn MatchWindowPaddleHitThenScoreA;                // @ 0x821F4280
CameraConditionFn MatchWindowPaddleHitThenScoreB;                // @ 0x821F43A8
CameraConditionFn MatchScore;                                    // @ 0x821F44D0
CameraConditionFn MatchScoreA;                                   // @ 0x821F4520
CameraConditionFn MatchScoreB;                                   // @ 0x821F4580
CameraConditionFn MatchWindowScore;                              // @ 0x821F45E0
CameraConditionFn MatchWindowScoreA;                             // @ 0x821F4618
CameraConditionFn MatchWindowScoreB;                             // @ 0x821F4650
CameraConditionFn MatchWindowScoreNotMiss;                       // @ 0x821F4688
CameraConditionFn MatchWindowScoreBNotMissA;                     // @ 0x821F46F8
CameraConditionFn MatchWindowScoreANotMissB;                     // @ 0x821F4768
CameraConditionFn MatchWindowMissOrScoreNotReturnOut;            // @ 0x821F47D8
CameraConditionFn MatchMiss;                                     // @ 0x821F4850
CameraConditionFn MatchMissA;                                    // @ 0x821F48A0
CameraConditionFn MatchMissB;                                    // @ 0x821F4900
CameraConditionFn MatchWindowMiss;                               // @ 0x821F4960
CameraConditionFn MatchWindowMissA;                              // @ 0x821F4998
CameraConditionFn MatchWindowMissB;                              // @ 0x821F49D0
CameraConditionFn MatchEndOfPointA;                              // @ 0x821F4FB0
CameraConditionFn MatchEndOfPointB;                              // @ 0x821F5010
CameraConditionFn MatchWindowEndOfPointA;                        // @ 0x821F5070
CameraConditionFn MatchWindowEndOfPointB;                        // @ 0x821F50A8

// Returns out
CameraConditionFn MatchReturnOut;                                // @ 0x821F4A08
CameraConditionFn MatchReturnOutSideNearPZ;                      // @ 0x821F4A58
CameraConditionFn MatchReturnOutSideNearNZ;                      // @ 0x821F4AD8
CameraConditionFn MatchReturnOutSideFarPZ;                       // @ 0x821F4B50
CameraConditionFn MatchReturnOutSideFarNZ;                       // @ 0x821F4BC8
CameraConditionFn MatchWindowReturnOut;                          // @ 0x821F4C40
CameraConditionFn MatchWindowReturnOutSideNearPZ;                // @ 0x821F4C78
CameraConditionFn MatchWindowReturnOutSideNearNZ;                // @ 0x821F4D48
CameraConditionFn MatchWindowReturnOutSideFarPZ;                 // @ 0x821F4E18
CameraConditionFn MatchWindowReturnOutSideFarNZ;                 // @ 0x821F4EE8

// Net, player and table collisions
CameraConditionFn MatchWindowPlayerCollide;                      // @ 0x821F50E0
CameraConditionFn MatchWindowPlayerCollideA;                     // @ 0x821F5118
CameraConditionFn MatchWindowPlayerCollideB;                     // @ 0x821F5150
CameraConditionFn MatchWindowNetCollideReboundA;                 // @ 0x821F5188
CameraConditionFn MatchWindowNetCollideReboundB;                 // @ 0x821F5248
CameraConditionFn MatchWindowNetCollideRebound;                  // @ 0x821F5308
CameraConditionFn MatchWindowNetCollideOver;                     // @ 0x821F53B8
CameraConditionFn MatchTableEndHitPZ_A;                          // @ 0x821F5468
CameraConditionFn MatchTableEndHitPZ_B;                          // @ 0x821F54D0
CameraConditionFn MatchTableEndHitNZ_A;                          // @ 0x821F5538
CameraConditionFn MatchTableEndHitNZ_B;                          // @ 0x821F55A0
CameraConditionFn MatchWindowTableEndHitPZ_A;                    // @ 0x821F5608
CameraConditionFn MatchWindowTableEndHitPZ_B;                    // @ 0x821F56C8
CameraConditionFn MatchWindowTableEndHitNZ_A;                    // @ 0x821F5788
CameraConditionFn MatchWindowTableEndHitNZ_B;                    // @ 0x821F5848
CameraConditionFn MatchTableSideHitNearPZ_A;                     // @ 0x821F5900
CameraConditionFn MatchTableSideHitNearPZ_B;                     // @ 0x821F5988
CameraConditionFn MatchTableSideHitNearNZ_A;                     // @ 0x821F5A10
CameraConditionFn MatchTableSideHitNearNZ_B;                     // @ 0x821F5A98
CameraConditionFn MatchTableSideHitFarPZ_A;                      // @ 0x821F5B20
CameraConditionFn MatchTableSideHitFarPZ_B;                      // @ 0x821F5BA8
CameraConditionFn MatchTableSideHitFarNZ_A;                      // @ 0x821F5C30
CameraConditionFn MatchTableSideHitFarNZ_B;                      // @ 0x821F5CB8
CameraConditionFn MatchWindowTableSideHitNearPZ_A;               // @ 0x821F5D38
CameraConditionFn MatchWindowTableSideHitNearPZ_B;               // @ 0x821F5E18
CameraConditionFn MatchWindowTableSideHitNearNZ_A;               // @ 0x821F5EF8
CameraConditionFn MatchWindowTableSideHitNearNZ_B;               // @ 0x821F5FD8
CameraConditionFn MatchWindowTableSideHitFarPZ_A;                // @ 0x821F60B0
CameraConditionFn MatchWindowTableSideHitFarPZ_B;                // @ 0x821F6188
CameraConditionFn MatchWindowTableSideHitFarNZ_A;                // @ 0x821F6260
CameraConditionFn MatchWindowTableSideHitFarNZ_B;                // @ 0x821F6338

// Shot types
CameraConditionFn MatchLungeForehandA;                           // @ 0x821F6410
CameraConditionFn MatchLungeForehandB;                           // @ 0x821F6478
CameraConditionFn MatchLungeBackhandA;                           // @ 0x821F64E8
CameraConditionFn MatchLungeBackhandB;                           // @ 0x821F6558
CameraConditionFn MatchLungeForehand;                            // @ 0x821F65C0
CameraConditionFn MatchLungeBackhand;                            // @ 0x821F6620
CameraConditionFn MatchLunge;                                    // @ 0x821F6680
CameraConditionFn MatchJustInTime;                               // @ 0x821F66D0
CameraConditionFn MatchOverTheTable;                             // @ 0x821F6720
CameraConditionFn MatchOverTheTableForehand;                     // @ 0x821F6770
CameraConditionFn MatchOverTheTableBackhand;                     // @ 0x821F67D0
CameraConditionFn MatchFocusShot;                                // @ 0x821F6830
CameraConditionFn MatchSlam;                                     // @ 0x821F6880
CameraConditionFn MatchSlamA;                                    // @ 0x821F68D0
CameraConditionFn MatchSlamB;                                    // @ 0x821F6930
CameraConditionFn SlamThenScore;                                 // @ 0x821F6990
CameraConditionFn SlamThenScoreA;                                // @ 0x821F6A20
CameraConditionFn SlamThenScoreB;                                // @ 0x821F6AB0
CameraConditionFn MatchWindowSlam;                               // @ 0x821F6B40
CameraConditionFn MatchWindowSlamA;                              // @ 0x821F6B78
CameraConditionFn MatchWindowSlamB;                              // @ 0x821F6BB0
CameraConditionFn MatchWindowFocusWinPointA;                     // @ 0x821F6D00
CameraConditionFn MatchWindowFocusWinPointB;                     // @ 0x821F6DE0
CameraConditionFn MatchWindowFocusMissA;                         // @ 0x821F6EC0
CameraConditionFn MatchWindowFocusMissB;                         // @ 0x821F6FA8
CameraConditionFn MatchWindowLungeWinPointA;                     // @ 0x821F7090
CameraConditionFn MatchWindowLungeWinPointB;                     // @ 0x821F7170
CameraConditionFn MatchWindowLungeMissA;                         // @ 0x821F7250
CameraConditionFn MatchWindowLungeMissB;                         // @ 0x821F7338
CameraConditionFn MatchPopFlyA;                                  // @ 0x821F7420
CameraConditionFn MatchPopFlyB;                                  // @ 0x821F7480
CameraConditionFn MatchWindowPopFlyA;                            // @ 0x821F74E0
CameraConditionFn MatchWindowPopFlyB;                            // @ 0x821F7518

// These are always met.
CameraConditionFn Wildcard;                                      // @ 0x8210CBD0
CameraConditionFn Try;                                           // @ 0x8210CBD0

// Shot masks and view-frustum flags
CameraConditionFn MatchSelectCCW;                                // @ 0x821F3700
CameraConditionFn MatchSelectCW;                                 // @ 0x821F3740
CameraConditionFn MatchJustInTimeMaskA;                          // @ 0x821F6BE8
CameraConditionFn MatchJustInTimeMaskB;                          // @ 0x821F6C20
CameraConditionFn MatchOverTheTableMaskA;                        // @ 0x821F6C58
CameraConditionFn MatchFocusShotMaskA;                           // @ 0x821F6C90
CameraConditionFn MatchFocusShotMaskB;                           // @ 0x821F6CC8
// These are never met.
CameraConditionFn MatchOverTheTableMaskB;                        // @ 0x8210CAF8
CameraConditionFn MatchLungeForehandMaskA;                       // @ 0x8210CAF8
CameraConditionFn MatchLungeForehandMaskB;                       // @ 0x8210CAF8
CameraConditionFn MatchLungeBackhandMaskA;                       // @ 0x8210CAF8
CameraConditionFn MatchLungeBackhandMaskB;                       // @ 0x8210CAF8
CameraConditionFn MatchPOI_PPBA_EnteringViewFrustum;             // @ 0x821F98A8
CameraConditionFn MatchPOI_PPBB_EnteringViewFrustum;             // @ 0x821F98B8
CameraConditionFn MatchPOI_PPB_EnteringViewFrustum;              // @ 0x821F98C8
CameraConditionFn MatchPOI_PPBA_ExitingViewFrustum;              // @ 0x821F98D8
CameraConditionFn MatchPOI_PPBB_ExitingViewFrustum;              // @ 0x821F98F0
CameraConditionFn MatchPOI_PPB_ExitingViewFrustum;               // @ 0x821F9908

// Timers
CameraConditionFn MatchTimer;                                    // @ 0x821F7550
CameraConditionFn MatchTimerPointFiveSec;                        // @ 0x821F7588
CameraConditionFn MatchTimerPointThreeSevenFiveSec;              // @ 0x821F75C8
CameraConditionFn MatchTimerPointSevenFiveSec;                   // @ 0x821F7608
CameraConditionFn MatchTimerOneSec;                              // @ 0x821F7648
CameraConditionFn MatchTimerTwoSec;                              // @ 0x821F7688
CameraConditionFn MatchOnceTimerPointTwoFiveSec;                 // @ 0x821F76C8
CameraConditionFn MatchOnceTimerPointThreeSevenFiveSec;          // @ 0x821F7738
CameraConditionFn MatchOnceTimerPointFiveSec;                    // @ 0x821F77A8

// Rally hit counter
CameraConditionFn MatchCounterOneHits;                           // @ 0x821F7DF8
CameraConditionFn MatchCounterTwoHits;                           // @ 0x821F7E00
CameraConditionFn MatchCounterThreeHits;                         // @ 0x821F7E08
CameraConditionFn MatchCounterFourHits;                          // @ 0x821F7E10
CameraConditionFn MatchCounterFiveHits;                          // @ 0x821F7E18
CameraConditionFn MatchCounterSixHits;                           // @ 0x821F7E20

// Points of interest
CameraConditionFn MatchInterestRally;                            // @ 0x821F80E0
CameraConditionFn MatchWindowInterestConclude;                   // @ 0x821F8250
CameraConditionFn MatchNotAlmostInterestRallyA;                  // @ 0x821F8498
CameraConditionFn MatchNotAlmostInterestRallyB;                  // @ 0x821F85D8
CameraConditionFn MatchNotAlmostInterestRally;                   // @ 0x821F8718
CameraConditionFn MatchNotAlmostInterestConcludeExcludeScore;    // @ 0x821F8960
CameraConditionFn MatchNotAlmostInterestConcludeA;               // @ 0x821F8C98
CameraConditionFn MatchNotAlmostInterestConcludeB;               // @ 0x821F8F88
CameraConditionFn MatchNotAlmostInterestConclude;                // @ 0x821F9278
CameraConditionFn MatchAlmostWayLowA;                            // @ 0x821F9648
CameraConditionFn MatchAlmostWayLowB;                            // @ 0x821F96E0
CameraConditionFn MatchAlmostFarApartA;                          // @ 0x821F9778
CameraConditionFn MatchAlmostFarApartB;                          // @ 0x821F9810

// Choice of the camera graph: the node that was picked
CameraConditionFn MatchChoiceOne;                                // @ 0x821F7E28
CameraConditionFn MatchChoiceTwo;                                // @ 0x821F7E40
CameraConditionFn MatchChoiceThree;                              // @ 0x821F7E60
CameraConditionFn MatchChoiceFour;                               // @ 0x821F7E80
CameraConditionFn MatchChoiceFive;                               // @ 0x821F7EA0
CameraConditionFn MatchChoiceSix;                                // @ 0x821F7EC0
CameraConditionFn MatchChoiceSeven;                              // @ 0x821F7EE0
CameraConditionFn MatchChoiceEight;                              // @ 0x821F7F00
CameraConditionFn MatchChoiceNine;                               // @ 0x821F7F20
CameraConditionFn MatchChoiceTen;                                // @ 0x821F7F40
CameraConditionFn MatchChoiceEleven;                             // @ 0x821F7F60
CameraConditionFn MatchChoiceTwelve;                             // @ 0x821F7F80
CameraConditionFn MatchChoiceThirteen;                           // @ 0x821F7FA0
CameraConditionFn MatchChoiceFourteen;                           // @ 0x821F7FC0
CameraConditionFn MatchChoiceFifteen;                            // @ 0x821F7FE0
CameraConditionFn MatchChoiceSixteen;                            // @ 0x821F8000
CameraConditionFn MatchChoiceSeventeen;                          // @ 0x821F8020
CameraConditionFn MatchChoiceEighteen;                           // @ 0x821F8040
CameraConditionFn MatchChoiceNineteen;                           // @ 0x821F8060
CameraConditionFn MatchChoiceTwenty;                             // @ 0x821F8080
CameraConditionFn MatchChoiceTwentyOne;                          // @ 0x821F80A0
CameraConditionFn MatchChoiceTwentyTwo;                          // @ 0x821F80C0

// Counts a paddle hit by either player inside the query window. @ 0x821F7818
void UpdatePaddleHitCount(const EventQuery* query);

// Records which shot types lead up to the coming point. @ 0x821F78D8
void UpdateShotMasks(const EventQuery* query);

extern int32_t g_cameraState;  // @ 0x825C5EB8  the picked node of the state that is looked at
extern float g_cameraCounterLimit;  // @ 0x825C5EBC  no code writes this; initially 99999
extern float g_cameraTimeLimit;  // @ 0x825C5EC0  look-ahead limit; 99999 = none
extern float g_cameraTransitionTime;  // @ 0x826064BC  clock value at the last transition
extern int32_t g_cameraOnceTimerState;  // @ 0x826064C0  2 disables the once-timers
extern int32_t g_cameraHitCount;  // @ 0x826064C4  paddle hits since the last transition
extern float g_cameraBallSpeedScale;  // @ 0x826064C8  divisor for the ball's z travel
extern uint8_t g_swapNearFar;  // @ 0x826064CC  swaps the near/far sides
extern uint8_t g_isPreviousCameraRequested;  // @ 0x826064CD  set by a button during a replay
extern uint8_t g_isNextCameraRequested;  // @ 0x826064CE
extern uint32_t g_cameraShotMasks;  // @ 0x826064D0
extern float g_cameraBallPosPrev[4];  // @ 0x82619AD0
extern float g_cameraBallPos[4];  // @ 0x82619AE0
extern uint8_t g_poiInFrustumPPBB;  // @ 0x825EDD3E
extern uint8_t g_poiInFrustumPPB;  // @ 0x825EDD3F
extern uint8_t g_poiInFrustumPPBA;  // @ 0x825EE294
