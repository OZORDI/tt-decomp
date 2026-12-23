/**
 * gd_game_data.cpp — settings of the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_game_data.hpp"

/** gdGameData::IsOnlineMatch @ 0x821C9D68 | size: 0x60 */
bool gdGameData::IsOnlineMatch() const {
    return (m_unk14E || m_unk154 != 0) && m_unk14C;
}
