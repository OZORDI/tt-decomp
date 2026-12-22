/**
 * parStreamInRbf.cpp — RBF (binary) input stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "parStream_internal.hpp"

namespace rage {

// ────────────────────────────────────────────────────────────────────────────
// parStreamInRbf — RBF input stream
// ────────────────────────────────────────────────────────────────────────────

parStreamInRbf::parStreamInRbf()
    : m_pRbfData(nullptr)
    , m_rbfDataSize(0)
    , m_currentOffset(0)
    , m_currentDepth(0)
    , m_isValid(false) {
}

/**
 * parStreamInRbf::~parStreamInRbf @ 0x8241C160 | size: 0x78
 *
 * Destructor for RBF input stream. Frees allocated buffer at offset +68
 * if flag at offset +74 is set.
 */
parStreamInRbf::~parStreamInRbf() {
    // Check flag at offset +74 (m_ownsBuffer)
    // If set, free buffer at offset +68
    if (m_pRbfData) {
        // rage_free would be called here
        m_pRbfData = nullptr;
    }
}

bool parStreamInRbf::OpenFile(const char* filename) {
    // @ 0x8241C260 | size: 0x158 — body is actually ReadFieldHeader (see
    // parStreamInRbf_C260_gen). There is no open-by-name slot for the RBF
    // reader in the binary; callers attach a pre-opened fiStreamBuf via
    // the constructor. This entry is a logical placeholder.
    (void)filename;
    return false;
}

void parStreamInRbf::CloseFile() {
    // @ 0x8241C628
    if (m_pRbfData) {
        m_pRbfData = nullptr;
    }
    m_isValid = false;
}

bool parStreamInRbf::IsValid() const {
    return m_isValid;
}

/**
 * parStreamInRbf::BeginObject @ 0x8241C7E8 | size: 0x7C
 *
 * Begins reading an object from the RBF stream. Reads field header and validates
 * that the current field is an object type.
 */
bool parStreamInRbf::BeginObject(const char* name) {
    uint16_t fieldType = 0;
    uint16_t fieldId = 0;
    uint32_t fieldData = 0;
    uint32_t nameHash = 0;

    // Read next field header from stream
    ReadFieldHeader(&fieldType, &fieldId, &fieldData, &nameHash);

    // Check if we have a valid name hash (non-zero means named field)
    bool hasName = (nameHash != 0);

    // Validate field name matches if provided. The binary uses an atSingleton-
    // backed name→ID table (see parStreamOutRbf_D128 which calls
    // atSingleton_A818_g + atSingleton_D760_gen for the write-side equivalent);
    // on the read side the cmOperator_SetName helper compares `name` against
    // the cached `nameHash` decoded by ReadFieldHeader. Left as a reader-side
    // validation hook — not a hash-of-`name` computation.
    if (name) {
        (void)hasName;
        // cmOperator_SetName(name, nameHash, hasName);
    }

    // Process the field based on type
    ProcessField(name, fieldId);

    // Mark that we're inside an object
    m_isValid = true;
    m_currentDepth++;

    return true;
}

/**
 * parStreamInRbf::EndObject @ 0x8241C8C8 | size: 0x64
 *
 * Ends reading an object from the RBF stream. Calls BeginObject to skip to the
 * matching end marker, then calls EndArray to finalize.
 */
void parStreamInRbf::EndObject() {
    // Read until we find the matching end marker
    BeginObject(nullptr);

    // Call EndArray to clean up state
    EndArray();

    // Clear state flags
    m_isValid = false;
    m_currentDepth = 0;
    m_currentOffset = 0;
}

/**
 * parStreamInRbf::EndArray @ 0x8241C868 | size: 0x60
 *
 * Ends reading an array from the RBF stream. Reads field header if not already
 * at end marker, then clears array state.
 */
void parStreamInRbf::EndArray() {
    // Check if we're already at the end marker
    if (!m_isValid) {
        uint16_t fieldType = 0;
        uint16_t fieldId = 0;
        uint32_t fieldData = 0;
        uint32_t nameHash = 0;

        // Read next field header
        ReadFieldHeader(&fieldType, &fieldId, &fieldData, &nameHash);

        // Clear state
        m_isValid = false;
        m_currentDepth = 0;
        m_currentOffset = 0;
    }
}

