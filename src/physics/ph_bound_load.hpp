/**
 * ph_bound_load.hpp — parts shared by the text loaders (slot 36, Load_v110) of
 * the bounds. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "ph_tokenizer.hpp"

uint32_t phBound_LoadMaterial(void* tokenizer);  // @ 0x8228D308

/** Bits of g_phCollisionFlags. */
const uint32_t kReportEmptyBounds = 1;
const uint32_t kAlwaysCheckPolygons = 2;
const uint32_t kRemoveBadPolygons = 8;
const uint32_t kTrustPolygons = 0x10;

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

/** Optional "centroid:" and "cg:" vectors. Without the second, the first is also the centre of gravity. */
inline void phBoundLoad_Centroids(void* self, void* tokenizer) {
    phBoundLayout* bound = phLayout<phBoundLayout>(self);
    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        phGuestVCall<6>(self, static_cast<const phVec4*>(&centroid));
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
        phVec4 centreOfGravity;
        phTokenizer_GetVector3(tokenizer, &centreOfGravity.x);
        bound->m_cgOffset = centreOfGravity;
        bound->m_hasCGOffset = 1;
    } else if (bound->m_hasCentroidOffset) {
        bound->m_cgOffset = bound->m_centroidOffset;
        bound->m_hasCGOffset = 1;
    }
}

/** The number after "materials:", or 0 if that is not the next token. */
inline int phBoundLoad_MaterialCount(void* tokenizer) {
    return fiAsciiTokenizer_CheckToken(tokenizer, "materials:", true) ? phTokenizer_GetInt(tokenizer) : 0;
}
