/**
 * movie_lists.hpp — reads and makes the lists in the variables of the menu movies
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. For graphics_page.cpp and controls_page.cpp. A page of a menu is a list of lines, and a line
 * is [text, state, number of the value, value 0, value 1, ...].
 */
#pragma once

#include <vector>

#include "rage/swf.hpp"
#include "rage/swf_internal.hpp"

namespace movieLists {

constexpr int kValueColumn = 2;

enum Language { kEnglish, kSpanish, kFrench, kGerman, kItalian, kLanguageCount };
typedef const char* Text[kLanguageCount];

inline const Text kOff = {"OFF", "NO", "NON", "AUS", "NO"};
inline const Text kOn = {"ON", "SÍ", "OUI", "EIN", "SÌ"};

/** language: as in gdOptionsValues. English for one without texts. */
inline int GetTextLanguage(int language) {
    return language >= 0 && language < kLanguageCount ? language : static_cast<int>(kEnglish);
}

inline rage::swfVALUE GetElement(const rage::swfVALUE& array, int index) {
    rage::swfVALUE value;
    if (rage::swfBASE* const pArray = array.ToObject()) {
        pArray->GetMember(rage::swfVALUE(index), value);
    }
    return value;
}

inline int GetLength(const rage::swfVALUE& array) {
    rage::swfVALUE length(0);
    if (rage::swfBASE* const pArray = array.ToObject()) {
        pArray->GetMember(rage::swfVALUE("length"), length);
    }
    return length.ToInt();
}

inline rage::swfVALUE GetVariable(rage::swfCONTEXT& movie, const char* pName) {
    const rage::swfVALUE* const pVariable = movie.FindVariable(pName);
    return pVariable != nullptr ? *pVariable : rage::swfVALUE();
}

/** The memory of the movie has to be bound. */
inline rage::swfVALUE MakeArray(std::vector<rage::swfVALUE>& elements) {
    rage::swfSCRIPTARRAY* const pArray = new rage::swfSCRIPTARRAY;
    if (pArray != nullptr) {
        rage::swfSCRIPTARRAY::Construct(pArray, static_cast<int>(elements.size()), elements.data(), nullptr);
    }
    return rage::swfVALUE(static_cast<rage::swfBASE*>(pArray));
}

inline std::vector<rage::swfVALUE> GetElements(const rage::swfVALUE& array) {
    std::vector<rage::swfVALUE> elements;
    for (int i = 0; i < GetLength(array); ++i) {
        elements.push_back(GetElement(array, i));
    }
    return elements;
}

}  // namespace movieLists
