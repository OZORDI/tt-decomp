/**
 * txt_string_table.cpp — the translated texts, by the hash of their ids
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/string_table.hpp"

#include <cstring>

#include "rage/fiAssetManager.hpp"
#include "rage/font_tex.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in the shipped game

rage::txtStringTable g_stringTable;                     // @ 0x82715FA0

namespace rage {

const char* const g_languageCodes[kLanguageCount] = {"en", "es", "fr", "de", "it", "pt", "jp", "ch", "ko", "no"};

namespace {

/** The font of texts that are not in the table. */
const char* s_defaultFont = nullptr;                    // @ 0x826066DC  never set

/** `value` or the next odd prime above it; above 3 only. */
int NextPrime(int value) {
    if (value % 2 == 0) {
        ++value;
    }
    for (int divisor = 3; divisor <= value / 2; divisor += 2) {
        if (value % divisor == 0) {
            value += 2;
            divisor = 1;
        }
    }
    return value;
}

}  // namespace

// ── txtStringData ───────────────────────────────────────────────────────────

txtStringData::~txtStringData() {
    delete[] m_text;
    if ((m_font & 1) != 0) {
        operator delete(reinterpret_cast<void*>(m_font & ~uintptr_t{1}));
    } else if (m_font != 0) {
        txtFreeFontTex(reinterpret_cast<txtFontTex*>(m_font));
    }
}

/**
 * txtStringData::Load @ 0x824089F0 | size: 0x138
 *
 * The name of the font is read and not used.
 */
bool txtStringData::Load(fiStreamBuf* stream) {
    fiStreamBuf_ReadInts(stream, &m_hash, 1);
    fiStreamBuf_ReadShorts(stream, &m_flags, 1);

    uint32_t fontNameLength = 0;
    fiStreamBuf_ReadInts(stream, &fontNameLength, 1);
    if (fontNameLength != 0) {
        char* const fontName = static_cast<char*>(__builtin_alloca(fontNameLength + 1));
        fiStreamBuf_Read(stream, fontName, static_cast<int32_t>(fontNameLength));
        fontName[fontNameLength] = '\0';
    }

    uint32_t textLength = 0;        // with the 0 at the end
    fiStreamBuf_ReadInts(stream, &textLength, 1);
    uint16_t* const text = static_cast<uint16_t*>(__builtin_alloca((textLength + 1) * sizeof(uint16_t)));
    fiStreamBuf_ReadShorts(stream, text, static_cast<int32_t>(textLength));

    fiStreamBuf_ReadInts(stream, reinterpret_cast<uint32_t*>(&m_scaleX), 2);
    fiStreamBuf_Read(stream, &m_reservedAfterScale, 1);
    fiStreamBuf_Read(stream, &m_reservedBeforeFlags, 1);
    if (m_flags == 0) {
        return false;
    }
    m_text = DuplicateWideText(text);
    return true;
}

/** DuplicateWideText @ 0x82427E50 | size: 0x70 */
uint16_t* DuplicateWideText(const uint16_t* text) {
    if (text == nullptr) {
        return nullptr;
    }
    size_t length = 0;
    while (text[length] != 0) {     // a function of the C library, @ 0x82433748
        ++length;
    }
    uint16_t* const copy = new uint16_t[length + 1];
    memcpy(copy, text, (length + 1) * sizeof(uint16_t));
    return copy;
}

// ── txtHashTable ────────────────────────────────────────────────────────────

/** txtHashTable::txtHashTable @ 0x8240A2C8 | size: 0x108 */
txtHashTable::txtHashTable(int slotCount) : m_slotCount(NextPrime(slotCount)) {
    m_slots = new Entry*[static_cast<uint32_t>(m_slotCount)];
    for (int i = 0; i < m_slotCount; ++i) {
        m_slots[i] = nullptr;
    }
}

/** txtHashTable::~txtHashTable @ 0x8240A3D0 | size: 0xC8 */
txtHashTable::~txtHashTable() {
    int entryCount = 0;
    for (int i = 0; i < m_slotCount; ++i) {
        for (const Entry* entry = m_slots[i]; entry != nullptr; entry = entry->m_next) {
            ++entryCount;
        }
    }
    if (entryCount != 0) {
        for (int i = 0; i < m_slotCount; ++i) {
            while (Entry* const entry = m_slots[i]) {
                Entry* const next = entry->m_next;
                delete entry;
                m_slots[i] = next;
            }
        }
    }
    delete[] m_slots;
}

/** txtHashTable::Insert @ 0x8240A498 | size: 0xD8 */
bool txtHashTable::Insert(uint32_t hash, txtStringData* data) {
    Entry*& slot = m_slots[hash % static_cast<uint32_t>(m_slotCount)];
    for (const Entry* entry = slot; entry != nullptr; entry = entry->m_next) {
        if (entry->m_hash == hash) {
            return false;
        }
    }
    slot = new Entry{hash, data, slot};
    ++m_entryCount;
    return true;
}

