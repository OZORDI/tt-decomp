/**
 * localized_text.hpp — texts of the current language for the Flash screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * Looks a string id up in the string table and copies it as UTF-8, always
 * terminated, at most `capacity` bytes. Two special characters of the texts
 * become '"', and line feeds become carriage returns. @ 0x82228990
 */
void CopyLocalizedText(const char* stringId, char* destination, uint32_t capacity);
