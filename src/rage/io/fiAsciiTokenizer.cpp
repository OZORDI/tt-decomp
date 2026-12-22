/**
 * fiAsciiTokenizer.cpp — RAGE text tokenizer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Reads and writes the engine's text formats (tuning files, archetypes, skeletons)
 * through a fiStreamBuf. The character-level scanner is fiAsciiTokenizerState::ReadToken;
 * this file holds the typed readers and the writer. All 38 vtable slots are here.
 */

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"

#include <strings.h>

#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

extern "C" {

// ─────────────────────────────────────────────────────────────────────────────
// Names other files link against. The bodies below are NOT reconstructed.
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x8215CE30 | size: 0xC0. Really an asset-path setup: it passes its second argument to
// 0x822E26E8 (search-path list at 0x825D0080), copies the third, a string of up to 63
// characters, to 0x825EBC60, then writes 0xFF000000 to object +0x04 and 0 to byte +0x1CC.
// TODO: render_loop.c passes two words here that the original treats as string pointers.
void fiAsciiTokenizer_InitializeTokenizer(void* object) {
    (void)object;
}

// @ 0x8222CFA8 | size: 0x1A8. string::assign(begin, end) for a string with a 16-byte inline
// buffer, end pointer at +0x10 and start pointer at +0x14.
// TODO: needs the append half at 0x8222D5E8.
void fiAsciiTokenizer_SetString(void* string, const char* begin, const char* end) {
    (void)string;
    (void)begin;
    (void)end;
}

// @ 0x82432628 | size: 0x250. The CRT tan().
float fiAsciiTokenizer_2628_g(float angle) {
    return static_cast<float>(std::tan(static_cast<double>(angle)));
}

int fiAsciiTokenizer_0030_g(char* out, const char* format, ...) {
    va_list args;
    va_start(args, format);
    // The original has no buffer size to pass on.
    const int length = std::vsnprintf(out, INT32_MAX, format, args);
    va_end(args);
    return length;
}

double jumptable_2B80(const char* text) {
    return std::atof(text);
}

} // extern "C"

