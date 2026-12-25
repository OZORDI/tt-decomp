/**
 * dat_parser.hpp — reads and writes named values in text files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A file looks like this, with as many levels as there are nested parsers:
 *
 *     name
 *     {
 *       value 1.0
 *     }
 */
#pragma once

#include <cstdint>

struct netCallback;
struct fiStreamBuf;

namespace rage {

class fiAsciiTokenizer;
class datParser;

/** rage::datParserRecord — vtable @ 0x82037494, 0x58 bytes. A named value of a parser. */
class datParserRecord {
public:
    /** What m_pValue points to. The names are not in the image. */
    enum Type : std::int32_t {
        kString = 0,        // m_stride characters
        kBool = 1,
        kChar = 2,          // read as a number but written as one character
        kByte = 3,
        kShort = 4,
        kInt = 5,
        kFloat = 6,
        kVector2 = 7,
        kVector3 = 8,       // 16 bytes apart in an array
        kVector4 = 9,
        kParser = 10,       // a nested parser, which the record owns
    };
    static constexpr int kNameSize = 0x40;

    datParserRecord() { m_name[0] = '\0'; }
    virtual ~datParserRecord();         // [0] @ 0x82177850, body @ 0x82177A68

    /** Reads the values from a file. Expanded inline in the original. */
    void Read(fiAsciiTokenizer& tokenizer);
    /** Writes the values and the end of the line. Expanded inline in the original. */
    void Write(fiAsciiTokenizer& tokenizer, const char* pFileName) const;

    std::int32_t     m_type = kString;      // +0x04
    std::uint16_t    m_count;               // +0x08  above 1 for an array; AddValue sets it
    std::uint16_t    m_stride;              // +0x0A  nothing sets it, because there are no strings
    char             m_name[kNameSize];     // +0x0C
    void*            m_pValue = nullptr;    // +0x4C
    netCallback*     m_pOnRead = nullptr;   // +0x50  called after a value was read; nothing sets it
    datParserRecord* m_pNext = nullptr;     // +0x54
};

/** rage::datParser — vtable @ 0x820374A0, 0x1660 bytes. The first 64 records need no allocation. */
class datParser {
public:
    explicit datParser(const char* pName);      //     @ 0x821778A0
    virtual ~datParser();                       // [0] @ 0x82177950, body @ 0x821779A0

    /** Adds a value. Its name loses its spaces. The last two arguments are not used. @ 0x82177B60 */
    void AddValue(std::int32_t type, const char* pName, void* pValue, int count = 1, int unused = 0);
    /** Adds a nested parser and returns it. @ 0x82177AD0 */
    datParser* AddParser(const char* pName);

    /** Reads a file. False if there is none. @ 0x82177CE8 */
    bool Load(const char* pFileName, const char* pExtension);
    /** Writes a file. False if it cannot be made. @ 0x82177E90 */
    bool Save(const char* pFileName, const char* pExtension, bool unused);

    /** Reads the name, which is dropped, and the values. @ 0x82177C88 */
    bool Read(fiAsciiTokenizer& tokenizer);
    /** Writes the name and the values to an open file. @ 0x82177D88 */
    bool Write(fiStreamBuf* pStream, const char* pFileName, int unused);

private:
    static constexpr int kPooledRecordCount = 64;

    datParserRecord* FindRecord(const char* pName) const;
    void ReadBlock(fiAsciiTokenizer& tokenizer);                    // @ 0x82177F18
    void WriteBlock(fiAsciiTokenizer& tokenizer, const char* pFileName) const; // @ 0x82178360

    friend class datParserRecord;

    char             m_name[0x40];                             // +0x04
    std::int32_t     m_recordCount = 0;                        // +0x44
    [[maybe_unused]] std::int32_t m_reservedAfterRecordCount;  // +0x48  nothing sets it, purpose unknown
    datParserRecord* m_pFirstRecord = nullptr;                 // +0x4C
    [[maybe_unused]] void* m_pReserved = nullptr;              // +0x50  purpose unknown
    datParserRecord  m_records[kPooledRecordCount];            // +0x54
    std::int32_t     m_pooledRecordCount = 0;                  // +0x1654
    std::int32_t     m_indent = 0;                             // +0x1658  spaces in front of each line
    [[maybe_unused]] bool m_reservedFlag = false;              // +0x165C  purpose unknown
};

} // namespace rage

/**
 * For the code that does not have the class. The types 6 and 9 are a float and a vector; the last two arguments are
 * not used. @ 0x82177B60
 */
extern "C" void RegisterTuningField(void* pParser, int type, const char* pName, void* pValue, int count, int unused);
