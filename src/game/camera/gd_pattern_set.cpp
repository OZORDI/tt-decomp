/**
 * gd_pattern_set.cpp — Named event patterns that select a replay camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_pattern_set.hpp"

#include <cstring>

#include "game/misc/cm_factory_support.hpp"

extern float g_cameraCounterLimit;           // @ 0x825C5EBC
extern float g_cameraTimeLimit;              // @ 0x825C5EC0

static constexpr int kArrayGrowth = 16;

/** gdPatternSet::AddCondition @ 0x821F99D0 | size: 0x58. atArray<gdPatternCondition>::Append is 0x8220B9B0. */
void gdPatternSet::AddCondition(gdPatternCondition condition) {
    m_conditions.Append(kArrayGrowth) = condition;
}

/** gdPatternSet::Test @ 0x821F9A28 | size: 0x2B0 */
bool gdPatternSet::Test(EventQuery* pQuery, gdTimeline* pTimeline) const {
    g_cameraTimeLimit = pQuery->time;
    g_cameraCounterLimit = GetOffset();
    pQuery->time += GetOffset();

    // Without conditions nothing is met.
    bool isMet = false;
    for (int i = 0; i < m_conditions.GetCount(); ++i) {
        isMet = m_conditions[i].m_pCondition(pQuery, pTimeline, m_param, m_tolerance);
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
    for (int i = 0; i < m_sets.GetCount(); ++i) {
        delete m_sets[i];
    }
    m_sets.Reset();
}

/** gdPatternBank::AddPatternSet @ 0x821F9DE8 | size: 0xC0. atArray<gdPatternSet*>::Append is 0x822665C0. */
gdPatternSet* gdPatternBank::AddPatternSet(const char* pName, float /*unused*/, bool needsAll,
                                           gdPatternSet::ViewEvent viewEvent) {
    void* const pMemory = cmOperatorCtor_Allocate(sizeof(gdPatternSet));
    gdPatternSet* const pSet = pMemory != nullptr ? new (pMemory) gdPatternSet(pName, needsAll, viewEvent) : nullptr;
    m_sets.Append(kArrayGrowth) = pSet;
    return pSet;
}

// The function that does nothing is shared with the debug output. @ 0x8240E6D0
static void DoNothing() {}

/** Calls the function of a callback object. @ 0x821E7BC0 | size: 0x10 */
static void InvokeCallback(gdPatternCallback* pCallback) { pCallback->m_pfnFunction(); }

/** MakePatternCondition @ 0x821F3498 | size: 0x68 */
gdPatternCondition MakePatternCondition(CameraConditionFn* pCondition, const char* /*pName*/) {
    gdPatternCondition condition;
    condition.m_pCondition = pCondition;
    condition.m_pReservedFunction = DoNothing;
    condition.m_callback.m_pfnFunction = DoNothing;
    condition.m_callback.m_pfnInvoke = InvokeCallback;
    return condition;
}

/** gdPatternBank::Find @ 0x8220B928 | size: 0x88 */
gdPatternSet* gdPatternBank::Find(const char* pName) const {
    for (int i = 0; i < m_sets.GetCount(); ++i) {
        if (std::strcmp(pName, m_sets[i]->m_pName) == 0) {
            m_sets[i]->m_offset = gdPatternSet::kNoOffset;
            return m_sets[i];
        }
    }
    return nullptr;
}