namespace rage {

namespace {

// CRT atoi. @ 0x82432120
int ParseInt(const char* text) {
    return static_cast<int>(std::strtol(text, nullptr, 10));
}

bool IsDigit(char c) {
    return c >= '0' && c <= '9';
}

bool IsBlank(int character) {
    return character == ' ' || character == '\t' || character == '\n' || character == '\r' || character == 0;
}

} // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Token access
// ─────────────────────────────────────────────────────────────────────────────

fiAsciiTokenizer::~fiAsciiTokenizer() = default;

/** GetToken @ 0x822E5550 — the scanner itself is in fiAsciiTokenizerState. */
int fiAsciiTokenizer::GetToken(char* out, int outSize) {
    return reinterpret_cast<fiAsciiTokenizerState*>(this)->ReadToken(out, outSize);
}

/** fiAsciiTokenizer::SkipLine @ 0x822E5C00 | size: 0xC8 */
void fiAsciiTokenizer::SkipLine() {
    int character;
    do {
        character = m_pushbackCount != 0 ? static_cast<signed char>(m_aPushbackBuffer[--m_pushbackCount])
                                         : fiStreamBuf_ReadByte(m_pStream);
        if (character == '\n') {
            ++m_lineNumber;
        }
    } while (character != '\n' && character != -1);
}

/** ExpectToken @ 0x822E58A8 | size: 0x60 */
void fiAsciiTokenizer::ExpectToken(const char* expected) {
    char token[64];
    token[0] = '\0';
    if (GetToken(token, sizeof(token)) != 0) {
        (void)strcasecmp(expected, token);
    }
}

/**
 * ReadLine @ 0x822E5A70 | size: 0x190
 *
 * Blanks at the end of the line are cut off. A comment is left out, but its
 * semicolon is not. The line feed that ends a line is not counted twice, unlike
 * in GetToken, and the lookahead character is not used.
 */
int fiAsciiTokenizer::ReadLine(char* out, int outSize, int /*delimiter*/, bool skipsBlanks) {
    int length = 0;
    bool isAtStart = true;
    while (length < outSize - 1) {
        const int character = m_pushbackCount != 0
            ? static_cast<signed char>(m_aPushbackBuffer[--m_pushbackCount])
            : fiStreamBuf_ReadByte(m_pStream);
        if (character == '\n') {
            ++m_lineNumber;
            break;
        }
        if (character == -1) {
            if (length == 0) {
                length = -1;
            }
            break;
        }
        if (character == ';') {
            reinterpret_cast<fiAsciiTokenizerState*>(this)->SkipComment();
        }
        if (skipsBlanks && isAtStart && IsBlank(character)) {
            continue;
        }
        out[length++] = static_cast<char>(character);
        isAtStart = false;
    }

    while (length > 0 && IsBlank(out[length - 1])) {
        --length;
    }
    if (length >= 0) {
        out[length] = '\0';
    }
    return length;
}

/** SkipToken @ 0x822E6260 | size: 0x40 */
void fiAsciiTokenizer::SkipToken() {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
}

// ─────────────────────────────────────────────────────────────────────────────
// Plain values
// ─────────────────────────────────────────────────────────────────────────────

/** GetIntTrampoline @ 0x822E5E78 | size: 0x10 */
int fiAsciiTokenizer::GetIntTrampoline() {
    return GetInt();
}

/** vfn_3 @ 0x822E5E78 — shares slot 2's code. */
int fiAsciiTokenizer::vfn_3() {
    return GetInt();
}

/** GetInt @ 0x822E5E88 | size: 0x80. Tokens that do not start like a number read as 0. */
int fiAsciiTokenizer::GetInt() {
    char token[32];
    token[0] = '\0';
    const int length = GetToken(token, sizeof(token));
    return (length != 0 && token[0] == '-') || IsDigit(token[0]) ? ParseInt(token) : 0;
}

/** GetFloat @ 0x822E5F08 | size: 0x90 */
float fiAsciiTokenizer::GetFloat() {
    char token[32];
    token[0] = '\0';
    const int length = GetToken(token, sizeof(token));
    if ((length != 0 && token[0] == '-') || token[0] == '.' || IsDigit(token[0])) {
        return static_cast<float>(jumptable_2B80(token));
    }
    return 0.0f;
}

/** GetVector2 @ 0x822E5F98 | size: 0x60 */
void fiAsciiTokenizer::GetVector2(float out[2]) {
    out[0] = GetFloat();
    out[1] = GetFloat();
}

/** GetVector3NoStage @ 0x822E5FF8 | size: 0x78 */
void fiAsciiTokenizer::GetVector3NoStage(float out[3]) {
    out[0] = GetFloat();
    out[1] = GetFloat();
    out[2] = GetFloat();
}

/** GetVector4NoStage @ 0x822E6070 | size: 0x90 */
void fiAsciiTokenizer::GetVector4NoStage(float out[4]) {
    out[0] = GetFloat();
    out[1] = GetFloat();
    out[2] = GetFloat();
    out[3] = GetFloat();
}

/** GetVector3 @ 0x822E6100 | size: 0x90. Writes the output only once all values are read. */
void fiAsciiTokenizer::GetVector3(float out[3]) {
    const float x = GetFloat();
    const float y = GetFloat();
    const float z = GetFloat();
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

/** GetVector4 @ 0x822E6190 | size: 0xD0. Writes the output only once all values are read. */
void fiAsciiTokenizer::GetVector4(float out[4]) {
    const float x = GetFloat();
    const float y = GetFloat();
    const float z = GetFloat();
    const float w = GetFloat();
    out[0] = x;
    out[1] = y;
    out[2] = z;
    out[3] = w;
}

// ─────────────────────────────────────────────────────────────────────────────
// "Match" values: one token is read and dropped first. The name is never checked.
// ─────────────────────────────────────────────────────────────────────────────

/** MatchIntField @ 0x822E62A0 | size: 0x60 */
int fiAsciiTokenizer::MatchIntField(const char* /*name*/) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    return GetInt();
}

/** MatchFloatField @ 0x822E6300 | size: 0x60 */
float fiAsciiTokenizer::MatchFloatField(const char* /*name*/) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    return GetFloat();
}

