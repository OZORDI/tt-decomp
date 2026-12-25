/**
 * par_stream_in_rbf.cpp — reads elements from an RBF file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <algorithm>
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

/** The original does not check that texts fit either. */
constexpr int TEXT_SIZE = 0x400;

uint16_t ReadShort(fiStreamBuf* stream) {
    uint16_t value = 0;
    fiStreamBuf_ReadShorts(stream, &value, 1);
    return value;
}

uint32_t ReadInt(fiStreamBuf* stream) {
    uint32_t value = 0;
    fiStreamBuf_ReadInts(stream, &value, 1);
    return value;
}

void ReadFloats(fiStreamBuf* stream, float* values, int count) {
    fiStreamBuf_ReadInts(stream, reinterpret_cast<uint32_t*>(values), count);
}

} // namespace

/** rage::parStreamInRbf::SkipComment @ 0x8241C1D8 | size: 0x84 */
void parStreamInRbf::SkipComment() {
    char buffer[TEXT_SIZE];
    uint32_t size = ReadInt(m_stream);
    while (size != 0) {
        size -= static_cast<uint32_t>(
            fiStreamBuf_Read(m_stream, buffer, std::min(static_cast<int>(size), m_blockSize)));
    }
}

/**
 * rage::parStreamInRbf::ReadRecord @ 0x8241C260 | size: 0x158
 *
 * Reads the start of the next record that is not a comment. `start` is the first number of it. The
 * marks have no name.
 */
void parStreamInRbf::ReadRecord(uint16_t& start, uint16_t& type, uint32_t& nameIndex, const char*& name) {
    uint16_t value = ReadShort(m_stream);
    while (value == PAR_RBF_COMMENT) {
        SkipComment();
        value = ReadShort(m_stream);
    }

    start = value;
    if (value == PAR_RBF_LONG) {
        const uint32_t longValue = ReadInt(m_stream);
        type = static_cast<uint16_t>(longValue >> 28);
        nameIndex = longValue & 0x0FFFFFFF;
    } else {
        type = value >> 12;
        nameIndex = value & 0x0FFF;
    }
    if (type == PAR_RBF_NO_NAME) {
        name = nullptr;
        return;
    }

    atArray<char*>& names = m_names != nullptr ? *m_names : m_ownNames;
    if (static_cast<int>(nameIndex) == names.GetCount()) {
        char*& newName = names.Append(16);
        const uint16_t length = ReadShort(m_stream);
        newName = new char[length + 1];
        fiStreamBuf_Read(m_stream, newName, length);
        newName[length] = '\0';
    }
    name = names[static_cast<int>(nameIndex)];
}

/**
 * rage::parStreamInRbf::ReadAttributes @ 0x8241C3B8 | size: 0x270
 *
 * The original has no break after PAR_RBF_FALSE: it goes on and reads a float, which is not in the
 * file, so such a file cannot be read.
 */
void parStreamInRbf::ReadAttributes(parElement& element) {
    const uint16_t major = ReadShort(m_stream);
    const uint16_t minor = ReadShort(m_stream);
    element.m_version = parVersion(major, minor);

    const int count = ReadShort(m_stream);
    for (int i = 0; i < count; ++i) {
        uint16_t start;
        uint16_t type;
        uint32_t nameIndex;
        const char* name;
        ReadRecord(start, type, nameIndex, name);
        const bool copyName = m_names == nullptr;
        switch (type) {
            case PAR_RBF_INT:
                element.AddAttribute(name, static_cast<int>(ReadInt(m_stream)), copyName);
                break;
            case PAR_RBF_TRUE:
                element.AddAttribute(name, true, copyName);
                break;
            case PAR_RBF_FALSE:
                element.AddAttribute(name, false, copyName);
                [[fallthrough]];
            case PAR_RBF_FLOAT: {
                float value;
                ReadFloats(m_stream, &value, 1);
                element.AddAttribute(name, value, copyName);
                break;
            }
            case PAR_RBF_STRING: {
                char text[TEXT_SIZE];
                const uint16_t length = ReadShort(m_stream);
                fiStreamBuf_Read(m_stream, text, length);
                text[length] = '\0';
                element.AddAttribute(name, text, copyName, true);
                if (strcmp(name, "content") == 0) {
                    m_content = FindContent(text);
                }
                break;
            }
            default:
                break;
        }
    }

    if (element.GetAttributeCount() > 4) {
        element.SortAttributes();
    }
}

/** rage::parStreamInRbf::ReadValue @ 0x8241C628 | size: 0x1C0 — returns true if the element is complete with it. */
bool parStreamInRbf::ReadValue(parElement& element, uint16_t type) {
    switch (type) {
        case PAR_RBF_ELEMENT:
            ReadAttributes(element);
            return false;
        case PAR_RBF_INT:
            element.AddAttribute("value", static_cast<int>(ReadInt(m_stream)), false);
            return true;
        case PAR_RBF_TRUE:
            element.AddAttribute("value", true, false);
            return true;
        case PAR_RBF_FALSE:
            element.AddAttribute("value", false, false);
            return true;
        case PAR_RBF_FLOAT: {
            float value;
            ReadFloats(m_stream, &value, 1);
            element.AddAttribute("value", value, false);
            return true;
        }
        case PAR_RBF_VECTOR3: {
            float value[3];
            ReadFloats(m_stream, value, 3);
            element.AddAttribute("x", value[0], false);
            element.AddAttribute("y", value[1], false);
            element.AddAttribute("z", value[2], false);
            return true;
        }
        default:
            return false;
    }
}

