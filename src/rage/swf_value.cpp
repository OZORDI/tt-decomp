/**
 * swf_value.cpp — values of the Flash scripts and the names they are stored under
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>

extern uint32_t HashStringUppercase(const char* text);          // @ 0x8223A868

namespace rage {

// ─── swfSTRING ───────────────────────────────────────────────────────────────

/** swfSTRING::Create @ 0x823FABC0 | size: 0xE8 */
swfSTRING* swfSTRING::Create(const char* text) {
    swfSTRING* first;
    swfSTRING** link = &first;
    // Copies whole pieces, so the last one ends with bytes from behind the text.
    for (int left = static_cast<int>(strlen(text)) + 1; left > 0; left -= kPieceLength) {
        *link = new swfSTRING;
        memcpy((*link)->m_text, text, kPieceLength);
        text += kPieceLength;
        link = &(*link)->m_pNext;
    }
    *link = nullptr;
    return first;
}

/** swfSTRING::Free @ 0x823F8A38 | size: 0x60 */
void swfSTRING::Free() {
    if (m_pNext != nullptr) {
        m_pNext->Free();
    }
    g_pSwfStringPool->Free(this);
}

// ─── swfVALUE ────────────────────────────────────────────────────────────────

/** swfVALUE::ToBool @ 0x823FA420 | size: 0xA8 */
bool swfVALUE::ToBool() const {
    switch (m_type) {
        case SWF_VALUE_BOOL:
            return m_bool;
        case SWF_VALUE_INT:
            return m_int != 0;
        case SWF_VALUE_FLOAT:
            return m_float != 0.0f;
        case SWF_VALUE_OBJECT:
            return m_object != nullptr;
        default:
            return false;
    }
}

/** swfVALUE::IsInteger @ 0x823FA4C8 | size: 0x100 */
bool swfVALUE::IsInteger() const {
    char buffer[kSwfStringBufferSize];
    const char* text;
    if (m_type == SWF_VALUE_STRING_PIECES) {
        text = m_pieces != nullptr ? m_pieces->CopyTo(buffer) : nullptr;
    } else if (m_type == SWF_VALUE_STRING) {
        text = m_string;
    } else {
        return m_type == SWF_VALUE_BOOL || m_type == SWF_VALUE_INT;
    }

    if (text == nullptr) {
        return true;
    }
    const char* digit = strchr(text, '.');
    if (digit == nullptr) {
        return true;
    }
    do {
        ++digit;
    } while (*digit == '0');
    return *digit == '\0';
}

/** swfVALUE::ToInt @ 0x823FA5C8 | size: 0xC0 */
int swfVALUE::ToInt() const {
    switch (m_type) {
        case SWF_VALUE_STRING_PIECES:   // the first piece only
        case SWF_VALUE_STRING:
            return atoi(m_string);
        case SWF_VALUE_BOOL:
            return m_bool;
        case SWF_VALUE_INT:
            return m_int;
        case SWF_VALUE_FLOAT:
            return static_cast<int>(m_float);
        default:
            return 0;
    }
}

/** swfVALUE::ToFloat @ 0x823FA688 | size: 0xE0 */
float swfVALUE::ToFloat() const {
    switch (m_type) {
        case SWF_VALUE_STRING_PIECES:   // the first piece only
        case SWF_VALUE_STRING:
            return static_cast<float>(atof(m_string));
        case SWF_VALUE_BOOL:
            return static_cast<float>(m_bool);
        case SWF_VALUE_INT:
            return static_cast<float>(m_int);
        case SWF_VALUE_FLOAT:
            return m_float;
        default:
            return 0.0f;
    }
}

/** swfVALUE::ToString @ 0x823FA768 | size: 0x1C0 */
const char* swfVALUE::ToString(char* buffer, int bufferSize) const {
    switch (m_type) {
        case SWF_VALUE_STRING_PIECES:
            return m_pieces != nullptr ? m_pieces->CopyTo(buffer) : nullptr;
        case SWF_VALUE_STRING:
            return m_string;
        case SWF_VALUE_BOOL:
            return m_bool ? "true" : "false";
        case SWF_VALUE_INT:
            snprintf(buffer, bufferSize, "%d", m_int);
            return buffer;
        case SWF_VALUE_FLOAT:
            snprintf(buffer, bufferSize, m_float == static_cast<float>(static_cast<int>(m_float)) ? "%0.f" : "%f",
                     m_float);
            return buffer;
        default:
            return nullptr;
    }
}

