/**
 * gd_shot_set.cpp — sets of camera shots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "gd_shot_data.hpp"

extern void rage_debugLog(const void* fmt, ...);        // @ 0x8240E6D0, no-op in the shipped game
extern int WrapInclusive(int value, int low, int high); // @ 0x820DC4E8

extern void* g_pShotDataMgr;    // @ 0x8271A314  gdShotDataMgr

static const gdShotDataMgr* GetShotData() {
    return static_cast<const gdShotDataMgr*>(g_pShotDataMgr);
}

// ── gdShotName ──────────────────────────────────────────────────

/** gdShotName::~gdShotName @ 0x821DCD20 | size: 0x68 */
gdShotName::~gdShotName() {
    rage_free(m_pName);
}

/** gdShotName::IsType @ 0x821DCD88 | size: 0x48 */
bool gdShotName::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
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
    rage_free(m_pName);
}

/** gdShotSet::PostLoadChildren @ 0x821DD0A0 | size: 0x134 */
void gdShotSet::PostLoadChildren() {
    uint16_t count = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdShotName::kTypeId)) {
            ++count;
        } else {
            rage_debugLog("unknown node type found in %s node: %s", GetName(), child->GetName());
        }
    }

    m_shotNames.Allocate(count);
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdShotName::kTypeId)) {
            m_shotNames.Append(static_cast<gdShotName*>(child));
        }
    }
}

/** gdShotSet::IsType @ 0x821DCF40 | size: 0x48 */
bool gdShotSet::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeId);
}

/** gdShotSet::RegisterFields @ 0x821DD038 | size: 0x64 */
void gdShotSet::RegisterFields() {
    RegisterSerializedField(this, "Name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "CanUserCycle", &m_canUserCycle, &g_boolFieldType, 0);
}

/** gdShotSet::GetTypeName @ 0x821DCF88 | size: 0xC */
const char* gdShotSet::GetTypeName() const {
    return "gdShotSet";
}

/** gdShotSet::GetShotCount @ 0x821DD1D8 | size: 0x8 */
int32_t gdShotSet::GetShotCount() const {
    return m_shotNames.m_count;
}

/** gdShotSet::GetShot @ 0x821DD1E0 | size: 0x34 — null if there is no shot with the name in the set. */
gdShotData* gdShotSet::GetShot(int32_t position) const {
    const int32_t index = m_shotIndices[position];
    return index != -1 ? GetShotData()->m_shots[index] : nullptr;
}

/** gdShotSet::GetShotIndex @ 0x821DD218 | size: 0x10 */
int32_t gdShotSet::GetShotIndex(int32_t position) const {
    return m_shotIndices[position];
}

/** gdShotSet::GetShotName @ 0x821DD228 | size: 0x40 */
const char* gdShotSet::GetShotName(int32_t position) const {
    const int32_t index = m_shotIndices[position];
    return index != -1 ? GetShotData()->m_shots[index]->m_pName : m_shotNames[position]->m_pName;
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
    const uint16_t count = m_shotNames.m_count;
    m_shotIndices.Allocate(count);

    for (int32_t i = 0; i < count; ++i) {
        m_shotIndices.Append(GetShotData()->FindShot(m_shotNames[i]->m_pName));
        if (m_shotIndices[i] == -1) {
            rage_debugLog("shot in shot set not found: %s", m_shotNames[i]->m_pName);
        }
    }
}

/** gdShotSet::SelectNext @ 0x821DD3C8 | size: 0x60 — false if the player may not change the shot. */
bool gdShotSet::SelectNext() {
    if (m_canUserCycle) {
        m_current = WrapInclusive(m_current + 1, 0, m_shotIndices.m_count - 1);
    }
    return m_canUserCycle;
}

/** gdShotSet::FindPosition @ 0x821DD298 | size: 0x80 */
int32_t gdShotSet::FindPosition(const char* pShotName) const {
    for (int32_t i = 0; i < m_shotNames.m_count; ++i) {
        if (strcmp(pShotName, m_shotNames[i]->m_pName) == 0) {
            return i;
        }
    }
    return -1;
}

// ── gdShotMultiSet ──────────────────────────────────────────────

/** gdShotMultiSet::PostLoadChildren @ 0x821DD5C0 | size: 0x190 */
void gdShotMultiSet::PostLoadChildren() {
    int count = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(gdShotSet::kTypeId)) {
            ++count;
        } else {
            const char* const pChildName = child->GetName();
            rage_debugLog("unknown node type found in %s node: %s", GetName(), pChildName);
        }
    }
    if (count == 0) {
        rage_debugLog("no subsets found in shot set %s", m_pName);
    } else {
        m_currentSet = 0;
    }

    m_sets.Allocate(count);
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (!child->IsType(gdShotSet::kTypeId)) {
            continue;
        }
        gdShotSet* const pSet = static_cast<gdShotSet*>(child);
        if (m_shotCount == -1 || pSet->GetShotCount() <= m_shotCount) {
            m_shotCount = pSet->GetShotCount();
            if (m_shotCount == 0) {
                rage_debugLog("minimum number of shots in multi set %s is 0!", m_pName);
            }
        }
        m_sets.Append(pSet);
    }
}

