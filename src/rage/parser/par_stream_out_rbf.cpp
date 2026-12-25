/**
 * par_stream_out_rbf.cpp — writes elements into an RBF file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "rage/par_stream.hpp"
#include "rage/par_tree.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0

namespace rage {

namespace {

/** Does not count the terminator. @ 0x82433748, wcslen for the two bytes that wchar_t has there */
int GetUtf16Length(const uint16_t* text) {
    int length = 0;
    while (text[length] != 0) {
        ++length;
    }
    return length;
}

/** Writes floats like the integers with the same bits. */
void WriteFloats(fiStreamBuf* stream, const float* values, int count) {
    fiStreamBuf_WriteInts(stream, reinterpret_cast<const uint32_t*>(values), count);
}

} // namespace

/** Inlined by the original. */
void parStreamOutRbf::WriteShort(uint16_t value) {
    const uint8_t bytes[2] = {static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8)};
    fiStreamBuf_Write(m_stream, bytes, sizeof(bytes));
}

/** rage::parStreamOutRbf::WriteHeader @ 0x8241CDC0 | size: 0x14 */
void parStreamOutRbf::WriteHeader() {
    fiStreamBuf_Write(m_stream, "RBF0", 4);
}

/** rage::parStreamOutRbf::WriteComment @ 0x8241CDD8 | size: 0x80 */
void parStreamOutRbf::WriteComment(const char* text) {
    FinishData();
    const int32_t length = static_cast<int32_t>(strlen(text));
    const uint32_t size = static_cast<uint32_t>(length);
    WriteShort(PAR_RBF_COMMENT);
    fiStreamBuf_WriteInts(m_stream, &size, 1);
    fiStreamBuf_Write(m_stream, text, length);
}

/** rage::parStreamOutRbf::FinishData @ 0x8241CE58 | size: 0x78 — fills in the size of data that came in parts. */
void parStreamOutRbf::FinishData() {
    if (m_isDataOpen) {
        const int32_t position = static_cast<int32_t>(m_stream->m_basePosition) + m_stream->m_cursor;
        fiStreamBuf_Reset(m_stream, m_sizePosition);
        fiStreamBuf_WriteInts(m_stream, &m_dataSize, 1);
        fiStreamBuf_Reset(m_stream, position);
        m_isDataOpen = false;
    }
}

/** rage::parStreamOutRbf::WriteNumbers @ 0x8241CED0 | size: 0xC0 */
void parStreamOutRbf::WriteNumbers(const void* data, int size, Content content) {
    if (data == nullptr) {
        return;
    }
    const uint32_t byteCount = static_cast<uint32_t>(size);
    switch (content) {
        case CONTENT_NONE:
        case CONTENT_ASCII:
        case CONTENT_BINARY:
        case CONTENT_RAW_XML:
        case CONTENT_CHAR_ARRAY:
            fiStreamBuf_Write(m_stream, data, size);
            break;
        case CONTENT_UTF16:
        case CONTENT_SHORT_ARRAY:
            fiStreamBuf_WriteShorts(m_stream, static_cast<const uint16_t*>(data), static_cast<int>(byteCount / 2));
            break;
        case CONTENT_INT_ARRAY:
        case CONTENT_FLOAT_ARRAY:
        case CONTENT_VECTOR2_ARRAY:
        case CONTENT_VECTOR3_ARRAY:
        case CONTENT_VECTOR4_ARRAY:
            fiStreamBuf_WriteInts(m_stream, static_cast<const uint32_t*>(data), static_cast<int>(byteCount / 4));
            break;
    }
}

/**
 * rage::parStreamOutRbf::WriteData @ 0x8241CF90 | size: 0x194
 *
 * Text may have the size -1, which stands for all of it up to the terminator.
 */
void parStreamOutRbf::WriteData(const void* data, int size, bool isComplete, Content content) {
    if (content == CONTENT_NONE) {
        content = m_content;
    }
    if (data == nullptr) {
        if (size < 0 && content != CONTENT_ASCII && content != CONTENT_UTF16) {
            rage_DebugLog("Size < 0 only allowed if data is ASCII or UTF16");
        }
        size = 0;
    } else if (size < 0) {
        if (content == CONTENT_ASCII) {
            size = static_cast<int>(strlen(static_cast<const char*>(data)));
        } else if (content == CONTENT_UTF16) {
            size = GetUtf16Length(static_cast<const uint16_t*>(data)) * 2;
        } else {
            rage_DebugLog("Size < 0 only allowed if data is ASCII or UTF16");
        }
    }

    if (!m_isDataOpen) {
        WriteShort(PAR_RBF_DATA);
        if (isComplete) {
            const uint32_t completeSize = static_cast<uint32_t>(size);
            fiStreamBuf_WriteInts(m_stream, &completeSize, 1);
            WriteNumbers(data, size, content);
            return;
        }
        m_sizePosition = static_cast<int32_t>(m_stream->m_basePosition) + m_stream->m_cursor;
        const uint32_t unknownSize = 0xCDCDCDCD;
        fiStreamBuf_WriteInts(m_stream, &unknownSize, 1);
        m_isDataOpen = true;
        m_dataSize = 0;
    }
    WriteNumbers(data, size, content);
    m_dataSize += static_cast<uint32_t>(size);
}

/**
 * rage::parStreamOutRbf::WriteRecord @ 0x8241D128 | size: 0x19C (a new name goes into the map with 0x8241D760)
 *
 * Writes the start of a record, with the text of the name if it is new. The original uses the short
 * form for indices below 0x2000, but only the ones below 0x1000 fit into 12 bits.
 */
