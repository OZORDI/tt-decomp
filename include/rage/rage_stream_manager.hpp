/**
 * rage_stream_manager.hpp — stream buffer reset and tokenizer bootstrap helpers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include "rage/fiStreamBuf.h"
#include "rage/fiAsciiTokenizerState.hpp"

namespace rage {

// One host descriptor shared by C and C++ callers.
using fiStreamBuf = ::fiStreamBuf;

int ResetStreamBuffer(fiStreamBuf* pStreamBuffer, std::int32_t resetWritePosition);

} // namespace rage
