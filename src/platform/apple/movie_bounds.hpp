/**
 * movie_bounds.hpp — how large the shapes and texts of the Flash movies are
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. For host_scene.cpp and touch_menus.mm.
 */
#pragma once

#include <algorithm>
#include <cstdint>
#include <string>

#include "rage/swf.hpp"
#include "rage/swf_definitions.hpp"
#include "rage/swf_internal.hpp"

namespace movieBounds {

/** Twips. The commands are those of swfSHAPE::Draw. */
inline rage::swfRECT GetOutline(const rage::swfSHAPE& shape) {
    rage::swfRECT outline = shape.m_bounds;
    const auto add = [&outline](float x, float y) {
        outline.m_left = std::min(outline.m_left, static_cast<int32_t>(x));
        outline.m_top = std::min(outline.m_top, static_cast<int32_t>(y));
        outline.m_right = std::max(outline.m_right, static_cast<int32_t>(x));
        outline.m_bottom = std::max(outline.m_bottom, static_cast<int32_t>(y));
    };
    for (const auto* pWord = shape.m_pCommands;;) {
        const uint32_t command = (pWord++)->m_command;
        switch (command) {
        case 1:    // a line through points
        case 2:    // a fan, with integers
        case 6:    // single lines
        case 7: {  // triangles
            const uint32_t count = (pWord++)->m_command * (command == 6 ? 2 : 1);
            for (uint32_t i = 0; i < count; ++i, pWord += 2) {
                if (command == 2) {
                    add(static_cast<float>(pWord[0].m_integer), static_cast<float>(pWord[1].m_integer));
                } else {
                    add(pWord[0].m_coordinate, pWord[1].m_coordinate);
                }
            }
            break;
        }
        case 3:
            pWord += 2;
            break;
        case 4:
        case 5:
            ++pWord;
            break;
        default:
            return outline;
        }
    }
}

/** Some shapes say that they have no height, for example the black behind the start screen and the arrows of the menus. */
inline rage::swfRECT Correct(const rage::swfOBJECT& object, const rage::swfRECT& bounds) {
    const bool isFlat = bounds.m_left == bounds.m_right || bounds.m_top == bounds.m_bottom;
    return isFlat && object.m_type == rage::swfOBJECT::kShape ? GetOutline(static_cast<const rage::swfSHAPE&>(object)) : bounds;
}

/** What swfEDITTEXT::Draw shows. */
inline std::string GetText(rage::swfCONTEXT& movie, const rage::swfEDITTEXT& field, const rage::swfDRAWSTATE& state) {
    char buffer[0x400] = "";
    if (state.m_pText != nullptr) {
        return state.m_pText->CopyTo(buffer);
    }
    if (field.m_variableName != nullptr && field.m_variableName[0] != '\0') {
        if (const rage::swfVALUE* const pVariable = movie.FindVariable(field.m_variableName)) {
            const char* const pText = pVariable->ToString(buffer, sizeof(buffer));
            return pText != nullptr ? pText : "";
        }
    }
    return field.m_text != nullptr ? field.m_text : "";
}

/** Pixels, from the corner of the field. */
struct TextPlace {
    float m_left = 0.0f, m_right = 0.0f, m_height = 0.0f;
};

/** The field is often far wider than its text. False: nothing is seen of it. */
inline bool FindText(rage::swfCONTEXT& movie, const rage::swfEDITTEXT& field, const rage::swfDRAWSTATE& state, TextPlace& place) {
    constexpr float kSizeToPixels = 1.0f / 20480.0f;
    const auto* const pFont = static_cast<const rage::swfFONT*>(movie.m_pFile->m_ppObjects[field.m_fontId]);
    const std::string text = GetText(movie, field, state);
    if (pFont == nullptr || text.find_first_not_of(' ') == std::string::npos) {
        return false;
    }
    bool isWhole = false;
    int length = 0;
    const float width = rage::swfFONT::MeasureLine(text.c_str(), *pFont, field.m_width, &isWhole, &length);
    const float left = field.m_alignment == rage::swfEDITTEXT::kRight    ? field.m_width - width
                       : field.m_alignment == rage::swfEDITTEXT::kCenter ? (field.m_width - width) * 0.5f
                                                                         : 0.0f;
    const float scale = static_cast<float>(field.m_fontSize) * kSizeToPixels;
    place.m_left = left * scale;
    place.m_right = (left + width) * scale;
    place.m_height = static_cast<float>(pFont->m_ascent + pFont->m_descent) * (isWhole ? 1.0f : 2.0f) * scale;
    return true;
}

}  // namespace movieBounds