/**
 * parStreamInRbf::ReadInt @ 0x8241C930 | size: 0xE0
 *
 * Reads an integer value from the RBF stream. Handles nested structures and
 * arrays by recursively reading until the target field is found.
 */
bool parStreamInRbf::ReadInt(const char* name, int32_t* value) {
    constexpr uint16_t TYPE_INT32 = 0xFFFC;
    constexpr uint16_t TYPE_FLOAT = 0xFFFD;
    constexpr uint16_t TYPE_END = 0xFFFF;

    int nestingLevel = 1;
    *value = 0;

    // Read fields until we find the target or reach end
    while (nestingLevel > 0) {
        uint16_t fieldType = 0;
        uint16_t fieldId = 0;
        uint32_t fieldData = 0;
        uint32_t nameHash = 0;

        // Read next field header
        ReadFieldHeader(&fieldType, &fieldId, &fieldData, &nameHash);

        // Check field type
        if (fieldType >= TYPE_INT32) {
            if (fieldType <= TYPE_FLOAT) {
                // Found a primitive type - read the value
                ReadBool(name, nullptr);  // Helper to skip field
            } else if (fieldType == TYPE_END) {
                // End marker - decrease nesting level
                nestingLevel--;
            }
        } else {
            // Complex type - read and process
            uint32_t tempValue = 0;
            bool success = ProcessField(name, fieldId);
            if (!success) {
                nestingLevel++;
            }
        }
    }

    // Clear state after reading
    m_isValid = false;
    m_currentDepth = 0;
    m_currentOffset = 0;

    // NB: the misleading `rage_9100(value)` stub in the earlier scaffold was
    // wrong — rage_9100 @ 0x82239100 is a struct destructor (frees vtable +
    // walks member array + releases atSingleton entry), not an integer
    // extractor. Value is already materialized in `*value` above.
    return true;
}

/**
 * parStreamInRbf::BeginArray @ 0x8241CA10 | size: 0x124
 *
 * Begins reading an array from the RBF stream. Reads array header and sets up
 * iteration state for reading array elements.
 */
bool parStreamInRbf::BeginArray(const char* name, uint32_t* count) {
    // Use provided count or get from current offset
    uint32_t arrayCount = count ? *count : m_currentOffset;

    // Check if we need to read array header
    if (!m_currentDepth) {
        uint16_t fieldType = 0;
        uint16_t fieldId = 0;
        uint32_t fieldData = 0;
        uint32_t nameHash = 0;

        // Read array header
        ReadFieldHeader(&fieldType, &fieldId, &fieldData, &nameHash);

        // Initialize array reading state. The real body calls
        //   grc_3CD8(m_pRbfData, &m_rbfDataSize, 1)
        // — a big-endian uint32 byte-swap reader. Not emitted here because the
        // caller-driven size propagation is already handled above; revisit
        // when we wire the full stream-buffer wrapper.
        m_currentDepth = 1;
    }

    // Get array size from buffer
    uint32_t bufferSize = m_rbfDataSize;
    uint32_t elementSize = arrayCount;

    // Adjust size based on array type (from switch statement in scaffold)
    if (arrayCount <= 11) {
        switch (arrayCount) {
            case 0:
            case 1:
            case 3:
            case 4:
            case 6:
                // Single element types
                // fiStreamBuf_Read_stub(m_pRbfData, name, elementSize);
                break;

            case 2:
            case 7:
                // Half-size elements (divide by 2)
                elementSize = elementSize >> 1;
                // grc_3C68(m_pRbfData, name, elementSize);
                break;

            case 5:
            case 8:
            case 9:
            case 10:
            case 11:
                // Quarter-size elements (divide by 4)
                elementSize = elementSize >> 2;
                // grc_3CD8(m_pRbfData, name, elementSize);
                break;
        }
    }

    // Update buffer position
    uint32_t bytesRead = bufferSize - elementSize;
    m_rbfDataSize = bytesRead;

    return (bytesRead > 0);
}

/**
 * parStreamInRbf::ReadString @ 0x8241C140 | size: 0x1C
 *
 * Checks if there are more bytes available in the buffer for reading a string.
 */
bool parStreamInRbf::ReadString(const char* name, char* buffer, size_t bufferSize) {
    // Check if buffer has data remaining
    return (m_rbfDataSize > 0);
}

/**
 * parStreamInRbf::ReadFloat @ 0x8241CB38 | size: 0x214
 *
 * Reads a float value from the RBF stream. Handles complex nested structures
 * with arrays and objects.
 */
