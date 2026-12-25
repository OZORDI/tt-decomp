/**
 * par_stream.hpp — readers and writers of elements, for XML and for RBF, its binary form
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/at_map.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/functor.hpp"

namespace rage {

class parAttribute;
class parElement;

/** rage::parStream  [vtable @ 0x82078E34] */
class parStream {
public:
    /** What the data of an element is; the text of its attribute "content". */
    enum Content : int32_t {
        CONTENT_NONE = 0,
        CONTENT_ASCII = 1,          // "ascii" or "text"
        CONTENT_UTF16 = 2,          // "utf16"
        CONTENT_BINARY = 3,         // "binary"
        CONTENT_RAW_XML = 4,        // "raw_xml", not implemented
        CONTENT_INT_ARRAY = 5,      // "int_array"
        CONTENT_CHAR_ARRAY = 6,     // "char_array"
        CONTENT_SHORT_ARRAY = 7,    // "short_array"
        CONTENT_FLOAT_ARRAY = 8,    // "float_array"
        CONTENT_VECTOR2_ARRAY = 9,  // "vector2_array"
        CONTENT_VECTOR3_ARRAY = 10, // "vector3_array", 16 bytes per vector
        CONTENT_VECTOR4_ARRAY = 11, // "vector4_array"
    };
    static Content FindContent(const char* name);       // @ 0x8241DA60

    explicit parStream(fiStreamBuf* stream) : m_stream(stream) {}
    parStream(const parStream&) = delete;
    parStream& operator=(const parStream&) = delete;
    virtual ~parStream() = default;                     // [0] @ 0x824193E0

protected:
    fiStreamBuf* m_stream;      // +0x04  is not closed
};

/** rage::parStreamIn */
class parStreamIn : public parStream {
public:
    explicit parStreamIn(fiStreamBuf* stream) : parStream(stream) {}

    /** Tells the reader about the first four bytes, which were read to find the type of the file. */
    virtual void ReadHeader(uint32_t magic) = 0;                                        // [1]
    /** Reads the whole file and calls the functors. */
    virtual void ReadWithCallbacks() = 0;                                               // [2]

    /* The same step by step. */
    virtual void ReadBeginElement(parElement& element) = 0;                             // [3]
    virtual void ReadLeafElement(parElement& element) = 0;                              // [4]
    /** Returns the number of bytes. CONTENT_NONE stands for the content of the element. */
    virtual int ReadData(char* buffer, int size, Content content = CONTENT_NONE) = 0;   // [5]
    virtual void ReadEndElement() = 0;                                                  // [6]
    /** Skips the rest of the open element with its children. */
    virtual void SkipElement() = 0;                                                     // [7]
    virtual bool HasMoreData() const = 0;                                               // [8]

    Functor<void(const parElement& element, bool isLeaf)> m_onBeginElement;             // +0x08
    Functor<void(bool isLeaf)> m_onEndElement;                                          // +0x18
    Functor<void(const char* data, int size, bool isIncomplete)> m_onData;              // +0x28
    int m_blockSize = 0x400;                    // +0x38  of the data for m_onData
    atArray<char*>* m_names = nullptr;          // +0x3C  if set, the names of an RBF file end up here and are not copied
};

/** rage::parStreamOut */
class parStreamOut : public parStream {
public:
    explicit parStreamOut(fiStreamBuf* stream) : parStream(stream) {}

    virtual void WriteHeader() = 0;                                                     // [1]
    virtual void WriteComment(const char* text) = 0;                                    // [2]
    virtual void WriteBeginElement(const parElement& element) = 0;                      // [3]
    virtual void WriteLeafElement(const parElement& element) = 0;                       // [4]
    /** The data may come in several parts, unless `isComplete` is set. CONTENT_NONE stands for the
     * content of the element. */
    virtual void WriteData(const void* data, int size, bool isComplete, Content content) = 0;   // [5]
    virtual void WriteEndElement(const parElement& element) = 0;                        // [6]
};

/** rage::parStreamInXml  [vtable @ 0x82078E40], 0x458 bytes */
class parStreamInXml : public parStreamIn {
public:
    explicit parStreamInXml(fiStreamBuf* stream) : parStreamIn(stream) {}

