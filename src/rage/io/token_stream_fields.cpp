/**
 * token_stream_fields.cpp — reading or writing fields through a token stream
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * One routine per field type serves both directions: it writes the value when
 * the stream is being written, and otherwise reads it. The names given to the
 * tokenizer's virtual functions describe how they are used here.
 */

#include <cstdint>

namespace {

/** Object passed to the routines below. */
struct FieldStream {
    uint32_t m_tokenizer;  // +0x00
    uint8_t m_isWriting;   // +0x04
};

// Virtual slots of the tokenizer.
constexpr uint32_t SLOT_READ_INT = 4;
constexpr uint32_t SLOT_READ_VECTOR2 = 10;
constexpr uint32_t SLOT_MATCH_TOKEN = 11;
constexpr uint32_t SLOT_WRITE_INDENT = 28;
constexpr uint32_t SLOT_WRITE_LINE_END = 29;
constexpr uint32_t SLOT_CHANGE_INDENT = 30;
constexpr uint32_t SLOT_WRITE_FLOAT = 34;
constexpr uint32_t SLOT_WRITE_INT = 35;
constexpr uint32_t SLOT_WRITE_STRING = 37;

template <typename Result = void, typename... Arguments>
Result CallTokenizer(const FieldStream* stream, uint32_t slot, Arguments... arguments) {
    auto* tokenizer = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(stream->m_tokenizer));
    const auto* vtable = reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(tokenizer[0]));
    using Function = Result (*)(const void* self, Arguments...);
    return reinterpret_cast<Function>(static_cast<uintptr_t>(vtable[slot]))(tokenizer, arguments...);
}

}  // namespace

/**
 * FieldStream_FieldName @ 0x82132990 (was atSingleton_2990_2h) | size: 0xB0
 *
 * Field name: starts a line with it, or expects it next. A null name is
 * skipped.
 */
void FieldStream_FieldName(void* self, const char* name) {
    const auto* stream = static_cast<const FieldStream*>(self);
    if (stream->m_isWriting != 0) {
        CallTokenizer(stream, SLOT_WRITE_INDENT);
        if (name != nullptr) {
            CallTokenizer(stream, SLOT_WRITE_STRING, name);
            CallTokenizer(stream, SLOT_WRITE_STRING, " ");
        }
    } else if (name != nullptr) {
        CallTokenizer(stream, SLOT_MATCH_TOKEN, name);
    }
}

/** FieldStream_BeginBlock @ 0x82132A40 (was atSingleton_2A40_2h) | size: 0xA8 — start of a block. */
void FieldStream_BeginBlock(void* self) {
    const auto* stream = static_cast<const FieldStream*>(self);
    if (stream->m_isWriting != 0) {
        CallTokenizer(stream, SLOT_WRITE_INDENT);
        CallTokenizer(stream, SLOT_WRITE_STRING, "{");
        CallTokenizer(stream, SLOT_WRITE_LINE_END);
        CallTokenizer(stream, SLOT_CHANGE_INDENT, 1);
    } else {
        CallTokenizer(stream, SLOT_MATCH_TOKEN, "{");
    }
}

/** FieldStream_Int @ 0x82132C18 (was atSingleton_2C18_2h) | size: 0x78 — integer field. */
void FieldStream_Int(void* self, int32_t* value) {
    const auto* stream = static_cast<const FieldStream*>(self);
    if (stream->m_isWriting != 0) {
        CallTokenizer(stream, SLOT_WRITE_INT, *value);
    } else {
        *value = CallTokenizer<int32_t>(stream, SLOT_READ_INT);
    }
}

/** FieldStream_Vector2 @ 0x82132D80 (was atSingleton_2D80_2h) | size: 0x88 — field of two floats. */
void FieldStream_Vector2(void* self, float* value) {
    const auto* stream = static_cast<const FieldStream*>(self);
    if (stream->m_isWriting != 0) {
        CallTokenizer(stream, SLOT_WRITE_FLOAT, value[0]);
        CallTokenizer(stream, SLOT_WRITE_FLOAT, value[1]);
    } else {
        CallTokenizer(stream, SLOT_READ_VECTOR2, value);
    }
}
