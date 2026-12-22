/**
 * fiSerialize.cpp - reading and writing of objects through one interface
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fiSerialize.hpp"

#include <algorithm>
#include <cstring>

namespace rage {

namespace {

/** Converts between the byte order of this machine and that of the files. */
uint16_t SwapToFile(uint16_t value) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return (uint16_t)((value << 8) | (value >> 8));
#else
    return value;
#endif
}

uint32_t SwapToFile(uint32_t value) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return __builtin_bswap32(value);
#else
    return value;
#endif
}

bool IsBlank(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

/** True for text with a blank that is followed or preceded by something else. */
bool HasInnerBlanks(const char* text) {
    bool hasBlank = false;
    bool hasOther = false;
    for (; *text != '\0' && !(hasBlank && hasOther); text++) {
        if (IsBlank(*text)) {
            hasBlank = true;
        } else {
            hasOther = true;
        }
    }
    return hasBlank && hasOther;
}

}  // namespace

/** fiStreamBuf_WriteInts @ 0x822E3DC0 | size: 0x80 */
int fiStreamBuf_WriteInts(::fiStreamBuf* stream, const void* values, int count) {
    const uint32_t* words = (const uint32_t*)values;
    int written = 0;
    for (int i = 0; i < count; i++) {
        const uint32_t word = SwapToFile(words[i]);
        written += fiStreamBuf_Write(stream, &word, sizeof(word)) >> 2;
    }
    return written;
}

/** datSerialize::Label @ 0x8222DE38 | size: 0xA8 */
datSerialize& datSerialize::Label(const char* const& name) {
    if (!IsBinary()) {
        if (IsLoading()) {
            ReadText(nullptr, 0);
        } else {
            WriteText(name);
        }
    }
    return *this;
}

/** datSerialize::NewLine @ 0x82260EB0 | size: 0x90 */
datSerialize& datSerialize::NewLine() {
    if (!IsBinary() && !IsLoading()) {
        WriteText("\r\n");
    }
    return *this;
}

/** SerializeText @ 0x8222DEE0 | size: 0x18C */
datSerialize& SerializeText(datSerialize& stream, datSerializeText& field) {
    if (!stream.IsLoading()) {
        if (field.m_owner != nullptr) {
            int32_t size = 1;
            if (field.m_text != nullptr) {
                size += (int32_t)std::strlen(field.m_text);
            }
            stream.Int(size);
        }
        stream.WriteText(field.m_text);
        return stream;
    }

    int32_t storedSize = field.m_size;
    if (field.m_owner != nullptr) {
        stream.Int(storedSize);
    }
    int32_t size = std::max(field.m_size, storedSize);
    char* text = field.m_text;
    if (field.m_owner != nullptr && field.m_size <= storedSize) {
        text = new char[storedSize];
        size = storedSize;
        delete[] *field.m_owner;
        *field.m_owner = text;
    }
    stream.ReadText(text, size);
    if (size > 0) {
        text[size - 1] = '\0';
    }
    *field.m_ownerSize = size;
    return stream;
}

/** fiSerialize::fiSerialize @ 0x822E7280 | size: 0xF8 */
fiSerialize::fiSerialize(::fiStreamBuf* stream, int unk1, int unk2) {
    (void)unk1;
    (void)unk2;
    m_flags = kLoading;
    m_stream = stream;
    m_tokenizer.m_indentDepth = 0;
    m_version = 2;

    char first[4];
    if (fiStreamBuf_Read(m_stream, first, 1) == 1 && first[0] == kBinaryMark) {
        m_flags |= kBinary;
    } else {
        // The original also stores "unavailable" as the name of the file here.
        m_tokenizer.m_pStream = stream;
        m_tokenizer.m_lineNumber = 1;
        m_tokenizer.m_currentChar = ' ';
        m_tokenizer.m_lineState = fiAsciiTokenizer::kLineStart;
        m_tokenizer.m_pushbackCount = 0;
        m_tokenizer.m_aPushbackBuffer[0] = '\0';
        m_tokenizer.m_pAdditionalTokenDelimiters = nullptr;
        m_tokenizer.GetToken(first, 1);
    }

    int32_t version;
    fiSerialize::Int(version);
    m_version = version;
}

/** fiSerialize::Float @ 0x822E7AE8 | size: 0x118 */
void fiSerialize::Float(float& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            fiStreamBuf_ReadInts(m_stream, &value, 1);
        } else {
            value = Tokenizer().GetFloat();
        }
    } else if (IsBinary()) {
        fiStreamBuf_WriteInts(m_stream, &value, 1);
    } else {
        Tokenizer().WriteFloat(value);
    }
}

