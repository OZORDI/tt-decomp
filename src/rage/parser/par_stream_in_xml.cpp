/**
 * par_stream_in_xml.cpp — reads elements from an XML file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdlib>
#include <cstring>

#if defined(_MSC_VER)
#include <malloc.h>
#else
#define alloca __builtin_alloca
#endif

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

/** Inlined by the original. Characters from UngetChar are signed, so 0xFF looks like the end of the file. */
int parStreamInXml::GetChar() {
    if (m_unreadCount > 0) {
        return static_cast<signed char>(m_unread[--m_unreadCount]);
    }
    return fiStreamBuf_ReadByte(m_stream);
}

void parStreamInXml::UngetChar(int character) {
    m_unread[m_unreadCount++] = static_cast<char>(character);
}

/** rage::parStreamInXml::Unread @ 0x82419428 | size: 0x60 — the first character of the text will be read first. */
void parStreamInXml::Unread(const char* text, int length) {
    if (length < 0) {
        length = static_cast<int>(strlen(text));
    }
    for (int i = length - 1; i >= 0; --i) {
        UngetChar(text[i]);
    }
}

/** rage::parStreamInXml::ReadHeader @ 0x82419570 | size: 0x34 */
void parStreamInXml::ReadHeader(uint32_t magic) {
    char bytes[sizeof(magic)];
    memcpy(bytes, &magic, sizeof(bytes));
    for (int i = sizeof(bytes) - 1; i >= 0; --i) {
        UngetChar(bytes[i]);
    }
}

/**
 * rage::parStreamInXml::ReadTextChar @ 0x824195A8 | size: 0x210
 *
 * Reads a character or an entity. The character after the letters of the entity is lost, whatever it
 * is. Unknown entities become '?'.
 */
