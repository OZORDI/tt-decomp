/**
 * xml_field_types.cpp — how a field of an XML element is read and written
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "xml_field_types.hpp"

#include <cstdio>
#include <cstdlib>

#include "tt_symbol_alias.h"

extern "C" {
char* rage_strDuplicate(const char* text);                              // @ 0x820C29E0
void* rage_Alloc(uint32_t byteCount);                                   // @ 0x820DEC88  operator new
void rage_free(void* memory);                                           // @ 0x820C00C0  operator delete
char* rage_snprintf(char* text, size_t size, const char* format, ...);        // @ 0x820C0B40
int atoi(const char* text);                                             // @ 0x82432120
int sscanf(const char* text, const char* format, ...);                  // @ 0x82432C38
}

namespace {

/** Size of the caller's buffer in xml_data_node.cpp. The original uses sprintf. */
constexpr size_t TEXT_SIZE = 0x500;

template <typename... Arguments>
void FormatText(char* text, const char* format, Arguments... arguments) {
    snprintf(text, TEXT_SIZE, format, arguments...);
}

}  // namespace

// Constants in the original too: each is one vtable pointer.
const xmlNodeStructBool      g_boolFieldType;       // @ 0x825CAF80
const xmlNodeStructChar      g_charFieldType;       // @ 0x825CAF84
const xmlNodeStructString    g_stringFieldType;     // @ 0x825CAF88
const xmlNodeStructShort     g_shortFieldType;      // @ 0x825CAF8C
const xmlNodeStructInt       g_enumFieldType;       // @ 0x825CAF90
const xmlNodeStructFloat     g_floatFieldType;      // @ 0x825CAF94
const xmlNodeStructVector2   g_vec2FieldType;       // @ 0x825CAF98
const xmlNodeStructVector3   g_vectorFieldType;     // @ 0x825CAF9C
const xmlNodeStructVector4   g_vector4FieldType;    // @ 0x825CAFA0
const xmlNodeStructMatrix34  g_matrixFieldType;     // @ 0x825CAFA4
const xmlNodeStructIntArray  g_intArrayFieldType;   // @ 0x8271B0D0
const xmlNodeStructCharArray g_charArrayFieldType;  // @ 0x8271ACC8
TT_SAME_OBJECT(g_xmlType_Int, g_enumFieldType);
TT_SAME_OBJECT(g_vector2FieldType, g_vec2FieldType);

// ─────────────────────────────────────────────────────────────────────────────
// Single values
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x821A8A38 | size: 0x44 — true for t, T, y, Y and 1. */
bool xmlNodeStructBool::Load(void* field, const char* text) const {
    const char c = text[0];
    *static_cast<bool*>(field) = c == 't' || c == 'T' || c == 'y' || c == 'Y' || c == '1';
    return true;
}

/** @ 0x821A8A80 | size: 0x18 */
void xmlNodeStructBool::Save(char* text, const void* field) const {
    text[0] = static_cast<char>(*static_cast<const uint8_t*>(field) + '0');
    text[1] = '\0';
}

/** @ 0x821A8A98 | size: 0x10 */
bool xmlNodeStructChar::Load(void* field, const char* text) const {
    *static_cast<char*>(field) = text[0];
    return true;
}

/** @ 0x821A8AA8 | size: 0x14 */
void xmlNodeStructChar::Save(char* text, const void* field) const {
    text[0] = *static_cast<const char*>(field);
    text[1] = '\0';
}

/** @ 0x821A8AC0 | size: 0x4C */
bool xmlNodeStructString::Load(void* field, const char* text) const {
    char** const string = static_cast<char**>(field);
    char* const copy = rage_strDuplicate(text);
    rage_free(*string);
    *string = copy;
    return true;
}

/** @ 0x821A8B10 | size: 0x34 — a null string is written as an empty one. */
void xmlNodeStructString::Save(char* text, const void* field) const {
    const char* source = *static_cast<const char* const*>(field);
    if (source != nullptr) {
        while (*source != '\0') {
            *text++ = *source++;
        }
    }
    *text = '\0';
}