/** fiSerialize::Int @ 0x822E79D0 | size: 0x118 */
void fiSerialize::Int(int32_t& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            fiStreamBuf_ReadInts(m_stream, &value, 1);
        } else {
            value = Tokenizer().GetInt();
        }
    } else if (IsBinary()) {
        fiStreamBuf_WriteInts(m_stream, &value, 1);
    } else {
        Tokenizer().WriteInt(value);
    }
}

void fiSerialize::UnsignedInt(uint32_t& value) {
    fiSerialize::Int(reinterpret_cast<int32_t&>(value));
}

/** fiSerialize::Short @ 0x822E7898 | size: 0x138 */
void fiSerialize::Short(int16_t& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            fiStreamBuf_ReadShorts(m_stream, &value, 1);
        } else {
            value = (int16_t)Tokenizer().vfn_3();
        }
    } else if (IsBinary()) {
        const uint16_t swapped = SwapToFile((uint16_t)value);
        fiStreamBuf_Write(m_stream, &swapped, sizeof(swapped));
    } else {
        Tokenizer().WriteShort(value);
    }
}

/** fiSerialize::UnsignedShort @ 0x822E7768 | size: 0x130 */
void fiSerialize::UnsignedShort(uint16_t& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            fiStreamBuf_ReadShorts(m_stream, &value, 1);
        } else {
            value = (uint16_t)Tokenizer().vfn_3();
        }
    } else if (IsBinary()) {
        const uint16_t swapped = SwapToFile(value);
        fiStreamBuf_Write(m_stream, &swapped, sizeof(swapped));
    } else {
        Tokenizer().WriteShort(value);
    }
}

/** fiSerialize::Char @ 0x822E7648 | size: 0x120 */
void fiSerialize::Char(int8_t& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            fiStreamBuf_Read(m_stream, &value, 1);
        } else {
            value = (int8_t)Tokenizer().GetIntTrampoline();
        }
    } else if (IsBinary()) {
        fiStreamBuf_Write(m_stream, &value, 1);
    } else {
        Tokenizer().WriteChar(value);
    }
}

/** fiSerialize::UnsignedChar @ 0x822E7530 | size: 0x118 */
void fiSerialize::UnsignedChar(uint8_t& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            fiStreamBuf_Read(m_stream, &value, 1);
        } else {
            value = (uint8_t)Tokenizer().GetIntTrampoline();
        }
    } else if (IsBinary()) {
        fiStreamBuf_Write(m_stream, &value, 1);
    } else {
        Tokenizer().WriteChar(value);
    }
}

/** fiSerialize::Bool @ 0x822E73C0 | size: 0x170 */
void fiSerialize::Bool(bool& value) {
    if (IsLoading()) {
        if (IsBinary()) {
            char byte;
            value = fiStreamBuf_Read(m_stream, &byte, 1) == 1 && byte == 1;
        } else {
            value = Tokenizer().GetIntTrampoline() == 1;
        }
    } else if (IsBinary()) {
        const char byte = value ? 1 : 0;
        fiStreamBuf_Write(m_stream, &byte, 1);
    } else {
        Tokenizer().WriteChar(value ? 1 : 0);
    }
}

/**
 * fiSerialize::WriteText @ 0x822E7C00 | size: 0x258
 *
 * A binary file gets the length with the terminator and then the text. In a
 * text file a blank follows, unless the text ends with one.
 */
void fiSerialize::WriteText(const char* text) {
    if (IsBinary()) {
        const int32_t size = (int32_t)std::strlen(text) + 1;
        fiStreamBuf_WriteInts(m_stream, &size, 1);
        fiStreamBuf_Write(m_stream, text, size);
        return;
    }

    const bool needsQuotes = m_version >= 2 && HasInnerBlanks(text);
    if (needsQuotes) {
        Tokenizer().WriteStringPadded("\"", 0);
    }
    Tokenizer().WriteStringPadded(text, 0);

    const int length = (int)std::strlen(text);
    if (m_version >= 2 && needsQuotes) {
        Tokenizer().WriteStringPadded("\" ", 0);
    } else if (length != 0 && !IsBlank(text[length - 1])) {
        Tokenizer().WriteStringPadded(" ", 0);
    }
}

/** fiSerialize::ReadText @ 0x822E7E58 | size: 0xD0. What does not fit is dropped. */
void fiSerialize::ReadText(char* text, int size) {
    if (!IsBinary()) {
        Tokenizer().GetToken(text, size);
        return;
    }

    int32_t storedSize;
    fiStreamBuf_ReadInts(m_stream, &storedSize, 1);
    if (size >= storedSize) {
        size = storedSize;
    }
    fiStreamBuf_Read(m_stream, text, size);
    text[size - 1] = '\0';
    for (int i = size; i < storedSize; i++) {
        char dropped;
        fiStreamBuf_Read(m_stream, &dropped, 1);
    }
}

}  // namespace rage
