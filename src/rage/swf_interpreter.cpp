/**
 * swf_interpreter.cpp — ActionScript bytecode interpreter
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The bytecode is that of Flash files (SWF 7). An action from 0x80 on has a
 * 16 bit length and data after the opcode. The tools swap the numbers in the
 * data of DefineFunction to the byte order of the console, but no others.
 */

#include "rage/swf_internal.hpp"

#include <cmath>
#include <cstring>

#include "xam/xapi.h"
#include "rage/swf.hpp"

swfCOMMANDHANDLER g_flashCommandHandler = nullptr;  // @ 0x826066D4

rage::swfVALUE g_swfStack[kSwfStackSize];                       // @ 0x82715C98
int32_t g_swfStackDepth = 0;                                    // @ 0x82604D1C

namespace rage {

namespace {

/** Opcodes as the Flash file format numbers them. */
enum Action : uint8_t {
    kActionEnd = 0x00,
    kActionNextFrame = 0x04,
    kActionPrevFrame = 0x05,
    kActionPlay = 0x06,
    kActionStop = 0x07,
    kActionToggleQuality = 0x08,
    kActionStopSounds = 0x09,
    kActionAdd = 0x0A,
    kActionSubtract = 0x0B,
    kActionMultiply = 0x0C,
    kActionDivide = 0x0D,
    kActionEquals = 0x0E,
    kActionLess = 0x0F,
    kActionAnd = 0x10,
    kActionOr = 0x11,
    kActionNot = 0x12,
    kActionStringEquals = 0x13,
    kActionStringLength = 0x14,
    kActionStringExtract = 0x15,
    kActionPop = 0x17,
    kActionToInteger = 0x18,
    kActionGetVariable = 0x1C,
    kActionSetVariable = 0x1D,
    kActionStringAdd = 0x21,
    kActionTrace = 0x26,
    kActionStringLess = 0x29,
    kActionRandomNumber = 0x30,
    kActionMbStringLength = 0x31,
    kActionCharToAscii = 0x32,
    kActionAsciiToChar = 0x33,
    kActionGetTime = 0x34,
    kActionMbStringExtract = 0x35,
    kActionMbCharToAscii = 0x36,
    kActionMbAsciiToChar = 0x37,
    kActionDelete = 0x3A,
    kActionDefineLocal = 0x3C,
    kActionCallFunction = 0x3D,
    kActionReturn = 0x3E,
    kActionModulo = 0x3F,
    kActionNewObject = 0x40,
    kActionDefineLocal2 = 0x41,
    kActionInitArray = 0x42,
    kActionInitObject = 0x43,
    kActionTypeOf = 0x44,
    kActionAdd2 = 0x47,
    kActionLess2 = 0x48,
    kActionEquals2 = 0x49,
    kActionPushDuplicate = 0x4C,
    kActionStackSwap = 0x4D,
    kActionGetMember = 0x4E,
    kActionSetMember = 0x4F,
    kActionIncrement = 0x50,
    kActionDecrement = 0x51,
    kActionCallMethod = 0x52,
    kActionBitAnd = 0x60,
    kActionBitOr = 0x61,
    kActionBitXor = 0x62,
    kActionBitLShift = 0x63,
    kActionBitRShift = 0x64,
    kActionBitURShift = 0x65,
    kActionStrictEquals = 0x66,
    kActionGreater = 0x67,
    kActionGotoFrame = 0x81,
    kActionGetUrl = 0x83,
    kActionStoreRegister = 0x87,
    kActionConstantPool = 0x88,
    kActionDefineFunction2 = 0x8E,
    kActionPush = 0x96,
    kActionJump = 0x99,
    kActionGetUrl2 = 0x9A,
    kActionDefineFunction = 0x9B,
    kActionIf = 0x9D,
};

/** Types of the values in the data of a Push action. */
enum PushType : uint8_t {
    kPushString = 0,
    kPushFloat = 1,
    kPushNull = 2,
    kPushUndefined = 3,
    kPushRegister = 4,
    kPushBool = 5,
    kPushDouble = 6,
    kPushInteger = 7,
    kPushConstant8 = 8,
    kPushConstant16 = 9,
};

constexpr int kTextBufferSize = 0x80;
constexpr int kMaxArguments = 0x58;
constexpr int kMaxRegisterFunctions = 128;

const char kCommandPrefix[] = "FSCommand:";
constexpr int kCommandPrefixLength = 10;

inline uint16_t ReadUInt16(const uint8_t* data) {
    return static_cast<uint16_t>(data[1] << 8 | data[0]);
}

inline uint32_t ReadUInt32(const uint8_t* data) {
    return static_cast<uint32_t>(data[3]) << 24 | data[2] << 16 | data[1] << 8 | data[0];
}

/** The tools swap these. */
inline uint16_t ReadSwappedUInt16(const uint8_t* data) {
    return *reinterpret_cast<const uint16_t*>(data);
}

inline swfVALUE ReadFloat(const uint8_t* data) {
    swfVALUE value;
    value.m_int = static_cast<int32_t>(ReadUInt32(data));
    value.m_type = SWF_VALUE_FLOAT;
    return value;
}

/** A double of a Flash file has its upper word first. Drops the bits that a float lacks. */
inline swfVALUE ReadDouble(const uint8_t* data) {
    const uint64_t bits = static_cast<uint64_t>(ReadUInt32(data)) << 32 | ReadUInt32(data + 4);
    if (bits == 0) {
        return swfVALUE(0);
    }
    const uint32_t exponent = static_cast<uint32_t>(bits >> 52) + 0x80;     // from bias 1023 to 127
    const uint32_t sign = static_cast<uint32_t>(bits >> 32) & 0x80000000;
    const uint32_t mantissa = static_cast<uint32_t>(bits >> 29) & 0x7FFFFF;
    swfVALUE value;
    value.m_int = static_cast<int32_t>(exponent << 23 | sign | mantissa);
    value.m_type = SWF_VALUE_FLOAT;
    return value;
}

inline void Push(const swfVALUE& value) {
    g_swfStack[g_swfStackDepth] = value;
    ++g_swfStackDepth;
}

/** The value stays valid until the next push. */
inline swfVALUE& Pop() {
    if (g_swfStackDepth == 0) {
        rage_DebugLog("Warning: Attempting to pop object from the stack but nothing is on the stack");
        g_swfStack[0] = swfVALUE(0);
        g_swfStackDepth = 1;
    }
    --g_swfStackDepth;
    return g_swfStack[g_swfStackDepth];
}

/** The arguments lie on the stack with the first one on top. */
inline void PopArguments(int count, swfVALUE* arguments) {
    for (int i = 0; i < count; ++i) {
        arguments[i] = Pop();
    }
}

inline swfSTRING* Concatenate(const char* first, const char* second) {
    const size_t firstLength = strlen(first);
    const size_t secondLength = strlen(second);
    char* const text = static_cast<char*>(__builtin_alloca(firstLength + secondLength + 1));
    memcpy(text, first, firstLength);
    memcpy(text + firstLength, second, secondLength + 1);
    return swfSTRING::Create(text);
}

inline const char* SkipString(const char* text) {
    return text + strlen(text) + 1;
}

}  // namespace

static swfACTIONFUNC s_registerFunctions[kMaxRegisterFunctions];    // @ 0x82630894
static int32_t s_registerFunctionCount = 0;                     // @ 0x826066D0
static int32_t s_randomSeed = 1;                                // @ 0x825E5A98

/** swfPopValue @ 0x82403270 | size: 0x80 */
swfVALUE swfPopValue() {
    return Pop();
}

/**
 * swfExecute @ 0x823FF7E8 | size: 0x37D8
 *
 * Runs `code` until its end marker, or for `length` bytes unless that is 0.
 * Without `registers` the code gets 256 of its own. Returns the end.
 */
const uint8_t* swfExecute(const uint8_t* code, swfBASE* scope, swfACTIONS* actions, int length,
                          swfVALUE* registers, bool keepStack) {
    swfVALUE localRegisters[swfACTIONFUNC::kRegisterCount];
    if (registers == nullptr) {
        registers = localRegisters;
    }
    if (!keepStack) {
        g_swfStackDepth = 0;
    }

    const uint8_t* const end = code + length;
    char buffer[kTextBufferSize];
    char leftBuffer[kTextBufferSize];

    while (*code != kActionEnd) {
        if (length != 0 && code >= end) {
            break;
        }
        const uint8_t action = *code;
        const uint8_t* data = code + 1;
        uint16_t dataLength = 0;
        if ((action & 0x80) != 0) {
            dataLength = ReadUInt16(data);
            data += 2;
        }

        switch (action) {
        // ─── Timeline ────────────────────────────────────────────────────────
        case kActionGotoFrame:
            scope->GotoFrame(ReadUInt16(data), false);
            break;
        case kActionNextFrame:
            scope->NextFrame(true);
            break;
        case kActionPrevFrame:
            scope->PrevFrame();
            break;
        case kActionPlay:
            scope->Play();
            break;
        case kActionStop:
            scope->Stop();
            break;
        case kActionToggleQuality:
        case kActionStopSounds:
            break;

        // ─── Commands for the game ───────────────────────────────────────────
        case kActionGetUrl: {
            const char* const url = reinterpret_cast<const char*>(data);
            if (strncmp(kCommandPrefix, url, kCommandPrefixLength) != 0) {
                rage_DebugLog("GetURL(%s)", url);
            } else if (g_flashCommandHandler == nullptr) {
                rage_DebugLog("FSCommand detected but no handler was specified: %s", url);
            } else {
                swfVALUE target(SkipString(url));
                g_flashCommandHandler(url, &target);
            }
            break;
        }
        case kActionGetUrl2: {
            swfVALUE target = Pop();
            const swfVALUE urlValue = Pop();
            const char* const url = urlValue.ToString(buffer, sizeof(buffer));
            if (strncmp(kCommandPrefix, url, kCommandPrefixLength) != 0) {
                rage_DebugLog("URLs are not supported: %s", url);
            } else if (g_flashCommandHandler == nullptr) {
                rage_DebugLog("FSCommand detected but no handler was specified: %s", url);
            } else {
                g_flashCommandHandler(url, &target);
            }
            // Steps back to the upper byte of the length. That is 0, so the actions end here.
            --data;
            dataLength = 0;
            break;
        }

        // ─── Stack ───────────────────────────────────────────────────────────
        case kActionPush:
            do {
                const uint8_t type = *data++;
                --dataLength;
                switch (type) {
                case kPushString:
                    Push(swfVALUE(reinterpret_cast<const char*>(data)));
                    while (*data != '\0') {
                        ++data;
                        --dataLength;
                    }
                    ++data;
                    --dataLength;
                    break;
                case kPushFloat:
                    // Forgets to skip the number, so what follows is read from the wrong place.
                    Push(ReadFloat(data));
                    dataLength -= 4;
                    break;
                case kPushNull:
                case kPushUndefined:
                    Push(swfVALUE(0));
                    break;
                case kPushRegister:
                    Push(registers[*data]);
                    ++data;
                    --dataLength;
                    break;
                case kPushBool:
                    Push(swfVALUE(*data != 0));
                    ++data;
                    --dataLength;
                    break;
                case kPushDouble:
                    Push(ReadDouble(data));
                    data += 8;
                    dataLength -= 8;
                    break;
                case kPushInteger:
                    Push(swfVALUE(static_cast<int32_t>(ReadUInt32(data))));
                    data += 4;
                    dataLength -= 4;
                    break;
                case kPushConstant8:
                    Push(swfVALUE(g_swfConstants[*data]));
                    ++data;
                    --dataLength;
                    break;
                case kPushConstant16:
                    Push(swfVALUE(g_swfConstants[ReadUInt16(data)]));
                    data += 2;
                    dataLength -= 2;
                    break;
                default:
                    break;
                }
            } while (dataLength != 0);
            break;
        case kActionPop:
            Pop();
            break;
        case kActionPushDuplicate:
            Push(g_swfStack[g_swfStackDepth - 1]);
            break;
        case kActionStackSwap: {
            const swfVALUE top = g_swfStack[g_swfStackDepth - 1];
            g_swfStack[g_swfStackDepth - 1] = g_swfStack[g_swfStackDepth - 2];
            g_swfStack[g_swfStackDepth - 2] = top;
            break;
        }
        case kActionStoreRegister:
            registers[*data] = g_swfStack[g_swfStackDepth - 1];
            ++data;
            --dataLength;
            break;
        case kActionConstantPool: {
            g_swfConstantCount = ReadUInt16(data);
            const char* text = reinterpret_cast<const char*>(data + 2);
            for (int i = 0; i < g_swfConstantCount; ++i) {
                g_swfConstants[i] = text;
                text = SkipString(text);
            }
            break;
        }

        // ─── Numbers ─────────────────────────────────────────────────────────
        case kActionAdd: {
            const swfVALUE right = Pop();
            const swfVALUE left = Pop();
            if (left.IsInteger() && right.IsInteger()) {
                Push(swfVALUE(right.ToInt() + left.ToInt()));
            } else {
                Push(swfVALUE(right.ToFloat() + left.ToFloat()));
            }
            break;
        }
        case kActionSubtract: {
            const swfVALUE right = Pop();
            const swfVALUE left = Pop();
            if (right.IsInteger() && left.IsInteger()) {
                Push(swfVALUE(left.ToInt() - right.ToInt()));
            } else {
                Push(swfVALUE(left.ToFloat() - right.ToFloat()));
            }
            break;
        }
        case kActionMultiply: {
            const float right = Pop().ToFloat();
            const float left = Pop().ToFloat();
            Push(swfVALUE(left * right));
            break;
        }
        case kActionDivide: {
            const float right = Pop().ToFloat();
            const float left = Pop().ToFloat();
            Push(right == 0.0f ? swfVALUE("#ERROR#") : swfVALUE(left / right));
            break;
        }
        case kActionModulo: {
            const int right = Pop().ToInt();
            const int left = Pop().ToInt();
            Push(swfVALUE(right != 0 ? left % right : 0));
            break;
        }
        case kActionIncrement:
            Push(swfVALUE(Pop().ToFloat() + 1.0f));
            break;
        case kActionDecrement:
            Push(swfVALUE(Pop().ToFloat() - 1.0f));
            break;
        case kActionToInteger:
            Push(swfVALUE(Pop().ToInt()));
            break;
        case kActionBitAnd: {
            const int right = Pop().ToInt();
            const int left = Pop().ToInt();
            Push(swfVALUE(left & right));
            break;
        }
        case kActionBitOr: {
            const int right = Pop().ToInt();
            const int left = Pop().ToInt();
            Push(swfVALUE(left | right));
            break;
        }
        case kActionBitXor: {
            const int right = Pop().ToInt();
            const int left = Pop().ToInt();
            Push(swfVALUE(left ^ right));
            break;
        }
        case kActionBitLShift: {
            const int count = Pop().ToInt();
            const int value = Pop().ToInt();
            Push(swfVALUE(value << count));
            break;
        }
        case kActionBitRShift: {
            const int count = Pop().ToInt();
            const int value = Pop().ToInt();
            Push(swfVALUE(value >> count));
            break;
        }
        case kActionBitURShift: {
            const int count = Pop().ToInt();
            const uint32_t value = static_cast<uint32_t>(Pop().ToInt());
            Push(swfVALUE(static_cast<int32_t>(value >> count)));
            break;
        }
        case kActionRandomNumber: {
            // The upper half of the seed is signed, so half of the results are not positive.
            const int count = Pop().ToInt();
            s_randomSeed = static_cast<int32_t>(static_cast<uint32_t>(s_randomSeed) * 0x343FD + 0x269EC3);
            Push(swfVALUE(static_cast<int16_t>(s_randomSeed >> 16) % count));
            break;
        }
        case kActionGetTime:
            Push(swfVALUE(static_cast<int32_t>(GetTickCount())));
            break;

        // ─── Comparisons ─────────────────────────────────────────────────────
        case kActionEquals: {
            const float right = Pop().ToFloat();
            const float left = Pop().ToFloat();
            Push(swfVALUE(fabsf(right - left) < 0.00001f));
            break;
        }
        case kActionLess: {
            const float right = Pop().ToFloat();
            const float left = Pop().ToFloat();
            Push(swfVALUE(left < right));
            break;
        }
        case kActionAnd: {
            const bool right = Pop().ToBool();
            const bool left = Pop().ToBool();
            Push(swfVALUE(right && left));
            break;
        }
        case kActionOr: {
            const bool right = Pop().ToBool();
            const bool left = Pop().ToBool();
            Push(swfVALUE(right || left));
            break;
        }
        case kActionNot:
            Push(swfVALUE(!Pop().ToBool()));
            break;
        case kActionLess2: {
            const swfVALUE& right = Pop();
            const swfVALUE& left = Pop();
            if (!right.IsString() && !left.IsString()) {
                Push(swfVALUE(left.ToFloat() < right.ToFloat()));
            } else {
                const char* const rightText = right.ToString(buffer, sizeof(buffer));
                const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
                Push(swfVALUE(strcmp(leftText, rightText) < 0));
            }
            break;
        }
        case kActionGreater: {
            const swfVALUE& right = Pop();
            const swfVALUE& left = Pop();
            if (!right.IsString() && !left.IsString()) {
                Push(swfVALUE(left.ToFloat() > right.ToFloat()));
            } else {
                const char* const rightText = right.ToString(buffer, sizeof(buffer));
                const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
                Push(swfVALUE(strcmp(leftText, rightText) > 0));
            }
            break;
        }
        case kActionEquals2: {
            const swfVALUE& right = Pop();
            const swfVALUE& left = Pop();
            if (right.IsString() || left.IsString()) {
                const char* const rightText = right.ToString(buffer, sizeof(buffer));
                const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
                Push(swfVALUE(strcmp(leftText, rightText) == 0));
            } else if (right.m_type == SWF_VALUE_FLOAT || left.m_type == SWF_VALUE_FLOAT) {
                Push(swfVALUE(right.ToFloat() == left.ToFloat()));
            } else if (right.m_type == SWF_VALUE_INT || left.m_type == SWF_VALUE_INT) {
                Push(swfVALUE(right.ToInt() == left.ToInt()));
            } else {
                rage_DebugLog("Unsupported comparison types %d and %d", right.m_type, left.m_type);
                Push(swfVALUE(true));
            }
            break;
        }
        case kActionStrictEquals: {
            const swfVALUE right = Pop();
            const swfVALUE left = Pop();
            Push(swfVALUE(right.m_type == left.m_type && right.Equals(left)));
            break;
        }

        // ─── Text ────────────────────────────────────────────────────────────
        case kActionStringEquals: {
            const swfVALUE& right = Pop();
            const char* const rightText = right.ToString(buffer, sizeof(buffer));
            const swfVALUE& left = Pop();
            const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
            Push(swfVALUE(strcmp(rightText, leftText) == 0));
            break;
        }
        case kActionStringLess: {
            const swfVALUE& right = Pop();
            const char* const rightText = right.ToString(buffer, sizeof(buffer));
            const swfVALUE& left = Pop();
            const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
            Push(swfVALUE(strcmp(leftText, rightText) < 0));
            break;
        }
        case kActionStringLength:
        case kActionMbStringLength:
            Push(swfVALUE(static_cast<int32_t>(strlen(Pop().ToString(buffer, sizeof(buffer))))));
            break;
        case kActionStringAdd: {
            const swfVALUE& right = Pop();
            const char* const rightText = right.ToString(buffer, sizeof(buffer));
            const swfVALUE& left = Pop();
            const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
            Push(swfVALUE(Concatenate(leftText, rightText)));
            break;
        }
        case kActionAdd2: {
            const swfVALUE& right = Pop();
            const swfVALUE& left = Pop();
            if (!right.IsString() && !left.IsString()) {
                Push(swfVALUE(right.ToFloat() + left.ToFloat()));
            } else {
                const char* const rightText = right.ToString(buffer, sizeof(buffer));
                const char* const leftText = left.ToString(leftBuffer, sizeof(leftBuffer));
                Push(swfVALUE(Concatenate(leftText, rightText)));
            }
            break;
        }
        case kActionStringExtract:
        case kActionMbStringExtract: {
            // Counts from 0, although Flash counts from 1.
            int count = Pop().ToInt();
            const int start = Pop().ToInt();
            const swfVALUE& value = Pop();
            const char* const text = value.ToString(buffer, sizeof(buffer));
            const int textLength = static_cast<int>(strlen(text));
            if (start < 0 || start >= textLength) {
                Push(swfVALUE(""));
                break;
            }
            if (start + count > textLength) {
                count = textLength - start;
            }
            char* const part = static_cast<char*>(__builtin_alloca(count + 1));
            memcpy(part, text + start, count);
            part[count] = '\0';
            Push(swfVALUE(swfSTRING::Create(part)));
            break;
        }
        case kActionCharToAscii:
        case kActionMbCharToAscii:
            Push(swfVALUE(static_cast<int32_t>(
                static_cast<signed char>(Pop().ToString(buffer, sizeof(buffer))[0]))));
            break;
        case kActionAsciiToChar:
        case kActionMbAsciiToChar: {
            const char text[2] = {static_cast<char>(Pop().ToInt()), '\0'};
            Push(swfVALUE(swfSTRING::Create(text)));
            break;
        }
        case kActionTypeOf: {
            const swfVALUE& value = Pop();
            if (value.IsString()) {
                Push(swfVALUE("string"));
            } else if (value.m_type == SWF_VALUE_FLOAT || value.m_type == SWF_VALUE_INT) {
                Push(swfVALUE("number"));
            } else if (value.m_type == SWF_VALUE_OBJECT) {
                Push(swfVALUE("object"));
            } else if (value.m_type == SWF_VALUE_BOOL) {
                Push(swfVALUE("bool"));
            } else {
                Push(swfVALUE("undefined"));
            }
            break;
        }
        case kActionTrace:
            Pop();
            break;

        // ─── Variables ───────────────────────────────────────────────────────
        case kActionGetVariable: {
            const swfVALUE name = Pop();
            swfVALUE value;
            if (!scope->GetMember(name, value)) {
                value = swfVALUE(0);
                scope->SetMember(name, value);
            }
            Push(value);
            break;
        }
        case kActionSetVariable:
        case kActionDefineLocal: {
            const swfVALUE& value = Pop();
            const swfVALUE& name = Pop();
            scope->SetMember(name, value);
            break;
        }
        case kActionDefineLocal2: {
            const swfVALUE& name = Pop();
            scope->SetMember(name, swfVALUE());
            break;
        }

        // ─── Objects ─────────────────────────────────────────────────────────
        case kActionGetMember: {
            const swfVALUE name = Pop();
            const swfVALUE object = Pop();
            if (object.IsString() && strcmp(name.ToString(buffer, sizeof(buffer)), "length") == 0) {
                Push(swfVALUE(static_cast<int32_t>(strlen(object.ToString(buffer, sizeof(buffer))))));
                break;
            }
            if (object.m_type != SWF_VALUE_OBJECT) {
                rage_DebugLog("ActionGetMember: object being referenced is not an object!");
                Push(swfVALUE(0));
                break;
            }
            swfVALUE value;
            Push(object.m_object->GetMember(name, value) ? value : swfVALUE(0));
            break;
        }
        case kActionSetMember: {
            const swfVALUE& value = Pop();
            const swfVALUE& name = Pop();
            const swfVALUE& object = Pop();
            if (object.m_type == SWF_VALUE_OBJECT) {
                object.m_object->SetMember(name, value);
            }
            break;
        }
        case kActionDelete: {
            const swfVALUE name = Pop();
            const swfVALUE object = Pop();
            if (object.m_type != SWF_VALUE_OBJECT) {
                rage_DebugLog("ActionDelete: can't delete property %s from non-object", name.m_string);
                break;
            }
            swfVALUE oldValue;
            object.m_object->DeleteMember(name.m_string, oldValue);
            Push(oldValue);
            break;
        }
        case kActionNewObject: {
            const swfVALUE& name = Pop();
            const int count = Pop().ToInt();
            swfVALUE arguments[kMaxArguments];
            PopArguments(count, arguments);
            swfSCRIPTOBJECT* const object =
                strcmp(name.m_string, "Array") == 0 ? new swfSCRIPTARRAY : new swfSCRIPTOBJECT;
            swfVALUE result;
            object->CallMethod(name.m_string, count, arguments, result);
            Push(swfVALUE(static_cast<swfBASE*>(object)));
            break;
        }
        case kActionInitArray: {
            // Makes a plain object with the names "0", "1", ...
            const int count = Pop().ToInt();
            swfSCRIPTOBJECT* const object = new swfSCRIPTOBJECT;
            for (int i = 0; i < count; ++i) {
                const swfVALUE value = Pop();
                const char* const name = swfInternName(swfVALUE(i).ToString(buffer, sizeof(buffer)));
                object->SetMember(swfVALUE(name), value);
            }
            Push(swfVALUE(static_cast<swfBASE*>(object)));
            break;
        }
        case kActionInitObject: {
            const int count = Pop().ToInt();
            swfSCRIPTOBJECT* const object = new swfSCRIPTOBJECT;
            for (int i = 0; i < count; ++i) {
                const swfVALUE value = Pop();
                const swfVALUE name = Pop();
                object->SetMember(name, value);
            }
            Push(swfVALUE(static_cast<swfBASE*>(object)));
            break;
        }

        // ─── Functions and jumps ─────────────────────────────────────────────
        case kActionCallMethod: {
            const swfVALUE& nameValue = Pop();
            const char* const name = nameValue.ToString(buffer, sizeof(buffer));
            const swfVALUE& object = Pop();
            if (object.m_type != SWF_VALUE_OBJECT) {
                // Leaves the arguments on the stack.
                rage_DebugLog("ActionCallMethod: object being referenced is not an object!");
                Push(swfVALUE(0));
                break;
            }
            const int count = Pop().ToInt();
            swfVALUE arguments[kMaxArguments];
            PopArguments(count, arguments);
            swfVALUE result;
            object.m_object->CallMethod(name, count, arguments, result);
            Push(result);
            break;
        }
        case kActionCallFunction: {
            const swfVALUE& nameValue = Pop();
            const char* const name = nameValue.ToString(buffer, sizeof(buffer));
            const int count = Pop().ToInt();
            swfVALUE arguments[kMaxArguments];
            PopArguments(count, arguments);
            swfVALUE result;
            actions->CallFunction(name, count, arguments, result, scope);
            Push(result);
            break;
        }
        case kActionReturn:
            data = end;
            dataLength = 0;
            break;
        case kActionDefineFunction: {
            swfACTIONFUNC function;
            const char* text = reinterpret_cast<const char*>(data);
            strncpy(function.m_name, text, sizeof(function.m_name));
            text = SkipString(text);
            function.m_parameterCount = ReadSwappedUInt16(reinterpret_cast<const uint8_t*>(text));
            text += 2;
            for (int i = 0; i < function.m_parameterCount; ++i) {
                strncpy(function.m_parameterNames[i], text, sizeof(function.m_parameterNames[i]));
                text = SkipString(text);
            }
            function.m_codeLength = ReadSwappedUInt16(reinterpret_cast<const uint8_t*>(text));
            function.m_code = reinterpret_cast<const uint8_t*>(text) + 2;
            dataLength = static_cast<uint16_t>(dataLength - (function.m_code - data));
            data = function.m_code + function.m_codeLength;

            swfACTIONFUNC& entry = g_swfFunctions.Append();
            entry = function;
            if (strlen(function.m_name) == 0) {
                Push(swfVALUE(static_cast<swfBASE*>(&entry)));
            }
            break;
        }
        case kActionDefineFunction2: {
            swfACTIONFUNC& function = s_registerFunctions[s_registerFunctionCount];
            ++s_registerFunctionCount;
            const char* const name = reinterpret_cast<const char*>(data);
            strncpy(function.m_name, name, sizeof(function.m_name));
            const uint8_t* parameters = reinterpret_cast<const uint8_t*>(SkipString(name));
            function.m_registerParameterCount = ReadUInt16(parameters);
            function.m_registerCount = parameters[2];
            parameters += 5;    // skips the flags
            for (int i = 0; i < function.m_registerParameterCount; ++i) {
                function.m_parameterRegisters[i] = parameters[0];
                parameters = reinterpret_cast<const uint8_t*>(
                    SkipString(reinterpret_cast<const char*>(parameters + 1)));
            }
            function.m_codeLength = ReadUInt16(parameters);
            function.m_code = parameters + 2;
            dataLength = static_cast<uint16_t>(dataLength - (function.m_code - data));
            data = function.m_code + function.m_codeLength;

            function.m_bUsesRegisters = true;
            function.m_constantCount = g_swfConstantCount;
            if (g_swfConstantCount > 0) {
                memcpy(function.m_constants, g_swfConstants, g_swfConstantCount * sizeof(g_swfConstants[0]));
            }
            Push(swfVALUE(static_cast<swfBASE*>(&function)));
            break;
        }
        case kActionIf:
            if (!Pop().ToBool()) {
                break;
            }
            [[fallthrough]];
        case kActionJump:
            data += dataLength + static_cast<int16_t>(ReadUInt16(data));
            dataLength = 0;
            break;

        default:
            rage_DebugLog("Unhandled action code 0x%x in actionlist", action);
            break;
        }
        code = data + dataLength;
    }
    return code;
}

}  // namespace rage
