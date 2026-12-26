/*
 * achievement_list.inc - the achievements of the game, and how they are set up in Game Center
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The one list that the program, its test and tools/achievements/app_store_connect.py read;
 * the script wants each entry in this shape, one string per line. The number is that of the title on Xbox Live and the
 * points are its gamerscore. The key is the end of the identifier in Game Center: App Store Connect never lets it be
 * changed again. The texts are our own, written after the conditions that the game checks (gd_unlock_conditions.cpp).
 *
 * ACHIEVEMENT(number, key, points, is hidden, name, text before it is earned, text after)
 */
ACHIEVEMENT(3, "graduate", 5, false,
    "The Graduate",
    "Get five stars in every training drill.",
    "You have five stars in every training drill.")
ACHIEVEMENT(7, "creampuff", 5, false,
    "The Creampuff",
    "Win an Easy tournament with best-of-three matches to 11 points.",
    "You won an Easy tournament.")
ACHIEVEMENT(8, "average_joe", 10, false,
    "The Average Joe",
    "Win a Medium tournament with best-of-three matches to 11 points.",
    "You won a Medium tournament.")
ACHIEVEMENT(9, "competitor", 20, false,
    "The Competitor",
    "Win a Hard tournament with best-of-three matches to 11 points.",
    "You won a Hard tournament.")
ACHIEVEMENT(10, "all_star", 30, false,
    "The All-Star",
    "Win an All-Star tournament with best-of-three matches to 11 points.",
    "You won an All-Star tournament.")
ACHIEVEMENT(11, "natural", 20, false,
    "The Natural",
    "Win a tournament with each of the characters, at any difficulty.",
    "You won a tournament with each of the characters.")
ACHIEVEMENT(12, "savant", 80, false,
    "The Savant",
    "Win an All-Star tournament with each of the characters.",
    "You won an All-Star tournament with each of the characters.")
ACHIEVEMENT(13, "unlocked_juergen", 5, false,
    "Unlocked Juergen",
    "Make Juergen available to play.",
    "Juergen is available to play.")
ACHIEVEMENT(14, "unlocked_kumi", 10, false,
    "Unlocked Kumi",
    "Make Kumi available to play.",
    "Kumi is available to play.")
ACHIEVEMENT(15, "unlocked_solayman", 15, false,
    "Unlocked Solayman",
    "Make Solayman available to play.",
    "Solayman is available to play.")
ACHIEVEMENT(16, "unlocked_carmen", 15, false,
    "Unlocked Carmen",
    "Make Carmen available to play.",
    "Carmen is available to play.")
ACHIEVEMENT(17, "unlocked_cassidy", 20, false,
    "Unlocked Cassidy",
    "Make Cassidy available to play.",
    "Cassidy is available to play.")
ACHIEVEMENT(18, "unlocked_jung_soo", 20, false,
    "Unlocked Jung Soo",
    "Make Jung Soo available to play.",
    "Jung Soo is available to play.")
ACHIEVEMENT(19, "unlocked_mark", 20, false,
    "Unlocked Mark",
    "Make Mark available to play.",
    "Mark is available to play.")
ACHIEVEMENT(20, "tourist", 20, false,
    "The Tourist",
    "Unlock every place to play in.",
    "Every place to play in is unlocked.")
ACHIEVEMENT(21, "tailor", 25, false,
    "The Tailor",
    "Unlock every outfit.",
    "Every outfit is unlocked.")
ACHIEVEMENT(22, "owner", 30, false,
    "The Owner",
    "Unlock every character.",
    "Every character is unlocked.")
ACHIEVEMENT(23, "collector", 45, false,
    "The Collector",
    "Unlock every character, place and outfit.",
    "Every character, place and outfit is unlocked.")
ACHIEVEMENT(24, "noob", 5, false,
    "The Noob",
    "Finish a match online.",
    "You finished a match online.")
ACHIEVEMENT(25, "victor", 10, false,
    "The Victor",
    "Win a match online.",
    "You won a match online.")
ACHIEVEMENT(26, "spectator", 5, false,
    "The Spectator",
    "Watch an online match until it ends.",
    "You watched an online match.")
ACHIEVEMENT(27, "win_streak_3", 35, false,
    "3 Match Winning Streak",
    "Win three ranked matches in a row.",
    "You won three ranked matches in a row.")
ACHIEVEMENT(28, "win_streak_4", 50, false,
    "4 Match Winning Streak",
    "Win four ranked matches in a row.",
    "You won four ranked matches in a row.")
ACHIEVEMENT(29, "win_streak_5", 85, false,
    "5 Match Winning Streak",
    "Win five ranked matches in a row.",
    "You won five ranked matches in a row.")
ACHIEVEMENT(30, "veteran", 60, false,
    "The Veteran",
    "Play offline for ten hours in all.",
    "You have played offline for ten hours.")
ACHIEVEMENT(31, "net_veteran", 60, false,
    "The Net Veteran",
    "Play online for ten hours in all.",
    "You have played online for ten hours.")
ACHIEVEMENT(32, "widowmaker", 95, false,
    "The Widowmaker",
    "Win five games in ranked matches without giving up a point.",
    "You won five ranked games without giving up a point.")
ACHIEVEMENT(33, "hall_of_famer", 100, false,
    "The Hall of Famer",
    "Win fifty ranked tournaments.",
    "You won fifty ranked tournaments.")
ACHIEVEMENT(34, "goat", 100, false,
    "The G.O.A.T.",
    "Reach a skill level of 50 online.",
    "You reached a skill level of 50 online.")
