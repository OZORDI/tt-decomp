/**
 * gd_pattern_bank.cpp — The event patterns that camera transitions can name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the patterns and of their conditions are the original's. A pattern lists its conditions in its name.
 */

#include "gd_pattern_set.hpp"

#include <initializer_list>

#include "pong_camera_conditions.hpp"

/**
 * A condition with its name, which MakePatternCondition does not use in this build. The binary contains the names of 145
 * conditions; where the compiler has inlined the call the name is gone, and ours follows the scheme of the others.
 */
#define CONDITION(function) { function, #function }

namespace {

struct NamedCondition {
    CameraConditionFn* m_pFunction;
    const char*        m_pName;
};

constexpr bool kAll = true;   // the conditions have to be met one after the other
constexpr bool kAny = false;  // the first condition that is met is enough

void AddPattern(gdPatternBank* pBank, const char* pName, bool needsAll,
                std::initializer_list<NamedCondition> conditions,
                gdPatternSet::ViewEvent viewEvent = gdPatternSet::kNoViewEvent) {
    gdPatternSet* const pSet = pBank->AddPatternSet(pName, 0.0f, needsAll, viewEvent);
    for (const NamedCondition& condition : conditions) {
        pSet->AddCondition(MakePatternCondition(condition.m_pFunction, condition.m_pName));
    }
}

}  // namespace

