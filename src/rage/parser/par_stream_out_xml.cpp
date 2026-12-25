/**
 * par_stream_out_xml.cpp — writes elements into an XML file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "rage/par_stream.hpp"
#include "rage/par_tree.hpp"

namespace rage {

namespace {

/** An element with more attributes than this gets one line for each. */
constexpr int MAX_ATTRIBUTES_PER_LINE = 5;
constexpr int BASE64_COLUMNS = 64;

/** @ 0x82419488 | size: 0x60 */
char EncodeBase64Digit(uint8_t value) {
    if (value < 26) {
        return static_cast<char>('A' + value);
    }
    if (value < 52) {
        return static_cast<char>('a' + value - 26);
    }
    if (value < 62) {
        return static_cast<char>('0' + value - 52);
    }
    if (value == 62) {
        return '+';
    }
    return value == 63 ? '/' : '\0';
}

} // namespace

/**
 * rage::parStream::FindContent @ 0x8241DA60 | size: 0x300 — CONTENT_NONE for an unknown name.
 */
parStream::Content parStream::FindContent(const char* name) {
    static constexpr struct {
        const char* m_name;
        Content m_content;
    } NAMES[] = {
        {"utf16", CONTENT_UTF16},
        {"binary", CONTENT_BINARY},
        {"raw_xml", CONTENT_RAW_XML},
        {"text", CONTENT_ASCII},
        {"ascii", CONTENT_ASCII},
        {"int_array", CONTENT_INT_ARRAY},
        {"char_array", CONTENT_CHAR_ARRAY},
        {"short_array", CONTENT_SHORT_ARRAY},
        {"float_array", CONTENT_FLOAT_ARRAY},
        {"vector2_array", CONTENT_VECTOR2_ARRAY},
        {"vector3_array", CONTENT_VECTOR3_ARRAY},
        {"vector4_array", CONTENT_VECTOR4_ARRAY},
    };
    for (const auto& entry : NAMES) {
        if (strcmp(name, entry.m_name) == 0) {
            return entry.m_content;
        }
    }
    return CONTENT_NONE;
}

/** Inlined by the original. */
void parStreamOutXml::WriteNewLine() {
    fiStreamBuf_WriteByte(m_stream, '\r');
    fiStreamBuf_WriteByte(m_stream, '\n');
}

/** rage::parStreamOutXml::WriteChar @ 0x8241B228 | size: 0x128 */
void parStreamOutXml::WriteChar(char character, bool escapeQuotes) {
    switch (character) {
        case '<':
            fiStreamBuf_Write(m_stream, "&lt;", 4);
            return;
        case '>':
            fiStreamBuf_Write(m_stream, "&gt;", 4);
            return;
        case '&':
            fiStreamBuf_Write(m_stream, "&amp;", 5);
            return;
        case '\'':
            if (escapeQuotes) {
                fiStreamBuf_Write(m_stream, "&apos;", 6);
                return;
            }
            break;
        case '"':
            if (escapeQuotes) {
                fiStreamBuf_Write(m_stream, "&quot;", 6);
                return;
            }
            break;
    }
    fiStreamBuf_WriteByte(m_stream, static_cast<uint8_t>(character));
}

/** rage::parStreamOutXml::WriteText @ 0x8241B350 | size: 0x68 — ends at a terminator. A negative length sets no limit. */
void parStreamOutXml::WriteText(const char* text, int length, bool escapeQuotes) {
    if (text == nullptr) {
        return;
    }
    const uint32_t maxLength = length < 0 ? UINT32_MAX : static_cast<uint32_t>(length);
    for (uint32_t i = 0; i < maxLength && text[i] != '\0'; ++i) {
        WriteChar(text[i], escapeQuotes);
    }
}

/** rage::parStreamOutXml::WriteUtf16 @ 0x8241B3B8 | size: 0xE8 — as UTF-8, with the same rules for the length. */
void parStreamOutXml::WriteUtf16(const uint16_t* text, int length) {
    const uint32_t maxLength = length < 0 ? UINT32_MAX : static_cast<uint32_t>(length);
    for (uint32_t i = 0; i < maxLength && text[i] != 0; ++i) {
        const uint16_t character = text[i];
        if (character < 0x80) {
            WriteChar(static_cast<char>(character), false);
        } else if (character < 0x800) {
            fiStreamBuf_WriteByte(m_stream, static_cast<char>(0xC0 + (character >> 6)));
            fiStreamBuf_WriteByte(m_stream, static_cast<uint8_t>(0x80 + (character & 0x3F)));
        } else {
            fiStreamBuf_WriteByte(m_stream, static_cast<char>(0xE0 + (character >> 12)));
            fiStreamBuf_WriteByte(m_stream, static_cast<uint8_t>(0x80 + (character >> 6 & 0x3F)));
            fiStreamBuf_WriteByte(m_stream, static_cast<uint8_t>(0x80 + (character & 0x3F)));
        }
    }
}

