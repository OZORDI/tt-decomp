/**
 * touch_script.hpp — fingers without a person, for checks
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. TT_TAPS="1500:640x360,1700:300x500>300x200" taps at the picture 1500 and moves a finger at
 * 1700, in pixels of the game's screen of 1280 x 720; places beside it are possible. Each finger stays for a tenth of a second
 * or, with "*30", for 30 pictures. A path can go on: ">300x200*6>500x200*60" takes 6 pictures for the first part and 60 for
 * the second one; a part to the same place holds the finger still. TT_BUTTONS can be used at the same time, see
 * button_script.hpp.
 */
#pragma once

#include <cstdint>
#include <vector>

struct touchScript_Contact {
    uint32_t m_finger;
    float    m_x, m_y;
    bool     m_isDown;
    bool     m_isFirst;     // it has just come down
};

/** TT_TAPS is set. */
bool touchScript_IsUsed();
/** What has changed since the call before. */
std::vector<touchScript_Contact> touchScript_GetContacts(uint32_t picture);