/** AddPointPatterns @ 0x821F9EA8 | size: 0x37A0 — Serves, scores, misses, returns out and paddle hits. */
void AddPointPatterns(gdPatternBank* pBank) {
    // The original's name of the second condition is not known; it always returns true.
    AddPattern(pBank, "Service", kAny, {CONDITION(MatchService), CONDITION(Wildcard)});
    AddPattern(pBank, "ServeHit", kAny, {CONDITION(MatchServeHit)});
    AddPattern(pBank, "ServeHitA", kAny, {CONDITION(MatchServeHitA)});
    AddPattern(pBank, "ServeHitB", kAny, {CONDITION(MatchServeHitB)});
    AddPattern(pBank, "WindowServeHit", kAny, {CONDITION(MatchWindowServeHit)});
    AddPattern(pBank, "WindowServeHitA", kAny, {CONDITION(MatchWindowServeHitA)});
    AddPattern(pBank, "WindowServeHitB", kAny, {CONDITION(MatchWindowServeHitB)});
    AddPattern(pBank, "EndOfPointA", kAny, {CONDITION(MatchEndOfPointA)});
    AddPattern(pBank, "EndOfPointB", kAny, {CONDITION(MatchEndOfPointB)});
    AddPattern(pBank, "WindowEndOfPointA", kAny, {CONDITION(MatchWindowEndOfPointA)});
    AddPattern(pBank, "WindowEndOfPointB", kAny, {CONDITION(MatchWindowEndOfPointB)});
    AddPattern(pBank, "WindowPaddleHitThenScore", kAny, {CONDITION(MatchWindowPaddleHitThenScore)});
    AddPattern(pBank, "WindowPaddleHitThenScoreA", kAny, {CONDITION(MatchWindowPaddleHitThenScoreA)});
    AddPattern(pBank, "WindowPaddleHitThenScoreB", kAny, {CONDITION(MatchWindowPaddleHitThenScoreB)});
    AddPattern(pBank, "PaddleHitThenScoreA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPaddleHitThenScoreA), CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "PaddleHitThenScoreB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPaddleHitThenScoreB), CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "WindowPaddleHitThenScore_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPaddleHitThenScore), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "WindowPaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPaddleHitThenScoreA), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "WindowPaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPaddleHitThenScoreB), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "WindowPaddleHitThenScore_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPaddleHitThenScore), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "WindowPaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPaddleHitThenScoreA), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "WindowPaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPaddleHitThenScoreB), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "PaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchPaddleHitThenScoreA), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "PaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchPaddleHitThenScoreB), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "PaddleHitThenScoreA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchPaddleHitThenScoreA), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    AddPattern(pBank, "PaddleHitThenScoreB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchPaddleHitThenScoreB), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConcludeExcludeScore)});
    // MatchScore is a class here.
    AddPattern(pBank, "Score", kAny, {{ MatchAnyScore, "MatchScore" }});
    AddPattern(pBank, "ScoreA", kAny, {CONDITION(MatchScoreA)});
    AddPattern(pBank, "ScoreB", kAny, {CONDITION(MatchScoreB)});
    AddPattern(pBank, "WindowScore", kAny, {CONDITION(MatchWindowScore)});
    AddPattern(pBank, "WindowScoreA", kAny, {CONDITION(MatchWindowScoreA)});
    AddPattern(pBank, "WindowScoreB", kAny, {CONDITION(MatchWindowScoreB)});
    AddPattern(pBank, "WindowScoreNotMiss", kAny, {CONDITION(MatchWindowScoreNotMiss)});
    AddPattern(pBank, "WindowScoreBNotMissA", kAny, {CONDITION(MatchWindowScoreBNotMissA)});
    AddPattern(pBank, "WindowScoreANotMissB", kAny, {CONDITION(MatchWindowScoreANotMissB)});
    AddPattern(pBank, "WindowMissOrScoreNotReturnOut", kAny, {CONDITION(MatchWindowMissOrScoreNotReturnOut)});
    AddPattern(pBank, "Miss", kAny, {CONDITION(MatchMiss)});
    AddPattern(pBank, "MissA", kAny, {CONDITION(MatchMissA)});
    AddPattern(pBank, "MissB", kAny, {CONDITION(MatchMissB)});
    AddPattern(pBank, "WindowMiss", kAny, {CONDITION(MatchWindowMiss)});
    AddPattern(pBank, "WindowMissA", kAny, {CONDITION(MatchWindowMissA)});
    AddPattern(pBank, "WindowMissB", kAny, {CONDITION(MatchWindowMissB)});
    AddPattern(pBank, "WindowMissOrScore", kAny, {CONDITION(MatchWindowMiss), CONDITION(MatchWindowScore)});
    AddPattern(pBank, "WindowMissAOrScoreB", kAny, {CONDITION(MatchWindowMissA), CONDITION(MatchWindowScoreB)});
    AddPattern(pBank, "WindowMissBOrScoreA", kAny, {CONDITION(MatchWindowMissB), CONDITION(MatchWindowScoreA)});
    AddPattern(pBank, "ReturnOut", kAny, {CONDITION(MatchReturnOut)});
    AddPattern(pBank, "ReturnOutSideNearPZ", kAny, {CONDITION(MatchReturnOutSideNearPZ)});
    AddPattern(pBank, "ReturnOutSideNearNZ", kAny, {CONDITION(MatchReturnOutSideNearNZ)});
    AddPattern(pBank, "ReturnOutSideFarPZ", kAny, {CONDITION(MatchReturnOutSideFarPZ)});
    AddPattern(pBank, "ReturnOutSideFarNZ", kAny, {CONDITION(MatchReturnOutSideFarNZ)});
    AddPattern(pBank, "WindowReturnOut", kAny, {CONDITION(MatchWindowReturnOut)});
    AddPattern(pBank, "WindowReturnOutSideNearPZ", kAny, {CONDITION(MatchWindowReturnOutSideNearPZ)});
    AddPattern(pBank, "WindowReturnOutSideNearNZ", kAny, {CONDITION(MatchWindowReturnOutSideNearNZ)});
    AddPattern(pBank, "WindowReturnOutSideFarPZ", kAny, {CONDITION(MatchWindowReturnOutSideFarPZ)});
    AddPattern(pBank, "WindowReturnOutSideFarNZ", kAny, {CONDITION(MatchWindowReturnOutSideFarNZ)});
    AddPattern(pBank, "WindowInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchTimerPointFiveSec), CONDITION(MatchWindowInterestConclude)});
    AddPattern(pBank, "WindowInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchTimerPointThreeSevenFiveSec), CONDITION(MatchWindowInterestConclude)});
    AddPattern(pBank, "LetA", kAny, {CONDITION(MatchLetA)});
    AddPattern(pBank, "LetB", kAny, {CONDITION(MatchLetB)});
    AddPattern(pBank, "PaddleHit", kAny, {CONDITION(MatchPaddleHit)});
    AddPattern(pBank, "PaddleHitA", kAny, {CONDITION(MatchPaddleHitA)});
    AddPattern(pBank, "PaddleHitB", kAny, {CONDITION(MatchPaddleHitB)});
    AddPattern(pBank, "PaddleHitDisplaced", kAny, {CONDITION(MatchPaddleHitDisplaced)});
    AddPattern(pBank, "PaddleHitDisplacedA", kAny, {CONDITION(MatchPaddleHitDisplacedA)});
    AddPattern(pBank, "PaddleHitDisplacedB", kAny, {CONDITION(MatchPaddleHitDisplacedB)});
    AddPattern(pBank, "WindowPaddleHit", kAny, {CONDITION(MatchWindowPaddleHit)});
    AddPattern(pBank, "WindowPaddleHitA", kAny, {CONDITION(MatchWindowPaddleHitA)});
    AddPattern(pBank, "WindowPaddleHitB", kAny, {CONDITION(MatchWindowPaddleHitB)});
    AddPattern(pBank, "PaddleHitA_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchPaddleHitA)});
    AddPattern(pBank, "PaddleHitA_TimerPointFiveSec", kAll,
               {CONDITION(MatchTimerPointFiveSec), CONDITION(MatchPaddleHitA)});
    AddPattern(pBank, "PaddleHitA_TimerPointSevenFiveSec", kAll,
               {CONDITION(MatchTimerPointSevenFiveSec), CONDITION(MatchPaddleHitA)});
    AddPattern(pBank, "PaddleHitA_TimerOneSec", kAll, {CONDITION(MatchTimerOneSec), CONDITION(MatchPaddleHitA)});
    AddPattern(pBank, "PaddleHitB_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchPaddleHitB)});
    AddPattern(pBank, "PaddleHitB_TimerPointFiveSec", kAll,
               {CONDITION(MatchTimerPointFiveSec), CONDITION(MatchPaddleHitB)});
    AddPattern(pBank, "PaddleHitB_TimerPointSevenFiveSec", kAll,
               {CONDITION(MatchTimerPointSevenFiveSec), CONDITION(MatchPaddleHitB)});
    AddPattern(pBank, "PaddleHitB_TimerOneSec", kAll, {CONDITION(MatchTimerOneSec), CONDITION(MatchPaddleHitB)});
    AddPattern(pBank, "WindowPaddleHitA_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchWindowPaddleHitA)});
    AddPattern(pBank, "WindowPaddleHitA_TimerPointFiveSec", kAll,
               {CONDITION(MatchTimerPointFiveSec), CONDITION(MatchWindowPaddleHitA)});
    AddPattern(pBank, "WindowPaddleHitA_TimerPointSevenFiveSec", kAll,
               {CONDITION(MatchTimerPointSevenFiveSec), CONDITION(MatchWindowPaddleHitA)});
    AddPattern(pBank, "WindowPaddleHitA_TimerOneSec", kAll,
               {CONDITION(MatchTimerOneSec), CONDITION(MatchWindowPaddleHitA)});
    AddPattern(pBank, "WindowPaddleHitB_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchWindowPaddleHitB)});
    AddPattern(pBank, "WindowPaddleHitB_TimerPointFiveSec", kAll,
               {CONDITION(MatchTimerPointFiveSec), CONDITION(MatchWindowPaddleHitB)});
    AddPattern(pBank, "WindowPaddleHitB_TimerPointSevenFiveSec", kAll,
               {CONDITION(MatchTimerPointSevenFiveSec), CONDITION(MatchWindowPaddleHitB)});
    AddPattern(pBank, "WindowPaddleHitB_TimerOneSec", kAll,
               {CONDITION(MatchTimerOneSec), CONDITION(MatchWindowPaddleHitB)});
    AddPattern(pBank, "PaddleHitA_AlmostWayLowB", kAll, {CONDITION(MatchPaddleHitA), CONDITION(MatchAlmostWayLowB)});
    AddPattern(pBank, "PaddleHitB_AlmostWayLowA", kAll, {CONDITION(MatchPaddleHitB), CONDITION(MatchAlmostWayLowA)});
    AddPattern(pBank, "PaddleHitA_AlmostFarApartB", kAll,
               {CONDITION(MatchPaddleHitA), CONDITION(MatchAlmostFarApartB)});
    AddPattern(pBank, "PaddleHitB_AlmostFarApartA", kAll,
               {CONDITION(MatchPaddleHitB), CONDITION(MatchAlmostFarApartA)});
    AddPattern(pBank, "PaddleHitA_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchNotAlmostInterestRally),
                CONDITION(MatchPaddleHitA)});
    AddPattern(pBank, "PaddleHitB_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchNotAlmostInterestRally),
                CONDITION(MatchPaddleHitB)});
}

/** AddShotPatterns @ 0x821FD648 | size: 0x4E58 — Shot types, table edge hits, collisions and points of interest. */
void AddShotPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "Slam", kAny, {CONDITION(MatchSlam)});
    AddPattern(pBank, "SlamA", kAny, {CONDITION(MatchSlamA)});
    AddPattern(pBank, "SlamB", kAny, {CONDITION(MatchSlamB)});
    AddPattern(pBank, "Slam_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchSlam)});
    AddPattern(pBank, "SlamA_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchSlamA)});
    AddPattern(pBank, "SlamB_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchSlamB)});
    AddPattern(pBank, "WindowSlam", kAny, {CONDITION(MatchWindowSlam)});
    AddPattern(pBank, "WindowSlamA", kAny, {CONDITION(MatchWindowSlamA)});
    AddPattern(pBank, "WindowSlamB", kAny, {CONDITION(MatchWindowSlamB)});
    AddPattern(pBank, "WindowSlam_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchWindowSlam)});
    AddPattern(pBank, "WindowSlamA_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchWindowSlamA)});
    AddPattern(pBank, "WindowSlamB_Timer", kAll, {CONDITION(MatchTimer), CONDITION(MatchWindowSlamB)});
    AddPattern(pBank, "Lunge", kAny, {CONDITION(MatchLunge)});
    AddPattern(pBank, "LungeForehand", kAny, {CONDITION(MatchLungeForehand)});
    AddPattern(pBank, "LungeBackhand", kAny, {CONDITION(MatchLungeBackhand)});
    AddPattern(pBank, "LungeForehandA", kAny, {CONDITION(MatchLungeForehandA)});
    AddPattern(pBank, "LungeForehandB", kAny, {CONDITION(MatchLungeForehandB)});
    AddPattern(pBank, "LungeBackhandA", kAny, {CONDITION(MatchLungeBackhandA)});
    AddPattern(pBank, "LungeBackhandB", kAny, {CONDITION(MatchLungeBackhandB)});
    AddPattern(pBank, "JustInTime", kAny, {CONDITION(MatchJustInTime)});
    AddPattern(pBank, "OverTheTable", kAny, {CONDITION(MatchOverTheTable)});
    AddPattern(pBank, "OverTheTableForehand", kAny, {CONDITION(MatchOverTheTableForehand)});
    AddPattern(pBank, "OverTheTableBackhand", kAny, {CONDITION(MatchOverTheTableBackhand)});
    AddPattern(pBank, "FocusShot", kAny, {CONDITION(MatchFocusShot)});
    AddPattern(pBank, "PopFlyA", kAny, {CONDITION(MatchPopFlyA)});
    AddPattern(pBank, "PopFlyB", kAny, {CONDITION(MatchPopFlyB)});
    AddPattern(pBank, "TableEndHitPZ_A", kAny, {CONDITION(MatchTableEndHitPZ_A)});
    AddPattern(pBank, "TableEndHitPZ_B", kAny, {CONDITION(MatchTableEndHitPZ_B)});
    AddPattern(pBank, "TableEndHitNZ_A", kAny, {CONDITION(MatchTableEndHitNZ_A)});
    AddPattern(pBank, "TableEndHitNZ_B", kAny, {CONDITION(MatchTableEndHitNZ_B)});
    AddPattern(pBank, "TableSideHitNearPZ_A", kAny, {CONDITION(MatchTableSideHitNearPZ_A)});
    AddPattern(pBank, "TableSideHitNearPZ_B", kAny, {CONDITION(MatchTableSideHitNearPZ_B)});
    AddPattern(pBank, "TableSideHitNearNZ_A", kAny, {CONDITION(MatchTableSideHitNearNZ_A)});
    AddPattern(pBank, "TableSideHitNearNZ_B", kAny, {CONDITION(MatchTableSideHitNearNZ_B)});
    AddPattern(pBank, "TableSideHitFarPZ_A", kAny, {CONDITION(MatchTableSideHitFarPZ_A)});
    AddPattern(pBank, "TableSideHitFarPZ_B", kAny, {CONDITION(MatchTableSideHitFarPZ_B)});
    AddPattern(pBank, "TableSideHitFarNZ_A", kAny, {CONDITION(MatchTableSideHitFarNZ_A)});
    AddPattern(pBank, "TableSideHitFarNZ_B", kAny, {CONDITION(MatchTableSideHitFarNZ_B)});
    AddPattern(pBank, "PopFlyA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPopFlyA), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "PopFlyB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPopFlyB), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableEndHitPZ_A_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableEndHitPZ_A), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableEndHitPZ_B_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableEndHitPZ_B), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableEndHitNZ_A_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableEndHitNZ_A), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableEndHitNZ_B_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableEndHitNZ_B), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitNearPZ_A_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitNearPZ_A), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitNearPZ_B_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitNearPZ_B), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitNearNZ_A_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitNearNZ_A), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitNearNZ_B_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitNearNZ_B), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitFarPZ_A_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitFarPZ_A), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitFarPZ_B_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitFarPZ_B), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitFarNZ_A_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitFarNZ_A), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "TableSideHitFarNZ_B_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchTableSideHitFarNZ_B), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyA), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyB), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_A), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_B), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_A), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_B), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_A), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_B), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_A), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_B), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_A), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_B), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_A), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_B), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyA), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyB), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_A), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_B), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_A), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_B), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_A), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_B), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_A), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_B), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_A), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_B), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_A), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_B), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyA), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyB), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_A), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_B), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_A), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_B), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_A), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_B), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_A), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_B), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_A), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_B), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_A), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_B), CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyA_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyA), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowPopFlyB_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowPopFlyB), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_A), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitPZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitPZ_B), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_A), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableEndHitNZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableEndHitNZ_B), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_A), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearPZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearPZ_B), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_A), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitNearNZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitNearNZ_B), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_A), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarPZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarPZ_B), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_A_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_A), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowTableSideHitFarNZ_B_NotAlmostInterestConclude_OnceTimerPointFiveSec", kAll,
               {CONDITION(MatchWindowTableSideHitFarNZ_B), CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "WindowFocusWinPointA", kAny, {CONDITION(MatchWindowFocusWinPointA)});
    AddPattern(pBank, "WindowFocusWinPointB", kAny, {CONDITION(MatchWindowFocusWinPointB)});
    AddPattern(pBank, "WindowFocusMissA", kAny, {CONDITION(MatchWindowFocusMissA)});
    AddPattern(pBank, "WindowFocusMissB", kAny, {CONDITION(MatchWindowFocusMissB)});
    AddPattern(pBank, "WindowLungeWinPointA", kAny, {CONDITION(MatchWindowLungeWinPointA)});
    AddPattern(pBank, "WindowLungeWinPointB", kAny, {CONDITION(MatchWindowLungeWinPointB)});
    AddPattern(pBank, "WindowLungeMissA", kAny, {CONDITION(MatchWindowLungeMissA)});
    AddPattern(pBank, "WindowLungeMissB", kAny, {CONDITION(MatchWindowLungeMissB)});
    AddPattern(pBank, "WindowNetCollideOver", kAny, {CONDITION(MatchWindowNetCollideOver)});
    AddPattern(pBank, "WindowNetCollideRebound", kAny, {CONDITION(MatchWindowNetCollideRebound)});
    AddPattern(pBank, "WindowNetCollideReboundA", kAny, {CONDITION(MatchWindowNetCollideReboundA)});
    AddPattern(pBank, "WindowNetCollideReboundB", kAny, {CONDITION(MatchWindowNetCollideReboundB)});
    AddPattern(pBank, "WindowPlayerCollide", kAny, {CONDITION(MatchWindowPlayerCollide)});
    AddPattern(pBank, "WindowPlayerCollideA", kAny, {CONDITION(MatchWindowPlayerCollideA)});
    AddPattern(pBank, "WindowPlayerCollideB", kAny, {CONDITION(MatchWindowPlayerCollideB)});
    AddPattern(pBank, "InterestRally_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchInterestRally)});
    AddPattern(pBank, "WindowInterestConclude", kAny, {CONDITION(MatchWindowInterestConclude)});
}