/** rage::parStreamOutXml::WriteBase64 @ 0x8241B4A0 | size: 0x264 — bytes of an incomplete group are kept. */
void parStreamOutXml::WriteBase64(const uint8_t* data, int size) {
    if (!m_hasData) {
        WriteNewLine();
    }
    for (int i = 0; i < size; ++i) {
        m_base64Bits = m_base64Bits << 8 | data[i];
        if (++m_base64Count != 3) {
            continue;
        }
        for (int shift = 18; shift >= 0; shift -= 6) {
            fiStreamBuf_WriteByte(m_stream, EncodeBase64Digit(static_cast<uint8_t>(m_base64Bits >> shift & 0x3F)));
        }
        m_base64Count = 0;
        m_base64Bits = 0;
        m_base64Column += 4;
        if (m_base64Column == BASE64_COLUMNS) {
            WriteNewLine();
            m_base64Column = 0;
        }
    }
}

/** rage::parStreamOutXml::FinishBase64 @ 0x8241B708 | size: 0x108 */
void parStreamOutXml::FinishBase64() {
    if (m_base64Count == 0) {
        return;
    }
    if (m_base64Count == 1) {
        m_base64Bits <<= 16;
        fiStreamBuf_WriteByte(m_stream, EncodeBase64Digit(static_cast<uint8_t>(m_base64Bits >> 18 & 0x3F)));
        fiStreamBuf_WriteByte(m_stream, EncodeBase64Digit(static_cast<uint8_t>(m_base64Bits >> 12 & 0x3F)));
        fiStreamBuf_WriteByte(m_stream, '=');
        fiStreamBuf_WriteByte(m_stream, '=');
    } else if (m_base64Count == 2) {
        m_base64Bits <<= 8;
        fiStreamBuf_WriteByte(m_stream, EncodeBase64Digit(static_cast<uint8_t>(m_base64Bits >> 18 & 0x3F)));
        fiStreamBuf_WriteByte(m_stream, EncodeBase64Digit(static_cast<uint8_t>(m_base64Bits >> 12 & 0x3F)));
        fiStreamBuf_WriteByte(m_stream, EncodeBase64Digit(static_cast<uint8_t>(m_base64Bits >> 6 & 0x3F)));
        fiStreamBuf_WriteByte(m_stream, '=');
    }
    WriteNewLine();
    m_base64Bits = 0;
    m_base64Count = 0;
    m_base64Column = 0;
}

