/**
 * gd_pattern_bank.cpp — The event patterns that camera transitions can name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names come from the binary and list the conditions of each pattern. Where a pattern does not test what its
 * name says (the lunge masks, OverTheTableMaskB), the original has a function there that always returns false.
 */

#include "gd_pattern_set.hpp"

#include <initializer_list>

#include "pong_camera_conditions.hpp"

namespace {

// Shares its code with every other function that returns true. @ 0x8210CBD0
bool MatchAlways(EventQuery* /*query*/, gdTimeline* /*timeline*/, float /*param*/, float /*tolerance*/) { return true; }

// Shares its code with every other function that returns false. @ 0x8210CAF8
bool MatchNever(EventQuery* /*query*/, gdTimeline* /*timeline*/, float /*param*/, float /*tolerance*/) { return false; }

constexpr bool kAll = true;   // the conditions have to be met one after the other
constexpr bool kAny = false;  // the first condition that is met is enough

void AddPattern(gdPatternBank* pBank, const char* pName, bool needsAll,
                std::initializer_list<CameraConditionFn*> conditions,
                gdPatternSet::ViewEvent viewEvent = gdPatternSet::kNoViewEvent) {
    gdPatternSet* const pSet = pBank->AddPatternSet(pName, 0.0f, needsAll, viewEvent);
    for (CameraConditionFn* const pCondition : conditions) {
        pSet->AddCondition(MakePatternCondition(pCondition));
    }
}

}  // namespace

