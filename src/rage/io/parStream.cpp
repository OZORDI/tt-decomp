/**
 * parStream.cpp — parStream base class and the XML input stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "parStream_internal.hpp"

namespace rage {

// ────────────────────────────────────────────────────────────────────────────
// parStream — Base class
// ────────────────────────────────────────────────────────────────────────────

/**
 * parStream::~parStream @ 0x824193E0 | size: 0x48
 * 
 * Base destructor. Sets vtable pointer and optionally frees memory.
 */
parStream::~parStream() {
    // Destructor implementation handled by derived classes
}

// ────────────────────────────────────────────────────────────────────────────
// parStreamInXml — XML input stream
// ────────────────────────────────────────────────────────────────────────────

parStreamInXml::parStreamInXml() 
    : m_pCurrentNode(nullptr)
    , m_pRootNode(nullptr)
    , m_pXmlData(nullptr)
    , m_xmlDataSize(0)
    , m_currentDepth(0)
    , m_isValid(false) {
}

/**
 * parStreamInXml::~parStreamInXml @ 0x82419570 | size: 0x34
 * 
 * Scalar destructor for XML input stream.
 */
parStreamInXml::~parStreamInXml() {
    CloseFile();
}

/**
 * parStreamInXml::OpenFile @ 0x82419428 | size: 0x60
 * 
 * Opens an XML file for reading. Copies string data into internal buffer.
 * This function copies the input string character by character in reverse order.
 */
bool parStreamInXml::OpenFile(const char* filename) {
    if (!filename) {
        return false;
    }
    
    // Calculate string length if not provided
    int length = -1;
    if (length < 0) {
        const char* p = filename;
        while (*p) p++;
        length = static_cast<int>(p - filename);
    }
    
    // Copy string data (assembly does this in reverse)
    // This is likely copying into an internal buffer at offset +64
    // with a counter at offset +1024
    
    m_isValid = true;
    return true;
}

void parStreamInXml::CloseFile() {
    if (m_pXmlData) {
        // Free XML data buffer
        m_pXmlData = nullptr;
    }
    m_isValid = false;
}

bool parStreamInXml::IsValid() const {
    return m_isValid;
}

bool parStreamInXml::BeginObject(const char* name) {
    // @ 0x8241ABF8
    bool result = parStreamInXml_ReadElement(this, name);
    *(uint8_t*)((char*)this + 1092) = result ? 1 : 0;
    *(uint8_t*)((char*)this + 1094) = 0;
    *(uint8_t*)((char*)this + 1093) = 1;
    *(uint8_t*)((char*)this + 1095) = 0;
    return result;
}

void parStreamInXml::EndObject() {
    // @ 0x8241AC40
    bool result = parStreamInXml_ReadElement(this, nullptr);
    if (!(result & 0xFF)) {
        char buf[64];
        parStreamInXml_ProcessFormat(this, "Sw", buf);
    }
    *(uint8_t*)((char*)this + 1092) = 0;
    *(uint8_t*)((char*)this + 1093) = 0;
    *(uint8_t*)((char*)this + 1094) = 0;
    *(uint8_t*)((char*)this + 1095) = 0;
    *(uint32_t*)((char*)this + 1096) = 0;
}

bool parStreamInXml::BeginArray(const char* name, uint32_t* count) {
    // @ 0x8241AD38
    uint8_t hasAttr = *(uint8_t*)((char*)this + 1092);
    if (hasAttr != 0) {
        return false;
    }

    uint8_t isInElem = *(uint8_t*)((char*)this + 1093);
    if (isInElem == 0) {
        uint8_t isInArray = *(uint8_t*)((char*)this + 1094);
        if (isInArray == 0) {
            return false;
        }
        uint8_t lastRead = *(uint8_t*)((char*)this + 1095);
        if (lastRead == 0) {
            return false;
        }
    }

    // Use element count from +1096 as the data type hint
    uint32_t dataType = *(uint32_t*)((char*)this + 1096);

    int result = parStreamInXml_ReadArrayData(this, name, count, dataType);

    // Update state flags
    *(uint8_t*)((char*)this + 1092) = 0;  // hasAttribute = false
    *(uint8_t*)((char*)this + 1094) = 1;  // isInArray = true
    *(uint8_t*)((char*)this + 1093) = 0;  // isInElement = false

    return result != 0;
}