/** @ 0x821A8B48 | size: 0x3C */
bool xmlNodeStructShort::Load(void* field, const char* text) const {
    *static_cast<int16_t*>(field) = static_cast<int16_t>(atoi(text));
    return true;
}

/** @ 0x821A8B88 | size: 0x18 */
void xmlNodeStructShort::Save(char* text, const void* field) const {
    FormatText(text, "%d", *static_cast<const int16_t*>(field));
}

/** @ 0x821A8BA0 | size: 0x3C */
bool xmlNodeStructInt::Load(void* field, const char* text) const {
    *static_cast<int32_t*>(field) = atoi(text);
    return true;
}

/** @ 0x821A8BE0 | size: 0x14 */
void xmlNodeStructInt::Save(char* text, const void* field) const {
    FormatText(text, "%d", *static_cast<const int32_t*>(field));
}

/** @ 0x821A8BF8 | size: 0x3C */
bool xmlNodeStructFloat::Load(void* field, const char* text) const {
    *static_cast<float*>(field) = static_cast<float>(atof(text));
    return true;
}

/** @ 0x821A8C38 | size: 0x38 */
void xmlNodeStructFloat::Save(char* text, const void* field) const {
    FormatText(text, "%f", *static_cast<const float*>(field));
}

// ─────────────────────────────────────────────────────────────────────────────
// Vectors. Numbers missing from the text leave their component as it was.
// ─────────────────────────────────────────────────────────────────────────────

/** @ 0x821A8C70 | size: 0x3C */
bool xmlNodeStructVector2::Load(void* field, const char* text) const {
    float* const v = static_cast<float*>(field);
    sscanf(text, "%f %f", &v[0], &v[1]);
    return true;
}

/** @ 0x821A8CB0 | size: 0x44 */
void xmlNodeStructVector2::Save(char* text, const void* field) const {
    const float* const v = static_cast<const float*>(field);
    FormatText(text, "%f %f", v[0], v[1]);
}

/** @ 0x821A8CF8 | size: 0x40 */
bool xmlNodeStructVector3::Load(void* field, const char* text) const {
    float* const v = static_cast<float*>(field);
    sscanf(text, "%f %f %f", &v[0], &v[1], &v[2]);
    return true;
}

/** @ 0x821A8D38 | size: 0x50 */
void xmlNodeStructVector3::Save(char* text, const void* field) const {
    const float* const v = static_cast<const float*>(field);
    FormatText(text, "%f %f %f", v[0], v[1], v[2]);
}

/** @ 0x821A8D88 | size: 0x44 */
bool xmlNodeStructVector4::Load(void* field, const char* text) const {
    float* const v = static_cast<float*>(field);
    sscanf(text, "%f %f %f %f", &v[0], &v[1], &v[2], &v[3]);
    return true;
}

/** @ 0x821A8DD0 | size: 0x5C */
void xmlNodeStructVector4::Save(char* text, const void* field) const {
    const float* const v = static_cast<const float*>(field);
    FormatText(text, "%f %f %f %f", v[0], v[1], v[2], v[3]);
}

/** @ 0x821A8E30 | size: 0x7C */
bool xmlNodeStructMatrix34::Load(void* field, const char* text) const {
    float* const m = static_cast<float*>(field);
    sscanf(text, "%f %f %f %f %f %f %f %f %f %f %f %f",
           &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6], &m[7], &m[8], &m[9], &m[10], &m[11]);
    return true;
}

/** @ 0x821A8EB0 | size: 0xA4 */
void xmlNodeStructMatrix34::Save(char* text, const void* field) const {
    const float* const m = static_cast<const float*>(field);
    FormatText(text, "%f %f %f %f %f %f %f %f %f %f %f %f",
                            m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11]);
}

// ─────────────────────────────────────────────────────────────────────────────
// Lists
// ─────────────────────────────────────────────────────────────────────────────

