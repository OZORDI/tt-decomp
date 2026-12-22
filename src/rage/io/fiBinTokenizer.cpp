/**
 * fiBinTokenizer.cpp — the tokenizer interface for binary files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiBinTokenizer.hpp"

#include <cstring>

#include "rage/fiStreamBuf.h"

extern "C" void nop_8240E6D0(const char* pFormat, ...);     // debug text, compiled out
/** Read little-endian values and return how many. @ 0x822E3C68 and 0x822E3CD8 */
extern "C" std::int32_t fiStreamBuf_ReadShorts(fiStreamBuf* pStream, std::uint16_t* pValues, std::int32_t count);
extern "C" std::int32_t fiStreamBuf_ReadInts(fiStreamBuf* pStream, std::uint32_t* pValues, std::int32_t count);

namespace rage {

namespace {

constexpr char kTextHeader[] = "type: a";       // @ 0x8203747C
constexpr char kBinaryHeader[] = "type: b";     // @ 0x82037474

void ReadFloats(fiStreamBuf* pStream, float* pValues, int count) {
    fiStreamBuf_ReadInts(pStream, reinterpret_cast<std::uint32_t*>(pValues), count);
}

/** Starts a tokenizer at the present place of a stream. Expanded inline in the original. */
void StartTokenizer(fiAsciiTokenizer& tokenizer, const char* pFileName, fiStreamBuf* pStream) {
    tokenizer.m_pFileName = pFileName;
    tokenizer.m_lineNumber = 1;
    tokenizer.m_pStream = pStream;
    tokenizer.m_currentChar = ' ';
    tokenizer.m_lineState = fiAsciiTokenizer::kLineStart;
    tokenizer.m_pushbackCount = 0;
    tokenizer.m_aPushbackBuffer[0] = '\0';
    tokenizer.m_pAdditionalTokenDelimiters = nullptr;
}

}  // namespace

// ── Readers: 0 at the end of the file ───────────────────────────

/** GetByte @ 0x822E6D18 | size: 0x3C */
int fiBinTokenizer::GetByte() {
    std::uint8_t value;
    return fiStreamBuf_Read(m_pStream, &value, 1) < 0 ? 0 : value;
}

/** GetShort @ 0x822E6D58 | size: 0x3C */
int fiBinTokenizer::GetShort() {
    std::uint16_t value;
    return fiStreamBuf_ReadShorts(m_pStream, &value, 1) < 0 ? 0 : value;
}

/** GetInt @ 0x822E6D98 | size: 0x3C */
int fiBinTokenizer::GetInt() {
    std::uint32_t value;
    return fiStreamBuf_ReadInts(m_pStream, &value, 1) < 0 ? 0 : static_cast<int>(value);
}

/** GetFloat @ 0x822E6DD8 | size: 0x50 */
float fiBinTokenizer::GetFloat() {
    std::uint32_t bits;
    if (fiStreamBuf_ReadInts(m_pStream, &bits, 1) < 0) {
        return 0.0f;
    }
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

/** GetVector2 @ 0x822E6E28 | size: 0xC */
void fiBinTokenizer::GetVector2(float out[2]) {
    ReadFloats(m_pStream, out, 2);
}

/** GetVector3 and GetVector3NoStage @ 0x822E6E38 | size: 0xC */
void fiBinTokenizer::GetVector3(float out[3]) {
    ReadFloats(m_pStream, out, 3);
}

void fiBinTokenizer::GetVector3NoStage(float out[3]) {
    ReadFloats(m_pStream, out, 3);
}

/** GetVector4 and GetVector4NoStage @ 0x822E6E48 | size: 0xC */
void fiBinTokenizer::GetVector4(float out[4]) {
    ReadFloats(m_pStream, out, 4);
}

void fiBinTokenizer::GetVector4NoStage(float out[4]) {
    ReadFloats(m_pStream, out, 4);
}

int fiBinTokenizer::MatchIntField(const char* /*name*/) { return GetInt(); }
float fiBinTokenizer::MatchFloatField(const char* /*name*/) { return GetFloat(); }
void fiBinTokenizer::MatchVector4Field(const char* /*name*/, float out[4]) { GetVector4(out); }
void fiBinTokenizer::MatchVector3Field(const char* /*name*/, float out[3]) { GetVector3(out); }
void fiBinTokenizer::MatchVector4NoStageField(const char* /*name*/, float out[4]) { GetVector4NoStage(out); }
void fiBinTokenizer::MatchVector3NoStageField(const char* /*name*/, float out[3]) { GetVector3NoStage(out); }
void fiBinTokenizer::MatchVector2Field(const char* /*name*/, float out[2]) { GetVector2(out); }

int fiBinTokenizer::ExpectInt(const char* /*name*/) { return GetInt(); }
float fiBinTokenizer::ExpectFloat(const char* /*name*/) { return GetFloat(); }
void fiBinTokenizer::ExpectVector4(const char* /*name*/, float out[4]) { GetVector4(out); }
void fiBinTokenizer::ExpectVector3(const char* /*name*/, float out[3]) { GetVector3(out); }
void fiBinTokenizer::ExpectVector4NoStage(const char* /*name*/, float out[4]) { GetVector4NoStage(out); }
void fiBinTokenizer::ExpectVector3NoStage(const char* /*name*/, float out[3]) { GetVector3NoStage(out); }
void fiBinTokenizer::ExpectVector2(const char* /*name*/, float out[2]) { GetVector2(out); }

// ── Writers: true if everything was written ─────────────────────

/** Expanded inline in the original. */
bool fiBinTokenizer::WriteBytes(const void* pData, int size) {
    return fiStreamBuf_Write(m_pStream, pData, size) == size;
}

/** WriteStringPadded @ 0x822E6ED0 | size: 0xA0 — writes the text and its final zero; no tabs. */
bool fiBinTokenizer::WriteStringPadded(const char* text, unsigned /*tabCount*/) {
    const int length = text != nullptr ? static_cast<int>(std::strlen(text)) : 0;
    return WriteBytes(text, length) && fiStreamBuf_Write(m_pStream, "", 1) != 0;
}

/** WriteByte @ 0x822E6F70 | size: 0x48 */
bool fiBinTokenizer::WriteByte(int value) {
    const std::uint8_t byte = static_cast<std::uint8_t>(value);
    return WriteBytes(&byte, sizeof(byte));
}

/** WriteShort @ 0x822E6FB8 | size: 0x48 */
bool fiBinTokenizer::WriteShort(int value) {
    const std::uint16_t half = static_cast<std::uint16_t>(value);
    return WriteBytes(&half, sizeof(half));
}

/** WriteInt @ 0x822E7000 | size: 0x44 */
bool fiBinTokenizer::WriteInt(int value) {
    return WriteBytes(&value, sizeof(value));
}

/** WriteFloat @ 0x822E7048 | size: 0x44 */
bool fiBinTokenizer::WriteFloat(float value) {
    return WriteBytes(&value, sizeof(value));
}

/** WriteVector2 @ 0x822E7090 | size: 0x3C */
bool fiBinTokenizer::WriteVector2(const float value[2]) {
    return WriteBytes(value, 2 * sizeof(float));
}

/** WriteVector3 and WriteVector4 @ 0x822E70D0 | size: 0x3C */
bool fiBinTokenizer::WriteVector3(const float value[3]) {
    return WriteBytes(value, 4 * sizeof(float));
}

bool fiBinTokenizer::WriteVector4(const float value[4]) {
    return WriteBytes(value, 4 * sizeof(float));
}

// ── fiTokenizerPair ─────────────────────────────────────────────

/** fiTokenizerPair::Start @ 0x822E7110 | size: 0x16C */
fiAsciiTokenizer* fiTokenizerPair::Start(const char* pFileName, fiStreamBuf* pStream) {
    char header[0x50];
    constexpr int kHeaderLength = sizeof(kTextHeader) - 1;
    if (fiStreamBuf_Read(pStream, header, kHeaderLength) < 0) {
        nop_8240E6D0("couldn't get header string");
    }
    header[kHeaderLength] = '\0';

    fiAsciiTokenizer* const pTokenizer =
        std::strcmp(header, kTextHeader) != 0 && std::strcmp(header, kBinaryHeader) == 0 ? &m_binary : &m_ascii;
    StartTokenizer(*pTokenizer, pFileName, pStream);
    return pTokenizer;
}

} // namespace rage