void parStreamInXml::EndArray() {
    // @ 0x8241AD08
    char buf[80];
    ReadString(nullptr, buf, sizeof(buf));
}

bool parStreamInXml::ReadInt(const char* name, int32_t* value) {
    // @ 0x8241ADD0 — XML tag nesting skipper / EndObject helper
    // Clear state flags
    *(uint8_t*)((char*)this + 1094) = 0;   // isInArray = false
    *(uint8_t*)((char*)this + 1093) = 0;   // isInElement = false
    *(uint8_t*)((char*)this + 1095) = 0;   // lastRead = false
    *(uint32_t*)((char*)this + 1096) = 0;  // element counter = 0

    uint8_t hasAttr = *(uint8_t*)((char*)this + 1092);
    if (hasAttr != 0) {
        *(uint8_t*)((char*)this + 1092) = 0;
        return true;
    }

    // Skip nested XML tags until nesting level reaches 0
    int32_t nestLevel = 1;
    while (nestLevel > 0) {
        parStreamInXml_SkipUntilChar(this, "<");

        bool isClosing = parStreamInXml_ExpectChar(this, '/', 1);
        if (isClosing) {
            parStreamInXml_SkipUntilChar(this, ">");
            nestLevel--;
        } else {
            // Read chars until '>' found, track last char for self-closing detection
            int lastChar = 0;
            int32_t bufCount = *(int32_t*)((char*)this + 1088);
            uint8_t* ringBuf = (uint8_t*)((char*)this + 64);

            while (true) {
                // Read next character from ring buffer
                if (bufCount <= 0) {
                    break;
                }
                bufCount--;
                int ch = ringBuf[bufCount];
                *(int32_t*)((char*)this + 1088) = bufCount;

                if (ch == '>') {
                    break;
                }
                lastChar = ch;
            }

            if (lastChar == '/') {
                // Self-closing tag <.../> — no nesting change
            } else {
                nestLevel++;
            }
        }
    }

    return true;
}

bool parStreamInXml::ReadFloat(const char* name, float* value) {
    // @ 0x8241AEF8 | size: 0x32C — largest parStreamInXml vfn. Drives the
    // text-to-float pipeline for every "<x>123.4</x>"-shaped XML payload
    // plus the mid-array element reader. Involves buffer refill, whitespace
    // run skip, sign/decimal/exponent scan, and fallback to the lbl_8202D110
    // default-float constant on parse failure. Lift deferred: needs pairing
    // with fiAsciiTokenizer_2628_g FP classification state machine.
    (void)name; (void)value;
    return false;
}

bool parStreamInXml::ReadString(const char* name, char* buffer, size_t bufferSize) {
    // @ 0x8241ACA8
    uint8_t flag = *(uint8_t*)((char*)this + 1092);
    if (flag == 0) {
        parStreamInXml_ProcessFormat(this, "Sw", buffer);
    }
    *(uint8_t*)((char*)this + 1092) = 0;
    *(uint8_t*)((char*)this + 1094) = 0;
    *(uint8_t*)((char*)this + 1093) = 0;
    *(uint8_t*)((char*)this + 1095) = 0;
    *(uint32_t*)((char*)this + 1096) = 0;
    return true;
}

/**
 * parStreamInXml::ReadBool @ 0x82419568 | size: 0x08
 * Returns the boolean state flag at offset +1095 (m_bLastReadWasBool).
 */
bool parStreamInXml::ReadBool(const char* name, bool* value) {
    return *(uint8_t*)((char*)this + 1095) != 0;
}

} // namespace rage
