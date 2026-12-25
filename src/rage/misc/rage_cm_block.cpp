/**
 * rage_cm_block.cpp — the blocks that a camera machine runs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage_cm_block.hpp"

#include <cstdio>
#include <cstring>

namespace rage {

// ── cmBlockUpdateData ────────────────────────────────────────────────────────────────────────────────────────────────

/** cmBlockUpdateData::CopyOutputToInput @ 0x82276EB8 | size: 0x1CC */
void cmBlockUpdateData::CopyOutputToInput() {
    for (int i = 0; i < m_pInput->m_pValues->GetCount(); ++i) {
        cmValueSet* const pInput = m_pInput->m_pValues;
        const cmValueSet* const pOutput = m_pOutput->m_pValues;
        switch (pInput->GetValue(i)->m_dim) {
            case CM_DIM_INT:    pInput->GetValue(i)->m_int = pOutput->GetValue(i)->m_int; break;
            case CM_DIM_FLOAT:  pInput->GetValue(i)->m_float = pOutput->GetValue(i)->m_float; break;
            case CM_DIM_BOOL:   pInput->GetValue(i)->m_bool = pOutput->GetValue(i)->m_bool; break;
            case CM_DIM_VECTOR: pInput->GetValue(i)->m_vector = pOutput->GetValue(i)->m_vector; break;
            default: break;
        }
    }
}

// ── cmBlock ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmBlock::cmBlock @ 0x82277088 | size: 0x104 */
cmBlock::cmBlock(const char* pName, cmBlockEnd end, const uint32_t& slotMask)
    : m_pName(pName), m_end(end), m_slotMask(slotMask), m_pIsNew(new cmValue(CM_DIM_BOOL)) {}

/** cmBlock::~cmBlock @ 0x822771E0 | size: 0xA0 */
cmBlock::~cmBlock() {
    m_pName = nullptr;
    delete m_pIsRunning;
    delete m_pIsNew;
    m_pPorts = nullptr;
}

/** cmBlock::End @ 0x82277280 | size: 0x20 */
void cmBlock::End() {
    m_pPorts = nullptr;
    if (m_pIsRunning != nullptr) {
        m_pIsRunning->Reset();
    }
}

/** cmBlock::Start @ 0x822772A0 | size: 0xA4 */
void cmBlock::Start(const atArray<cmNodePort>* pPorts) {
    m_pIsNew->m_bool = true;
    m_pPorts = pPorts;
    if (m_pIsRunning != nullptr) {
        m_pIsRunning->m_bool = true;
    }
    for (cmProbe& probe : m_probes) {
        probe.m_evaluated = false;
    }
    m_cachedOperators.Invalidate();
    cmStartOperators(m_operators);
}

/** cmBlock::Stop @ 0x82277348 | size: 0x18 */
void cmBlock::Stop() {
    if (m_pIsRunning != nullptr) {
        m_pIsRunning->m_bool = false;
    }
}

/** cmBlock::Update @ 0x82277360 | size: 0x154 */
void cmBlock::Update(cmBlockUpdateData* pData) {
    m_cachedOperators.StoreLastValues();
    for (cmProbe& probe : m_probes) {
        probe.m_evaluated = false;
    }
    m_cachedOperators.Invalidate();

    if (pData->m_pMatrix != nullptr) {
        cmTransformOperators(m_operators, pData->m_pMatrix);
        cmTransformOperators(m_cachedOperators.m_operators, pData->m_pMatrix);
    }
    cmUpdateOperators(m_operators);
    if (!m_pIsNew->m_bool) {
        m_cachedOperators.Restart();
    }
    m_cachedOperators.Evaluate();

    for (const cmBlockReport& report : m_reports) {
        ++report.m_pReporter->m_count;
        report.m_pReporter->Report(report.m_port);
    }
    m_pIsNew->m_bool = false;
}

/** cmBlock::ShiftOrigin @ 0x822774B8 | size: 0x90 */
void cmBlock::ShiftOrigin(const cmVec4& position) {
    cmMatrix34 matrix;
    matrix.m_aRows[0] = {1.0f, 0.0f, 0.0f, 0.0f};
    matrix.m_aRows[1] = {0.0f, 1.0f, 0.0f, 0.0f};
    matrix.m_aRows[2] = {0.0f, 0.0f, 1.0f, 0.0f};
    matrix.m_aRows[3] = cmVec4{} - position;
    cmTransformOperators(m_cachedOperators.m_operators, &matrix);
    cmTransformOperators(m_operators, &matrix);
}

// ── cmBlockBank ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmBlockBank::~cmBlockBank @ 0x82277598 | size: 0x130 */
cmBlockBank::~cmBlockBank() {
    for (cmBlockEntry* pEntry : m_blocks) {
        delete pEntry;
    }
    m_blocks.Reset();
    m_reservedAfterBlocks = 0;
}

/** cmBlockBank::Begin @ 0x822776C8 | size: 0x5C */
void cmBlockBank::Begin(cmMachineRunner* /*pRunner*/) {
    for (cmBlockEntry* pEntry : m_blocks) {
        pEntry->m_pBlock->Begin();
    }
}

/** cmBlockBank::End @ 0x82277728 | size: 0x5C */
void cmBlockBank::End() {
    for (cmBlockEntry* pEntry : m_blocks) {
        pEntry->m_pBlock->End();
    }
}

/** cmBlockBank::AddBlock @ 0x82277788 | size: 0x78 — in the original the empty suffix is a constant in the function. */
void cmBlockBank::AddBlock(const char* pSuffix, cmBlock* pBlock) {
    m_blocks.Append(16) = new cmBlockEntry{pSuffix, pBlock};
}

/** cmBlockBank::FindBlock @ 0x82277800 | size: 0xB8 — the name is always "cameraroot" and a constant in the original. */
cmBlock* cmBlockBank::FindBlock(const char* pName) const {
    return FindBlock(m_blocks, pName);
}

cmBlock* cmBlockBank::FindBlock(const atArray<cmBlockEntry*>& entries, const char* pName) {
    for (const cmBlockEntry* pEntry : entries) {
        char name[0x80];
        std::sprintf(name, "%s%s", pEntry->m_pBlock->m_pName, pEntry->m_pSuffix);
        if (std::strcmp(name, pName) == 0) {
            return pEntry->m_pBlock;
        }
    }
    return nullptr;
}

}  // namespace rage
