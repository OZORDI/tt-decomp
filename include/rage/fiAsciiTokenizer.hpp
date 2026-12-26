/**
 * fiAsciiTokenizer.hpp — text tokenizer over a buffered stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * rage::fiAsciiTokenizer, vtable @ 0x8202777C (40 slots). fiBinTokenizer (fiBinTokenizer.hpp) has the same slots for
 * binary files.
 *
 * Reading comes in three flavours: plain values, "Match" values that read and drop one
 * token first, and "Expect" values that read one token and compare it with a name.
 */
#pragma once

#include "rage/fiBaseTokenizer.hpp"

namespace rage {

class fiAsciiTokenizer : public fiBaseTokenizer {
public:
    bool  IsBinary() const override { return false; }                     // [0]  @ 0x8210CAF8
    int   GetByte() override;                                             // [2]  @ 0x822E5E78, calls GetInt
    int   GetShort() override;                                            // [3]  @ 0x822E5E78 (same body as slot 2)
    int   GetInt() override;                                              // [4]  @ 0x822E5E88
    float GetFloat() override;                                            // [5]  @ 0x822E5F08
    void  GetVector4(float out[4]) override;                              // [6]  @ 0x822E6190
    void  GetVector3(float out[3]) override;                              // [7]  @ 0x822E6100
    void  GetVector4NoStage(float out[4]) override;                       // [8]  @ 0x822E6070
    void  GetVector3NoStage(float out[3]) override;                       // [9]  @ 0x822E5FF8
    void  GetVector2(float out[2]) override;                              // [10] @ 0x822E5F98
    // The name argument of slots 11-18 is passed by callers but never read.
    void  SkipToken(const char* name) override;                           // [11] @ 0x822E6260
    int   MatchIntField(const char* name) override;                       // [12] @ 0x822E62A0
    float MatchFloatField(const char* name) override;                     // [13] @ 0x822E6300
    void  MatchVector4Field(const char* name, float out[4]) override;     // [14] @ 0x822E6520
    void  MatchVector3Field(const char* name, float out[3]) override;     // [15] @ 0x822E64B0
    void  MatchVector4NoStageField(const char* name, float out[4]) override;  // [16] @ 0x822E6440
    void  MatchVector3NoStageField(const char* name, float out[3]) override;  // [17] @ 0x822E63D0
    void  MatchVector2Field(const char* name, float out[2]) override;     // [18] @ 0x822E6360
    int   ExpectInt(const char* name) override;                           // [19] @ 0x822E6590
    float ExpectFloat(const char* name) override;                         // [20] @ 0x822E65D0
    void  ExpectVector4(const char* name, float out[4]) override;         // [21] @ 0x822E6750
    void  ExpectVector3(const char* name, float out[3]) override;         // [22] @ 0x822E6700
    void  ExpectVector4NoStage(const char* name, float out[4]) override;  // [23] @ 0x822E66B0
    void  ExpectVector3NoStage(const char* name, float out[3]) override;  // [24] @ 0x822E6660
    void  ExpectVector2(const char* name, float out[2]) override;         // [25] @ 0x822E6610
    void  WriteBlockOpen() override;                                      // [26] @ 0x822E67A0
    void  WriteBlockClose() override;                                     // [27] @ 0x822E6828
    void  WriteIndent() override;                                         // [28] @ 0x822E68A8
    void  WriteNewLine() override;                                        // [29] @ 0x822E6928
    void  SetIndentDepth(int delta) override;                             // [30] @ 0x820C2E08
    bool  WriteVector4(const float value[4]) override;                    // [31] @ 0x822E6C58
    bool  WriteVector3(const float value[3]) override;                    // [32] @ 0x822E6BC0
    bool  WriteVector2(const float value[2]) override;                    // [33] @ 0x822E6B30
    bool  WriteFloat(float value) override;                               // [34] @ 0x822E6AB8
    bool  WriteInt(int value) override;                                   // [35] @ 0x822E6A40
    bool  WriteStringPadded(const char* text, unsigned tabCount) override;  // [36] @ 0x822E6998
    bool  WriteString(const char* text) override;                         // [37] @ 0x822E6D00
    // Smaller numbers have a size only in a binary file. Both are WriteInt here.
    bool  WriteByte(int value) override;                                  // [38] @ 0x822E6A40
    bool  WriteShort(int value) override;                                 // [39] @ 0x822E6A40

private:
    bool WriteText(const char* text, int length);
};

/** What the game reads its text files with. It changes nothing. [vtable @ 0x8205A594] */
class fiTokenizer : public fiAsciiTokenizer {};

} // namespace rage

/** Reads one token and returns whether it is `name`. One that does not match goes back, one that does only if not `consume`. */
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);          // @ 0x822E5908
bool fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);     // @ 0x822E59C8  ignores case
void fiAsciiTokenizer_SkipBlock(void* tokenizer);                                           // @ 0x822E5CC8  up to the "}"