/**
 * xmlReadWord @ 0x821A8718 | size: 0x94
 *
 * Skips spaces and copies the text up to the next space. The caller's buffer
 * has to be large enough.
 */
void xmlReadWord(char* word, const char** text) {
    if (*text != nullptr) {
        if (word == nullptr) {
            return;
        }
        while (**text == ' ') {
            ++*text;
        }
        while (**text != ' ' && **text != '\0') {
            *word++ = **text;
            ++*text;
        }
    }
    if (word != nullptr) {
        *word = '\0';
    }
}

/** xmlWriteWord @ 0x821A87B0 | size: 0x6C — the opposite: copies up to the first space. */
void xmlWriteWord(char** text, const char* word) {
    if (word != nullptr && *text != nullptr) {
        for (; *word != ' ' && *word != '\0'; ++word) {
            **text = *word;
            ++*text;
        }
    }
    if (*text != nullptr) {
        **text = '\0';
    }
}

/** xmlReadInt @ 0x821A8820 | size: 0x78 — *value stays as it was when no word is left. */
void xmlReadInt(const char** text, int* value) {
    char word[16];
    xmlReadWord(word, text);
    if (word[0] != '\0') {
        *value = atoi(word);
    }
}

namespace {

template <typename T>
struct ArrayField {
    T* m_pElements;         // +0x00
    uint16_t m_count;       // +0x04
    uint16_t m_capacity;    // +0x06
};

/** Frees the elements and makes room for `count` new ones. */
template <typename T>
void ResetArray(ArrayField<T>* array, int count) {
    array->m_pElements = count != 0 ? static_cast<T*>(rage_Alloc(count * sizeof(T))) : nullptr;
    array->m_count = 0;
    array->m_capacity = static_cast<uint16_t>(count);
}

/** The count, then every element, with a space between. */
template <typename T>
void WriteArray(char* text, const ArrayField<T>* array) {
    char word[16];
    const int count = array->m_count;
    rage_snprintf(word, 10, "%d", count);
    xmlWriteWord(&text, word);
    for (int i = 0; i < count; ++i) {
        const int value = array->m_pElements[i];
        *text++ = ' ';
        rage_snprintf(word, 10, "%d", value);
        xmlWriteWord(&text, word);
    }
    *text = '\0';
}

}  // namespace

/**
 * @ 0x820DE968 | size: 0xAC
 *
 * As in the original, a number missing from the text repeats the one before it.
 */
bool xmlNodeStructIntArray::Load(void* field, const char* text) const {
    auto* const array = static_cast<ArrayField<int32_t>*>(field);
    rage_free(array->m_pElements);
    int value = 0;
    xmlReadInt(&text, &value);
    const int count = value;
    ResetArray(array, count);
    for (int i = 0; i < count; ++i) {
        xmlReadInt(&text, &value);
        array->m_pElements[array->m_count++] = value;
    }
    return true;
}

/** @ 0x820DEA18 | size: 0xBC */
void xmlNodeStructIntArray::Save(char* text, const void* field) const {
    WriteArray(text, static_cast<const ArrayField<int32_t>*>(field));
}

/** @ 0x821DC560 | size: 0xEC. Gets the memory in 0x821DC490. */
bool xmlNodeStructCharArray::Load(void* field, const char* text) const {
    auto* const array = static_cast<ArrayField<signed char>*>(field);
    rage_free(array->m_pElements);
    int count = 0;
    xmlReadInt(&text, &count);
    ResetArray(array, count);
    int value = 0;
    for (int i = 0; i < count; ++i) {
        xmlReadInt(&text, &value);
        array->m_pElements[array->m_count++] = static_cast<signed char>(value);
    }
    return true;
}

/** @ 0x821DC650 | size: 0xB4 */
void xmlNodeStructCharArray::Save(char* text, const void* field) const {
    WriteArray(text, static_cast<const ArrayField<signed char>*>(field));
}
