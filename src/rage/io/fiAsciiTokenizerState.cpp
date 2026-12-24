/**
 * fiAsciiTokenizerState.cpp — how fiAsciiTokenizer reads characters and tokens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiAsciiTokenizer.hpp"

#include <cstring>

namespace rage {

namespace {

bool IsBlank(int character) {
    return character == ' ' || character == '\t' || character == '\n' || character == '\r' || character == 0;
}

/** The end of the file, -1, is never a delimiter: the original compares it with characters from 0 to 255. */
bool IsDelimiter(const char* delimiters, int character) {
    return delimiters != nullptr && character >= 0 && std::strchr(delimiters, character) != nullptr;
}

}  // namespace

/**
 * fiAsciiTokenizer::ReadChar @ 0x822E53F8 | size: 0x68
 *
 * A character that was put back comes first. It is signed there, so 0xFF looks like the end of the file.
 */
int fiAsciiTokenizer::ReadChar() {
    const int character = m_pushbackCount != 0 ? static_cast<signed char>(m_aPushbackBuffer[--m_pushbackCount])
                                               : fiStreamBuf_ReadByte(m_pStream);
    if (character == '\n') {
        ++m_lineNumber;
    }
    return character;
}

/**
 * fiAsciiTokenizer::PushToken @ 0x822E5310 | size: 0xE4
 *
 * Puts a token back, last character first, with a blank after it. A token with blanks gets quotes. The number of
 * the line stays.
 */
void fiAsciiTokenizer::PushToken(const char* token, int length) {
    m_pushbackCount = length + 1;
    const bool needsQuotes =
        token[0] != '"' && (std::strchr(token, ' ') != nullptr || std::strchr(token, '\t') != nullptr);
    int position = length;
    if (needsQuotes) {
        m_pushbackCount += 2;
        m_aPushbackBuffer[length + 2] = '"';
        position = length + 1;
    }
    for (; *token != '\0'; ++token) {
        m_aPushbackBuffer[position--] = *token;
    }
    if (needsQuotes) {
        m_aPushbackBuffer[1] = '"';
    }
    m_aPushbackBuffer[0] = ' ';
}

/** fiAsciiTokenizer::SkipComment @ 0x822E5460 | size: 0xF0 — a comment goes from a semicolon to the end of the line. */
void fiAsciiTokenizer::SkipComment() {
    if (m_currentChar != ';') {
        return;
    }
    while (m_currentChar != -1 && m_currentChar != '\n' && m_currentChar != '\r') {
        m_currentChar = ReadChar();
    }
}

/**
 * fiAsciiTokenizer::GetToken @ 0x822E5550 | size: 0x354
 *
 * Returns the length of what fits into `out`; the rest of a longer token is lost. Blanks end a token, except in
 * quotes, and so do the additional delimiters, one of which is skipped after the token.
 */
int fiAsciiTokenizer::GetToken(char* out, int outSize) {
    while (IsBlank(m_currentChar)) {
        m_currentChar = ReadChar();
    }

    int length = 0;
    if (m_currentChar == '"') {
        m_currentChar = ReadChar();
        while (m_currentChar != -1 && m_currentChar != '"') {
            if (length < outSize - 1) {
                out[length++] = static_cast<char>(m_currentChar);
            }
            m_currentChar = ReadChar();
        }
        m_currentChar = ReadChar();
    } else {
        while (m_currentChar != -1) {
            if (IsBlank(m_currentChar) || IsDelimiter(m_pAdditionalTokenDelimiters, m_currentChar)) {
                break;
            }
            if (m_currentChar == ';') {
                SkipComment();
                // Comments before the token
                while (length == 0) {
                    while (IsBlank(m_currentChar)) {
                        m_currentChar = ReadChar();
                    }
                    if (m_currentChar != ';') {
                        break;
                    }
                    SkipComment();
                }
            }
            if (m_currentChar != -1 && length < outSize - 1) {
                out[length++] = static_cast<char>(m_currentChar);
            }
            m_currentChar = ReadChar();
        }
    }

    if (IsDelimiter(m_pAdditionalTokenDelimiters, m_currentChar)) {
        m_currentChar = ReadChar();
    }
    if (out != nullptr) {
        out[length] = '\0';
    }
    return length;
}

/** fiAsciiTokenizer::Reset @ 0x822E52B0 | size: 0x5C — back to the start of the stream. */
void fiAsciiTokenizer::Reset() {
    fiStreamBuf_Reset(m_pStream, 0);
    m_pushbackCount = 0;
    m_lineNumber = 1;
    m_currentChar = ' ';
    m_aPushbackBuffer[0] = '\0';
    m_pAdditionalTokenDelimiters = nullptr;
    m_lineState = kLineStart;
}

}  // namespace rage
