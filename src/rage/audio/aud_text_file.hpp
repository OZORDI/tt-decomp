/**
 * aud_text_file.hpp — text files below $/audio, which have a label in front of most values
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"

/** Stack of folder names. */
struct fiAssetManager {
    char    m_folders[12][0x80];
    int32_t m_folderDepth;  // +0x600
};
extern fiAssetManager g_assetManager;                                                // @ 0x825D0080
extern void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);  // @ 0x822E2E60
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);                                  // @ 0x822E3040

namespace rage {

/** Constructor of the tokenizer, inlined in the original. pName is only for messages. */
inline void audOpenTokenizer(fiAsciiTokenizer* pTokenizer, const char* pName, fiStreamBuf* pStream) {
    pTokenizer->m_objectFlags = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pName));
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
