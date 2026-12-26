/**
 * fiBaseTokenizer.hpp — what the tokenizers for text and for binary files have in common
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/fiStreamBuf.h"

namespace rage {

/**
 * The base of fiAsciiTokenizer and fiBinTokenizer. It has no table of its own in the original; only its type information
 * and GetToken, which both tables share, are known. That the other functions belong here follows from their use.
 */
class fiBaseTokenizer {
public:
    virtual bool  IsBinary() const = 0;                                   // [0]
    virtual int   GetToken(char* out, int outSize);                       // [1]  @ 0x822E5550
    virtual int   GetByte() = 0;                                          // [2]
    virtual int   GetShort() = 0;                                         // [3]
    virtual int   GetInt() = 0;                                           // [4]
    virtual float GetFloat() = 0;                                         // [5]
    virtual void  GetVector4(float out[4]) = 0;                           // [6]
    virtual void  GetVector3(float out[3]) = 0;                           // [7]
    virtual void  GetVector4NoStage(float out[4]) = 0;                    // [8]
    virtual void  GetVector3NoStage(float out[3]) = 0;                    // [9]
    virtual void  GetVector2(float out[2]) = 0;                           // [10]
    // The name argument of slots 11-18 is passed by callers but never read.
    virtual void  SkipToken(const char* name) = 0;                        // [11]
    virtual int   MatchIntField(const char* name) = 0;                    // [12]
    virtual float MatchFloatField(const char* name) = 0;                  // [13]
    virtual void  MatchVector4Field(const char* name, float out[4]) = 0;  // [14]
    virtual void  MatchVector3Field(const char* name, float out[3]) = 0;  // [15]
    virtual void  MatchVector4NoStageField(const char* name, float out[4]) = 0;  // [16]
    virtual void  MatchVector3NoStageField(const char* name, float out[3]) = 0;  // [17]
    virtual void  MatchVector2Field(const char* name, float out[2]) = 0;  // [18]
    virtual int   ExpectInt(const char* name) = 0;                        // [19]
    virtual float ExpectFloat(const char* name) = 0;                      // [20]
    virtual void  ExpectVector4(const char* name, float out[4]) = 0;      // [21]
    virtual void  ExpectVector3(const char* name, float out[3]) = 0;      // [22]
    virtual void  ExpectVector4NoStage(const char* name, float out[4]) = 0;  // [23]
    virtual void  ExpectVector3NoStage(const char* name, float out[3]) = 0;  // [24]
    virtual void  ExpectVector2(const char* name, float out[2]) = 0;      // [25]
    virtual void  WriteBlockOpen() = 0;                                   // [26]
    virtual void  WriteBlockClose() = 0;                                  // [27]
    virtual void  WriteIndent() = 0;                                      // [28]
    virtual void  WriteNewLine() = 0;                                     // [29]
    virtual void  SetIndentDepth(int delta) = 0;                          // [30]
    virtual bool  WriteVector4(const float value[4]) = 0;                 // [31]
    virtual bool  WriteVector3(const float value[3]) = 0;                 // [32]
    virtual bool  WriteVector2(const float value[2]) = 0;                 // [33]
    virtual bool  WriteFloat(float value) = 0;                            // [34]
    virtual bool  WriteInt(int value) = 0;                                // [35]
    virtual bool  WriteStringPadded(const char* text, unsigned tabCount) = 0;  // [36]
    virtual bool  WriteString(const char* text) = 0;                      // [37]
    // Smaller numbers have a size only in a binary file.
    virtual bool  WriteByte(int value) = 0;                               // [38]
    virtual bool  WriteShort(int value) = 0;                              // [39]

    bool Print(const char* format, ...);                                  // @ 0x822E5D48
    bool PrintLine(const char* format, ...);                              // @ 0x822E5DC8

    /** Read one token and compare it with `expected`, ignoring case. The original result of
     *  the comparison is left in r3 but no caller uses it. */
    void ExpectToken(const char* expected);                               // @ 0x822E58A8
    /** Reads up to the end of the line. */
    void SkipLine();                                                      // @ 0x822E5C00

    /**
     * Reads up to the end of the line and returns the length, or -1 at the end
     * of the file. `delimiter` is not used. With `skipsBlanks`, blanks at the
     * start of the line are left out.
     */
    int ReadLine(char* out, int outSize, int delimiter, bool skipsBlanks);    // @ 0x822E5A70
    /** The next character, -1 at the end of the file. */
    int ReadChar();                                                       // @ 0x822E53F8
    void SkipComment();                                                   // @ 0x822E5460
    /** Puts a token back. Callers restore m_currentChar, too. The buffer has room for 125 characters. */
    void PushToken(const char* token, int length);                        // @ 0x822E5310
    /** Goes back to the start of the stream. */
    void Reset();                                                         // @ 0x822E52B0
    /** Starts at the present place of a stream. @ 0x822E5278, often expanded inline */
    void Start(const char* pFileName, fiStream* pStream) {
        m_pFileName = pFileName;
        m_lineNumber = 1;
        m_pStream = pStream;
        m_currentChar = ' ';
        m_lineState = kLineStart;
        m_pushbackCount = 0;
        m_aPushbackBuffer[0] = '\0';
        m_pAdditionalTokenDelimiters = nullptr;
    }

    enum LineState : std::int32_t {
        kMidLine = 0,    // text has been written on this line
        kIndented = 1,   // tabs have been written, no text yet
        kLineStart = 2,  // a new line has just been started
    };

    // Only the depth has a value before Start: the constructor in the original sets nothing else.
    const char* m_pFileName;                              // +0x04
    std::int32_t m_lineNumber;                            // +0x08
    fiStream* m_pStream;                                  // +0x0C
    std::int32_t m_currentChar;                           // +0x10
    std::int32_t m_lineState;                             // +0x14
    std::int32_t m_pushbackCount;                         // +0x18
    char m_aPushbackBuffer[128];                          // +0x1C  the first m_pushbackCount characters are valid
    const char* m_pAdditionalTokenDelimiters;             // +0x9C
    std::int32_t m_indentDepth = 0;                       // +0xA0

protected:
    ~fiBaseTokenizer() = default;
};

}  // namespace rage