/** Inlined by the original. */
void parStreamInRbf::ResetElement() {
    m_isLeaf = false;
    m_dataLeft = 0;
    m_isInData = false;
    m_isAfterBegin = false;
    m_content = CONTENT_NONE;
}

/** rage::parStreamInRbf::ReadBeginElement @ 0x8241C7E8 | size: 0x7C */
void parStreamInRbf::ReadBeginElement(parElement& element) {
    uint16_t start;
    uint16_t type;
    uint32_t nameIndex;
    const char* name;
    ReadRecord(start, type, nameIndex, name);
    element.SetName(name, m_names == nullptr);
    m_isLeaf = ReadValue(element, type);
    m_isAfterBegin = true;
}

/** rage::parStreamInRbf::ReadEndElement @ 0x8241C868 | size: 0x60 */
void parStreamInRbf::ReadEndElement() {
    if (m_isLeaf) {
        return;     // m_isLeaf stays set
    }
    uint16_t start;
    uint16_t type;
    uint32_t nameIndex;
    const char* name;
    ReadRecord(start, type, nameIndex, name);
    ResetElement();
}

/** rage::parStreamInRbf::ReadLeafElement @ 0x8241C8C8 | size: 0x64 */
void parStreamInRbf::ReadLeafElement(parElement& element) {
    ReadBeginElement(element);
    ReadEndElement();
    ResetElement();
}

/** rage::parStreamInRbf::SkipElement @ 0x8241C930 | size: 0xE0 */
void parStreamInRbf::SkipElement() {
    parElement element;     // collects the attributes of all children
    int depth = 1;
    do {
        uint16_t start;
        uint16_t type;
        uint32_t nameIndex;
        const char* name;
        ReadRecord(start, type, nameIndex, name);
        if (start == PAR_RBF_COMMENT || start == PAR_RBF_DATA) {
            SkipComment();
        } else if (start == PAR_RBF_END) {
            --depth;
        } else if (!ReadValue(element, type)) {
            ++depth;
        }
    } while (depth > 0);
    ResetElement();
}

/** rage::parStreamInRbf::ReadData @ 0x8241CA10 | size: 0x128 */
int parStreamInRbf::ReadData(char* buffer, int size, Content content) {
    if (content == CONTENT_NONE) {
        content = m_content;
    }
    if (!m_isInData) {
        uint16_t start;
        uint16_t type;
        uint32_t nameIndex;
        const char* name;
        ReadRecord(start, type, nameIndex, name);
        m_isInData = true;
        m_dataLeft = ReadInt(m_stream);
    }

    const uint32_t byteCount = std::min(static_cast<uint32_t>(size), m_dataLeft);
    switch (content) {
        case CONTENT_NONE:
        case CONTENT_ASCII:
        case CONTENT_BINARY:
        case CONTENT_RAW_XML:
        case CONTENT_CHAR_ARRAY:
            fiStreamBuf_Read(m_stream, buffer, static_cast<int>(byteCount));
            break;
        case CONTENT_UTF16:
        case CONTENT_SHORT_ARRAY:
            fiStreamBuf_ReadShorts(m_stream, reinterpret_cast<uint16_t*>(buffer), static_cast<int>(byteCount / 2));
            break;
        case CONTENT_INT_ARRAY:
        case CONTENT_FLOAT_ARRAY:
        case CONTENT_VECTOR2_ARRAY:
        case CONTENT_VECTOR3_ARRAY:
        case CONTENT_VECTOR4_ARRAY:
            fiStreamBuf_ReadInts(m_stream, reinterpret_cast<uint32_t*>(buffer), static_cast<int>(byteCount / 4));
            break;
    }
    m_dataLeft -= byteCount;
    return static_cast<int>(byteCount);
}

/** rage::parStreamInRbf::ReadWithCallbacks @ 0x8241CB38 | size: 0x218 — ends with the end of the root. */
void parStreamInRbf::ReadWithCallbacks() {
    int depth = 0;
    bool isAtEnd = false;
    do {
        uint16_t start;
        uint16_t type;
        uint32_t nameIndex;
        const char* name;
        ReadRecord(start, type, nameIndex, name);

        switch (start) {
            case PAR_RBF_COMMENT:
                SkipComment();
                break;
            case PAR_RBF_DATA: {
                char* const buffer = static_cast<char*>(alloca(m_blockSize));
                m_dataLeft = ReadInt(m_stream);
                m_isInData = true;
                while (m_dataLeft != 0) {
                    const int dataLeft = static_cast<int>(m_dataLeft);
                    const bool isLast = dataLeft <= m_blockSize;
                    const int size = ReadData(buffer, std::min(dataLeft, m_blockSize), CONTENT_NONE);
                    m_onData(buffer, size, !isLast);
                }
                m_isInData = false;
                break;
            }
            case PAR_RBF_END:
                m_onEndElement(false);
                --depth;
                isAtEnd = depth <= 0;
                break;
            default: {
                parElement element;
                element.SetName(name, m_names == nullptr);
                const bool isLeaf = ReadValue(element, type);
                m_onBeginElement(element, isLeaf);
                if (isLeaf) {
                    m_onEndElement(true);
                } else {
                    ++depth;
                }
                break;
            }
        }
    } while (!isAtEnd);
}

} // namespace rage