/** MatchVector4Field @ 0x822E6520 | size: 0x70 */
void fiAsciiTokenizer::MatchVector4Field(const char* /*name*/, float out[4]) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    GetVector4(out);
}

/** MatchVector3Field @ 0x822E64B0 | size: 0x70 */
void fiAsciiTokenizer::MatchVector3Field(const char* /*name*/, float out[3]) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    GetVector3(out);
}

/** MatchVector4NoStageField @ 0x822E6440 | size: 0x70 */
void fiAsciiTokenizer::MatchVector4NoStageField(const char* /*name*/, float out[4]) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    GetVector4NoStage(out);
}

/** MatchVector3NoStageField @ 0x822E63D0 | size: 0x70 */
void fiAsciiTokenizer::MatchVector3NoStageField(const char* /*name*/, float out[3]) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    GetVector3NoStage(out);
}

/** MatchVector2Field @ 0x822E6360 | size: 0x70 */
void fiAsciiTokenizer::MatchVector2Field(const char* /*name*/, float out[2]) {
    char token[64];
    token[0] = '\0';
    GetToken(token, sizeof(token));
    GetVector2(out);
}

// ─────────────────────────────────────────────────────────────────────────────
// "Expect" values: one token is read and compared with the name, then the value is read.
// A mismatch is not reported.
// ─────────────────────────────────────────────────────────────────────────────

/** ExpectInt @ 0x822E6590 | size: 0x40 */
int fiAsciiTokenizer::ExpectInt(const char* name) {
    ExpectToken(name);
    return GetInt();
}

/** ExpectFloat @ 0x822E65D0 | size: 0x40 */
float fiAsciiTokenizer::ExpectFloat(const char* name) {
    ExpectToken(name);
    return GetFloat();
}

/** ExpectVector4 @ 0x822E6750 | size: 0x50 */
void fiAsciiTokenizer::ExpectVector4(const char* name, float out[4]) {
    ExpectToken(name);
    GetVector4(out);
}

/** ExpectVector3 @ 0x822E6700 | size: 0x50 */
void fiAsciiTokenizer::ExpectVector3(const char* name, float out[3]) {
    ExpectToken(name);
    GetVector3(out);
}

/** ExpectVector4NoStage @ 0x822E66B0 | size: 0x50 */
void fiAsciiTokenizer::ExpectVector4NoStage(const char* name, float out[4]) {
    ExpectToken(name);
    GetVector4NoStage(out);
}

/** ExpectVector3NoStage @ 0x822E6660 | size: 0x50 */
void fiAsciiTokenizer::ExpectVector3NoStage(const char* name, float out[3]) {
    ExpectToken(name);
    GetVector3NoStage(out);
}

/** ExpectVector2 @ 0x822E6610 | size: 0x50 */
void fiAsciiTokenizer::ExpectVector2(const char* name, float out[2]) {
    ExpectToken(name);
    GetVector2(out);
}

// ─────────────────────────────────────────────────────────────────────────────
// Writing
// ─────────────────────────────────────────────────────────────────────────────

/** WriteBlockOpen @ 0x822E67A0 | size: 0x88. Indent, "{", new line, one level deeper. */
void fiAsciiTokenizer::WriteBlockOpen() {
    for (int tabs = m_indentDepth; tabs != 0; --tabs) {
        fiStreamBuf_WriteByte(m_pStream, '\t');
    }
    fiStreamBuf_WriteByte(m_pStream, '{');
    fiStreamBuf_WriteByte(m_pStream, '\r');
    fiStreamBuf_WriteByte(m_pStream, '\n');
    ++m_indentDepth;
}

/** WriteBlockClose @ 0x822E6828 | size: 0x80. One level shallower, indent, "}", new line. */
void fiAsciiTokenizer::WriteBlockClose() {
    --m_indentDepth;
    for (int tabs = m_indentDepth; tabs != 0; --tabs) {
        fiStreamBuf_WriteByte(m_pStream, '\t');
    }
    fiStreamBuf_WriteByte(m_pStream, '}');
    fiStreamBuf_WriteByte(m_pStream, '\r');
    fiStreamBuf_WriteByte(m_pStream, '\n');
}