    void ReadHeader(uint32_t magic) override;                               // [1] @ 0x82419570
    void ReadWithCallbacks() override;                                      // [2] @ 0x8241AEF8
    void ReadBeginElement(parElement& element) override;                    // [3] @ 0x8241ABF8
    void ReadLeafElement(parElement& element) override;                     // [4] @ 0x8241AC40
    int ReadData(char* buffer, int size, Content content) override;         // [5] @ 0x8241AD38
    void ReadEndElement() override;                                         // [6] @ 0x8241AD08
    void SkipElement() override;                                            // [7] @ 0x8241ADD0
    bool HasMoreData() const override { return m_hasMoreData; }             // [8] @ 0x82419568
    virtual void ReadEndTag(char* name);                                    // [9] @ 0x8241ACA8
    /** Reads an end tag if one comes next, even after a leaf. Expanded inline in the original. */
    bool ReadEndTagIfNext(char* name) {
        if (!Match("</", false)) {
            return false;
        }
        m_isLeaf = false;
        parStreamInXml::ReadEndTag(name);
        return true;
    }
    /** Whether the element that was read last is complete. */
    bool IsLeaf() const { return m_isLeaf; }

private:
    int GetChar();
    void UngetChar(int character);
    void Unread(const char* text, int length);                              // @ 0x82419428
    int ReadTextChar();                                                     // @ 0x824195A8
    bool Match(const char* text, bool consume);                             // @ 0x824197B8
    bool MatchChar(char character, bool consume);                           // @ 0x82419890
    bool ReadPattern(const char* pattern, char* word);                      // @ 0x82419920
    int ReadWord(char* word);                                               // @ 0x824199E8
    void SkipPast(const char* text);                                        // @ 0x82419B38
    int SkipSpace(bool skipComments, char* buffer, int size);               // @ 0x82419C18
    int ReadBase64(char* buffer, int size);                                 // @ 0x82419E68
    int ReadUtf16(uint16_t* buffer, int count);                             // @ 0x8241A230
    int ReadDataBlock(char* buffer, int size, Content content);             // @ 0x8241A3A0
    bool ReadTag(parElement& element);                                      // @ 0x8241A8E8
    template <class Store> int ReadNumbers(int count, Store store);

    char m_unread[0x400];                   // +0x040  the last one comes next
    int m_unreadCount = 0;                  // +0x440
    bool m_isLeaf = false;                  // +0x444  the open element has no end tag
    bool m_isAfterBegin = false;            // +0x445
    bool m_isAfterData = false;             // +0x446
    bool m_hasMoreData = false;             // +0x447
    Content m_content = CONTENT_NONE;       // +0x448  of the open element
    uint32_t m_base64Rest = 0;              // +0x44C  bytes that did not fit into the last buffer
    int m_base64RestCount = 0;              // +0x450
    int m_reservedAfterBase64Rest = 0;      // +0x454  purpose unknown, only cleared
};

/** rage::parStreamOutXml  [vtable @ 0x82078E70], 0x20 bytes */
class parStreamOutXml : public parStreamOut {
public:
    explicit parStreamOutXml(fiStreamBuf* stream) : parStreamOut(stream) {}

    void WriteHeader() override;                                            // [1] @ 0x8241B810
    void WriteComment(const char* text) override;                           // [2] @ 0x8241B840
    void WriteBeginElement(const parElement& element) override;             // [3] @ 0x8241BB38
    void WriteLeafElement(const parElement& element) override;              // [4] @ 0x8241BBE8
    void WriteData(const void* data, int size, bool isComplete, Content content) override;  // [5] @ 0x8241BC20
    void WriteEndElement(const parElement& element) override;               // [6] @ 0x8241BB40

private:
    void WriteChar(char character, bool escapeQuotes);                      // @ 0x8241B228
    void WriteText(const char* text, int length, bool escapeQuotes);        // @ 0x8241B350
    void WriteUtf16(const uint16_t* text, int length);                      // @ 0x8241B3B8
    void WriteBase64(const uint8_t* data, int size);                        // @ 0x8241B4A0
    void FinishBase64();                                                    // @ 0x8241B708
    void WriteTabs(int count);                                              // @ 0x8241B870
    void WriteTag(const parElement& element, bool isLeaf);                  // @ 0x8241B8C8
    void WriteNewLine();
    template <class Print> void WriteLines(int count, Print print);

    int m_depth = 0;                        // +0x08
    bool m_hasData = false;                 // +0x0C  the open element
    uint32_t m_base64Bits = 0;              // +0x10
    int m_base64Count = 0;                  // +0x14  bytes in m_base64Bits
    int m_base64Column = 0;                 // +0x18
    Content m_content = CONTENT_NONE;       // +0x1C  of the open element
};

