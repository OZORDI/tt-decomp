/**
 * flash_context.hpp — interface to a running Flash movie instance
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Every HUD screen owns one flash context (created by hudFlashBase::Load).
 * The screens drive their movie by writing named variables into it and read
 * the movie's answers back the same way.
 *
 * The functions below live in the 0x823F8D08..0x823FA7xx range of the original
 * and are not lifted yet. Older files call some of them by names from an
 * auto-naming pass that took them for network code
 * (snSession_FindProperty = 0x823F9318, SinglesNetworkClient_* = the rest).
 */
#pragma once

#include <cstdint>

/** Type tag stored next to a variable's value. 0x823FA5C8 also handles tags 0, 2 and 5. */
enum FlashVariableType : uint32_t {
    FLASH_VARIABLE_STRING = 1,
    FLASH_VARIABLE_INT = 3,
    FLASH_VARIABLE_FLOAT = 4,
};

/** One named variable of a movie. 8 bytes in the original. */
struct FlashVariable {
    union {
        int32_t m_int;
        float m_float;
        const char* m_string;
    };                      // +0x00
    uint32_t m_type;        // +0x04  FlashVariableType
};

/** Loaded movie file. Only the field the HUD base reads is known. */
struct FlashMovieFile {
    uint8_t m_unk00[0x2C];
    uint16_t m_frameRateFixed;      // +0x2C  frames per second, 8.8 fixed point
};

/**
 * A running movie instance, 0xAC bytes in the original. Partial layout: the
 * members between the listed ones are not identified.
 */
class FlashContext {
public:
    virtual ~FlashContext();                                    // [0]
    virtual void Advance(float seconds, int flag1, int flag2);  // [1] flags are 1, 0 at the only known call

    uint32_t m_unk04[5];            // +0x04
    FlashMovieFile* m_pMovieFile;   // +0x18
};

// Allocates and constructs a context for a loaded movie file. The constructor
// sizes six fixed pools from the counts: 0xD4-byte elements (objectCount),
// 8-byte (count1), 0x14-byte (count2), 0x10- and 0x18-byte (count3 each) and
// 0x10-byte (poolBytes / 12). @ 0x823F8D08 (constructor, 0xAC bytes)
FlashContext* FlashContext_Create(void* movieFile, uint16_t objectCount, uint16_t count1,
                                  uint16_t count2, uint16_t count3, int32_t poolBytes);

// Throws the running movie instance away and starts it again. @ 0x823F9868
void FlashContext_Restart(FlashContext* context);

// Returns the frame rate stored in the movie header. The original reads a
// 16-bit 8.8 fixed point value at (context+0x18)->+0x2C.
uint16_t FlashContext_GetFrameRateFixed(const FlashContext* context);

// Finds a variable, creating it with int value 0 when absent. Can still
// return null, so every caller checks. @ 0x823F9318
FlashVariable* FlashContext_FindOrAddVariable(FlashContext* context, const char* name);

// Finds an existing variable, or null. @ 0x823F9280
FlashVariable* FlashContext_FindVariable(FlashContext* context, const char* name);

// Converts a variable of any type to int. @ 0x823FA5C8
int FlashVariable_ToInt(const FlashVariable* variable);

// Reads a variable as int. Returns false and leaves *value alone when the
// movie has no such variable. @ 0x823F9808
bool FlashContext_ReadInt(FlashContext* context, const char* name, int32_t* value);

// The screens set variables with this find-then-store sequence, expanded
// inline at every site in the original.
inline void FlashContext_SetInt(FlashContext* context, const char* name, int32_t value) {
    if (FlashVariable* variable = FlashContext_FindOrAddVariable(context, name)) {
        variable->m_int = value;
        variable->m_type = FLASH_VARIABLE_INT;
    }
}

// The movie keeps the pointer, so the text must outlive the screen.
inline void FlashContext_SetString(FlashContext* context, const char* name, const char* text) {
    if (FlashVariable* variable = FlashContext_FindOrAddVariable(context, name)) {
        variable->m_string = text;
        variable->m_type = FLASH_VARIABLE_STRING;
    }
}

// Looks a string id up in the localized string table and copies it as UTF-8,
// always terminated, at most `capacity` bytes. Two of the source's special
// characters become '"' and line feeds become carriage returns. @ 0x82228990
void CopyLocalizedText(const char* stringId, char* destination, uint32_t capacity);