/** AddPointPatterns @ 0x821F9EA8 | size: 0x37A0 — Serves, scores, misses, returns out and paddle hits. */
void AddPointPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "Service", kAny, {MatchService, MatchAlways});
    AddPattern(pBank, "ServeHit", kAny, {MatchServeHit});
    AddPattern(pBank, "ServeHitA", kAny, {MatchServeHitA});
    AddPattern(pBank, "ServeHitB", kAny, {MatchServeHitB});
    AddPattern(pBank, "WindowServeHit", kAny, {MatchWindowServeHit});
    AddPattern(pBank, "WindowServeHitA", kAny, {MatchWindowServeHitA});
    AddPattern(pBank, "WindowServeHitB", kAny, {MatchWindowServeHitB});
    AddPattern(pBank, "EndOfPointA", kAny, {MatchEndOfPointA});
    AddPattern(pBank, "EndOfPointB", kAny, {MatchEndOfPointB});
    AddPattern(pBank, "WindowEndOfPointA", kAny, {MatchWindowEndOfPointA});
    AddPattern(pBank, "WindowEndOfPointB", kAny, {MatchWindowEndOfPointB});
    AddPattern(pBank, "WindowPaddleHitThenScore", kAny, {MatchWindowPaddleHitThenScore});
    AddPattern(pBank, "WindowPaddleHitThenScoreA", kAny, {MatchWindowPaddleHitThenScoreA});
    AddPattern(pBank, "WindowPaddleHitThenScoreB", kAny, {MatchWindowPaddleHitThenScoreB});
    AddPattern(pBank, "PaddleHitThenScoreA_NotAlmostInterestConclude", kAll,
               {MatchPaddleHitThenScoreA, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "PaddleHitThenScoreB_NotAlmostInterestConclude", kAll,
               {MatchPaddleHitThenScoreB, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "WindowPaddleHitThenScore_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowPaddleHitThenScore, MatchTimerPointFiveSec, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "WindowPaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowPaddleHitThenScoreA, MatchTimerPointFiveSec, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "WindowPaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowPaddleHitThenScoreB, MatchTimerPointFiveSec, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "WindowPaddleHitThenScore_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPaddleHitThenScore, MatchTimerPointThreeSevenFiveSec,
                MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "WindowPaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPaddleHitThenScoreA, MatchTimerPointThreeSevenFiveSec,
                MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "WindowPaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPaddleHitThenScoreB, MatchTimerPointThreeSevenFiveSec,
                MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "PaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchPaddleHitThenScoreA, MatchTimerPointFiveSec, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "PaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchPaddleHitThenScoreB, MatchTimerPointFiveSec, MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "PaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchPaddleHitThenScoreA, MatchTimerPointThreeSevenFiveSec,
                MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "PaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchPaddleHitThenScoreB, MatchTimerPointThreeSevenFiveSec,
                MatchNotAlmostInterestConcludeExcludeScore});
    AddPattern(pBank, "Score", kAny, {MatchAnyScore});
    AddPattern(pBank, "ScoreA", kAny, {MatchScoreA});
    AddPattern(pBank, "ScoreB", kAny, {MatchScoreB});
    AddPattern(pBank, "WindowScore", kAny, {MatchWindowScore});
    AddPattern(pBank, "WindowScoreA", kAny, {MatchWindowScoreA});
    AddPattern(pBank, "WindowScoreB", kAny, {MatchWindowScoreB});
    AddPattern(pBank, "WindowScoreNotMiss", kAny, {MatchWindowScoreNotMiss});
    AddPattern(pBank, "WindowScoreBNotMissA", kAny, {MatchWindowScoreBNotMissA});
    AddPattern(pBank, "WindowScoreANotMissB", kAny, {MatchWindowScoreANotMissB});
    AddPattern(pBank, "WindowMissOrScoreNotReturnOut", kAny, {MatchWindowMissOrScoreNotReturnOut});
    AddPattern(pBank, "Miss", kAny, {MatchMiss});
    AddPattern(pBank, "MissA", kAny, {MatchMissA});
    AddPattern(pBank, "MissB", kAny, {MatchMissB});
    AddPattern(pBank, "WindowMiss", kAny, {MatchWindowMiss});
    AddPattern(pBank, "WindowMissA", kAny, {MatchWindowMissA});
    AddPattern(pBank, "WindowMissB", kAny, {MatchWindowMissB});
    AddPattern(pBank, "WindowMissOrScore", kAny, {MatchWindowMiss, MatchWindowScore});
    AddPattern(pBank, "WindowMissAOrScoreB", kAny, {MatchWindowMissA, MatchWindowScoreB});
    AddPattern(pBank, "WindowMissBOrScoreA", kAny, {MatchWindowMissB, MatchWindowScoreA});
    AddPattern(pBank, "ReturnOut", kAny, {MatchReturnOut});
    AddPattern(pBank, "ReturnOutSideNearPZ", kAny, {MatchReturnOutSideNearPZ});
    AddPattern(pBank, "ReturnOutSideNearNZ", kAny, {MatchReturnOutSideNearNZ});
    AddPattern(pBank, "ReturnOutSideFarPZ", kAny, {MatchReturnOutSideFarPZ});
    AddPattern(pBank, "ReturnOutSideFarNZ", kAny, {MatchReturnOutSideFarNZ});
    AddPattern(pBank, "WindowReturnOut", kAny, {MatchWindowReturnOut});
    AddPattern(pBank, "WindowReturnOutSideNearPZ", kAny, {MatchWindowReturnOutSideNearPZ});
    AddPattern(pBank, "WindowReturnOutSideNearNZ", kAny, {MatchWindowReturnOutSideNearNZ});
    AddPattern(pBank, "WindowReturnOutSideFarPZ", kAny, {MatchWindowReturnOutSideFarPZ});
    AddPattern(pBank, "WindowReturnOutSideFarNZ", kAny, {MatchWindowReturnOutSideFarNZ});
    AddPattern(pBank, "WindowInterestConclude_TimerPointFiveSec", kAll,
               {MatchTimerPointFiveSec, MatchWindowInterestConclude});
    AddPattern(pBank, "WindowInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchTimerPointThreeSevenFiveSec, MatchWindowInterestConclude});
    AddPattern(pBank, "LetA", kAny, {MatchLetA});
    AddPattern(pBank, "LetB", kAny, {MatchLetB});
    AddPattern(pBank, "PaddleHit", kAny, {MatchPaddleHit});
    AddPattern(pBank, "PaddleHitA", kAny, {MatchPaddleHitA});
    AddPattern(pBank, "PaddleHitB", kAny, {MatchPaddleHitB});
    AddPattern(pBank, "PaddleHitDisplaced", kAny, {MatchPaddleHitDisplaced});
    AddPattern(pBank, "PaddleHitDisplacedA", kAny, {MatchPaddleHitDisplacedA});
    AddPattern(pBank, "PaddleHitDisplacedB", kAny, {MatchPaddleHitDisplacedB});
    AddPattern(pBank, "WindowPaddleHit", kAny, {MatchWindowPaddleHit});
    AddPattern(pBank, "WindowPaddleHitA", kAny, {MatchWindowPaddleHitA});
    AddPattern(pBank, "WindowPaddleHitB", kAny, {MatchWindowPaddleHitB});
    AddPattern(pBank, "PaddleHitA_Timer", kAll, {MatchTimer, MatchPaddleHitA});
    AddPattern(pBank, "PaddleHitA_TimerPointFiveSec", kAll, {MatchTimerPointFiveSec, MatchPaddleHitA});
    AddPattern(pBank, "PaddleHitA_TimerPointSevenFiveSec", kAll, {MatchTimerPointSevenFiveSec, MatchPaddleHitA});
    AddPattern(pBank, "PaddleHitA_TimerOneSec", kAll, {MatchTimerOneSec, MatchPaddleHitA});
    AddPattern(pBank, "PaddleHitB_Timer", kAll, {MatchTimer, MatchPaddleHitB});
    AddPattern(pBank, "PaddleHitB_TimerPointFiveSec", kAll, {MatchTimerPointFiveSec, MatchPaddleHitB});
    AddPattern(pBank, "PaddleHitB_TimerPointSevenFiveSec", kAll, {MatchTimerPointSevenFiveSec, MatchPaddleHitB});
    AddPattern(pBank, "PaddleHitB_TimerOneSec", kAll, {MatchTimerOneSec, MatchPaddleHitB});
    AddPattern(pBank, "WindowPaddleHitA_Timer", kAll, {MatchTimer, MatchWindowPaddleHitA});
    AddPattern(pBank, "WindowPaddleHitA_TimerPointFiveSec", kAll, {MatchTimerPointFiveSec, MatchWindowPaddleHitA});
    AddPattern(pBank, "WindowPaddleHitA_TimerPointSevenFiveSec", kAll,
               {MatchTimerPointSevenFiveSec, MatchWindowPaddleHitA});
    AddPattern(pBank, "WindowPaddleHitA_TimerOneSec", kAll, {MatchTimerOneSec, MatchWindowPaddleHitA});
    AddPattern(pBank, "WindowPaddleHitB_Timer", kAll, {MatchTimer, MatchWindowPaddleHitB});
    AddPattern(pBank, "WindowPaddleHitB_TimerPointFiveSec", kAll, {MatchTimerPointFiveSec, MatchWindowPaddleHitB});
    AddPattern(pBank, "WindowPaddleHitB_TimerPointSevenFiveSec", kAll,
               {MatchTimerPointSevenFiveSec, MatchWindowPaddleHitB});
    AddPattern(pBank, "WindowPaddleHitB_TimerOneSec", kAll, {MatchTimerOneSec, MatchWindowPaddleHitB});
    AddPattern(pBank, "PaddleHitA_AlmostWayLowB", kAll, {MatchPaddleHitA, MatchAlmostWayLowB});
    AddPattern(pBank, "PaddleHitB_AlmostWayLowA", kAll, {MatchPaddleHitB, MatchAlmostWayLowA});
    AddPattern(pBank, "PaddleHitA_AlmostFarApartB", kAll, {MatchPaddleHitA, MatchAlmostFarApartB});
    AddPattern(pBank, "PaddleHitB_AlmostFarApartA", kAll, {MatchPaddleHitB, MatchAlmostFarApartA});
    AddPattern(pBank, "PaddleHitA_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestConclude, MatchNotAlmostInterestRally, MatchPaddleHitA});
    AddPattern(pBank, "PaddleHitB_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestConclude, MatchNotAlmostInterestRally, MatchPaddleHitB});
}

/** AddShotPatterns @ 0x821FD648 | size: 0x4E58 — Shot types, table edge hits, collisions and points of interest. */
void AddShotPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "Slam", kAny, {MatchSlam});
    AddPattern(pBank, "SlamA", kAny, {MatchSlamA});
    AddPattern(pBank, "SlamB", kAny, {MatchSlamB});
    AddPattern(pBank, "Slam_Timer", kAll, {MatchTimer, MatchSlam});
    AddPattern(pBank, "SlamA_Timer", kAll, {MatchTimer, MatchSlamA});
    AddPattern(pBank, "SlamB_Timer", kAll, {MatchTimer, MatchSlamB});
    AddPattern(pBank, "WindowSlam", kAny, {MatchWindowSlam});
    AddPattern(pBank, "WindowSlamA", kAny, {MatchWindowSlamA});
    AddPattern(pBank, "WindowSlamB", kAny, {MatchWindowSlamB});
    AddPattern(pBank, "WindowSlam_Timer", kAll, {MatchTimer, MatchWindowSlam});
    AddPattern(pBank, "WindowSlamA_Timer", kAll, {MatchTimer, MatchWindowSlamA});
    AddPattern(pBank, "WindowSlamB_Timer", kAll, {MatchTimer, MatchWindowSlamB});
    AddPattern(pBank, "Lunge", kAny, {MatchLunge});
    AddPattern(pBank, "LungeForehand", kAny, {MatchLungeForehand});
    AddPattern(pBank, "LungeBackhand", kAny, {MatchLungeBackhand});
    AddPattern(pBank, "LungeForehandA", kAny, {MatchLungeForehandA});
    AddPattern(pBank, "LungeForehandB", kAny, {MatchLungeForehandB});
    AddPattern(pBank, "LungeBackhandA", kAny, {MatchLungeBackhandA});
    AddPattern(pBank, "LungeBackhandB", kAny, {MatchLungeBackhandB});
    AddPattern(pBank, "JustInTime", kAny, {MatchJustInTime});
    AddPattern(pBank, "OverTheTable", kAny, {MatchOverTheTable});
    AddPattern(pBank, "OverTheTableForehand", kAny, {MatchOverTheTableForehand});
    AddPattern(pBank, "OverTheTableBackhand", kAny, {MatchOverTheTableBackhand});
    AddPattern(pBank, "FocusShot", kAny, {MatchFocusShot});
    AddPattern(pBank, "PopFlyA", kAny, {MatchPopFlyA});
    AddPattern(pBank, "PopFlyB", kAny, {MatchPopFlyB});
    AddPattern(pBank, "TableEndHitPZ_A", kAny, {MatchTableEndHitPZ_A});
    AddPattern(pBank, "TableEndHitPZ_B", kAny, {MatchTableEndHitPZ_B});
    AddPattern(pBank, "TableEndHitNZ_A", kAny, {MatchTableEndHitNZ_A});
    AddPattern(pBank, "TableEndHitNZ_B", kAny, {MatchTableEndHitNZ_B});
    AddPattern(pBank, "TableSideHitNearPZ_A", kAny, {MatchTableSideHitNearPZ_A});
    AddPattern(pBank, "TableSideHitNearPZ_B", kAny, {MatchTableSideHitNearPZ_B});
    AddPattern(pBank, "TableSideHitNearNZ_A", kAny, {MatchTableSideHitNearNZ_A});
    AddPattern(pBank, "TableSideHitNearNZ_B", kAny, {MatchTableSideHitNearNZ_B});
    AddPattern(pBank, "TableSideHitFarPZ_A", kAny, {MatchTableSideHitFarPZ_A});
    AddPattern(pBank, "TableSideHitFarPZ_B", kAny, {MatchTableSideHitFarPZ_B});
    AddPattern(pBank, "TableSideHitFarNZ_A", kAny, {MatchTableSideHitFarNZ_A});
    AddPattern(pBank, "TableSideHitFarNZ_B", kAny, {MatchTableSideHitFarNZ_B});
    AddPattern(pBank, "PopFlyA_NotAlmostInterestConclude", kAll, {MatchPopFlyA, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "PopFlyB_NotAlmostInterestConclude", kAll, {MatchPopFlyB, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableEndHitPZ_A_NotAlmostInterestConclude", kAll,
               {MatchTableEndHitPZ_A, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableEndHitPZ_B_NotAlmostInterestConclude", kAll,
               {MatchTableEndHitPZ_B, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableEndHitNZ_A_NotAlmostInterestConclude", kAll,
               {MatchTableEndHitNZ_A, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableEndHitNZ_B_NotAlmostInterestConclude", kAll,
               {MatchTableEndHitNZ_B, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitNearPZ_A_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitNearPZ_A, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitNearPZ_B_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitNearPZ_B, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitNearNZ_A_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitNearNZ_A, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitNearNZ_B_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitNearNZ_B, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitFarPZ_A_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitFarPZ_A, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitFarPZ_B_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitFarPZ_B, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitFarNZ_A_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitFarNZ_A, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "TableSideHitFarNZ_B_NotAlmostInterestConclude", kAll,
               {MatchTableSideHitFarNZ_B, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowPopFlyA, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowPopFlyB, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableEndHitPZ_A, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableEndHitPZ_B, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableEndHitNZ_A, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableEndHitNZ_B, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_A, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_B, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_A, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_B, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_A, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_B, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_A, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_B, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPopFlyA, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPopFlyB, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitPZ_A, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitPZ_B, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitNZ_A, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitNZ_B, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_A, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_B, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_A, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_B, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_A, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_B, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_A, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_B, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPopFlyA, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowPopFlyB, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitPZ_A, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitPZ_B, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitNZ_A, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableEndHitNZ_B, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_A, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_B, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_A, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_B, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_A, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_B, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_A, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_B, MatchOnceTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowPopFlyA, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowPopFlyB, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableEndHitPZ_A, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableEndHitPZ_B, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableEndHitNZ_A, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableEndHitNZ_B, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_A, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearPZ_B, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_A, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitNearNZ_B, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_A, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarPZ_B, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_A, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {MatchWindowTableSideHitFarNZ_B, MatchOnceTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "WindowFocusWinPointA", kAny, {MatchWindowFocusWinPointA});
    AddPattern(pBank, "WindowFocusWinPointB", kAny, {MatchWindowFocusWinPointB});
    AddPattern(pBank, "WindowFocusMissA", kAny, {MatchWindowFocusMissA});
    AddPattern(pBank, "WindowFocusMissB", kAny, {MatchWindowFocusMissB});
    AddPattern(pBank, "WindowLungeWinPointA", kAny, {MatchWindowLungeWinPointA});
    AddPattern(pBank, "WindowLungeWinPointB", kAny, {MatchWindowLungeWinPointB});
    AddPattern(pBank, "WindowLungeMissA", kAny, {MatchWindowLungeMissA});
    AddPattern(pBank, "WindowLungeMissB", kAny, {MatchWindowLungeMissB});
    AddPattern(pBank, "WindowNetCollideOver", kAny, {MatchWindowNetCollideOver});
    AddPattern(pBank, "WindowNetCollideRebound", kAny, {MatchWindowNetCollideRebound});
    AddPattern(pBank, "WindowNetCollideReboundA", kAny, {MatchWindowNetCollideReboundA});
    AddPattern(pBank, "WindowNetCollideReboundB", kAny, {MatchWindowNetCollideReboundB});
    AddPattern(pBank, "WindowPlayerCollide", kAny, {MatchWindowPlayerCollide});
    AddPattern(pBank, "WindowPlayerCollideA", kAny, {MatchWindowPlayerCollideA});
    AddPattern(pBank, "WindowPlayerCollideB", kAny, {MatchWindowPlayerCollideB});
    AddPattern(pBank, "InterestRally_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchInterestRally});
    AddPattern(pBank, "WindowInterestConclude", kAny, {MatchWindowInterestConclude});
}

/** AddCounterPatterns @ 0x822024A0 | size: 0x48BC — Timers and the number of hits in the rally. */
void AddCounterPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "Timer", kAny, {MatchTimer});
    AddPattern(pBank, "TimerPointFiveSec", kAny, {MatchTimerPointFiveSec});
    AddPattern(pBank, "TimerPointSevenFiveSec", kAny, {MatchTimerPointSevenFiveSec});
    AddPattern(pBank, "TimerOneSec", kAny, {MatchTimerOneSec});
    AddPattern(pBank, "TimerTwoSec", kAny, {MatchTimerTwoSec});
    AddPattern(pBank, "CounterTwoHits", kAny, {MatchCounterTwoHits});
    AddPattern(pBank, "CounterThreeHits", kAny, {MatchCounterThreeHits});
    AddPattern(pBank, "CounterFourHits", kAny, {MatchCounterFourHits});
    AddPattern(pBank, "CounterFiveHits", kAny, {MatchCounterFiveHits});
    AddPattern(pBank, "CounterSixHits", kAny, {MatchCounterSixHits});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestRally, MatchNotAlmostInterestConclude, MatchCounterOneHits});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestRally, MatchNotAlmostInterestConclude, MatchCounterTwoHits});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestRally, MatchNotAlmostInterestConclude, MatchCounterThreeHits});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestRally, MatchNotAlmostInterestConclude, MatchCounterFourHits});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestRally, MatchNotAlmostInterestConclude, MatchCounterFiveHits});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAny", kAll,
               {MatchNotAlmostInterestRally, MatchNotAlmostInterestConclude, MatchCounterSixHits});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyA", kAll,
               {MatchNotAlmostInterestRallyA, MatchNotAlmostInterestConcludeA, MatchCounterOneHits});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyA", kAll,
               {MatchNotAlmostInterestRallyA, MatchNotAlmostInterestConcludeA, MatchCounterTwoHits});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyA", kAll,
               {MatchNotAlmostInterestRallyA, MatchNotAlmostInterestConcludeA, MatchCounterThreeHits});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyA", kAll,
               {MatchNotAlmostInterestRallyA, MatchNotAlmostInterestConcludeA, MatchCounterFourHits});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyA", kAll,
               {MatchNotAlmostInterestRallyA, MatchNotAlmostInterestConcludeA, MatchCounterFiveHits});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyA", kAll,
               {MatchNotAlmostInterestRallyA, MatchNotAlmostInterestConcludeA, MatchCounterSixHits});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyB", kAll,
               {MatchNotAlmostInterestRallyB, MatchNotAlmostInterestConcludeB, MatchCounterOneHits});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyB", kAll,
               {MatchNotAlmostInterestRallyB, MatchNotAlmostInterestConcludeB, MatchCounterTwoHits});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyB", kAll,
               {MatchNotAlmostInterestRallyB, MatchNotAlmostInterestConcludeB, MatchCounterThreeHits});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyB", kAll,
               {MatchNotAlmostInterestRallyB, MatchNotAlmostInterestConcludeB, MatchCounterFourHits});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyB", kAll,
               {MatchNotAlmostInterestRallyB, MatchNotAlmostInterestConcludeB, MatchCounterFiveHits});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyB", kAll,
               {MatchNotAlmostInterestRallyB, MatchNotAlmostInterestConcludeB, MatchCounterSixHits});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchCounterOneHits});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchCounterTwoHits});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchCounterThreeHits});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchCounterFourHits});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchCounterFiveHits});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestConclude", kAll,
               {MatchNotAlmostInterestConclude, MatchCounterSixHits});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRally,
                MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyA,
                MatchNotAlmostInterestConcludeA});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestRallyB,
                MatchNotAlmostInterestConcludeB});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {MatchCounterOneHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {MatchCounterTwoHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {MatchCounterThreeHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFourHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {MatchCounterFiveHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {MatchCounterSixHits, MatchTimerPointThreeSevenFiveSec, MatchNotAlmostInterestConclude});
}

/** AddViewPatterns @ 0x82206D60 | size: 0x4BC4 — Points of interest in view, and choices by the state of the camera. */
void AddViewPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPB_EnteringViewFrustum", kAll,
               {MatchPOI_PPB_EnteringViewFrustum}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_ExitingViewFrustum", kAll,
               {MatchPOI_PPBA_ExitingViewFrustum}, gdPatternSet::kExitingView);
    AddPattern(pBank, "POI_PPBB_ExitingViewFrustum", kAll,
               {MatchPOI_PPBB_ExitingViewFrustum}, gdPatternSet::kExitingView);
    AddPattern(pBank, "POI_PPB_ExitingViewFrustum", kAll,
               {MatchPOI_PPB_ExitingViewFrustum}, gdPatternSet::kExitingView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchFocusShotMaskA, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchFocusShotMaskB, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchJustInTimeMaskA, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchJustInTimeMaskB, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchOverTheTableMaskA, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchFocusShotMaskA, MatchTimerPointFiveSec,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchFocusShotMaskB, MatchTimerPointFiveSec,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchJustInTimeMaskA, MatchTimerPointFiveSec,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchJustInTimeMaskB, MatchTimerPointFiveSec,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchOverTheTableMaskA, MatchTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchFocusShotMaskA, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchFocusShotMaskB, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchJustInTimeMaskA, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchJustInTimeMaskB, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchOverTheTableMaskA, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointTwoFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchFocusShotMaskA, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchFocusShotMaskB, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchJustInTimeMaskA, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchJustInTimeMaskB, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchOverTheTableMaskA, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointThreeSevenFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchFocusShotMaskA, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchFocusShotMaskB, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchJustInTimeMaskA, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchJustInTimeMaskB, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchOverTheTableMaskA, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBA_EnteringViewFrustum, MatchNever, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll, {MatchPOI_PPBB_EnteringViewFrustum, MatchNever, MatchOnceTimerPointFiveSec,
                      MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchNever,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchNever,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchNever,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchNever,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchJustInTimeMaskA,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchJustInTimeMaskB,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchFocusShotMaskA,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchFocusShotMaskB,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBA_EnteringViewFrustum, MatchOverTheTableMaskA,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude", kAll,
               {MatchPOI_PPBB_EnteringViewFrustum, MatchNever,
                MatchNotAlmostInterestConclude}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "ChoiceOne", kAny, {MatchCameraState0});
    AddPattern(pBank, "ChoiceTwo", kAny, {MatchCameraState1});
    AddPattern(pBank, "ChoiceThree", kAny, {MatchCameraState2});
    AddPattern(pBank, "ChoiceFour", kAny, {MatchCameraState3});
    AddPattern(pBank, "ChoiceFive", kAny, {MatchCameraState4});
    AddPattern(pBank, "ChoiceSix", kAny, {MatchCameraState5});
    AddPattern(pBank, "ChoiceSeven", kAny, {MatchCameraState6});
    AddPattern(pBank, "ChoiceEight", kAny, {MatchCameraState7});
    AddPattern(pBank, "ChoiceNine", kAny, {MatchCameraState8});
    AddPattern(pBank, "ChoiceTen", kAny, {MatchCameraState9});
    AddPattern(pBank, "ChoiceEleven", kAny, {MatchCameraState10});
    AddPattern(pBank, "ChoiceTwelve", kAny, {MatchCameraState11});
    AddPattern(pBank, "ChoiceThirteen", kAny, {MatchCameraState12});
    AddPattern(pBank, "ChoiceFourteen", kAny, {MatchCameraState13});
    AddPattern(pBank, "ChoiceFifteen", kAny, {MatchCameraState14});
    AddPattern(pBank, "ChoiceSixteen", kAny, {MatchCameraState15});
    AddPattern(pBank, "ChoiceSeventeen", kAny, {MatchCameraState16});
    AddPattern(pBank, "ChoiceEighteen", kAny, {MatchCameraState17});
    AddPattern(pBank, "ChoiceNineteen", kAny, {MatchCameraState18});
    AddPattern(pBank, "ChoiceTwenty", kAny, {MatchCameraState19});
    AddPattern(pBank, "ChoiceTwentyOne", kAny, {MatchCameraState20});
    AddPattern(pBank, "ChoiceTwentyTwo", kAny, {MatchCameraState21});
    AddPattern(pBank, "SelectCCW", kAny, {MatchSideFlagA});
    AddPattern(pBank, "SelectCW", kAny, {MatchSideFlagB});
    AddPattern(pBank, "Wildcard", kAny, {MatchAlways});
    AddPattern(pBank, "Try", kAny, {MatchAlways});
    AddPattern(pBank, "TestWildcard", kAny, {MatchAlways});
}
