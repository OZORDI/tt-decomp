/**
 * front_end_state.hpp — the pages of the front end
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * Values of the variable UI_STATE. The names are the original ones, from the script of pongUI_001, the movie of the
 * front end. "A_TO_B" is the way from one page to another. Only those are listed that the program knows.
 */
enum FrontEndState : int32_t {
    FE_NONE = -3,                           // before the first page; the movie has no name for it
    FE_GAME = 0,                            // given to the movie when the match starts
    FE_TITLE = 1,                           // nobody has pressed Start yet
    FE_MAIN = 3,
    FE_TOURNAMENT = 5,
    FE_TOURNAMENT_CONFIRMED = 6,
    FE_EXHIBITION_ONE = 9,                  // one player
    FE_EXHIBITION_ONE_ACONFIRMED = 0xA,
    FE_EXHIBITION_ONE_BCONFIRMED = 0xB,
    FE_EXHIBITION_TWO = 0xC,                // two players
    FE_EXHIBITION_TWO_ACONFIRMED = 0xD,
    FE_EXHIBITION_TWO_BCONFIRMED = 0xE,
    FE_EXHIBITION_TWO_ABCONFIRMED = 0xF,
    FE_OPTIONS = 0x12,                      // the movie gets the options
    FE_GAME_OPTIONS = 0x15,
    FE_AUDIO_OPTIONS = 0x18,
    FE_LEVEL = 0x1E,
    FE_ONLINE = 0x24,
    FE_LOBBY = 0x2A,
    FE_MATCH_RESULTS = 0x2C,                // the matches that a search has found
    FE_ONLINE_TO_JOIN_DEV_LINK = 0x30,      // joins a match over a system link
    FE_ONLINE_TO_POST_DEV_LINK = 0x31,      // hosts a match over a system link
    FE_MATCH_RESULTS_TO_LOBBY = 0x32,       // joins the match that was chosen
    FE_LOBBY_TO_MATCH_RESULTS = 0x33,       // the sessions are left there, as on the way from the lobby to other pages
    FE_QUICK_CC = 0x35,                     // quick match, custom match and create match
    FE_SEARCH = 0x38,
    FE_CREATE = 0x3A,
    FE_CREATE_TO_LOBBY = 0x3B,              // hosts the match
    FE_LOBBY_TO_QUICK_CC = 0x41,
    FE_QUICK_CC_TO_CUSTOM = 0x42,
    FE_CUSTOM = 0x43,
    FE_LOBBY_TO_CREATE = 0x49,
    FE_POST_LOBBY_TO_ONLINE = 0x4A,
    FE_POST_LOBBY = 0x4C,                   // results of the match and list of the spectators
    FE_CHOOSE_MODE_TO_SEARCH = 0x4E,        // starts the quick match
    FE_CONTROLLER = 0x4F,
    FE_LOBBY_TO_CUSTOM = 0x52,
    FE_TRAINING = 0x53,
    FE_EXHIBITION_TWO_CONFIRM_DELAY = 0x54,
    FE_SPECTATE = 0x56,
    FE_SPECTATE_TO_SEARCH = 0x57,           // searches a match to watch
    FE_LOBBY_TO_SPECTATE = 0x58,
    FE_TOURNAMENT_DIFFICULTY = 0x5A,
    FE_LIMBO = 0x3E8,                       // nothing but the ring of lights
};
