/**
 * ph_helpers.cpp — small helpers used by the physics loaders and constructors.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiAsciiTokenizer.hpp"
#include "ph_field_access.hpp"
#include "ph_tokenizer.hpp"
#include "rage/fiAsciiTokenizerState.hpp"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40

namespace {

const int kTokenSize = 0x80;

bool EqualIgnoringCase(const char* a, const char* b) { return _stricmp(a, b) == 0; }
bool EqualExactly(const char* a, const char* b) { return strcmp(a, b) == 0; }

/**
 * Reads one token and compares it with `name`. The token is put back when it
 * differs, or when `consume` is false; the current character is then restored.
 */
template <typename Compare>
bool MatchToken(void* tokenizer, const char* name, bool consume, Compare equal) {
    char token[kTokenSize];
    token[0] = '\0';

    int32_t& currentChar = phTokenizer(tokenizer).m_currentChar;
    const int32_t savedChar = currentChar;
    const int length = phTokenizer_GetToken(tokenizer, token, kTokenSize);
    const bool matched = length != 0 && equal(name, token);
    if (!matched || !consume) {
        static_cast<rage::fiAsciiTokenizerState*>(tokenizer)->PushToken(token, length);
        currentChar = savedChar;
    }
    return matched;
}

} // namespace

/** fiAsciiTokenizer_CheckTokenNoCase @ 0x822E59C8 (was ph_59C8) | size: 0xB8 — fiAsciiTokenizer: is the next token `name`, ignoring case */
bool fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume) {
    return MatchToken(tokenizer, name, (consume & 0xFF) != 0, EqualIgnoringCase);
}

/** fiAsciiTokenizer_CheckToken @ 0x822E5908 (was ph_5908) — fiAsciiTokenizer: is the next token exactly `name` */
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume) {
    return MatchToken(tokenizer, name, consume, EqualExactly);
}

/** rage::fiAsciiTokenizer::ExpectToken for a tokenizer in the original layout. */
void fiAsciiTokenizer_ExpectToken(void* tokenizer, const char* name) {
    static_cast<rage::fiAsciiTokenizer*>(tokenizer)->ExpectToken(name);
}

/** fiAsciiTokenizer_SkipBlock @ 0x822E5CC8 (was ph_5CC8) | size: 0x7C — reads up to the "}" of an opened block */
void fiAsciiTokenizer_SkipBlock(void* tokenizer) {
    char token[100];
    int depth = 1;
    do {
        phTokenizer_GetToken(tokenizer, token, static_cast<int>(sizeof token));
        if (token[0] == '{') {
            depth++;
        } else if (token[0] == '}') {
            depth--;
        }
    } while (depth > 0);
}

/**
 * rage_ConstructArray @ 0x820C0170 (was phJoint3Dof_0170_g) | size: 0x48
 *
 * Compiler helper: calls `constructor` for each of `count` array elements that
 * are `stride` bytes apart.
 */
void rage_ConstructArray(void* elements, int stride, int count, void* constructor) {
    typedef void (*Constructor)(void*);
    uint8_t* element = static_cast<uint8_t*>(elements);
    for (int i = count - 1; i >= 0; i--) {
        reinterpret_cast<Constructor>(constructor)(element);
        element += stride;
    }
}

/** ph_MemcpyWrapper @ 0x8256BB38 | size: 0x30 — memcpy with its own return value */
void* ph_MemcpyWrapper(void* destination, const void* source, size_t size) {
    memcpy(destination, source, size);
    return destination;
}

/**
 * ph_VtableInit @ 0x825764C8 | size: 0x18
 *
 * Stores the address of a constant block and the value 0x4A, probably its size,
 * through two pointers. What the block holds is not known.
 */
void ph_VtableInit(uint32_t* outTable, uint32_t* outSize) {
    *outTable = 0x82024320;
    *outSize = 0x4A;
}
