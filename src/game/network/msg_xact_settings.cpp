/**
 * msg_xact_settings.cpp — the virtual functions with which GlobalSettings reads the settings file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The functions call each other through the virtual table, as the original does.
 */
#include "msg_xact.hpp"

namespace xact {
namespace {

constexpr uint32_t kSlotGetCategory          = 0x04;
constexpr uint32_t kSlotGetHeader            = 0x2C;
constexpr uint32_t kSlotGetCategoryHashTable = 0x30;
constexpr uint32_t kSlotGetVariableHashTable = 0x3C;

constexpr uint32_t kVtableListNode = 0x82003DC8;
constexpr uint32_t kVtableVariable = 0x82003E54;

constexpr uint32_t kMemTagVariables = 0x20840051;  // an array of variables
constexpr uint32_t kMemTagVariable  = 0x20848026;

const GlobalSettingsHeader* Header(GlobalSettings* settings) {
    return CallSlot<const GlobalSettingsHeader*>(settings, kSlotGetHeader);
}

const CategoryData* Category(GlobalSettings* settings, uint16_t category) {
    return CallSlot<const CategoryData*>(settings, kSlotGetCategory, category);
}

// A table of the file whose offset is in the header.
template <typename T>
const T* Table(GlobalSettings* settings, uint32_t GlobalSettingsHeader::*pOffset) {
    const auto* const start = reinterpret_cast<const uint8_t*>(Header(settings));
    return reinterpret_cast<const T*>(start + Header(settings)->*pOffset);
}

// The entries follow the hash table.
uint16_t IndexOf(const NameEntry* entry, const uint16_t* hashTable, uint16_t hashSize) {
    const auto offset = ToGuest(entry) - ToGuest(hashTable) - hashSize * static_cast<uint32_t>(sizeof(uint16_t));
    return static_cast<uint16_t>(offset / sizeof(NameEntry));
}

}  // namespace

/** GlobalSettings::GetHeader @ 0x8244B380 | size: 0x8 (was ph_vt3DB0_53_GetField132) */
const GlobalSettingsHeader* GlobalSettings::GetHeader() {
    return m_pHeader;
}

/** GlobalSettings::GetAt @ 0x8244B7A0 | size: 0x3C (was ph_vt3DB0_45_GetOffsetPtr) — used for texts and curves. */
const void* GlobalSettings::GetAt(uint32_t offset) {
    return reinterpret_cast<const uint8_t*>(Header(this)) + offset;
}

// ── categories ──────────────────────────────────────────────────────────────

/** GlobalSettings::GetCategory @ 0x8244B508 | size: 0x60 */
const CategoryData* GlobalSettings::GetCategory(uint16_t category) {
    return Table<CategoryData>(this, &GlobalSettingsHeader::m_categoriesOffset) + category;
}

/** GlobalSettings::GetCategoryLimit @ 0x8244B5C0 | size: 0x30 (was ph_vt3DB0_46_GetBoundType) */
uint8_t GlobalSettings::GetCategoryLimit(uint16_t category) {
    return Category(this, category)->m_limit.m_limit;
}

/** GlobalSettings::GetLimitBehavior @ 0x8244B5F0 | size: 0x34 (was ph_vt3DB0_47_GetBoundFlags3) */
uint8_t GlobalSettings::GetLimitBehavior(uint16_t category) {
    return static_cast<uint8_t>(Category(this, category)->m_limit.Behavior());
}

/** GlobalSettings::GetParentCategory @ 0x8244B628 | size: 0x30 (was ph_vt3DB0_48_GetBoundMaterial) */
uint16_t GlobalSettings::GetParentCategory(uint16_t category) {
    return Category(this, category)->m_parentCategory;
}

/** GlobalSettings::GetCategoryFileVolume @ 0x8244B658 | size: 0x30 (was ph_vt3DB0_49_GetBoundIndex) */
uint8_t GlobalSettings::GetCategoryFileVolume(uint16_t category) {
    return Category(this, category)->m_volume;
}

/**
 * GlobalSettings::IsBackgroundMusic @ 0x8244B758 | size: 0x48
 * Named by its use: the voices of such a category get the second voice category of the sound
 * library (0x8244C4D0), and in the game's settings file only the music categories have the flag.
 */
bool GlobalSettings::IsBackgroundMusic(uint16_t category) {
    return (Category(this, category)->m_flags & 1) != 0;
}

/** GlobalSettings::GetCategoryHashTable @ 0x8244B388 | size: 0x5C */
const uint16_t* GlobalSettings::GetCategoryHashTable() {
    return Table<uint16_t>(this, &GlobalSettingsHeader::m_categoryHashOffset);
}

/** GlobalSettings::GetCategoryNameEntry @ 0x8244B3E8 | size: 0x60 */
const NameEntry* GlobalSettings::GetCategoryNameEntry(uint16_t index) {
    return Table<NameEntry>(this, &GlobalSettingsHeader::m_categoryNamesOffset) + index;
}

/** GlobalSettings::GetCategoryIndex @ 0x8244B688 | size: 0x68 */
uint16_t GlobalSettings::GetCategoryIndex(const NameEntry* entry) {
    const auto* const hashTable = CallSlot<const uint16_t*>(this, kSlotGetCategoryHashTable);
    return IndexOf(entry, hashTable, Header(this)->m_categoryHashSize);
}

// ── variables ───────────────────────────────────────────────────────────────

/** GlobalSettings::GetVariableData @ 0x8244B568 | size: 0x58 */
const VariableData* GlobalSettings::GetVariableData(uint16_t index) {
    return Table<VariableData>(this, &GlobalSettingsHeader::m_variablesOffset) + index;
}

/** GlobalSettings::GetVariableHashTable @ 0x8244B448 | size: 0x5C */
const uint16_t* GlobalSettings::GetVariableHashTable() {
    return Table<uint16_t>(this, &GlobalSettingsHeader::m_variableHashOffset);
}

/** GlobalSettings::GetVariableNameEntry @ 0x8244B4A8 | size: 0x60 */
const NameEntry* GlobalSettings::GetVariableNameEntry(uint16_t index) {
    return Table<NameEntry>(this, &GlobalSettingsHeader::m_variableNamesOffset) + index;
}

/** GlobalSettings::GetVariableIndex @ 0x8244B6F0 | size: 0x68 */
uint16_t GlobalSettings::GetVariableIndex(const NameEntry* entry) {
    const auto* const hashTable = CallSlot<const uint16_t*>(this, kSlotGetVariableHashTable);
    return IndexOf(entry, hashTable, Header(this)->m_nameHashSize);
}

/** Variable::Destroy @ 0x8244B2A8 | size: 0x84 */
void Variable::Destroy() {
    m_link.m_vtable = kVtableVariable;
    m_observers.Destroy();
    m_link.m_vtable = kVtableListNode;
}

/**
 * DeleteVariable @ 0x8244D0B8 | size: 0xB0
 * Bit 1 of the flags is set for an array of variables; its length is in the word before it.
 */
void* DeleteVariable(Variable* variable, uint32_t flags) {
    if ((flags & 2) != 0) {
        uint32_t* const pCount = reinterpret_cast<uint32_t*>(variable) - 1;
        for (auto i = static_cast<int32_t>(*pCount) - 1; i >= 0; --i) {
            variable[i].Destroy();
        }
        if ((flags & 1) != 0) {
            XMemFree(pCount, kMemTagVariables);
        }
        return pCount;
    }
    variable->Destroy();
    if ((flags & 1) != 0) {
        XMemFree(variable, kMemTagVariable);
    }
    return variable;
}

}  // namespace xact
