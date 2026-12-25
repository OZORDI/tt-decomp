/**
 * rage_dat.hpp — debug text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/data/dat_base.hpp"
#include <cstdint>

/**
 * DrawDebugText @ 0x8227DEC0 | size: 0x114
 * Draws debug text with a drop shadow at (x, y), returns next Y position.
 */
int DrawDebugText(int x, int y, const char* text, std::uint32_t color);