/**
 * The records of an RBF file. A record starts with a 16-bit number: the type in the upper 4 bits and
 * the index of a name in the others, or one of the marks. After the first use of an index follow the
 * length and the text of the name. All numbers are little-endian.
 */
enum parRbfType : uint16_t {
    PAR_RBF_ELEMENT = 0,        // version, number of attributes, the attributes; it ends with PAR_RBF_END
    PAR_RBF_INT = 1,            // 1 to 5: an attribute, or an element with nothing but this value
    PAR_RBF_TRUE = 2,
    PAR_RBF_FALSE = 3,
    PAR_RBF_FLOAT = 4,
    PAR_RBF_VECTOR3 = 5,        // elements only
    PAR_RBF_STRING = 6,         // attributes only
    PAR_RBF_NO_NAME = 15,       // the type of the marks
};
enum parRbfMark : uint16_t {
    PAR_RBF_COMMENT = 0xFFFC,   // a 32-bit size and the text
    PAR_RBF_DATA = 0xFFFD,      // a 32-bit size and the data
    PAR_RBF_LONG = 0xFFFE,      // a 32-bit number with the type in 4 bits and the index in 28
    PAR_RBF_END = 0xFFFF,
};

/** rage::parStreamInRbf  [vtable @ 0x82078ED4], 0x54 bytes */
class parStreamInRbf : public parStreamIn {
public:
    explicit parStreamInRbf(fiStreamBuf* stream) : parStreamIn(stream) {}
    /* [0] @ 0x8241C160  the names in m_ownNames are not freed */

    void ReadHeader(uint32_t /*magic*/) override {}                         // [1] @ 0x8240E6D0
    void ReadWithCallbacks() override;                                      // [2] @ 0x8241CB38
    void ReadBeginElement(parElement& element) override;                    // [3] @ 0x8241C7E8
    void ReadLeafElement(parElement& element) override;                     // [4] @ 0x8241C8C8
    int ReadData(char* buffer, int size, Content content) override;         // [5] @ 0x8241CA10
    void ReadEndElement() override;                                         // [6] @ 0x8241C868
    void SkipElement() override;                                            // [7] @ 0x8241C930
    bool HasMoreData() const override { return m_dataLeft != 0; }           // [8] @ 0x8241C140

private:
    void SkipComment();                                                                         // @ 0x8241C1D8
    void ReadRecord(uint16_t& start, uint16_t& type, uint32_t& nameIndex, const char*& name);   // @ 0x8241C260
    void ReadAttributes(parElement& element);                                                   // @ 0x8241C3B8
    bool ReadValue(parElement& element, uint16_t type);                                         // @ 0x8241C628
    void ResetElement();

    Content m_content = CONTENT_NONE;       // +0x40  of the open element
    atArray<char*> m_ownNames;              // +0x44  used while m_names is null
    uint32_t m_dataLeft = 0;                // +0x4C  bytes
    bool m_isLeaf = false;                  // +0x50
    bool m_isInData = false;                // +0x51
    bool m_isAfterBegin = false;            // +0x52
};

/** rage::parStreamOutRbf  [vtable @ 0x82078F00], 0x20 bytes */
class parStreamOutRbf : public parStreamOut {
public:
    explicit parStreamOutRbf(fiStreamBuf* stream) : parStreamOut(stream) {}
    /* [0] @ 0x8241CD50 */

    void WriteHeader() override;                                            // [1] @ 0x8241CDC0
    void WriteComment(const char* text) override;                           // [2] @ 0x8241CDD8
    void WriteBeginElement(const parElement& element) override;             // [3] @ 0x8241D2C8
    void WriteLeafElement(const parElement& element) override;              // [4] @ 0x8241D570
    void WriteData(const void* data, int size, bool isComplete, Content content) override;  // [5] @ 0x8241CF90
    void WriteEndElement(const parElement& element) override;               // [6] @ 0x8241D520

private:
    void FinishData();                                                      // @ 0x8241CE58
    void WriteNumbers(const void* data, int size, Content content);         // @ 0x8241CED0
    void WriteRecord(parRbfType type, const char* name);                    // @ 0x8241D128
    void WriteShort(uint16_t value);

    Content m_content = CONTENT_NONE;       // +0x08  of the open element
    int32_t m_sizePosition = 0;             // +0x0C  where the size of the open data is in the file
    bool m_isDataOpen = false;              // +0x10
    uint32_t m_dataSize = 0;                // +0x14
    atMap<const char*, uint32_t> m_names;   // +0x18  to the index
};

} // namespace rage
