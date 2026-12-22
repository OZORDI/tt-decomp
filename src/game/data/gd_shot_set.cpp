/**
 * gd_shot_set.cpp — sets of camera shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "gd_shot_data.hpp"

extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game
extern "C" void rage_free(void* ptr);                   // @ 0x820C00C0
extern int WrapInclusive(int value, int low, int high); // @ 0x820DC4E8

extern void* g_pShotDataMgr;    // @ 0x8271A314  gdShotListsView

namespace {

enum : uint32_t {
    TYPE_SHOT_NAME = 0x825C7518,
    TYPE_SHOT_SET = 0x825C751C,
};

const gdShotListsView* GetShotLists() {
    return static_cast<const gdShotListsView*>(g_pShotDataMgr);
}

int32_t FindByName(gdNamedShot* const* entries, uint16_t count, const char* name) {
    for (int32_t i = 0; i < count; ++i) {
        if (strcmp(name, entries[i]->m_pName) == 0) {
            return i;
        }
    }
    return -1;
}

}  // namespace

/** @ 0x821DDAF0 | size: 0x80 — the index of the shot with this name, or -1. */
int32_t FindShot(const gdShotListsView* lists, const char* name) {
    return FindByName(lists->m_ppShots, lists->m_shotCount, name);
}

/** @ 0x821DDB70 | size: 0x80 — the index of the shot set with this name, or -1. */
int32_t FindShotSet(const gdShotListsView* lists, const char* name) {
    return FindByName(lists->m_ppShotSets, lists->m_shotSetCount, name);
}

// ── gdShotName ──────────────────────────────────────────────────

/** gdShotName::~gdShotName @ 0x821DCD20 | size: 0x68 */
gdShotName::~gdShotName() {
    rage_free(m_pName);
}

/** gdShotName::IsType @ 0x821DCD88 | size: 0x48 */
bool gdShotName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SHOT_NAME);
}

/** gdShotName::RegisterFields @ 0x821DCE60 | size: 0x1C */
void gdShotName::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
}

/** gdShotName::GetTypeName @ 0x821DCDD0 | size: 0xC */
const char* gdShotName::GetTypeName() const {
    return "gdShotName";
}

// ── gdShotSet ───────────────────────────────────────────────────

/** gdShotSet::~gdShotSet @ 0x821DCED0 | size: 0x6C (scalar deleting wrapper at 0x821DCE80) */
gdShotSet::~gdShotSet() {
    if (m_shotIndexCapacity != 0) {
        delete[] m_pShotIndices;
    }
    if (m_shotNameCapacity != 0) {
        delete[] m_ppShotNames;
    }
    rage_free(m_pName);
}

/** gdShotSet::PostLoadChildren @ 0x821DD0A0 | size: 0x134 */
void gdShotSet::PostLoadChildren() {
    uint16_t count = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_SHOT_NAME)) {
            ++count;
        } else {
            rage_debugLog("unknown node type found in %s node: %s", GetName(), child->GetName());
        }
    }

    // The original does not reset the count of the list here.
    m_ppShotNames = count != 0 ? new gdShotName*[count] : nullptr;
    m_shotNameCapacity = count;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(TYPE_SHOT_NAME)) {
            m_ppShotNames[m_shotNameCount++] = static_cast<gdShotName*>(child);
        }
    }
}

/** gdShotSet::IsType @ 0x821DCF40 | size: 0x48 */
bool gdShotSet::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, TYPE_SHOT_SET);
}

/** gdShotSet::RegisterFields @ 0x821DD038 | size: 0x64 */
void gdShotSet::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CanUserCycle", &m_bCanUserCycle, &g_boolFieldType, 0);
}

/** gdShotSet::GetTypeName @ 0x821DCF88 | size: 0xC */
const char* gdShotSet::GetTypeName() const {
    return "gdShotSet";
}

/** gdShotSet::GetShotCount @ 0x821DD1D8 | size: 0x8 */
int32_t gdShotSet::GetShotCount() const {
    return m_shotNameCount;
}

/** gdShotSet::GetShot @ 0x821DD1E0 | size: 0x34 — null if there is no shot with the name in the set. */
gdNamedShot* gdShotSet::GetShot(int32_t position) const {
    const int32_t index = m_pShotIndices[position];
    return index != -1 ? GetShotLists()->m_ppShots[index] : nullptr;
}

/** gdShotSet::GetShotIndex @ 0x821DD218 | size: 0x10 */
int32_t gdShotSet::GetShotIndex(int32_t position) const {
    return m_pShotIndices[position];
}

/** gdShotSet::GetShotName @ 0x821DD228 | size: 0x40 */
const char* gdShotSet::GetShotName(int32_t position) const {
    const int32_t index = m_pShotIndices[position];
    return index != -1 ? GetShotLists()->m_ppShots[index]->m_pName : m_ppShotNames[position]->m_pName;
}

/** gdShotSet::GetCurrentShotIndex @ 0x821DD268 | size: 0x14 */
int32_t gdShotSet::GetCurrentShotIndex() const {
    return GetShotIndex(m_current);
}

/** gdShotSet::GetCurrentShotName @ 0x821DD280 | size: 0x14 */
const char* gdShotSet::GetCurrentShotName() const {
    return GetShotName(m_current);
}

/** gdShotSet::SetCurrent @ 0x821DD318 | size: 0x8 */
void gdShotSet::SetCurrent(int32_t position) {
    m_current = position;
}

/** gdShotSet::FindShots @ 0x821DD320 | size: 0xA8 — looks up every shot of the set by name. */
void gdShotSet::FindShots() {
    const uint16_t count = m_shotNameCount;
    m_pShotIndices = count != 0 ? new int32_t[count] : nullptr;
    m_shotIndexCapacity = count;

    for (int32_t i = 0; i < count; ++i) {
        m_pShotIndices[m_shotIndexCount++] = FindShot(GetShotLists(), m_ppShotNames[i]->m_pName);
        if (m_pShotIndices[i] == -1) {
            rage_debugLog("shot in shot set not found: %s", m_ppShotNames[i]->m_pName);
        }
    }
}

/** gdShotSet::SelectNext @ 0x821DD3C8 | size: 0x60 — false if the player may not change the shot. */
bool gdShotSet::SelectNext() {
    if (m_bCanUserCycle) {
        m_current = WrapInclusive(m_current + 1, 0, m_shotIndexCount - 1);
    }
    return m_bCanUserCycle != 0;
}
