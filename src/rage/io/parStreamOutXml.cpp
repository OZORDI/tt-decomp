/**
 * parStreamOutXml.cpp — XML output stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "parStream_internal.hpp"

namespace rage {

// ────────────────────────────────────────────────────────────────────────────
// parStreamOutXml — XML output stream
// ────────────────────────────────────────────────────────────────────────────

parStreamOutXml::parStreamOutXml()
    : m_pXmlBuffer(nullptr)
    , m_bufferSize(0)
    , m_bufferUsed(0)
    , m_currentDepth(0)
    , m_indentSpaces(2)
    , m_isValid(false) {
}

/**
 * parStreamOutXml::~parStreamOutXml @ 0x8241B810 | size: 0x2C
 *
 * Scalar destructor for XML output stream.
 */
parStreamOutXml::~parStreamOutXml() {
    if (m_pXmlBuffer) {
        // Free buffer
        m_pXmlBuffer = nullptr;
    }
}

/**
 * parStreamOutXml_9488_2hr @ 0x82419488 | size: 0x60
 *
 * Base64-like encoding helper. Converts 6-bit values to ASCII characters.
 * Used for encoding binary data in XML output.
 */
static uint8_t EncodeBase64Char(uint8_t value) {
    uint8_t v = value & 0xFF;

    if (v < 26) {
        return v + 65;  // 'A'-'Z'
    }
    if (v < 52) {
        return v + 71;  // 'a'-'z'
    }
    if (v < 62) {
        return v + 252;  // '0'-'9' (wraps around due to uint8_t)
    }
    if (v == 62) {
        return 43;  // '+'
    }
    if (v == 63) {
        return 47;  // '/'
    }

    return 0;
}

bool parStreamOutXml::CreateFile(const char* filename) {
    // Open-for-write is not present as a dedicated slot in the binary — the
    // constructor plus an external fiDevice::Open call seeds the FILE* at
    // +4. This entry is retained as a logical open hook; the actual file
    // handle is attached elsewhere by the caller.
    (void)filename;
    m_isValid = true;
    return true;
}

/**
 * parStreamOutXml::FlushToFile @ 0x82432A70 | size: 0x0C
 * Flushes the XML output buffer to the file handle.
 */
bool parStreamOutXml::FlushToFile() {
    fiAsciiTokenizer_FlushBuffer(*(void**)((char*)this + 4), 0);
    return true;
}

void parStreamOutXml::SetIndentation(int spaces) {
    m_indentSpaces = spaces;
}

/**
 * parStreamOutXml::BeginObject @ 0x8241BB38 | size: 0x08
 * Opens an XML element tag. Tail-calls the tokenizer with isArray=false.
 */
bool parStreamOutXml::BeginObject(const char* name) {
    return fiAsciiTokenizer_BeginElement(this, name, 0);
}

/**
 * parStreamOutXml::EndObject @ 0x8241BB40
 *
 * Closes an XML element tag. Decrements indent depth, writes CRLF
 * and indentation (or calls close element for inline arrays),
 * then clears flags.
 */
void parStreamOutXml::EndObject() {
    // @ 0x8241BB40
    uint32_t indent = *(uint32_t*)((char*)this + 8);
    uint8_t flags = *(uint8_t*)((char*)this + 12);
    indent--;
    *(uint32_t*)((char*)this + 8) = indent;

    if (flags != 0) {
        uint32_t arrayType = *(uint32_t*)((char*)this + 28);
        if (arrayType == 3) {
            // Inline array element — close without CRLF
            fiAsciiTokenizer_CloseElement(this);
        }
        // Otherwise skip to write formatted element count
    } else {
        // Write CR LF and indentation
        void* file = *(void**)((char*)this + 4);
        fiAsciiTokenizer_WriteChar(file, '\r');
        fiAsciiTokenizer_WriteChar(file, '\n');
        util_WriteIndentation(this, indent);
    }

    // Clear flags and array type
    *(uint8_t*)((char*)this + 12) = 0;
    *(uint32_t*)((char*)this + 28) = 0;
}