/** rage::parStreamOutXml::WriteHeader @ 0x8241B810 | size: 0x2C */
void parStreamOutXml::WriteHeader() {
    fiStreamBuf_Printf(m_stream, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\r\n");
}

/** rage::parStreamOutXml::WriteComment @ 0x8241B840 | size: 0x30 */
void parStreamOutXml::WriteComment(const char* text) {
    fiStreamBuf_Printf(m_stream, "\r\n<!-- %s -->\r\n", text);
}

/** rage::parStreamOutXml::WriteTabs @ 0x8241B870 | size: 0x54 */
void parStreamOutXml::WriteTabs(int count) {
    for (int i = 0; i < count; ++i) {
        fiStreamBuf_WriteByte(m_stream, '\t');
    }
}

/** rage::parStreamOutXml::WriteTag @ 0x8241B8C8 | size: 0x270 */
void parStreamOutXml::WriteTag(const parElement& element, bool isLeaf) {
    WriteNewLine();
    WriteTabs(m_depth);
    fiStreamBuf_Printf(m_stream, "<%s", element.GetName());
    m_content = CONTENT_NONE;
    if (element.m_version.IsSet()) {
        fiStreamBuf_Printf(m_stream, " v=\"%d.%d\"", element.m_version.m_major, element.m_version.m_minor);
    }

    const bool hasLines = element.GetAttributeCount() > MAX_ATTRIBUTES_PER_LINE;
    for (int i = 0; i < element.GetAttributeCount(); ++i) {
        const parAttribute& attribute = element.GetAttribute(i);
        if (hasLines) {
            WriteNewLine();
            WriteTabs(m_depth + 1);
            fiStreamBuf_Printf(m_stream, "%s=\"", attribute.GetName());
        } else {
            fiStreamBuf_Printf(m_stream, " %s=\"", attribute.GetName());
        }
        char buffer[0x40];
        WriteText(attribute.ToString(buffer), -1, true);
        fiStreamBuf_Printf(m_stream, "\"");
        if (strcmp(attribute.GetName(), "content") == 0) {
            m_content = FindContent(attribute.GetString());
        }
    }
    if (hasLines) {
        WriteNewLine();
        WriteTabs(m_depth);
    }

    if (isLeaf) {
        fiStreamBuf_Printf(m_stream, "/>");
    } else {
        fiStreamBuf_WriteByte(m_stream, '>');
        ++m_depth;
    }
    m_hasData = false;
    m_base64Bits = 0;
    m_base64Count = 0;
    m_base64Column = 0;
}

/** rage::parStreamOutXml::WriteBeginElement @ 0x8241BB38 | size: 0x8 */
void parStreamOutXml::WriteBeginElement(const parElement& element) {
    WriteTag(element, false);
}

/** rage::parStreamOutXml::WriteLeafElement @ 0x8241BBE8 | size: 0x38 */
void parStreamOutXml::WriteLeafElement(const parElement& element) {
    WriteTag(element, true);
    m_content = CONTENT_NONE;
}

/** rage::parStreamOutXml::WriteEndElement @ 0x8241BB40 | size: 0xA4 */
void parStreamOutXml::WriteEndElement(const parElement& element) {
    --m_depth;
    if (!m_hasData) {
        WriteNewLine();
        WriteTabs(m_depth);
    } else if (m_content == CONTENT_BINARY) {
        FinishBase64();
    }
    fiStreamBuf_Printf(m_stream, "</%s>", element.GetName());
    m_hasData = false;
    m_content = CONTENT_NONE;
}

/** Writes one line for each index. Written out for each type by the original. */
template <class Print> void parStreamOutXml::WriteLines(int count, Print print) {
    WriteNewLine();
    WriteTabs(m_depth - 1);
    for (int i = 0; i < count; ++i) {
        fiStreamBuf_WriteByte(m_stream, '\t');
        print(i);
        WriteTabs(m_depth - 1);
    }
}

/** rage::parStreamOutXml::WriteData @ 0x8241BC20 | size: 0x51C */
void parStreamOutXml::WriteData(const void* data, int size, bool /*isComplete*/, Content content) {
    if (data == nullptr) {
        return;
    }
    if (content == CONTENT_NONE) {
        content = m_content;
    }

    const uint32_t byteCount = static_cast<uint32_t>(size);
    const float* const floats = static_cast<const float*>(data);
    switch (content) {
        case CONTENT_NONE:
        case CONTENT_ASCII:
            WriteText(static_cast<const char*>(data), size, false);
            break;
        case CONTENT_UTF16:
            WriteUtf16(static_cast<const uint16_t*>(data), static_cast<int>(byteCount / 2));
            break;
        case CONTENT_BINARY:
            WriteBase64(static_cast<const uint8_t*>(data), size);
            break;
        case CONTENT_RAW_XML:
            break;
        case CONTENT_INT_ARRAY:
            WriteLines(static_cast<int>(byteCount / 4), [&](int i) {
                fiStreamBuf_Printf(m_stream, "%d\r\n", static_cast<const int32_t*>(data)[i]);
            });
            break;
        case CONTENT_CHAR_ARRAY:
            WriteLines(size, [&](int i) {
                fiStreamBuf_Printf(m_stream, "%d\r\n", static_cast<const int8_t*>(data)[i]);
            });
            break;
        case CONTENT_SHORT_ARRAY:
            WriteLines(static_cast<int>(byteCount / 2), [&](int i) {
                fiStreamBuf_Printf(m_stream, "%d\r\n", static_cast<const int16_t*>(data)[i]);
            });
            break;
        case CONTENT_FLOAT_ARRAY:
            WriteLines(static_cast<int>(byteCount / 4), [&](int i) {
                fiStreamBuf_Printf(m_stream, "%f\n", floats[i]);
            });
            break;
        case CONTENT_VECTOR2_ARRAY:
            WriteLines(static_cast<int>(byteCount / 8), [&](int i) {
                const float* const v = floats + i * 2;
                fiStreamBuf_Printf(m_stream, "%f\t%f\r\n", v[0], v[1]);
            });
            break;
        case CONTENT_VECTOR3_ARRAY:
            WriteLines(static_cast<int>(byteCount / 16), [&](int i) {
                const float* const v = floats + i * 4;
                fiStreamBuf_Printf(m_stream, "%f\t%f\t%f\r\n", v[0], v[1], v[2]);
            });
            break;
        case CONTENT_VECTOR4_ARRAY:
            WriteLines(static_cast<int>(byteCount / 16), [&](int i) {
                const float* const v = floats + i * 4;
                fiStreamBuf_Printf(m_stream, "%f\t%f\t%f\t%f\r\n", v[0], v[1], v[2], v[3]);
            });
            break;
    }
    m_hasData = true;
}

} // namespace rage
