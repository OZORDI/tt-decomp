/**
 * ph_bound_load.hpp — parts shared by the text loaders (slot 36, Load_v110) of
 * the bounds. Private to src/physics.
 */
#pragma once

#include "ph_bound.hpp"
#include "ph_bound_tree.hpp"
#include "ph_tokenizer.hpp"

uint32_t phBound_LoadMaterial(void* tokenizer);  // @ 0x8228D308

namespace rage {
bool ph_TestCollisionFlag(uint32_t mask);              // @ 0x8228C1A0
bool ph_WarnsAboutBounds();                            // @ 0x8228C1C8
void ph_SetCollisionBits(uint32_t bits, bool enable);  // @ 0x82290F30
}

/** Skips a field name of up to 63 characters and reads the number after it. */
inline float phBoundLoad_NamedFloat(void* tokenizer) {
    char name[64];
    name[0] = '\0';
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    return phTokenizer_GetFloat(tokenizer);
}

/** The same for a whole number. */
inline int phBoundLoad_NamedInt(void* tokenizer) {
    char name[64];
    name[0] = '\0';
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    return phTokenizer_GetInt(tokenizer);
}

/** Optional "centroid:" and "cg:" vectors. Without the second, the first is also the center of gravity. */
inline void phBoundLoad_Centroids(phBound* bound, void* tokenizer) {
    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        bound->SetCentroidOffset(&centroid);
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
        phVec4 centerOfGravity;
        phTokenizer_GetVector3(tokenizer, &centerOfGravity.x);
        bound->m_cgOffset = centerOfGravity;
        bound->m_hasCGOffset = true;
    } else if (bound->m_hasCentroidOffset) {
        bound->m_cgOffset = bound->m_centroidOffset;
        bound->m_hasCGOffset = true;
    }
}

/** The number after "materials:", or 0 if that is not the next token. */
inline int phBoundLoad_MaterialCount(void* tokenizer) {
    return fiAsciiTokenizer_CheckToken(tokenizer, "materials:", true) ? phTokenizer_GetInt(tokenizer) : 0;
}

extern uint8_t g_physicsDisabled;  // @ 0x826064E0
