/**
 * fiBinTokenizer.hpp — the tokenizer interface for binary files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/fiAsciiTokenizer.hpp"

namespace rage {

/**
 * rage::fiBinTokenizer — vtable @ 0x8202F3E4 (40 slots)
 *
 * Values are little-endian. The "Match" and "Expect" readers have no name to skip, so both read
 * the plain value. The writers do not change the byte order. GetToken is the one of the base
 * class.
 */
class fiBinTokenizer : public fiAsciiTokenizer {
public:
    bool  IsBinary() const override { return true; }                    // [0]  @ 0x8210CBD0
    int   GetByte() override;                                           // [2]  @ 0x822E6D18
    int   GetShort() override;                                          // [3]  @ 0x822E6D58, not signed
    int   GetInt() override;                                            // [4]  @ 0x822E6D98
    float GetFloat() override;                                          // [5]  @ 0x822E6DD8
    void  GetVector4(float out[4]) override;                            // [6]  @ 0x822E6E48
    void  GetVector3(float out[3]) override;                            // [7]  @ 0x822E6E38
    void  GetVector4NoStage(float out[4]) override;                     // [8]  @ 0x822E6E48
    void  GetVector3NoStage(float out[3]) override;                     // [9]  @ 0x822E6E38
    void  GetVector2(float out[2]) override;                            // [10] @ 0x822E6E28
    void  SkipToken(const char* /*name*/) override {}                   // [11] empty
    int   MatchIntField(const char* name) override;                     // [12] @ 0x822E5E78
    float MatchFloatField(const char* name) override;                   // [13] @ 0x8212B088
    void  MatchVector4Field(const char* name, float out[4]) override;   // [14] @ 0x822E6EB8
    void  MatchVector3Field(const char* name, float out[3]) override;   // [15] @ 0x822E6EA0
    void  MatchVector4NoStageField(const char* name, float out[4]) override;    // [16] @ 0x822E6E88
    void  MatchVector3NoStageField(const char* name, float out[3]) override;    // [17] @ 0x822E6E70
    void  MatchVector2Field(const char* name, float out[2]) override;   // [18] @ 0x822E6E58
    int   ExpectInt(const char* name) override;                         // [19] slots 19-25: as 12-18
    float ExpectFloat(const char* name) override;
    void  ExpectVector4(const char* name, float out[4]) override;
    void  ExpectVector3(const char* name, float out[3]) override;
    void  ExpectVector4NoStage(const char* name, float out[4]) override;
    void  ExpectVector3NoStage(const char* name, float out[3]) override;
    void  ExpectVector2(const char* name, float out[2]) override;
    void  WriteBlockOpen() override {}                                  // [26] slots 26-30 are empty
    void  WriteBlockClose() override {}
    void  WriteIndent() override {}
    void  WriteNewLine() override {}
    void  SetIndentDepth(int /*delta*/) override {}
    bool  WriteVector4(const float value[4]) override;                  // [31] @ 0x822E70D0
    bool  WriteVector3(const float value[3]) override;                  // [32] @ 0x822E70D0, all four values
    bool  WriteVector2(const float value[2]) override;                  // [33] @ 0x822E7090
    bool  WriteFloat(float value) override;                             // [34] @ 0x822E7048
    bool  WriteInt(int value) override;                                 // [35] @ 0x822E7000
    bool  WriteStringPadded(const char* text, unsigned tabCount) override;  // [36] @ 0x822E6ED0
    bool  WriteString(const char* /*text*/) override { return true; }   // [37] @ 0x8210CBD0
    bool  WriteByte(int value) override;                                // [38] @ 0x822E6F70
    bool  WriteShort(int value) override;                               // [39] @ 0x822E6FB8

private:
    bool WriteBytes(const void* pData, int size);
};

/** Reads a file of either kind. The first line of the file tells which it is. */
struct fiTokenizerPair {
    fiAsciiTokenizer m_ascii;       // +0x00
    fiBinTokenizer   m_binary;      // +0xA4

    /** Reads the first line and starts the tokenizer that fits; text if it is not known. @ 0x822E7110 */
    fiAsciiTokenizer* Start(const char* pFileName, fiStreamBuf* pStream);
};

} // namespace rage