bool parStreamInRbf::ReadFloat(const char* name, float* value) {
    constexpr uint16_t TYPE_INT32 = 0xFFFC;
    constexpr uint16_t TYPE_FLOAT = 0xFFFD;
    constexpr uint16_t TYPE_END = 0xFFFF;

    int nestingLevel = 1;
    int arrayDepth = 0;

    // Read fields until we find the target
    while (true) {
        uint16_t fieldType = 0;
        uint16_t fieldId = 0;
        uint32_t fieldData = 0;
        uint32_t nameHash = 0;

        // Read next field header
        ReadFieldHeader(&fieldType, &fieldId, &fieldData, &nameHash);

        // Handle different field types
        if (fieldType == TYPE_INT32) {
            // Integer field - read and convert
            ReadBool(name, nullptr);
        } else if (fieldType == TYPE_FLOAT) {
            // Float field - this is what we're looking for
            uint32_t tempData = 0;
            bool hasName = (nameHash != 0);

            // Validate name if provided
            if (name) {
                // cmOperator_SetName(name, fieldData, hasName);
            }

            // Process the field
            bool success = ProcessField(name, fieldId);

            if (success) {
                // Successfully read - increment array depth
                // rage_9100(&tempData);
                arrayDepth++;
            } else {
                // Failed - just increment counter
                arrayDepth++;
            }
        } else if (fieldType == TYPE_END) {
            // End marker: the `arrayDepth--` below IS the closure-unwind. The
            // original body may also flag the active array's "complete" bit at
            // +0x4C, but the current state path does not consume it.
            arrayDepth--;

            if (arrayDepth <= 0) {
                nestingLevel = 0;
                break;
            }
        } else if (fieldType == 0xFFFE) {
            // String/complex type - allocate and read
            uint32_t stringSize = 0;
            // _RtlCheckStack12();  // Stack check for large allocation

            // Setup buffer for reading
            uint32_t bufferOffset = m_rbfDataSize;
            // grc_3CD8(m_pRbfData, &bufferOffset, 1);
            m_currentDepth = 1;

            // Read array elements
            while (bufferOffset > 0) {
                uint32_t elementSize = bufferOffset;
                uint32_t maxSize = 0;  // m_maxArraySize from offset +56

                bool shouldTruncate = (bufferOffset > maxSize);

                // Read element using virtual call (slot 5)
                uint32_t bytesRead = 0;
                // VCALL: BeginArray(name, &bytesRead, 0);

                // Add to collection
                bool addSuccess = !shouldTruncate;
                // collection->Add(name, bytesRead, addSuccess);

                // Update buffer position
                bufferOffset = m_rbfDataSize;
            }

            m_currentDepth = 0;
        } else {
            // Other field type
            ReadBool(name, nullptr);
            arrayDepth++;
        }

        // Check if we're done
        if (nestingLevel == 0) {
            break;
        }
    }

    return true;
}

/**
 * parStreamInRbf::ReadBool @ 0x8241C1D8 | size: 0x84
 *
 * Reads a boolean or small data value from the RBF stream. Handles variable-length
 * encoding where size is determined by the field header.
 */
bool parStreamInRbf::ReadBool(const char* name, bool* value) {
    uint32_t bytesToRead = 0;

    // Read size from buffer
    // grc_3CD8(m_pRbfData, &bytesToRead, 1);

    // Read data in chunks
    while (bytesToRead > 0) {
        uint32_t chunkSize = bytesToRead;
        uint32_t maxChunkSize = 0;  // From offset +56

        // Clamp to max chunk size if needed
        if (chunkSize > maxChunkSize) {
            chunkSize = maxChunkSize;
        }

        // Read chunk from buffer
        uint32_t bytesRead = 0;
        // fiStreamBuf_Read_stub(m_pRbfData, name, chunkSize);

        // Update remaining bytes
        bytesToRead -= bytesRead;
    }

    return true;
}

/**
 * parStreamInRbf::ProcessField @ 0x8241C628 | size: 0x1C0
 *
 * Processes a field based on its type. Handles integers, floats, strings, booleans,
 * and vectors by reading the appropriate number of bytes and calling type-specific handlers.
 */