/** gdShotMultiSet::IsType @ 0x821DD4A0 | size: 0x58 */
bool gdShotMultiSet::IsType(uint32_t typeId) const {
    return typeId == kTypeId || gdShotSet::IsType(typeId);
}

/** gdShotMultiSet::GetTypeName @ 0x821DD4F8 | size: 0xC */
const char* gdShotMultiSet::GetTypeName() const {
    return "gdShotMultiSet";
}

/** gdShotMultiSet::GetShot @ 0x821DD750 | size: 0x20 */
gdShotData* gdShotMultiSet::GetShot(int32_t position) const {
    return m_sets[m_currentSet]->GetShot(position);
}

/** gdShotMultiSet::GetShotIndex @ 0x821DD770 | size: 0x20 */
int32_t gdShotMultiSet::GetShotIndex(int32_t position) const {
    return m_sets[m_currentSet]->GetShotIndex(position);
}

/** gdShotMultiSet::GetShotName @ 0x821DD790 | size: 0x20 */
const char* gdShotMultiSet::GetShotName(int32_t position) const {
    return m_sets[m_currentSet]->GetShotName(position);
}

/** gdShotMultiSet::GetCurrentShotIndex @ 0x821DD7B0 | size: 0x20 */
int32_t gdShotMultiSet::GetCurrentShotIndex() const {
    return m_sets[m_currentSet]->GetCurrentShotIndex();
}

/** gdShotMultiSet::GetCurrentShotName @ 0x821DD7D0 | size: 0x20 */
const char* gdShotMultiSet::GetCurrentShotName() const {
    return m_sets[m_currentSet]->GetCurrentShotName();
}

/** gdShotMultiSet::SetCurrent @ 0x821DD7F0 | size: 0x5C */
void gdShotMultiSet::SetCurrent(int32_t position) {
    const int count = m_sets.m_count;
    m_current = position;
    for (int i = 0; i < count; ++i) {
        m_sets[i]->SetCurrent(position);
    }
}

/** gdShotMultiSet::FindShots @ 0x821DD850 | size: 0x50 */
void gdShotMultiSet::FindShots() {
    const int count = m_sets.m_count;
    for (int i = 0; i < count; ++i) {
        m_sets[i]->FindShots();
    }
}

/** gdShotMultiSet::SelectNext @ 0x821DD8A0 | size: 0x68 */
bool gdShotMultiSet::SelectNext() {
    if (m_canUserCycle) {
        SetCurrent(WrapInclusive(m_current + 1, 0, m_shotCount - 1));
    }
    return m_canUserCycle;
}