/** WriteIndent @ 0x822E68A8 | size: 0x80. Does nothing if this line is already indented. */
void fiAsciiTokenizer::WriteIndent() {
    if (m_lineState != kIndented) {
        for (int tabs = m_indentDepth; tabs != 0; --tabs) {
            fiStreamBuf_WriteByte(m_pStream, '\t');
        }
    }
    m_lineState = kIndented;
}

/** WriteNewLine @ 0x822E6928 | size: 0x70. Does nothing at the start of a line. */
void fiAsciiTokenizer::WriteNewLine() {
    if (m_lineState != kLineStart) {
        fiStreamBuf_WriteByte(m_pStream, '\r');
        fiStreamBuf_WriteByte(m_pStream, '\n');
    }
    m_lineState = kLineStart;
}

/** SetIndentDepth @ 0x820C2E08 | size: 0x10. Adds to the depth; it does not replace it. */
void fiAsciiTokenizer::SetIndentDepth(int delta) {
    m_indentDepth += delta;
}

// Shared tail of the value writers (inlined in each of them in the original).
bool fiAsciiTokenizer::WriteText(const char* text, int length) {
    return fiStreamBuf_Write(m_pStream, text, length) == length;
}

/** WriteVector4 @ 0x822E6C58 | size: 0xA8. The only writer that uses plain %g. */
bool fiAsciiTokenizer::WriteVector4(const float value[4]) {
    char text[128];
    m_lineState = kMidLine;
    const int length = fiAsciiTokenizer_0030_g(text, "%g\t%g\t%g\t%g ", value[0], value[1], value[2], value[3]);
    return WriteText(text, length);
}

/** WriteVector3 @ 0x822E6BC0 | size: 0x98 */
bool fiAsciiTokenizer::WriteVector3(const float value[3]) {
    char text[128];
    m_lineState = kMidLine;
    const int length = fiAsciiTokenizer_0030_g(text, "%.8g\t%.8g\t%.8g ", value[0], value[1], value[2]);
    return WriteText(text, length);
}

/** WriteVector2 @ 0x822E6B30 | size: 0x90 */
bool fiAsciiTokenizer::WriteVector2(const float value[2]) {
    char text[128];
    m_lineState = kMidLine;
    const int length = fiAsciiTokenizer_0030_g(text, "%.8g\t%.8g ", value[0], value[1]);
    return WriteText(text, length);
}

/** WriteFloat @ 0x822E6AB8 | size: 0x78 */
bool fiAsciiTokenizer::WriteFloat(float value) {
    char text[64];
    m_lineState = kMidLine;
    const int length = fiAsciiTokenizer_0030_g(text, "%.8g ", value);
    return WriteText(text, length);
}

/** WriteInt @ 0x822E6A40 | size: 0x78 */
bool fiAsciiTokenizer::WriteInt(int value) {
    char text[64];
    m_lineState = kMidLine;
    const int length = fiAsciiTokenizer_0030_g(text, "%d ", value);
    return WriteText(text, length);
}

/**
 * WriteStringPadded @ 0x822E6998 | size: 0xA8
 *
 * Writes the text and then tabCount tabs. An empty string is written as "" so that it can
 * be read back as a token. Returns true if every text byte was written.
 */
bool fiAsciiTokenizer::WriteStringPadded(const char* text, unsigned tabCount) {
    m_lineState = kMidLine;
    if (text[0] == '\0') {
        text = "\"\"";
    }
    int length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    const int written = fiStreamBuf_Write(m_pStream, text, length);
    for (unsigned tab = tabCount; tab != 0; --tab) {
        fiStreamBuf_WriteByte(m_pStream, '\t');
    }
    return written == length;
}

/** WriteString @ 0x822E6D00 | size: 0x18 */
bool fiAsciiTokenizer::WriteString(const char* text) {
    return WriteStringPadded(text, 0);
}

} // namespace rage
