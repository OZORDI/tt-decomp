/**
 * dialog_result.hpp — how a dialog was left
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * Values of the movie's "iResult" and of dialogManager::m_answer. The names are the original ones, from the script of
 * pong_popups_001. They stand for the first, second and third button, whatever the buttons say.
 */
enum DialogResult : int32_t {
    RESULT_UNKNOWN = 0,     // not left by a button
    RESULT_YES = 1,
    RESULT_NO = 2,
    RESULT_CANCEL = 3,
};