/** AddCounterPatterns @ 0x822024A0 | size: 0x48BC — Timers and the number of hits in the rally. */
void AddCounterPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "Timer", kAny, {CONDITION(MatchTimer)});
    AddPattern(pBank, "TimerPointFiveSec", kAny, {CONDITION(MatchTimerPointFiveSec)});
    AddPattern(pBank, "TimerPointSevenFiveSec", kAny, {CONDITION(MatchTimerPointSevenFiveSec)});
    AddPattern(pBank, "TimerOneSec", kAny, {CONDITION(MatchTimerOneSec)});
    AddPattern(pBank, "TimerTwoSec", kAny, {CONDITION(MatchTimerTwoSec)});
    AddPattern(pBank, "CounterTwoHits", kAny, {CONDITION(MatchCounterTwoHits)});
    AddPattern(pBank, "CounterThreeHits", kAny, {CONDITION(MatchCounterThreeHits)});
    AddPattern(pBank, "CounterFourHits", kAny, {CONDITION(MatchCounterFourHits)});
    AddPattern(pBank, "CounterFiveHits", kAny, {CONDITION(MatchCounterFiveHits)});
    AddPattern(pBank, "CounterSixHits", kAny, {CONDITION(MatchCounterSixHits)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude),
                CONDITION(MatchCounterOneHits)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude),
                CONDITION(MatchCounterTwoHits)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude),
                CONDITION(MatchCounterThreeHits)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude),
                CONDITION(MatchCounterFourHits)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude),
                CONDITION(MatchCounterFiveHits)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAny", kAll,
               {CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude),
                CONDITION(MatchCounterSixHits)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyA", kAll,
               {CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA),
                CONDITION(MatchCounterOneHits)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyA", kAll,
               {CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA),
                CONDITION(MatchCounterTwoHits)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyA", kAll,
               {CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA),
                CONDITION(MatchCounterThreeHits)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyA", kAll,
               {CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA),
                CONDITION(MatchCounterFourHits)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyA", kAll,
               {CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA),
                CONDITION(MatchCounterFiveHits)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyA", kAll,
               {CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA),
                CONDITION(MatchCounterSixHits)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyB", kAll,
               {CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB),
                CONDITION(MatchCounterOneHits)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyB", kAll,
               {CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB),
                CONDITION(MatchCounterTwoHits)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyB", kAll,
               {CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB),
                CONDITION(MatchCounterThreeHits)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyB", kAll,
               {CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB),
                CONDITION(MatchCounterFourHits)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyB", kAll,
               {CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB),
                CONDITION(MatchCounterFiveHits)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyB", kAll,
               {CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB),
                CONDITION(MatchCounterSixHits)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchCounterOneHits)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchCounterTwoHits)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchCounterThreeHits)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchCounterFourHits)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchCounterFiveHits)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchNotAlmostInterestConclude), CONDITION(MatchCounterSixHits)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAny_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAny_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRally), CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyA_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyB_TimerPointFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyA_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyA), CONDITION(MatchNotAlmostInterestConcludeA)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestAnyB_TimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestRallyB), CONDITION(MatchNotAlmostInterestConcludeB)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestConclude_TimerTimerPointFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterOneHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterOneHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterTwoHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterTwoHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterThreeHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterThreeHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFourHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFourHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterFiveHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterFiveHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
    AddPattern(pBank, "CounterSixHits_NotAlmostInterestConclude_TimerTimerPointThreeSevenFiveSec", kAll,
               {CONDITION(MatchCounterSixHits), CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)});
}

