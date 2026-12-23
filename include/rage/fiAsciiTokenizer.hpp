/**
 * fiAsciiTokenizer.hpp — text tokenizer over a buffered stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * rage::fiAsciiTokenizer, vtable @ 0x8202777C (40 slots). fiBinTokenizer
 * (fiBinTokenizer.hpp) derives from it and overrides the same slots for binary files.
 *
 * Reading comes in three flavours: plain values, "Match" values that read and drop one
 * token first, and "Expect" values that read one token and compare it with a name.
 */
#pragma once

#include <cstdint>

#include "rage/fiStreamBuf.h"

namespace rage {

class fiAsciiTokenizer {
public:
    virtual bool  IsBinary() const { return false; }                      // [0]  @ 0x8210CAF8
    virtual int   GetToken(char* out, int outSize);                       // [1]  @ 0x822E5550
    virtual int   GetByte();                                              // [2]  @ 0x822E5E78, calls GetInt
    virtual int   GetShort();                                             // [3]  @ 0x822E5E78 (same body as slot 2)
    virtual int   GetInt();                                               // [4]  @ 0x822E5E88
    virtual float GetFloat();                                             // [5]  @ 0x822E5F08
    virtual void  GetVector4(float out[4]);                               // [6]  @ 0x822E6190
    virtual void  GetVector3(float out[3]);                               // [7]  @ 0x822E6100
    virtual void  GetVector4NoStage(float out[4]);                        // [8]  @ 0x822E6070
    virtual void  GetVector3NoStage(float out[3]);                        // [9]  @ 0x822E5FF8
    virtual void  GetVector2(float out[2]);                               // [10] @ 0x822E5F98
    // The name argument of slots 11-18 is passed by callers but never read.
    virtual void  SkipToken(const char* name);                            // [11] @ 0x822E6260
    virtual int   MatchIntField(const char* name);                        // [12] @ 0x822E62A0
    virtual float MatchFloatField(const char* name);                      // [13] @ 0x822E6300
    virtual void  MatchVector4Field(const char* name, float out[4]);      // [14] @ 0x822E6520
    virtual void  MatchVector3Field(const char* name, float out[3]);      // [15] @ 0x822E64B0
    virtual void  MatchVector4NoStageField(const char* name, float out[4]);  // [16] @ 0x822E6440
    virtual void  MatchVector3NoStageField(const char* name, float out[3]);  // [17] @ 0x822E63D0
    virtual void  MatchVector2Field(const char* name, float out[2]);      // [18] @ 0x822E6360
    virtual int   ExpectInt(const char* name);                            // [19] @ 0x822E6590
    virtual float ExpectFloat(const char* name);                          // [20] @ 0x822E65D0
    virtual void  ExpectVector4(const char* name, float out[4]);          // [21] @ 0x822E6750
    virtual void  ExpectVector3(const char* name, float out[3]);          // [22] @ 0x822E6700
    virtual void  ExpectVector4NoStage(const char* name, float out[4]);   // [23] @ 0x822E66B0
    virtual void  ExpectVector3NoStage(const char* name, float out[3]);   // [24] @ 0x822E6660
    virtual void  ExpectVector2(const char* name, float out[2]);          // [25] @ 0x822E6610
    virtual void  WriteBlockOpen();                                       // [26] @ 0x822E67A0
    virtual void  WriteBlockClose();                                      // [27] @ 0x822E6828
    virtual void  WriteIndent();                                          // [28] @ 0x822E68A8
    virtual void  WriteNewLine();                                         // [29] @ 0x822E6928
    virtual void  SetIndentDepth(int delta);                              // [30] @ 0x820C2E08
    virtual bool  WriteVector4(const float value[4]);                     // [31] @ 0x822E6C58
    virtual bool  WriteVector3(const float value[3]);                     // [32] @ 0x822E6BC0
    virtual bool  WriteVector2(const float value[2]);                     // [33] @ 0x822E6B30
    virtual bool  WriteFloat(float value);                                // [34] @ 0x822E6AB8
    virtual bool  WriteInt(int value);                                    // [35] @ 0x822E6A40
    virtual bool  WriteStringPadded(const char* text, unsigned tabCount); // [36] @ 0x822E6998
    virtual bool  WriteString(const char* text);                          // [37] @ 0x822E6D00
    // Smaller numbers have a size only in a binary file. Both are WriteInt here.
    virtual bool  WriteByte(int value);                                   // [38] @ 0x822E6A40
    virtual bool  WriteShort(int value);                                  // [39] @ 0x822E6A40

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
    void Start(const char* pFileName, fiStreamBuf* pStream) {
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

    const char* m_pFileName = nullptr;                    // +0x04
    std::int32_t m_lineNumber = 0;                        // +0x08
    fiStreamBuf* m_pStream = nullptr;                     // +0x0C
    std::int32_t m_currentChar = 0;                       // +0x10
    std::int32_t m_lineState = kMidLine;                  // +0x14
    std::int32_t m_pushbackCount = 0;                     // +0x18
    char m_aPushbackBuffer[128] = {};                     // +0x1C
    const char* m_pAdditionalTokenDelimiters = nullptr;   // +0x9C
    std::int32_t m_indentDepth = 0;                       // +0xA0

private:
    bool WriteText(const char* text, int length);
};

/** What the game reads its text files with. It changes nothing. [vtable @ 0x8205A594] */
class fiTokenizer : public fiAsciiTokenizer {};

} // namespace rage