void parStreamOutRbf::WriteRecord(parRbfType type, const char* name) {
    uint32_t index;
    const char* newName = nullptr;
    uint16_t newNameLength = 0;
    if (const uint32_t* const knownIndex = m_names.Find(name)) {
        index = *knownIndex;
    } else {
        index = static_cast<uint32_t>(m_names.GetCount());
        newName = name;
        newNameLength = static_cast<uint16_t>(strlen(name));
        m_names[name] = index;
    }

    if (index < 0x2000) {
        WriteShort(static_cast<uint16_t>(type << 12 | index));
    } else {
        WriteShort(PAR_RBF_LONG);
        const uint32_t value = static_cast<uint32_t>(type) << 28 | index;
        fiStreamBuf_WriteInts(m_stream, &value, 1);
    }
    if (newName != nullptr) {
        WriteShort(newNameLength);
        fiStreamBuf_Write(m_stream, newName, newNameLength);
    }
}

/** rage::parStreamOutRbf::WriteBeginElement @ 0x8241D2C8 | size: 0x258 */
void parStreamOutRbf::WriteBeginElement(const parElement& element) {
    FinishData();
    m_content = CONTENT_NONE;
    WriteRecord(PAR_RBF_ELEMENT, element.GetName());
    WriteShort(static_cast<uint16_t>(element.m_version.m_major));
    WriteShort(static_cast<uint16_t>(element.m_version.m_minor));
    WriteShort(static_cast<uint16_t>(element.GetAttributeCount()));

    for (int i = 0; i < element.GetAttributeCount(); ++i) {
        const parAttribute& attribute = element.GetAttribute(i);
        switch (attribute.GetType()) {
            case parAttribute::TYPE_STRING: {
                WriteRecord(PAR_RBF_STRING, attribute.GetName());
                const char* const text = attribute.GetString();
                const uint16_t length = text != nullptr ? static_cast<uint16_t>(strlen(text)) : 0;
                WriteShort(length);
                if (length != 0) {
                    fiStreamBuf_Write(m_stream, text, length);
                }
                if (strcmp(attribute.GetName(), "content") == 0) {
                    m_content = FindContent(text);
                }
                break;
            }
            case parAttribute::TYPE_INT: {
                WriteRecord(PAR_RBF_INT, attribute.GetName());
                const uint32_t value = static_cast<uint32_t>(attribute.GetRawInt());
                fiStreamBuf_WriteInts(m_stream, &value, 1);
                break;
            }
            case parAttribute::TYPE_FLOAT: {
                WriteRecord(PAR_RBF_FLOAT, attribute.GetName());
                const float value = attribute.GetRawFloat();
                WriteFloats(m_stream, &value, 1);
                break;
            }
            case parAttribute::TYPE_BOOL:
                WriteRecord(attribute.GetRawBool() ? PAR_RBF_TRUE : PAR_RBF_FALSE, attribute.GetName());
                break;
        }
    }
}

/** rage::parStreamOutRbf::WriteEndElement @ 0x8241D520 | size: 0x4C */
void parStreamOutRbf::WriteEndElement(const parElement& /*element*/) {
    FinishData();
    WriteShort(PAR_RBF_END);
    m_content = CONTENT_NONE;
}

/**
 * rage::parStreamOutRbf::WriteLeafElement @ 0x8241D570 | size: 0x1EC
 *
 * There are short records for elements that only have a value that is not a text, or three floats x, y
 * and z. The version is lost in them.
 */
void parStreamOutRbf::WriteLeafElement(const parElement& element) {
    FinishData();
    m_content = CONTENT_NONE;

    if (element.GetAttributeCount() == 1) {
        const parAttribute* const attribute = element.FindAttribute("value");
        if (attribute != nullptr) {
            switch (attribute->GetType()) {
                case parAttribute::TYPE_INT: {
                    WriteRecord(PAR_RBF_INT, element.GetName());
                    const uint32_t value = static_cast<uint32_t>(attribute->GetRawInt());
                    fiStreamBuf_WriteInts(m_stream, &value, 1);
                    return;
                }
                case parAttribute::TYPE_FLOAT: {
                    WriteRecord(PAR_RBF_FLOAT, element.GetName());
                    const float value = attribute->GetRawFloat();
                    WriteFloats(m_stream, &value, 1);
                    return;
                }
                case parAttribute::TYPE_BOOL:
                    WriteRecord(attribute->GetRawBool() ? PAR_RBF_TRUE : PAR_RBF_FALSE, element.GetName());
                    return;
                case parAttribute::TYPE_STRING:
                    break;
            }
        }
    } else if (element.GetAttributeCount() == 3) {
        const parAttribute* const x = element.FindAttribute("x");
        const parAttribute* const y = x != nullptr ? element.FindAttribute("y") : nullptr;
        const parAttribute* const z = y != nullptr ? element.FindAttribute("z") : nullptr;
        if (z != nullptr && x->GetType() == parAttribute::TYPE_FLOAT && y->GetType() == parAttribute::TYPE_FLOAT
            && z->GetType() == parAttribute::TYPE_FLOAT) {
            const float value[3] = {x->GetRawFloat(), y->GetRawFloat(), z->GetRawFloat()};
            WriteRecord(PAR_RBF_VECTOR3, element.GetName());
            WriteFloats(m_stream, value, 3);
            return;
        }
    }

    WriteBeginElement(element);
    WriteEndElement(element);
}

} // namespace rage