/** AddViewPatterns @ 0x82206D60 | size: 0x4BC4 — Points of interest in view, and choices by the state of the camera. */
void AddViewPatterns(gdPatternBank* pBank) {
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPB_EnteringViewFrustum", kAll,
               {CONDITION(MatchPOI_PPB_EnteringViewFrustum)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_ExitingViewFrustum", kAll,
               {CONDITION(MatchPOI_PPBA_ExitingViewFrustum)}, gdPatternSet::kExitingView);
    AddPattern(pBank, "POI_PPBB_ExitingViewFrustum", kAll,
               {CONDITION(MatchPOI_PPBB_ExitingViewFrustum)}, gdPatternSet::kExitingView);
    AddPattern(pBank, "POI_PPB_ExitingViewFrustum", kAll,
               {CONDITION(MatchPOI_PPB_ExitingViewFrustum)}, gdPatternSet::kExitingView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchFocusShotMaskA),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchFocusShotMaskB),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskA),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskB),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskA),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskB),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskA),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskB),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskA),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_TimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskB),
                CONDITION(MatchTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchFocusShotMaskA),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_TimerPointFiveSec", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchFocusShotMaskB),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskA),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskB),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskA),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskB),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskA),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskB),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskA),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_TimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskB),
                CONDITION(MatchTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchFocusShotMaskA),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchFocusShotMaskB),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskA),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskB),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskA),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskB),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskA),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskB),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskA),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_OnceTimerPointTwoFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskB),
                CONDITION(MatchOnceTimerPointTwoFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchFocusShotMaskA),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchFocusShotMaskB),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskA),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskB),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskA),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskB),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskA),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskB),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskA),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_OnceTimerPointThreeSevenFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskB),
                CONDITION(MatchOnceTimerPointThreeSevenFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchFocusShotMaskA),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchFocusShotMaskB),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskA),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskB),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskA),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskB),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskA),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskB),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskA),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude_OnceTimerPointFiveSec",
               kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskB),
                CONDITION(MatchOnceTimerPointFiveSec),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeForehandMaskA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskA),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeForehandMaskB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeForehandMaskB),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_LungeBackhandMaskA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskA),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_LungeBackhandMaskB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchLungeBackhandMaskB),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_JustInTimeMaskA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskA),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_JustInTimeMaskB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchJustInTimeMaskB),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_FocusShotMaskA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchFocusShotMaskA),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_FocusShotMaskB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchFocusShotMaskB),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBA_EnteringViewFrustum_OverTheTableMaskA_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBA_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskA),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "POI_PPBB_EnteringViewFrustum_OverTheTableMaskB_NotAlmostInterestConclude", kAll,
               {CONDITION(MatchPOI_PPBB_EnteringViewFrustum), CONDITION(MatchOverTheTableMaskB),
                CONDITION(MatchNotAlmostInterestConclude)}, gdPatternSet::kEnteringView);
    AddPattern(pBank, "ChoiceOne", kAny, {CONDITION(MatchChoiceOne)});
    AddPattern(pBank, "ChoiceTwo", kAny, {CONDITION(MatchChoiceTwo)});
    AddPattern(pBank, "ChoiceThree", kAny, {CONDITION(MatchChoiceThree)});
    AddPattern(pBank, "ChoiceFour", kAny, {CONDITION(MatchChoiceFour)});
    AddPattern(pBank, "ChoiceFive", kAny, {CONDITION(MatchChoiceFive)});
    AddPattern(pBank, "ChoiceSix", kAny, {CONDITION(MatchChoiceSix)});
    AddPattern(pBank, "ChoiceSeven", kAny, {CONDITION(MatchChoiceSeven)});
    AddPattern(pBank, "ChoiceEight", kAny, {CONDITION(MatchChoiceEight)});
    AddPattern(pBank, "ChoiceNine", kAny, {CONDITION(MatchChoiceNine)});
    AddPattern(pBank, "ChoiceTen", kAny, {CONDITION(MatchChoiceTen)});
    AddPattern(pBank, "ChoiceEleven", kAny, {CONDITION(MatchChoiceEleven)});
    AddPattern(pBank, "ChoiceTwelve", kAny, {CONDITION(MatchChoiceTwelve)});
    AddPattern(pBank, "ChoiceThirteen", kAny, {CONDITION(MatchChoiceThirteen)});
    AddPattern(pBank, "ChoiceFourteen", kAny, {CONDITION(MatchChoiceFourteen)});
    AddPattern(pBank, "ChoiceFifteen", kAny, {CONDITION(MatchChoiceFifteen)});
    AddPattern(pBank, "ChoiceSixteen", kAny, {CONDITION(MatchChoiceSixteen)});
    AddPattern(pBank, "ChoiceSeventeen", kAny, {CONDITION(MatchChoiceSeventeen)});
    AddPattern(pBank, "ChoiceEighteen", kAny, {CONDITION(MatchChoiceEighteen)});
    AddPattern(pBank, "ChoiceNineteen", kAny, {CONDITION(MatchChoiceNineteen)});
    AddPattern(pBank, "ChoiceTwenty", kAny, {CONDITION(MatchChoiceTwenty)});
    AddPattern(pBank, "ChoiceTwentyOne", kAny, {CONDITION(MatchChoiceTwentyOne)});
    AddPattern(pBank, "ChoiceTwentyTwo", kAny, {CONDITION(MatchChoiceTwentyTwo)});
    AddPattern(pBank, "SelectCCW", kAny, {CONDITION(MatchSelectCCW)});
    AddPattern(pBank, "SelectCW", kAny, {CONDITION(MatchSelectCW)});
    AddPattern(pBank, "Wildcard", kAny, {CONDITION(Wildcard)});
    AddPattern(pBank, "Try", kAny, {CONDITION(Try)});
    // The original's name of this condition is not known; it always returns true.
    AddPattern(pBank, "TestWildcard", kAny, {CONDITION(Wildcard)});
}
