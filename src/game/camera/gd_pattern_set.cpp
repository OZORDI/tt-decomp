/**
 * gd_pattern_set.cpp — Named event patterns that select a replay camera
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_pattern_set.hpp"

#include <cstring>

#include "game/misc/cm_factory_support.hpp"

extern void* rage_Alloc(uint32_t size);  // @ 0x820DEC88
extern "C" void  rage_free(void* ptr);       // @ 0x820C00C0

// Adds a pointer to an array of them. The second argument is not used. @ 0x822665C0
extern "C" void* atFreeList_Alloc(void* pArray, int growBy);

/** gdPatternSet::~gdPatternSet @ 0x821F9970 | size: 0x60 */
gdPatternSet::~gdPatternSet() {
    rage_free(m_pConditions);
}

/**
 * gdPatternSet::AppendCondition @ 0x8220B9B0 | size: 0x170
 *
 * Adds a condition at the end for the caller to fill in.
 */
gdPatternCondition* gdPatternSet::AppendCondition() {
    if (m_conditionCount == m_conditionCapacity) {
        m_conditionCapacity = static_cast<uint16_t>(m_conditionCapacity + 16);
        auto* const pGrown =
            static_cast<gdPatternCondition*>(rage_Alloc(m_conditionCapacity * sizeof(gdPatternCondition)));
        if (pGrown != nullptr) {
            // The original leaves the second and last words of each callback as they are.
            std::memset(pGrown, 0, m_conditionCapacity * sizeof(gdPatternCondition));
        }
        if (m_conditionCount != 0) {
            std::memcpy(pGrown, m_pConditions, m_conditionCount * sizeof(gdPatternCondition));
        }
        rage_free(m_pConditions);
        m_pConditions = pGrown;
    }
    return &m_pConditions[m_conditionCount++];
}

/** gdPatternSet::AddCondition @ 0x821F99D0 | size: 0x58 */
void gdPatternSet::AddCondition(gdPatternCondition condition) {
    *AppendCondition() = condition;
}

/** gdPatternSetOwner::AddPatternSet @ 0x821F9DE8 | size: 0xC0 */
gdPatternSet* gdPatternSetOwner::AddPatternSet(const char* pName, float /*unused*/, bool unk20, uint32_t unk24) {
    void* const pMemory = cmOperatorCtor_Allocate(sizeof(gdPatternSet));
    gdPatternSet* const pSet = pMemory != nullptr ? new (pMemory) gdPatternSet(pName, unk20, unk24) : nullptr;
    *static_cast<gdPatternSet**>(atFreeList_Alloc(&m_ppSets, 16)) = pSet;
    return pSet;
}

/** MakePatternCondition @ 0x821F3498 | size: 0x64 */
gdPatternCondition MakePatternCondition(uint32_t function) {
    constexpr uint32_t kDoNothing = 0x8240E6D0;
    constexpr uint32_t kInvokeDirectly = 0x821E7BC0;
    // The second word of the callback is not initialised in the original.
    return {function, kDoNothing, {kDoNothing, 0, 0, kInvokeDirectly}};
}

/** pongCameraMgr_3100_p45 @ 0x821F3100 | size: 0x14 — raises a value to a minimum. */
void pongCameraMgr_3100_p45(float* pValue, float minimum) {
    *pValue = *pValue - minimum >= 0.0f ? *pValue : minimum;
}

/** pongCameraMgr_3114_p45 @ 0x821F3114 | size: 0x14 — lowers a value to a maximum. */
void pongCameraMgr_3114_p45(float* pValue, float maximum) {
    *pValue = *pValue - maximum >= 0.0f ? maximum : *pValue;
}
