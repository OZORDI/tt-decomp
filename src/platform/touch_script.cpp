/**
 * touch_script.cpp — fingers without a person, for checks
 * Rockstar Presents Table Tennis
 *
 * See touch_script.hpp.
 */
#include "touch_script.hpp"

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>

namespace {

constexpr uint32_t kUsualLength = 6;    // pictures

struct Part {
    float    m_x, m_y;
    uint32_t m_end;     // pictures after the first one
};

struct Tap {
    uint32_t          m_first = 0;
    std::vector<Part> m_parts;      // the first one is where the finger comes down
    bool              m_isDown = false;
    bool              m_isDone = false;
};

/** False if it is not understood. */
bool ReadTap(const std::string& entry, Tap& tap) {
    const size_t colon = entry.find(':');
    if (colon == std::string::npos || std::sscanf(entry.c_str(), "%u", &tap.m_first) != 1) {
        return false;
    }
    std::istringstream parts(entry.substr(colon + 1));
    uint32_t end = 0;
    for (std::string text; std::getline(parts, text, '>');) {
        Part part = {};
        uint32_t length = kUsualLength;
        const int count = std::sscanf(text.c_str(), "%fx%f*%u", &part.m_x, &part.m_y, &length);
        if (count < 2) {
            return false;
        }
        if (!tap.m_parts.empty() || count == 3) {
            end += length;
        }
        part.m_end = end;
        tap.m_parts.push_back(part);
    }
    if (end == 0 && !tap.m_parts.empty()) {
        tap.m_parts.back().m_end = kUsualLength;
    }
    return !tap.m_parts.empty();
}

std::vector<Tap> ReadScript(const char* pText) {
    std::vector<Tap> taps;
    std::istringstream entries(pText);
    for (std::string entry; std::getline(entries, entry, ',');) {
        Tap tap;
        if (ReadTap(entry, tap)) {
            taps.push_back(tap);
        } else {
            std::fprintf(stderr, "[input] TT_TAPS: '%s' is not understood\n", entry.c_str());
        }
    }
    return taps;
}

/** time: pictures since the finger came down. */
void FindPlace(const Tap& tap, uint32_t time, float& x, float& y) {
    x = tap.m_parts.front().m_x;
    y = tap.m_parts.front().m_y;
    uint32_t start = 0;
    for (const Part& part : tap.m_parts) {
        if (time < part.m_end) {
            const float share = static_cast<float>(time - start) / static_cast<float>(part.m_end - start);
            x += (part.m_x - x) * share;
            y += (part.m_y - y) * share;
            return;
        }
        x = part.m_x;
        y = part.m_y;
        start = part.m_end;
    }
}

}  // namespace

bool touchScript_IsUsed() {
    static const bool s_isUsed = std::getenv("TT_TAPS") != nullptr;
    return s_isUsed;
}

std::vector<touchScript_Contact> touchScript_GetContacts(uint32_t picture) {
    std::vector<touchScript_Contact> contacts;
    if (!touchScript_IsUsed()) {
        return contacts;
    }
    static std::vector<Tap> s_taps = ReadScript(std::getenv("TT_TAPS"));
    for (size_t i = 0; i < s_taps.size(); ++i) {
        Tap& tap = s_taps[i];
        if (tap.m_isDone || picture < tap.m_first) {
            continue;
        }
        const uint32_t time = picture - tap.m_first;
        const bool isFirst = !tap.m_isDown;
        tap.m_isDone = !isFirst && time >= tap.m_parts.back().m_end;
        tap.m_isDown = !tap.m_isDone;
        float x = 0.0f;
        float y = 0.0f;
        FindPlace(tap, time, x, y);
        contacts.push_back({static_cast<uint32_t>(i + 1), x, y, tap.m_isDown, isFirst});
    }
    return contacts;
}
