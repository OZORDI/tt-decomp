/**
 * button_script.cpp — buttons pressed without a person, for checks
 * Rockstar Presents Table Tennis
 *
 * See button_script.hpp.
 */
#include "button_script.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kUsualLength = 6;    // pictures

struct Press {
    uint32_t m_first;
    uint32_t m_length;
    uint32_t m_period;    // 0: once
    uint16_t m_buttons;
    int16_t  m_leftX, m_leftY;
    int16_t  m_rightX, m_rightY;
};

constexpr struct {
    const char* m_pName;
    uint16_t    m_buttons;
    int16_t     m_leftX, m_leftY;
    int16_t     m_rightX = 0, m_rightY = 0;
} kButtons[] = {
    {"up", XINPUT_GAMEPAD_DPAD_UP, 0, 0},
    {"down", XINPUT_GAMEPAD_DPAD_DOWN, 0, 0},
    {"left", XINPUT_GAMEPAD_DPAD_LEFT, 0, 0},
    {"right", XINPUT_GAMEPAD_DPAD_RIGHT, 0, 0},
    {"start", XINPUT_GAMEPAD_START, 0, 0},
    {"back", XINPUT_GAMEPAD_BACK, 0, 0},
    {"a", XINPUT_GAMEPAD_A, 0, 0},
    {"b", XINPUT_GAMEPAD_B, 0, 0},
    {"x", XINPUT_GAMEPAD_X, 0, 0},
    {"y", XINPUT_GAMEPAD_Y, 0, 0},
    {"lb", XINPUT_GAMEPAD_LEFT_SHOULDER, 0, 0},
    {"rb", XINPUT_GAMEPAD_RIGHT_SHOULDER, 0, 0},
    {"stickup", 0, 0, 32767},
    {"stickdown", 0, 0, -32767},
    {"stickleft", 0, -32767, 0},
    {"stickright", 0, 32767, 0},
    {"spinup", 0, 0, 0, 0, 32767},
    {"spindown", 0, 0, 0, 0, -32767},
    {"spinleft", 0, 0, 0, -32767, 0},
    {"spinright", 0, 0, 0, 32767, 0},
};

std::vector<Press> ReadScript(const char* pText) {
    std::vector<Press> presses;
    std::istringstream entries(pText);
    for (std::string entry; std::getline(entries, entry, ',');) {
        unsigned first = 0, length = kUsualLength, period = 0;
        char name[16] = "";
        const int found = std::sscanf(entry.c_str(), "%u:%15[a-z]*%u/%u", &first, name, &length, &period);
        const auto button = std::find_if(std::begin(kButtons), std::end(kButtons),
                                         [&name](const auto& candidate) { return std::string(candidate.m_pName) == name; });
        if (found < 2 || button == std::end(kButtons)) {
            std::fprintf(stderr, "[input] TT_BUTTONS: '%s' is not understood\n", entry.c_str());
            continue;
        }
        presses.push_back({first, length, period, button->m_buttons, button->m_leftX, button->m_leftY,
                           button->m_rightX, button->m_rightY});
    }
    return presses;
}

}  // namespace

bool buttonScript_IsUsed() {
    static const bool s_isUsed = std::getenv("TT_BUTTONS") != nullptr || std::getenv("TT_TAPS") != nullptr;
    return s_isUsed;
}

bool buttonScript_Read(uint32_t picture, XINPUT_GAMEPAD& pad) {
    static const char* const s_pText = std::getenv("TT_BUTTONS");
    if (s_pText == nullptr) {
        return false;
    }
    static const std::vector<Press> s_presses = ReadScript(s_pText);
    for (const Press& press : s_presses) {
        const uint32_t elapsed = picture - press.m_first;
        const bool repeats = press.m_period != 0 && picture >= press.m_first;
        if ((repeats ? elapsed % press.m_period : elapsed) < press.m_length) {
            pad.wButtons |= press.m_buttons;
            pad.sThumbLX = press.m_leftX != 0 ? press.m_leftX : pad.sThumbLX;
            pad.sThumbLY = press.m_leftY != 0 ? press.m_leftY : pad.sThumbLY;
            pad.sThumbRX = press.m_rightX != 0 ? press.m_rightX : pad.sThumbRX;
            pad.sThumbRY = press.m_rightY != 0 ? press.m_rightY : pad.sThumbRY;
        }
    }
    return true;
}
