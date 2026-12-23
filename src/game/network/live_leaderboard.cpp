/**
 * live_leaderboard.cpp — rows of the Xbox Live leaderboards
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/network/live_leaderboard.hpp"

namespace live {

/** InitSkillRow @ 0x823368C0 | size: 0x88 */
void InitSkillRow(SkillRow* row) {
    InitRow(row, {kColumnSkill, kColumnGamesPlayed});
}

/** InitRatingRow4 @ 0x82336948 | size: 0xD0 */
ExhibitionRow* InitRatingRow4(ExhibitionRow* row) {
    InitRow(row, {kColumnRating, 1, 2, 3});
    return row;
}

/** InitSecondRatingRow4 @ 0x82336A18 | size: 0xD0 */
ExhibitionRow* InitSecondRatingRow4(ExhibitionRow* row) {
    InitRow(row, {1, kColumnRating, 2, 3});
    return row;
}

/** InitSecondRatingRow5 @ 0x82336BB8 | size: 0xDC */
TournamentRow* InitSecondRatingRow5(TournamentRow* row) {
    InitRow(row, {1, kColumnRating, 2, 3, 4});
    return row;
}

/** InitRatingRow5 @ 0x82336C98 | size: 0xDC */
TournamentRow* InitRatingRow5(TournamentRow* row) {
    InitRow(row, {kColumnRating, 1, 2, 3, 4});
    return row;
}

/** InitFourthRatingRow4 @ 0x82336AE8 | size: 0xD0 */
ExhibitionRow* InitFourthRatingRow4(ExhibitionRow* row) {
    InitRow(row, {1, 2, 3, kColumnRating});
    return row;
}

/** InitThirdRatingRow5 @ 0x82336D78 | size: 0xDC */
TournamentRow* InitThirdRatingRow5(TournamentRow* row) {
    InitRow(row, {1, 2, kColumnRating, 3, 4});
    return row;
}

/** InitFifthRatingRow5 @ 0x82336E58 | size: 0xDC */
TournamentRow* InitFifthRatingRow5(TournamentRow* row) {
    InitRow(row, {1, 2, 3, 4, kColumnRating});
    return row;
}

}  // namespace live
