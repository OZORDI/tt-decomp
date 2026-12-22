/**
 * fiAsciiTokenizerState.cpp — Recovered token input and replay operations.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/fiAsciiTokenizerState.hpp"
#include "rage/rage_stream_manager.hpp"

#include <cstring>

namespace {
bool IsTokenSpace(std::int32_t character) {
    // The binary recognizes these five values, not the locale's isspace set.
    return character == 0 || character == ' ' || character == '\t' ||
           character == '\n' || character == '\r';
}

bool IsAdditionalDelimiter(const char* delimiters, std::int32_t character) {
    // ph_21B0 compares the full character word against zero-extended bytes.
    // Unlike a native strchr call with -1, it cannot match a 0xFF byte for EOF.
    return delimiters != nullptr && character >= 0 && character <= 255 &&
           std::strchr(delimiters, character) != nullptr;
}
} // namespace

namespace rage {

/**
 * fiAsciiTokenizerState::ReadChar (ph_53F8) @ 0x822E53F8 | size: 0x68
 *
 * Replay bytes before reading the stream. Replayed bytes are sign-extended;
 * stream bytes are zero-extended. Preserve that asymmetry, including replayed
 * 0xFF comparing equal to EOF. Only LF increments the line word.
 */
std::int32_t fiAsciiTokenizerState::ReadChar() {
    std::int32_t character;
    if (m_pushbackCount != 0) {
        --m_pushbackCount;
        const auto byte = static_cast<std::uint8_t>(m_aPushbackBuffer[m_pushbackCount]);
        character = byte < 128 ? static_cast<std::int32_t>(byte) : static_cast<std::int32_t>(byte) - 256;
    } else {
        character = fiStreamBuf_ReadByte(m_pInputStream);
    }
    if (character == '\n') {
        const std::uint32_t nextLine = static_cast<std::uint32_t>(m_lineNumber) + 1u;
        std::memcpy(&m_lineNumber, &nextLine, sizeof(nextLine));
    }
    return character;
}

/**
 * fiAsciiTokenizerState::PushToken (ph_5310) @ 0x822E5310 | size: 0xE4
 *
 * Replace replay storage with a reversed token and a trailing space. Add quotes
 * for embedded spaces/tabs unless the token already starts with a quote. The
 * original does not adjust the current lookahead or undo line accounting.
 */
void fiAsciiTokenizerState::PushToken(const char* token, std::int32_t tokenLength) {
    m_pushbackCount = tokenLength + 1;
    const bool addQuotes = token[0] != '"' &&
        (std::strchr(token, ' ') != nullptr || std::strchr(token, '\t') != nullptr);
    std::int32_t destination = tokenLength;
    if (addQuotes) {
        m_pushbackCount += 2;
        m_aPushbackBuffer[tokenLength + 2] = '"';
        ++destination;
    }

    for (const char* source = token; *source != '\0'; ++source, --destination) {
        m_aPushbackBuffer[destination] = *source;
    }
    if (addQuotes) {
        m_aPushbackBuffer[1] = '"';
    }
    m_aPushbackBuffer[0] = ' ';
}

/**
 * fiAsciiTokenizerState::SkipComment (ph_5460) @ 0x822E5460 | size: 0xF0
 *
 * A semicolon starts a comment. Leave its terminating CR, LF, or EOF in the
 * lookahead rather than skipping it. Other starting characters do nothing.
 */
void fiAsciiTokenizerState::SkipComment() {
    if (m_currentChar != ';') {
        return;
    }
    for (; m_currentChar != -1 && m_currentChar != '\n' && m_currentChar != '\r';) {
        m_currentChar = ReadChar();
    }
}

/**
 * fiAsciiTokenizerState::ReadToken (fiAsciiTokenizer_vfn_1)
 * @ 0x822E5550 | size: 0x354
 *
 * Preserve branch order, including comments encountered after a partial token
 * and quotes reached after a leading comment. Truncation limits storage only.
 * Delimiters are checked again at the common exit and consumed there.
 */
std::int32_t fiAsciiTokenizerState::ReadToken(char* output, std::int32_t outputCapacity) {
    for (; IsTokenSpace(m_currentChar);) {
        m_currentChar = ReadChar();
    }

    std::int32_t stored = 0;
    if (m_currentChar == '"') {
        m_currentChar = ReadChar();
        for (; m_currentChar != -1 && m_currentChar != '"';) {
            if (stored < outputCapacity - 1) {
                const auto byte = static_cast<std::uint8_t>(m_currentChar);
                std::memcpy(output + stored, &byte, sizeof(byte));
                ++stored;
            }
            m_currentChar = ReadChar();
        }
        // Even an unterminated quote performs this extra read at EOF.
        m_currentChar = ReadChar();
    } else {
        for (; m_currentChar != -1;) {
            if (IsTokenSpace(m_currentChar) ||
                IsAdditionalDelimiter(m_pAdditionalTokenDelimiters, m_currentChar)) {
                break;
            }
            if (m_currentChar == ';') {
                SkipComment();
                if (stored == 0) {
                    for (;;) {
                        for (; IsTokenSpace(m_currentChar);) {
                            m_currentChar = ReadChar();
                        }
                        if (m_currentChar != ';') {
                            break;
                        }
                        SkipComment();
                    }
                }
            }
            // The original resumes here after comment handling; it does not
            // restart quote recognition or repeat the delimiter test first.
            if (m_currentChar != -1 && stored < outputCapacity - 1) {
                const auto byte = static_cast<std::uint8_t>(m_currentChar);
                std::memcpy(output + stored, &byte, sizeof(byte));
                ++stored;
            }
            m_currentChar = ReadChar();
        }
    }

    if (IsAdditionalDelimiter(m_pAdditionalTokenDelimiters, m_currentChar)) {
        m_currentChar = ReadChar();
    }
    if (output != nullptr) {
        output[stored] = '\0';
    }
    return stored;
}

/**
 * InitializeAsciiTokenizerState (rage_52B0_1) @ 0x822E52B0 | size: 0x5C
 *
 * Reset after seeking, even when the seek fails. +0x9C is the optional delimiter
 * pointer; the unrelated +0xA0 word and the rest of replay storage are preserved.
 */
void InitializeAsciiTokenizerState(fiAsciiTokenizerState* state) {
    if (state == nullptr) {
        return;
    }
    if (state->m_pInputStream != nullptr) {
        ResetStreamBuffer(state->m_pInputStream, 0);
    }
    state->m_pushbackCount = 0;
    state->m_lineNumber = 1;
    state->m_currentChar = ' ';
    state->m_aPushbackBuffer[0] = '\0';
    state->m_pAdditionalTokenDelimiters = nullptr;
    state->m_parseMode = 2;
}

} // namespace rage

extern "C" void rage_52B0_1(rage::fiAsciiTokenizerState* state) {
    rage::InitializeAsciiTokenizerState(state);
}
