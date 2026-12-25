/**
 * fiSerialize.hpp - reading and writing of objects through one interface
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An object passes each of its fields to a rage::datSerialize, which either
 * fills the field or stores it. rage::fiSerialize does this with a file, in
 * text or in binary form.
 *
 * Offsets are those of the original 32-bit layout; pointers are native.
 */
#pragma once

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiStreamBuf.h"

#include <cstddef>
#include <cstdint>

namespace rage {

/** Vtable @ 0x8205A644. */
class datSerialize {
public:
    enum Flags : uint32_t {
        kLoading = 1 << 0,
        kBinary  = 1 << 1,
        kFailed  = 1 << 2,
    };

    virtual ~datSerialize() = default;                  // [0]  @ 0x822E7378
    virtual void OnReservedAtStart() = 0;               // [1] no caller found, purpose unknown
    virtual void Float(float& value) = 0;               // [2]
    virtual void Int(int32_t& value) = 0;               // [3]
    virtual void UnsignedInt(uint32_t& value) = 0;      // [4]
    virtual void Short(int16_t& value) = 0;             // [5]
    virtual void UnsignedShort(uint16_t& value) = 0;    // [6]
    virtual void Char(int8_t& value) = 0;               // [7]
    virtual void UnsignedChar(uint8_t& value) = 0;      // [8]
    virtual void Bool(bool& value) = 0;                 // [9]
    /** Text that is only there for the reader of the file. */
    virtual void WriteText(const char* text) = 0;       // [10]
    virtual void ReadText(char* text, int size) = 0;    // [11]

    bool IsLoading() const { return (m_flags & kLoading) != 0; }
    bool IsBinary() const { return (m_flags & kBinary) != 0; }
    bool HasFailed() const { return (m_flags & kFailed) != 0; }

    /** Skips a label when loading, writes it when storing as text. @ 0x8222DE38 */
    datSerialize& Label(const char* const& name);

    /** Ends the line of a text file that is being written. @ 0x82260EB0 */
    datSerialize& NewLine();

    uint32_t m_flags = 0;  // +0x04
};

/** Vtable @ 0x8205A67C; 0xB4 bytes in the original. */
class fiSerialize : public datSerialize {
public:
    /** Finds out whether the file is binary and reads its version. The last two arguments are not read. @ 0x822E7280 */
    fiSerialize(::fiStreamBuf* stream, int unusedFirst, int unusedSecond);

    void OnReservedAtStart() override {}                // [1]
    void Float(float& value) override;                  // [2]  @ 0x822E7AE8
    void Int(int32_t& value) override;                  // [3]  @ 0x822E79D0
    void UnsignedInt(uint32_t& value) override;         // [4]  @ 0x822E79D0 (same body as slot 3)
    void Short(int16_t& value) override;                // [5]  @ 0x822E7898
    void UnsignedShort(uint16_t& value) override;       // [6]  @ 0x822E7768
    void Char(int8_t& value) override;                  // [7]  @ 0x822E7648
    void UnsignedChar(uint8_t& value) override;         // [8]  @ 0x822E7530
    void Bool(bool& value) override;                    // [9]  @ 0x822E73C0
    void WriteText(const char* text) override;          // [10] @ 0x822E7C00
    void ReadText(char* text, int size) override;       // [11] @ 0x822E7E58

    /** The text reader and writer, as the file sees it: every call is a virtual one. */
    fiAsciiTokenizer& Tokenizer() { return m_tokenizer; }

    static constexpr char kBinaryMark = 0x1A;  // first byte of a binary file

    ::fiStreamBuf*     m_stream;      // +0x08
    fiAsciiTokenizer m_tokenizer;   // +0x0C  for text files
    int32_t          m_version;     // +0xB0  2: names with blanks are in quotation marks
};

/** Reads 32-bit numbers from a little-endian file; returns how many. @ 0x822E3CD8 */
inline int fiStreamBuf_ReadInts(::fiStreamBuf* stream, void* values, int count) {
    return ::fiStreamBuf_ReadInts(stream, static_cast<uint32_t*>(values), count);
}

/** Reads 16-bit numbers from a little-endian file; returns how many. @ 0x822E3C68 */
inline int fiStreamBuf_ReadShorts(::fiStreamBuf* stream, void* values, int count) {
    return ::fiStreamBuf_ReadShorts(stream, static_cast<uint16_t*>(values), count);
}

/** Writes 32-bit numbers in little-endian order; returns how many. @ 0x822E3DC0 */
inline int fiStreamBuf_WriteInts(::fiStreamBuf* stream, const void* values, int count) {
    return ::fiStreamBuf_WriteInts(stream, static_cast<const uint32_t*>(values), count);
}

/** Text to serialize. With m_owner nullptr the buffer is fixed and its size is not stored. */
struct datSerializeText {
    char*    m_text;       // +0x00
    int32_t  m_size;       // +0x04
    char**   m_owner;      // +0x08  where the owner keeps the buffer
    int32_t* m_ownerSize;  // +0x0C
};
/** @ 0x8222DEE0 */
datSerialize& SerializeText(datSerialize& stream, datSerializeText& field);

/** An array to serialize. With m_owner nullptr it cannot grow. */
template <class T, class Count>
struct datSerializeArray {
    T*     m_elements;    // +0x00
    T**    m_owner;       // +0x04  where the owner keeps the array
    Count* m_ownerCount;  // +0x08
    Count  m_count;       // +0x0C
};

inline void SerializeCount(datSerialize& stream, int32_t& count) { stream.Int(count); }
inline void SerializeCount(datSerialize& stream, uint16_t& count) { stream.UnsignedShort(count); }

/** The count, then the elements by means of serializeElement(stream, element). */
template <class T, class Count, class SerializeElement>
datSerialize& SerializeArray(datSerialize& stream, datSerializeArray<T, Count>& array,
                             SerializeElement serializeElement) {
    Count count = array.m_count;
    SerializeCount(stream, count);

    T* elements = array.m_elements;
    if (array.m_owner != nullptr && stream.IsLoading() && array.m_count < count) {
        elements = new T[count];
        delete[] *array.m_owner;
        *array.m_owner = elements;
        *array.m_ownerCount = count;
    }
    for (int i = 0; i < count; i++) {
        serializeElement(stream, elements[i]);
    }
    return stream;
}

}  // namespace rage
