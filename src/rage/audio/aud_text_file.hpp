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
inline void audOpenTokenizer(fiAsciiTokenizer* pTokenizer, const char* pName, fiStreamBuf* pStream) {
    pTokenizer->m_pFileName = pName;
    pTokenizer->m_lineNumber = 1;
    pTokenizer->m_pStream = pStream;
    pTokenizer->m_currentChar = ' ';
    pTokenizer->m_lineState = fiAsciiTokenizer::kLineStart;
}

inline void audSkipLabel(fiAsciiTokenizer* pTokenizer) {
    char aLabel[64];
    aLabel[0] = '\0';
    pTokenizer->fiAsciiTokenizer::GetToken(aLabel, sizeof(aLabel));
}

}  // namespace rage