/**
 * parStreamOutXml::BeginArray @ 0x8241BBE8 | size: 0x38
 * Opens an XML array element. Calls tokenizer with isArray=true,
 * then resets m_arrayElementIndex (+28) to 0.
 */
bool parStreamOutXml::BeginArray(const char* name, uint32_t* count) {
    fiAsciiTokenizer_BeginElement(this, name, 1);
    *(uint32_t*)((char*)this + 28) = 0;  // m_arrayElementIndex = 0
    return true;
}

/**
 * parStreamOutXml::EndArray @ 0x8241BC20 | size: 0x51C
 *
 * Closes an XML array element. Contains a 12-way switch over the element
 * type stored at +28 (m_arrayElementIndex doubles as element-type code):
 *   0 : int32     — "%d" per element
 *   1 : uint32    — "%u"
 *   2 : int16     — "%hd" with big-endian swap
 *   3 : uint16    — "%hu" with big-endian swap
 *   4 : int8      — "%hhd"
 *   5 : float     — "%g" via fiAsciiTokenizer_2628_g
 *   6 : uint8/bool — "%s" ("true"/"false") or raw byte
 *   7 : Vector2   — "%g %g"
 *   8 : Vector3   — "%g %g %g"
 *   9 : Vector4   — "%g %g %g %g"
 *  10 : Matrix34  — 12 floats
 *  11 : string    — raw UTF-8 pass-through
 * All paths emit indentation via util_WriteIndentation, separator CRLF,
 * and terminate with fiAsciiTokenizer_CloseElement. Lift deferred — the
 * baseline EndObject fall-through is sound for non-array close but will
 * drop the typed payload tail. Revisit when fiAsciiTokenizer_2628_g
 * gains its real FP-classification body.
 */
void parStreamOutXml::EndArray() {
    EndObject();
}

/**
 * parStreamOutXml::WriteInt @ 0x8241B810 | size: 0x2C
 * Writes an integer value as XML text. Gets the file handle at +4,
 * loads a "%d" format string, and calls the XML formatter.
 */
bool parStreamOutXml::WriteInt(const char* name, int32_t value) {
    void* file = *(void**)((char*)this + 4);
    parStreamOutXml_WriteFormatted(file, "%d", value);
    return true;
}

/**
 * parStreamOutXml::WriteFloat @ 0x822E3E40
 *
 * Writes a float value as XML text. Formats via vsnprintf into a
 * stack buffer, then writes bytes to the file handle.
 */
bool parStreamOutXml::WriteFloat(const char* name, float value) {
    // @ 0x822E3E40
    char buf[256];
    void* file = *(void**)((char*)this + 4);
    parStreamOutXml_FormatToBuffer(buf, "%g", (double)value);
    util_WriteBytes(file, buf, strlen(buf));
    return true;
}

/**
 * parStreamOutXml::WriteString @ 0x822E5D48
 *
 * Writes a string value as XML text. Clears counter at +20,
 * formats the string into a buffer, then writes to file.
 */
bool parStreamOutXml::WriteString(const char* name, const char* value) {
    // @ 0x822E5D48
    *(uint32_t*)((char*)this + 20) = 0;  // clear counter
    char buf[1024];
    void* file = *(void**)((char*)this + 4);
    parStreamOutXml_FormatToBuffer(buf, "%s", value);
    util_WriteBytes(file, buf, strlen(buf));
    return true;
}

/**
 * parStreamOutXml::WriteBool @ 0x822E5DC8
 *
 * Writes a boolean value as XML text. Writes indentation,
 * formats "true"/"false", writes the value, then writes newline.
 */
bool parStreamOutXml::WriteBool(const char* name, bool value) {
    // @ 0x822E5DC8
    void* file = *(void**)((char*)this + 4);
    uint32_t indent = *(uint32_t*)((char*)this + 8);
    util_WriteIndentation(this, indent);
    char buf[64];
    parStreamOutXml_FormatToBuffer(buf, "%s", value ? "true" : "false");
    util_WriteBytes(file, buf, strlen(buf));
    // Write CRLF newline
    fiAsciiTokenizer_WriteChar(file, '\r');
    fiAsciiTokenizer_WriteChar(file, '\n');
    return true;
}

} // namespace rage
