/**
 * gd_pattern_set.cpp — Named event patterns that select a replay camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_pattern_set.hpp"

#include <cstring>

#include "game/misc/cm_factory_support.hpp"

extern "C" void rage_free(void* ptr);         // @ 0x820C00C0

extern float g_cameraCounterLimit;           // @ 0x825C5EBC
extern float g_cameraTimeLimit;              // @ 0x825C5EC0

// Adds a pointer to an array of them. The second argument is not used. @ 0x822665C0
extern "C" void* atFreeList_Alloc(void* pArray, int growBy);

/** gdPatternSet::ConditionArray::Append @ 0x8220B9B0 | size: 0x170 */
gdPatternCondition* gdPatternSet::ConditionArray::Append() {
    if (m_count == m_capacity) {
        m_capacity = static_cast<uint16_t>(m_capacity + 16);
        // The original leaves the second and last words of each callback as they are.
        gdPatternCondition* const pGrown = new gdPatternCondition[m_capacity]();
        for (int i = 0; i < m_count; ++i) {
            pGrown[i] = m_pItems[i];
        }
        delete[] m_pItems;
        m_pItems = pGrown;
    }
    return &m_pItems[m_count++];
}

/** gdPatternSet::AddCondition @ 0x821F99D0 | size: 0x58 */
void gdPatternSet::AddCondition(gdPatternCondition condition) {
    *m_conditions.Append() = condition;
}

/** gdPatternSet::Test @ 0x821F9A28 | size: 0x2B0 */
bool gdPatternSet::Test(EventQuery* pQuery, gdTimeline* pTimeline) const {
    g_cameraTimeLimit = pQuery->time;
    g_cameraCounterLimit = GetOffset();
    pQuery->time += GetOffset();

    // Without conditions nothing is met.
    bool isMet = false;
    for (int i = 0; i < m_conditions.m_count; ++i) {
        isMet = m_conditions.m_pItems[i].m_pCondition(pQuery, pTimeline, m_param, m_tolerance);
        if (isMet != m_needsAll) {
            break;
        }
    }

    pQuery->time -= GetOffset();
    g_cameraCounterLimit = kNoOffset;
    g_cameraTimeLimit = kNoOffset;
    return isMet;
}

/** gdPatternBank::~gdPatternBank @ 0x821F9CD8 | size: 0x110 */
gdPatternBank::~gdPatternBank() {
    for (int i = 0; i < m_setCount; ++i) {
        delete m_ppSets[i];
    }
    rage_free(m_ppSets);
}

/** gdPatternBank::AddPatternSet @ 0x821F9DE8 | size: 0xC0 */
gdPatternSet* gdPatternBank::AddPatternSet(const char* pName, float /*unused*/, bool needsAll,
                                           gdPatternSet::ViewEvent viewEvent) {
    void* const pMemory = cmOperatorCtor_Allocate(sizeof(gdPatternSet));
    gdPatternSet* const pSet = pMemory != nullptr ? new (pMemory) gdPatternSet(pName, needsAll, viewEvent) : nullptr;
    *static_cast<gdPatternSet**>(atFreeList_Alloc(&m_ppSets, 16)) = pSet;
    return pSet;
}

// The function that does nothing is shared with the debug output. @ 0x8240E6D0
static void DoNothing() {}

/** Calls the function of a callback object. @ 0x821E7BC0 | size: 0x10 */
static void InvokeCallback(gdPatternCallback* pCallback) { pCallback->m_pfnFunction(); }

/** MakePatternCondition @ 0x821F3498 | size: 0x68 */
gdPatternCondition MakePatternCondition(CameraConditionFn* pCondition) {
    // m_unk04 of the callback is not initialised in the original.
    return {pCondition, DoNothing, {DoNothing, 0, 0, InvokeCallback}};
}

/** gdPatternBank::Find @ 0x8220B928 | size: 0x88 */
gdPatternSet* gdPatternBank::Find(const char* pName) const {
    for (int i = 0; i < m_setCount; ++i) {
        if (std::strcmp(pName, m_ppSets[i]->m_pName) == 0) {
            m_ppSets[i]->m_offset = gdPatternSet::kNoOffset;
            return m_ppSets[i];
        }
    }
    return nullptr;
}
