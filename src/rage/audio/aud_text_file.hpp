/**
 * aud_text_file.hpp — text files below $/audio, which have a label in front of most values
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"


namespace rage {

/** Constructor of the tokenizer, inlined in the original. pName is only for messages. */
inline void audOpenTokenizer(fiBaseTokenizer* pTokenizer, const char* pName, fiStream* pStream) {
    pTokenizer->Start(pName, pStream);
}

inline void audSkipLabel(fiBaseTokenizer* pTokenizer) {
    char aLabel[64];
    aLabel[0] = '\0';
    pTokenizer->fiAsciiTokenizer::GetToken(aLabel, sizeof(aLabel));
}

}  // namespace rage