int parStreamInXml::ReadTextChar() {
    const int character = GetChar();
    if (character != '&') {
        return character;
    }

    char name[8];
    int length = 0;
    for (int letter = GetChar(); letter >= 'a' && letter <= 'z'; letter = GetChar()) {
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

/** rage::parStreamInXml::Match @ 0x824197B8 | size: 0xD4 — a different text is not consumed. */
bool parStreamInXml::Match(const char* text, bool consume) {
    int count = 0;
    for (; text[count] != '\0'; ++count) {
        const int character = GetChar();
        if (character != text[count]) {
            UngetChar(character);
            Unread(text, count);
            return false;
        }
    }
    if (!consume) {
        Unread(text, count);
    }
    return true;
}

/**
 * rage::parStreamInXml::ReadPattern @ 0x82419920 | size: 0xC8
 *
 * In the pattern 's' stands for white space, 'S' for white space and comments, and 'w' for a name.
 * Every other character stands for one character, which is not checked.
 */
bool parStreamInXml::ReadPattern(const char* pattern, char* word) {
    for (; *pattern != '\0'; ++pattern) {
        switch (*pattern) {
            case 's':
                SkipSpace(false, nullptr, -1);
                break;
            case 'S':
                SkipSpace(true, nullptr, -1);
                break;
            case 'w':
                ReadWord(word);
                break;
            default:
                GetChar();
                break;
        }
    }
    return true;
}

/** rage::parStreamInXml::MatchChar @ 0x82419890 | size: 0x90 — another character is not consumed. */
bool parStreamInXml::MatchChar(char character, bool consume) {
    const int next = GetChar();
    if (next != character || !consume) {
        UngetChar(next);
    }
    return next == character;
}

/** rage::parStreamInXml::ReadWord @ 0x824199E8 | size: 0x150 — returns the length, which has no limit. */
int parStreamInXml::ReadWord(char* word) {
    int length = 0;
    int character = GetChar();
    while (IsNameCharacter(character)) {
        word[length++] = static_cast<char>(character);
        character = GetChar();
    }
    word[length] = '\0';
    if (character >= 0) {
        UngetChar(character);
    }
    return length;
}

/** rage::parStreamInXml::SkipPast @ 0x82419B38 | size: 0xE0 — never returns if the text is not in the file. */
void parStreamInXml::SkipPast(const char* text) {
    do {
        while (GetChar() != text[0]) {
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
        const int character = GetChar();
        if (skipComments && character == '<') {
            if (Match("!--", true)) {
                SkipPast("-->");
            } else if (MatchChar('!', true)) {
                int depth = 1;
                do {
                    const int next = GetChar();
                    if (next == '<') {
                        ++depth;
                    } else if (next == '>') {
                        --depth;
                    }
                } while (depth > 0);
            } else if (MatchChar('?', true)) {
                SkipPast("?>");
            } else {
                UngetChar('<');
                isSpace = false;
            }
        } else if (!IsSpace(character)) {
            UngetChar(character);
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
        digits[0] = static_cast<char>(GetChar());
        if (digits[0] == '<') {
            m_hasMoreData = false;
            UngetChar('<');
            return count;
        }
        for (int i = 1; i < 4; ++i) {
            digits[i] = static_cast<char>(GetChar());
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
            UngetChar('<');
            m_hasMoreData = false;
            break;
        }

        const uint8_t first = static_cast<uint8_t>(character);
        const uint8_t second = first >= 0xC0 ? static_cast<uint8_t>(GetChar()) : 0;
        const uint8_t third = first >= 0xE0 ? static_cast<uint8_t>(GetChar()) : 0;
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

/** Reads numbers up to the next tag and returns how many. Written out for each type by the original. */
template <class Store> int parStreamInXml::ReadNumbers(int count, Store store) {
    int i = 0;
    for (; i < count; ++i) {
        SkipSpace(false, nullptr, -1);
        if (MatchChar('<', false)) {
            m_hasMoreData = false;
            break;
        }
        char word[NAME_SIZE];
        ReadWord(word);
        store(i, word);
    }
    return i;
}

/**
 * rage::parStreamInXml::ReadDataBlock @ 0x8241A3A0 | size: 0x544
 *
 * Returns the number of bytes, or -1 for CONTENT_RAW_XML. m_hasMoreData tells if the end tag was not
 * reached. Text loses one character at the end of each full block, and at the end of the file there
 * is always more data.
 */
int parStreamInXml::ReadDataBlock(char* buffer, int size, Content content) {
    m_hasMoreData = true;
    const uint32_t byteCount = static_cast<uint32_t>(size);

    switch (content) {
        case CONTENT_NONE:
        case CONTENT_ASCII: {
            int count = 0;
            int character = ReadTextChar();
            while (character != END_OF_FILE && character != '<' && count < size - 1) {
                buffer[count++] = static_cast<char>(character);
                character = ReadTextChar();
            }
            buffer[count] = '\0';
            if (character == '<') {
                UngetChar('<');
                m_hasMoreData = false;
            }
            return count;
        }
        case CONTENT_UTF16:
            return ReadUtf16(reinterpret_cast<uint16_t*>(buffer), static_cast<int>(byteCount / 2)) * 2;
        case CONTENT_BINARY:
            return ReadBase64(buffer, size);
        case CONTENT_INT_ARRAY: {
            int32_t* const values = reinterpret_cast<int32_t*>(buffer);
            return ReadNumbers(static_cast<int>(byteCount / 4), [&](int i, const char* word) { values[i] = atoi(word); }) * 4;
        }
        case CONTENT_CHAR_ARRAY:
            return ReadNumbers(size, [&](int i, const char* word) { buffer[i] = static_cast<char>(atoi(word)); });
        case CONTENT_SHORT_ARRAY: {
            int16_t* const values = reinterpret_cast<int16_t*>(buffer);
            return ReadNumbers(static_cast<int>(byteCount / 2),
                               [&](int i, const char* word) { values[i] = static_cast<int16_t>(atoi(word)); }) * 2;
        }
        case CONTENT_FLOAT_ARRAY: {
            float* const values = reinterpret_cast<float*>(buffer);
            return ReadNumbers(static_cast<int>(byteCount / 4),
                               [&](int i, const char* word) { values[i] = static_cast<float>(atof(word)); }) * 4;
        }
        // An incomplete vector is not counted.
        case CONTENT_VECTOR2_ARRAY:
        case CONTENT_VECTOR3_ARRAY:
        case CONTENT_VECTOR4_ARRAY: {
            float* const values = reinterpret_cast<float*>(buffer);
            const int components = static_cast<int>(content) - CONTENT_VECTOR2_ARRAY + 2;
            const int stride = content == CONTENT_VECTOR2_ARRAY ? 2 : 4;
            const int vectorCount = static_cast<int>(byteCount / (stride * sizeof(float)));
            const int count = ReadNumbers(vectorCount * components, [&](int i, const char* word) {
                values[i / components * stride + i % components] = static_cast<float>(atof(word));
            });
            return count / components * stride * static_cast<int>(sizeof(float));
        }
        default:
            return -1;
    }
}

/**
 * rage::parStreamInXml::ReadTag @ 0x8241A8E8 | size: 0x310
 *
 * Reads a tag with its attributes. Returns true if the element is complete with it. At an end tag it
 * returns true and reads nothing. The attribute "v" is the version; a version without a point is used
 * for both numbers.
 */
bool parStreamInXml::ReadTag(parElement& element) {
    element.Reset();
    if (Match("</", false)) {
        return true;
    }

    char attributeName[0x40];
    ReadPattern("S<", attributeName);
    char elementName[0x40];
    ReadWord(elementName);
    element.SetName(elementName, true);
    SkipSpace(false, nullptr, -1);

    m_base64Rest = 0;
    m_base64RestCount = 0;
    m_content = CONTENT_NONE;
    while (!MatchChar('>', false) && !Match("/>", false)) {
        char text[0x400];
        char word[0x40];
        ReadWord(attributeName);
        ReadPattern("s=s", word);
        int length = 0;
        const int quote = ReadTextChar();
        for (int character = ReadTextChar(); character > 0 && character != quote; character = ReadTextChar()) {
            text[length++] = static_cast<char>(character);
        }
        text[length] = '\0';

        if (strcmp(attributeName, "content") == 0) {
            m_content = FindContent(text);
        }
        if (strcmp(attributeName, "v") == 0) {
            const char* minorText = text;
            for (char* character = text; *character != '\0'; ++character) {
                if (*character == '.') {
                    *character = '\0';
                    minorText = character + 1;
                }
            }
            const int major = atoi(text);
            const int minor = atoi(minorText);
            element.m_version = parVersion(major, minor);
        } else {
            element.AddAttribute(attributeName, text, true, true);
        }
        SkipSpace(false, nullptr, -1);
    }

    if (element.GetAttributeCount() > 4) {
        element.SortAttributes();
    }
    return !MatchChar('>', true) && Match("/>", true);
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
                character = GetChar();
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
    const int first = GetChar();
    if (first == 0xEF) {
        ReadPattern("\xBB\xBF", word);
    } else {
        UngetChar(first);
    }

    char* const buffer = static_cast<char*>(alloca(m_blockSize));
    int depth = 0;
    bool isAtEnd = false;
    while (!isAtEnd) {
        char space[0x400];
        const int spaceSize = SkipSpace(true, space, sizeof(space));
        const int character = GetChar();
        if (character == END_OF_FILE) {
            break;
        }

        if (character != '<') {
            // White space before data belongs to it.
            UngetChar(character);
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

        const int next = GetChar();
        if (next == '/') {
            ReadPattern("sws>", word);
            --depth;
            isAtEnd = depth == 0;
            m_onEndElement(false);
            m_isAfterBegin = false;
            m_isAfterData = false;
            continue;
        }

        UngetChar(next);
        UngetChar('<');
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
}

} // namespace rage
