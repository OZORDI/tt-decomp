/**
 * par_stream_in_xml.cpp — reads elements from an XML file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * TODO: Match (0x824197B8), ReadPattern (0x82419920), ReadDataBlock (0x8241A3A0) and ReadTag
 * (0x8241A8E8) are not here yet.
 */

#include <cstdlib>
#include <cstring>

#include "rage/par_stream.hpp"
#include "rage/par_tree.hpp"

namespace rage {

namespace {

constexpr int END_OF_FILE = -1;
/** ReadTextChar adds this to characters that were written as an entity. */
constexpr int ENTITY = 0x100;
/** The original does not limit the length of names either. */
constexpr int NAME_SIZE = 0x80;

/** The value of a base64 digit, 0 for other characters. @ 0x824194E8 | size: 0x7C */
uint8_t DecodeBase64Digit(char character) {
    if (character >= 'A' && character <= 'Z') {
        return static_cast<uint8_t>(character - 'A');
    }
    if (character >= 'a' && character <= 'z') {
        return static_cast<uint8_t>(character - 'a' + 26);
    }
    if (character >= '0' && character <= '9') {
        return static_cast<uint8_t>(character - '0' + 52);
    }
    if (character == '+') {
        return 62;
    }
    return character == '/' ? 63 : 0;
}

bool IsNameCharacter(int character) {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z')
        || (character >= '0' && character <= '9') || character == ':' || character == '_' || character == '.'
        || character == '-';
}

bool IsSpace(int character) {
    return character == ' ' || character == '\t' || character == '\r' || character == '\f' || character == '\n';
}

} // namespace

/** Inlined by the original. Characters from UnreadChar are signed, so 0xFF looks like the end of the file. */
int parStreamInXml::ReadChar() {
    if (m_unreadCount > 0) {
        return static_cast<signed char>(m_unread[--m_unreadCount]);
    }
    return fiStreamBuf_ReadByte(m_stream);
}

void parStreamInXml::UnreadChar(int character) {
    m_unread[m_unreadCount++] = static_cast<char>(character);
}

/** rage::parStreamInXml::Unread @ 0x82419428 | size: 0x60 — the first character of the text will be read first. */
void parStreamInXml::Unread(const char* text, int length) {
    if (length < 0) {
        length = static_cast<int>(strlen(text));
    }
    for (int i = length - 1; i >= 0; --i) {
        UnreadChar(text[i]);
    }
}

/** rage::parStreamInXml::ReadHeader @ 0x82419570 | size: 0x34 */
void parStreamInXml::ReadHeader(uint32_t magic) {
    char bytes[sizeof(magic)];
    memcpy(bytes, &magic, sizeof(bytes));
    for (int i = sizeof(bytes) - 1; i >= 0; --i) {
        UnreadChar(bytes[i]);
    }
}

/**
 * rage::parStreamInXml::ReadTextChar @ 0x824195A8 | size: 0x210
 *
 * Reads a character or an entity. The character after the letters of the entity is lost, whatever it
 * is. Unknown entities become '?'.
 */
int parStreamInXml::ReadTextChar() {
    const int character = ReadChar();
    if (character != '&') {
        return character;
    }

    char name[8];
    int length = 0;
    for (int letter = ReadChar(); letter >= 'a' && letter <= 'z'; letter = ReadChar()) {
        if (length < 7) {
            name[length++] = static_cast<char>(letter);
        }
    }
    name[length] = '\0';

    if (strcmp(name, "lt") == 0) {
        return ENTITY + '<';
    }
    if (strcmp(name, "gt") == 0) {
        return ENTITY + '>';
    }
    if (strcmp(name, "apos") == 0) {
        return ENTITY + '\'';
    }
    if (strcmp(name, "quot") == 0) {
        return ENTITY + '"';
    }
    return ENTITY + (strcmp(name, "amp") == 0 ? '&' : '?');
}

/** rage::parStreamInXml::MatchChar @ 0x82419890 | size: 0x90 — another character is not consumed. */
bool parStreamInXml::MatchChar(char character, bool consume) {
    const int next = ReadChar();
    if (next != character || !consume) {
        UnreadChar(next);
    }
    return next == character;
}

/** rage::parStreamInXml::ReadWord @ 0x824199E8 | size: 0x150 — returns the length, which has no limit. */
int parStreamInXml::ReadWord(char* word) {
    int length = 0;
    int character = ReadChar();
    while (IsNameCharacter(character)) {
        word[length++] = static_cast<char>(character);
        character = ReadChar();
    }
    word[length] = '\0';
    if (character >= 0) {
        UnreadChar(character);
    }
    return length;
}

/** rage::parStreamInXml::SkipPast @ 0x82419B38 | size: 0xE0 — never returns if the text is not in the file. */
void parStreamInXml::SkipPast(const char* text) {
    do {
        while (ReadChar() != text[0]) {
        }
    } while (!Match(text + 1, true));
}

/**
 * rage::parStreamInXml::SkipSpace @ 0x82419C18 | size: 0x250
 *
 * If a buffer is given, it receives the white space with a terminator, and the function returns the
 * number of characters with the terminator. Pass a size of -1 without a buffer. Besides comments
 * `skipComments` skips other tags that begin with an exclamation mark or a question mark.
 */
int parStreamInXml::SkipSpace(bool skipComments, char* buffer, int size) {
    int count = buffer != nullptr ? 0 : size - 2;
    bool isSpace = true;
    while (isSpace && count < size - 1) {
        const int character = ReadChar();
        if (skipComments && character == '<') {
            if (Match("!--", true)) {
                SkipPast("-->");
            } else if (MatchChar('!', true)) {
                int depth = 1;
                do {
                    const int next = ReadChar();
                    if (next == '<') {
                        ++depth;
                    } else if (next == '>') {
                        --depth;
                    }
                } while (depth > 0);
            } else if (MatchChar('?', true)) {
                SkipPast("?>");
            } else {
                UnreadChar('<');
                isSpace = false;
            }
        } else if (!IsSpace(character)) {
            UnreadChar(character);
            isSpace = false;
        } else if (buffer != nullptr) {
            buffer[count++] = static_cast<char>(character);
        }
    }

    if (buffer != nullptr) {
        buffer[count++] = '\0';
    }
    return count;
}

/**
 * rage::parStreamInXml::ReadBase64 @ 0x82419E68 | size: 0x3C4
 *
 * Decodes until the buffer is full, or to the next tag. Bytes of the last group that do not fit into
 * the buffer are kept for the next call.
 */
int parStreamInXml::ReadBase64(char* buffer, int size) {
    int count = 0;
    if (m_base64RestCount == 2) {
        buffer[count++] = static_cast<char>(m_base64Rest >> 8);
    }
    if (m_base64RestCount == 1 || m_base64RestCount == 2) {
        buffer[count++] = static_cast<char>(m_base64Rest);
    }
    m_base64RestCount = 0;
    m_base64Rest = 0;

    while (count < size) {
        SkipSpace(false, nullptr, -1);
        char digits[4];
        digits[0] = static_cast<char>(ReadChar());
        if (digits[0] == '<') {
            m_hasMoreData = false;
            UnreadChar('<');
            return count;
        }
        for (int i = 1; i < 4; ++i) {
            digits[i] = static_cast<char>(ReadChar());
        }

        uint8_t values[4];
        for (int i = 0; i < 4; ++i) {
            values[i] = DecodeBase64Digit(digits[i]);
        }
        const uint8_t bytes[3] = {
            static_cast<uint8_t>(values[0] << 2 | values[1] >> 4),
            static_cast<uint8_t>(values[1] << 4 | values[2] >> 2),
            static_cast<uint8_t>(values[2] << 6 | values[3]),
        };

        buffer[count++] = static_cast<char>(bytes[0]);
        if (digits[2] == '=') {
            return count;
        }
        if (digits[3] == '=') {
            if (count < size) {
                buffer[count++] = static_cast<char>(bytes[1]);
            } else {
                m_base64Rest = bytes[1];
                m_base64RestCount = 1;
            }
            return count;
        }
        if (count == size) {
            m_base64Rest = static_cast<uint32_t>(bytes[1] << 8 | bytes[2]);
            m_base64RestCount = 2;
            break;
        }
        buffer[count++] = static_cast<char>(bytes[1]);
        if (count == size) {
            m_base64Rest = bytes[2];
            m_base64RestCount = 1;
            break;
        }
        buffer[count++] = static_cast<char>(bytes[2]);
    }
    return count;
}

/**
 * rage::parStreamInXml::ReadUtf16 @ 0x8241A230 | size: 0x16C
 *
 * Converts UTF-8 text up to the next tag. Returns the number of characters. For characters of three
 * bytes the original masks the second and third byte with 0xC0 instead of 0x3F, so they come out wrong.
 */
int parStreamInXml::ReadUtf16(uint16_t* buffer, int count) {
    int i = 0;
    for (; i < count; ++i) {
        const int character = ReadTextChar();
        if (character == '<') {
            UnreadChar('<');
            m_hasMoreData = false;
            break;
        }

        const uint8_t first = static_cast<uint8_t>(character);
        const uint8_t second = first >= 0xC0 ? static_cast<uint8_t>(ReadChar()) : 0;
        const uint8_t third = first >= 0xE0 ? static_cast<uint8_t>(ReadChar()) : 0;
        if (first < 0x80) {
            buffer[i] = first;
        } else if ((first & 0xE0) == 0xC0) {
            buffer[i] = static_cast<uint16_t>((first & 0x1F) << 6 | (second & 0x3F));
        } else if ((first & 0xF0) == 0xE0) {
            buffer[i] = static_cast<uint16_t>((first << 6 | (second & 0xC0)) << 6 | (third & 0xC0));
        }
    }
    return i;
}

/** rage::parStreamInXml::ReadBeginElement @ 0x8241ABF8 | size: 0x44 */
void parStreamInXml::ReadBeginElement(parElement& element) {
    m_isLeaf = ReadTag(element);
    m_isAfterData = false;
    m_isAfterBegin = true;
    m_hasMoreData = false;
}

/** rage::parStreamInXml::ReadLeafElement @ 0x8241AC40 | size: 0x64 — accepts `<name></name>` too. */
void parStreamInXml::ReadLeafElement(parElement& element) {
    if (!ReadTag(element)) {
        char name[NAME_SIZE];
        ReadPattern("S</sws>", name);
    }
    m_isLeaf = false;
    m_isAfterBegin = false;
    m_isAfterData = false;
    m_hasMoreData = false;
    m_content = CONTENT_NONE;
}

/** rage::parStreamInXml::ReadData @ 0x8241AD38 | size: 0x98 */
int parStreamInXml::ReadData(char* buffer, int size, Content content) {
    if (m_isLeaf || (!m_isAfterBegin && !(m_isAfterData && m_hasMoreData))) {
        return 0;
    }
    const int count = ReadDataBlock(buffer, size, content != CONTENT_NONE ? content : m_content);
    m_isLeaf = false;
    m_isAfterData = true;
    m_isAfterBegin = false;
    return count;
}

/** rage::parStreamInXml::ReadEndElement @ 0x8241AD08 | size: 0x30 */
void parStreamInXml::ReadEndElement() {
    char name[NAME_SIZE];
    ReadEndTag(name);
}

/** rage::parStreamInXml::ReadEndTag @ 0x8241ACA8 | size: 0x5C — the name is not set for a leaf. */
void parStreamInXml::ReadEndTag(char* name) {
    if (!m_isLeaf) {
        ReadPattern("S</sws>", name);
    }
    m_isLeaf = false;
    m_isAfterData = false;
    m_isAfterBegin = false;
    m_hasMoreData = false;
    m_content = CONTENT_NONE;
}

/** rage::parStreamInXml::SkipElement @ 0x8241ADD0 | size: 0x124 */
void parStreamInXml::SkipElement() {
    m_isAfterData = false;
    m_isAfterBegin = false;
    m_hasMoreData = false;
    m_content = CONTENT_NONE;
    if (m_isLeaf) {
        m_isLeaf = false;
        return;
    }

    int depth = 1;
    do {
        SkipPast("<");
        if (MatchChar('/', true)) {
            --depth;
            SkipPast(">");
        } else {
            int previous;
            int character = ' ';
            do {
                previous = character;
                character = ReadChar();
            } while (character != '>');
            if (previous != '/') {
                ++depth;
            }
        }
    } while (depth > 0);
}

/**
 * rage::parStreamInXml::ReadWithCallbacks @ 0x8241AEF8 | size: 0x32C
 *
 * Ends with the end tag of the root, or at the end of the file. The byte order mark of UTF-8 is only
 * known if ReadHeader was not called, because unread characters are signed.
 */
void parStreamInXml::ReadWithCallbacks() {
    char word[0x40];
    const int first = ReadChar();
    if (first == 0xEF) {
        ReadPattern("\xBB\xBF", word);
    } else {
        UnreadChar(first);
    }

    char* const buffer = new char[m_blockSize];     // on the stack in the original
    int depth = 0;
    bool isAtEnd = false;
    while (!isAtEnd) {
        char space[0x400];
        const int spaceSize = SkipSpace(true, space, sizeof(space));
        const int character = ReadChar();
        if (character == END_OF_FILE) {
            break;
        }

        if (character != '<') {
            // White space before data belongs to it.
            UnreadChar(character);
            Unread(space, spaceSize - 1);
            m_isAfterBegin = false;
            m_hasMoreData = true;
            do {
                const int size = ReadDataBlock(buffer, m_blockSize, m_content);
                m_onData(buffer, size, m_hasMoreData);
            } while (m_hasMoreData);
            m_isAfterData = true;
            continue;
        }

        const int next = ReadChar();
        if (next == '/') {
            ReadPattern("sws>", word);
            --depth;
            isAtEnd = depth == 0;
            m_onEndElement(false);
            m_isAfterBegin = false;
            m_isAfterData = false;
            continue;
        }

        UnreadChar(next);
        UnreadChar('<');
        parElement element;
        if (ReadTag(element)) {
            SkipSpace(true, nullptr, -1);
            m_onBeginElement(element, true);
            m_onEndElement(true);
            m_isAfterBegin = false;
        } else {
            ++depth;
            m_onBeginElement(element, false);
            m_isAfterBegin = true;
        }
        m_isAfterData = false;
    }
    delete[] buffer;
}

} // namespace rage