/** swfVALUE::Equals @ 0x823FA928 | size: 0x278 */
bool swfVALUE::Equals(const swfVALUE& other) const {
    char buffer[kSwfStringBufferSize];
    char otherBuffer[kSwfStringBufferSize];
    switch (m_type) {
        case SWF_VALUE_STRING_PIECES: {
            const char* const otherText = other.ToString(otherBuffer, sizeof(otherBuffer));
            return strcmp(m_pieces != nullptr ? m_pieces->CopyTo(buffer) : nullptr, otherText) == 0;
        }
        case SWF_VALUE_STRING:
            return strcmp(m_string, other.ToString(otherBuffer, sizeof(otherBuffer))) == 0;
        case SWF_VALUE_BOOL:
            return m_bool == other.ToBool();
        case SWF_VALUE_INT:
            return m_int == other.ToInt();
        case SWF_VALUE_FLOAT:
            return m_float == other.ToFloat();
        case SWF_VALUE_OBJECT:
            return m_object == other.ToObject();
        case SWF_VALUE_NATIVE:
            return m_native == other.m_native;
        default:
            return false;
    }
}

/** swfVALUE::ToObject @ 0x823FABA0 | size: 0x20 */
swfBASE* swfVALUE::ToObject() const {
    return m_type == SWF_VALUE_OBJECT ? m_object : nullptr;
}

// ─── swfSYMTAB ───────────────────────────────────────────────────────────────

/** Names that are looked up often. New symbols with these names go first. @ 0x825C2D30 */
static const char* const s_frequentNames[] = {
    "_global", "i", "j", "k", "x", "y", "z", "f", "Array", "0", "1", "2", "3",
};
constexpr int kFrequentNameCount = sizeof(s_frequentNames) / sizeof(s_frequentNames[0]);

static uint32_t s_frequentNameHashes[kFrequentNameCount];       // @ 0x82604CE8
static bool s_bFrequentNamesHashed = false;                     // @ 0x826066C8

swfSYMTAB::Symbol::Symbol(const char* name, const swfVALUE& value)
    : m_name(name), m_value(value), m_pNext(nullptr), m_hash(HashStringUppercase(name)) {}

static bool IsFrequentName(uint32_t hash) {
    if (!s_bFrequentNamesHashed) {
        for (int i = 0; i < kFrequentNameCount; ++i) {
            s_frequentNameHashes[i] = HashStringUppercase(s_frequentNames[i]);
        }
        s_bFrequentNamesHashed = true;
    }
    for (int i = 0; i < kFrequentNameCount; ++i) {
        if (hash == s_frequentNameHashes[i]) {
            return true;
        }
    }
    return false;
}

/** swfSYMTAB::Insert @ 0x823FB258 | size: 0x160 */
void swfSYMTAB::Insert(const char* name, const swfVALUE& value) {
    if (swfVALUE* const existing = Find(name)) {
        *existing = value;
        return;
    }

    Symbol* const symbol = new Symbol(name, value);
    if (m_pFirst == nullptr) {
        m_pLast = symbol;
        m_pFirst = symbol;
    } else if (IsFrequentName(symbol->m_hash)) {
        symbol->m_pNext = m_pFirst;
        m_pFirst = symbol;
    } else {
        m_pLast->m_pNext = symbol;
        m_pLast = symbol;
    }
}

/** swfSYMTAB::Find @ 0x823FB3B8 | size: 0x68 */
swfVALUE* swfSYMTAB::Find(const char* name) const {
    Symbol* symbol = m_pFirst;
    const uint32_t hash = HashStringUppercase(name);
    for (; symbol != nullptr; symbol = symbol->m_pNext) {
        if (symbol->m_hash == hash) {
            return &symbol->m_value;
        }
    }
    return nullptr;
}

/** swfSYMTAB::Delete @ 0x823FB420 | size: 0xD0 */
void swfSYMTAB::Delete(const char* name) {
    Symbol** previousLink = &m_pFirst;
    for (Symbol** link = &m_pFirst; *link != nullptr; link = &(*link)->m_pNext) {
        Symbol* const symbol = *link;
        if (symbol->m_name == name || strcasecmp(symbol->m_name, name) == 0) {
            if (symbol == m_pLast) {
                m_pLast = *previousLink;
            }
            *link = symbol->m_pNext;
            delete symbol;
            return;
        }
        previousLink = link;
    }
    rage_debugLog("SYMTAB::Delete(%s) failed", name);
}

/** swfSYMTAB::GetByIndex @ 0x823FB4F0 | size: 0x80 */
bool swfSYMTAB::GetByIndex(int index, char* name, swfVALUE* value) const {
    const Symbol* symbol = m_pFirst;
    for (int i = 0; symbol != nullptr && i < index; ++i) {
        symbol = symbol->m_pNext;
    }
    if (symbol == nullptr) {
        return false;
    }
    strcpy(name, symbol->m_name);
    *value = symbol->m_value;
    return true;
}

/** swfSYMTAB::Mark @ 0x823FECA8 | size: 0x68 */
void swfSYMTAB::Mark() {
    for (Symbol* symbol = m_pFirst; symbol != nullptr; symbol = symbol->m_pNext) {
        if (symbol->m_value.m_type == SWF_VALUE_STRING_PIECES) {
            symbol->m_value.m_pieces->Mark();
        }
    }
}

}  // namespace rage