txtStringData* txtHashTable::Find(uint32_t hash) const {
    for (const Entry* entry = m_slots[hash % static_cast<uint32_t>(m_slotCount)]; entry != nullptr;
         entry = entry->m_next) {
        if (entry->m_hash == hash) {
            return entry->m_data;
        }
    }
    return nullptr;
}

/** txtHashTable::DeleteAll @ 0x82408858 | size: 0x198 */
void txtHashTable::DeleteAll() {
    for (int i = 0; i < m_slotCount; ++i) {
        while (m_slots[i] != nullptr) {
            Entry* const next = m_slots[i]->m_next;
            delete m_slots[i]->m_data;
            delete m_slots[i];
            m_slots[i] = next;
        }
    }
}

// ── txtStringTable ──────────────────────────────────────────────────────────

/** txtStringTable::Kill @ 0x82408B28 | size: 0x100 */
void txtStringTable::Kill() {
    g_stringTable.m_table->DeleteAll();
    delete g_stringTable.m_table;
    g_stringTable.m_table = nullptr;

    for (int i = 0; i < g_stringTable.m_objectCount; ++i) {
        operator delete(g_stringTable.m_ppObjects[i]);
    }
    delete[] g_stringTable.m_ppObjects;
    g_stringTable.m_objectCount = 0;
    g_stringTable.m_ppObjects = nullptr;
}

/**
 * txtStringTable::Load @ 0x82408C28 | size: 0x2E0
 *
 * The file begins with the positions of the languages. The compiler gave the original the
 * name "global" of its only caller as a constant.
 */
bool txtStringTable::Load(const char* name, int language) {
    constexpr int kSlotCount = 100;
    g_stringTable.m_table = new txtHashTable(kSlotCount);

    fiStreamBuf* stream = fiStreamBuf_OpenAll(&g_assetManager, name, "strtbl", 0, true);
    if (stream == nullptr) {
        return false;
    }
    stream = fiStream_LoadIntoMemory(stream);

    uint32_t languageCount = 0;
    fiStreamBuf_ReadInts(stream, &languageCount, 1);
    int32_t start = 0;
    for (int i = 0; i < static_cast<int32_t>(languageCount); ++i) {
        uint32_t position;
        fiStreamBuf_ReadInts(stream, &position, 1);
        if (i == language) {
            start = static_cast<int32_t>(position);
        }
    }
    uint32_t unused;
    fiStreamBuf_ReadInts(stream, &unused, 1);
    if (start == 0) {
        rage_DebugLog("No data for language %d", language);
        fiStreamBuf_Close(stream);
        return false;
    }
    fiStreamBuf_Reset(stream, start);

    uint32_t textCount = 0;
    fiStreamBuf_ReadInts(stream, &textCount, 1);
    for (int i = 0; i < static_cast<int32_t>(textCount); ++i) {
        txtStringData data;
        if (data.Load(stream)) {
            txtStringData* const copy = new txtStringData;
            *copy = data;
            g_stringTable.m_table->Insert(copy->m_hash, copy);
        }
        // The copy owns them now.
        data.m_font = 0;
        data.m_text = nullptr;
    }
    fiStreamBuf_Close(stream);

    if (textCount == 0) {
        rage_DebugLog("No translations available for %s", g_languageCodes[language]);
        return false;
    }
    return true;
}

/** txtStringTable::Get @ 0x82408F08 | size: 0x1C8 */
txtStringData* txtStringTable::Get(const char* stringId) {
    if (g_stringTable.m_table == nullptr) {
        rage_DebugLog("Must call STRINGTABLE.Init() or STRINGTABLE.Load() before txtStringTable::Get()");
        return nullptr;
    }
    if (txtStringData* const data = g_stringTable.m_table->Find(Hash(stringId))) {
        return data;
    }
    rage_DebugLog("String '%s' not in stringtable (creating temporary entry).", stringId);

    uint16_t* text = nullptr;
    if (stringId != nullptr) {
        const int length = static_cast<int>(strlen(stringId)) + 1;
        text = static_cast<uint16_t*>(__builtin_alloca(static_cast<size_t>(length) * sizeof(uint16_t)));
        for (int i = 0; i < length; ++i) {
            text[i] = static_cast<uint8_t>(stringId[i]);
        }
    }

    txtStringData* const data = new txtStringData;
    data->m_text = DuplicateWideText(text);
    data->m_hash = Hash(stringId);
    if (s_defaultFont != nullptr) {
        data->m_font = reinterpret_cast<uintptr_t>(txtGetFontTex(s_defaultFont));
    }
    g_stringTable.m_table->Insert(data->m_hash, data);
    return data;
}

/** txtStringTable::Hash @ 0x824090D0 | size: 0x54 — ELF hash over signed characters. */
uint32_t txtStringTable::Hash(const char* stringId) {
    uint32_t hash = 0;
    for (; *stringId != '\0'; ++stringId) {
        hash = (hash << 4) + static_cast<uint32_t>(static_cast<signed char>(*stringId));
        if (const uint32_t top = hash & 0xF0000000) {
            hash ^= top ^ (top >> 24);
        }
    }
    return hash;
}

}  // namespace rage
