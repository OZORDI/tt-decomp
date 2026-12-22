/**
 * cm_operators.hpp — Small functions the symbol list files under "cmOperatorCtor"
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * None of them belongs to the camera machine. Its operators (cmCond, cmLookup, the reporters, the remaps, ...) are
 * declared in src/rage/misc/rage_cm*.hpp.
 */
#pragma once

#include <cstdint>

/** Text of a number as the callers pass it. The first word is not used. */
struct textValue {
    void*       m_unk00;    // +0x00
    const char* m_pText;    // +0x04
};

// Converts the text to a float. False, and *pValue unchanged, without text.
bool textValue_ReadFloat(const textValue* self, float* pValue);     // @ 0x82186690

// Calls slot 2 of the texture factory, then slot 13 (1, 1) of the result while the flag at 0x8260660D is set.
void* textureFactory_CallSlot2(void* argument);                     // @ 0x822EC220
// Calls slot 10 of the texture factory with a third argument of 1.
void textureFactory_CallSlot10(void* argument1, void* argument2);   // @ 0x822EC3F0

// Sets the texture of stage 0. Null selects the default object at *0x825EBA20.
void SetFirstTexture(void* texture);                                // @ 0x822EC298
