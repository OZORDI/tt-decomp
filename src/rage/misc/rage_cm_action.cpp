/**
 * rage_cm_action.cpp — blocks that compute something themselves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_action.hpp"

#include <cstring>

extern "C" void rage_DebugLog(const char* format, ...);         // debug text, compiled out

namespace rage {

// ── cmAction ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmAction::End @ 0x82260F40 | size: 0x4C */
void cmAction::End() {
    cmBlock::End();
    OnEnd();
}

/** cmAction::Begin @ 0x82260F90 | size: 0xA0 — switches to the fallback if the action cannot run. */
void cmAction::Begin() {
    OnBegin();
    if (CanRun()) {
        return;
    }
    if (m_pFallback != nullptr) {
        m_useFallback = true;
        rage_DebugLog("Warning: Can't run action '%s'. Using '%s' as a fallback", m_pName, m_pFallback->m_pName);
    } else {
        rage_DebugLog("Warning: Can't run action '%s'", m_pName);
    }
}

/** cmAction::Start @ 0x82261030 | size: 0x24 */
void cmAction::Start(const atArray<cmNodePort>* pPorts) {
    if (m_useFallback) {
        m_pFallback->Start(pPorts);
    } else {
        cmBlock::Start(pPorts);
    }
}

/** cmAction::BeginSample @ 0x82261058 | size: 0x30 */
void cmAction::BeginSample(cmBlockUpdateData* pData) {
    if (m_useFallback) {
        m_pFallback->OnBeginSample(pData);  // slot 13, unlike Sample below
    } else {
        OnBeginSample(pData);
    }
}

/** cmAction::Sample @ 0x82261088 | size: 0x30 */
void cmAction::Sample(cmBlockUpdateData* pData) {
    if (m_useFallback) {
        m_pFallback->Sample(pData);
    } else {
        OnSample(pData);
    }
}

/** cmAction::ReadPortFloat @ 0x822610B8 | size: 0x8C */
float cmAction::ReadPortFloat(int index) const {
    return (*m_pPorts)[index].GetFloat();
}

/** cmAction::ReadPortVector @ 0x82261148 | size: 0x88 */
cmVec4 cmAction::ReadPortVector(int index) const {
    return (*m_pPorts)[index].GetVector();
}

// ── cmSimpleAction ───────────────────────────────────────────────────────────────────────────────────────────────────

/** cmSimpleAction::cmSimpleAction @ 0x822611D0 | size: 0xBC */
cmSimpleAction::cmSimpleAction(const char* pName, cmBlockEnd end, const uint32_t& slotMask, const SampleFunctor& sample,
                               const SampleFunctor& beginSample, const EndFunctor& onEnd)
    : cmAction(pName, end, slotMask), m_sample(sample), m_beginSample(beginSample), m_onEnd(onEnd) {}

/** cmSimpleAction::Sample @ 0x82261290 | size: 0x14 */
void cmSimpleAction::Sample(cmBlockUpdateData* pData) {
    m_sample(pData, this);
}

/** cmSimpleAction::End @ 0x822612A8 | size: 0x48 */
void cmSimpleAction::End() {
    cmBlock::End();
    m_onEnd(this);
}

/** cmSimpleAction::BeginSample @ 0x822612F0 | size: 0x14 */
void cmSimpleAction::BeginSample(cmBlockUpdateData* pData) {
    m_beginSample(pData, this);
}

// ── cmActionFactory ──────────────────────────────────────────────────────────────────────────────────────────────────

/** cmActionFactory::~cmActionFactory @ 0x82261358 | size: 0xC8 — the original does not free the ctors. */
cmActionFactory::~cmActionFactory() {
    for (cmBlockEntry* pEntry : m_blocks) {
        delete pEntry->m_pBlock;
    }
}

/** cmActionFactory::GetAction @ 0x82261420 | size: 0xA8 — takes the last action with this name. */
cmBlock* cmActionFactory::GetAction(const char* pName) {
    cmBlock* pAction = nullptr;
    for (cmBlockEntry* pEntry : m_blocks) {
        if (std::strcmp(pEntry->m_pBlock->m_pName, pName) == 0) {
            pAction = pEntry->m_pBlock;
        }
    }
    return pAction != nullptr ? pAction : CreateAction(pName);
}

/** cmActionFactory::CreateAction @ 0x822614C8 | size: 0xD0 */
cmBlock* cmActionFactory::CreateAction(const char* pName) {
    const cmActionCtorBase* const* const ppCtor = m_ctors.Find(pName);
    if (ppCtor == nullptr || *ppCtor == nullptr) {
        rage_DebugLog("Couldn't create action named %s", pName);
        return nullptr;
    }
    cmBlock* const pAction = (*ppCtor)->Create(pName);
    AddBlock("", pAction);
    return pAction;
}

/** cmActionFactory::FinishRegistration @ 0x82261598 | size: 0x5C */
void cmActionFactory::FinishRegistration() {
    m_ctors.Sort();
}

/** cmActionFactory::Register @ 0x822615F8 | size: 0x64 */
void cmActionFactory::Register(const char* pName, const cmActionCtorBase* pCtor) {
    m_ctors.Add(pName, pCtor);
}

}  // namespace rage