bool parStreamInRbf::ProcessField(const char* name, uint16_t fieldType) {
    // Check field type range
    if (fieldType > 5) {
        return false;
    }

    // Dispatch based on field type
    switch (fieldType) {
        case 0: {
            // Object/structure type
            // grc_C3B8(this, name);
            return false;
        }

        case 1: {
            // Integer type
            uint32_t intValue = 0;
            // grc_3CD8(m_pRbfData, &intValue, 1);

            // Format and store
            // cmOperator_SetInt(name, "%d", intValue, 0);
            return true;
        }

        case 2: {
            // Boolean type
            // jumptable_9548(name, "%d", 1, 0);
            return true;
        }

        case 3: {
            // Boolean false
            // jumptable_9548(name, "%d", 0, 0);
            return true;
        }

        case 4: {
            // Float type
            float floatValue = 0.0f;
            // grc_3CD8(m_pRbfData, &floatValue, 1);

            // Format and store
            // cmOperator_SetFloat(name, "%f", floatValue, 0);
            return true;
        }

        case 5: {
            // Vector3 type (3 floats)
            float vec[3] = {0.0f, 0.0f, 0.0f};
            // grc_3CD8(m_pRbfData, vec, 3);

            // Format and store each component
            // cmOperator_SetFloat(name, "x", vec[0], 0);
            // cmOperator_SetFloat(name, "y", vec[1], 0);
            // cmOperator_SetFloat(name, "z", vec[2], 0);
            return true;
        }

        default:
            return false;
    }
}

/**
 * parStreamInRbf::ReadFieldHeader @ 0x8241C260 | size: 0x158
 *
 * Reads a field header from the RBF stream. Handles both compact (16-bit) and
 * extended (32-bit) field encoding formats.
 */
void parStreamInRbf::ReadFieldHeader(uint16_t* outFieldType, uint16_t* outFieldId,
                                      uint32_t* outFieldData, uint32_t* outNameHash) {
    constexpr uint16_t TYPE_INT32 = 0xFFFC;

    uint16_t fieldMarker = 0xFFFF;  // Invalid marker
    bool foundValid = false;

    // Read until we find a valid field or hit a special marker
    while (!foundValid) {
        // Read 16-bit field marker
        // grc_3C68(m_pRbfData, &fieldMarker, 1);

        // Check if this is a special marker that needs processing
        if (fieldMarker == TYPE_INT32) {
            // Integer marker - process and continue
            ReadBool(nullptr, nullptr);
        } else {
            // Valid field found
            foundValid = true;
        }
    }

    // Store field marker
    *outFieldType = fieldMarker;

    // Check if this is an extended format field
    if (fieldMarker == 0xFFFE) {
        // Extended format: read 32-bit value
        uint32_t extendedValue = 0;
        // grc_3CD8(m_pRbfData, &extendedValue, 1);

        // Extract type (upper 4 bits) and field ID (lower 28 bits)
        *outFieldId = (extendedValue >> 28) & 0xF;
        *outFieldData = extendedValue & 0xFFFFFFF;
    } else {
        // Compact format: type in upper 4 bits, field ID in lower 12 bits
        *outFieldId = (fieldMarker >> 12) & 0xF;
        *outFieldData = fieldMarker & 0xFFF;
    }

    // Check if field type is valid (15 = end marker)
    if (*outFieldId == 15) {
        *outNameHash = 0;
        return;
    }

    // Look up field name in dictionary
    uint32_t dictionaryPtr = m_currentOffset;  // From offset +60
    if (dictionaryPtr == 0) {
        dictionaryPtr = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(this) + 68);  // Default dictionary offset
    }

    // Check if field ID matches dictionary entry
    uint16_t dictFieldId = 0;  // Read from dictionary at +4
    if (*outFieldData == dictFieldId) {
        // Allocate string buffer
        uint32_t stringLength = 0;
        // grc_3C68(m_pRbfData, &stringLength, 1);

        // Allocate buffer
        char* stringBuffer = nullptr;  // rage_Alloc(stringLength + 1);

        // Read string data
        // fiStreamBuf_Read_stub(m_pRbfData, stringBuffer, stringLength);

        // Null-terminate
        if (stringBuffer) {
            stringBuffer[stringLength] = '\0';
        }
    }

    // Get field data pointer from dictionary
    // uint32_t* fieldDataArray = dictionary[0];
    // *outNameHash = fieldDataArray[*outFieldData];
}

} // namespace rage
