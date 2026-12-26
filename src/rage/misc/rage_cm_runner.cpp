/**
 * rage_cm_runner.cpp — runs the root block of a machine once per frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_cm_runner.hpp"
#include "rage/misc/rage_cm_types.hpp"

namespace rage {

cmReporterFactory* g_pReporterFactory = nullptr;
float g_cm_timeScale = 1.0f;  // @ 0x825C4958

/** cmMachineRunner::cmMachineRunner @ 0x82261748 | size: 0x11C */
cmMachineRunner::cmMachineRunner(const char* pName, const uint32_t& allSlots) : m_pName(pName), m_allSlots(allSlots) {
    if (g_pReporterFactory == nullptr) {
        g_pReporterFactory = new cmReporterFactory;
        g_pReporterFactory->RegisterAll();
    }
    m_data.m_allSlots = allSlots;
}

cmMachineRunner::~cmMachineRunner() {
    // The parts belong to someone else. The original forgets the parameters as well before it deletes them, so that
    // memory is never freed (0x8216DF2C).
    m_pPlant = nullptr;
    m_pActions = nullptr;
    m_pMachines = nullptr;
    m_pParameters = nullptr;
    m_pOperators = nullptr;
    m_pConstants = nullptr;
    m_data.m_pTuning = nullptr;
    m_data.m_pProbes = nullptr;
    m_data.m_pReporters = nullptr;
    m_data.m_pCachedOperators = nullptr;
    m_data.m_pParameters = nullptr;
    delete m_data.m_pInput;
    delete m_data.m_pOutput;
    delete m_data.m_pParameters;
    m_pRoot = nullptr;
    delete m_pValues;
    m_pName = nullptr;
}

/** cmMachineRunner::SetPlant @ 0x82261868 | size: 0x2A8 */
void cmMachineRunner::SetPlant(cmMotorPlant* pPlant) {
    m_pPlant = pPlant;

    delete m_pValues;
    m_pValues = new cmValueSet;
    const cmValueSet& plantValues = *pPlant->m_pValues;
    m_pValues->SetCount(plantValues.GetCount());
    for (int i = 0; i < plantValues.GetCount(); i++) {
        switch (plantValues.GetValue(i)->m_dim) {
            case CM_DIM_INT:    m_pValues->AddInt(i, nullptr); break;
            case CM_DIM_FLOAT:  m_pValues->AddFloat(i, nullptr); break;
            case CM_DIM_BOOL:   m_pValues->AddBool(i, nullptr); break;
            case CM_DIM_VECTOR: m_pValues->AddVector(i, nullptr); break;
            default: break;
        }
    }

    delete m_data.m_pInput;
    m_data.m_pInput = new cmDofState{m_pValues, 0, true, false};
    delete m_data.m_pOutput;
    m_data.m_pOutput = new cmDofState{pPlant->m_pValues, 0, true, true};
}

void cmMachineRunner::SetParameters(cmValueSet* pParameters) {
    m_pParameters = pParameters;
    delete m_data.m_pParameters;
    m_data.m_pParameters = new cmDofState{pParameters, 0, true, false};
}

void cmMachineRunner::ForgetLastFrame() {
    for (cmProbe& probe : *m_data.m_pProbes) {
        probe.m_evaluated = false;
    }
    m_data.m_pCachedOperators->Invalidate();
}

void cmMachineRunner::CopyValuesFromPlant() {
    const cmValueSet& plantValues = *m_pPlant->m_pValues;
    for (int i = 0; i < plantValues.GetCount(); i++) {
        const cmValue& value = *plantValues.GetValue(i);
        switch (value.m_dim) {
            case CM_DIM_INT:    m_pValues->GetValue(i)->m_int = value.m_int; break;
            case CM_DIM_FLOAT:  m_pValues->GetValue(i)->m_float = value.m_float; break;
            case CM_DIM_BOOL:   m_pValues->GetValue(i)->m_bool = value.m_bool; break;
            case CM_DIM_VECTOR: m_pValues->GetValue(i)->m_vector = value.m_vector; break;
            default: break;
        }
    }
}

/** cmMachineRunner::Start @ 0x82261B10 | size: 0x2A0 */
void cmMachineRunner::Start() {
    m_isFirstFrame = true;
    ForgetLastFrame();
    cmStartOperators(m_pOperators->m_operators);
    m_pPlant->Reset();
    m_pActions->End();
    m_pMachines->End();
    CopyValuesFromPlant();
    m_pRoot->Start(nullptr);
    m_pRoot->BeginSample(&m_data);
}

/** cmMachineRunner::Update @ 0x82261DB0 | size: 0x400 */
void cmMachineRunner::Update() {
    for (int i = 0; i < m_data.m_pReporters->GetCount(); i++) {
        m_data.m_pReporters->GetValue(i)->Reset();
    }

    const float timeScale = g_cm_timeScale;
    g_cm_timeScale = m_timeScale;

    m_data.m_pCachedOperators->StoreLastValues();
    ForgetLastFrame();
    m_data.m_flags = 0;
    // Nothing moves the platform in this game.
    m_data.m_pMatrix = &g_identityMatrix;
    m_pPlant->Move(&m_data, m_pRoot);
    cmTransformOperators(m_data.m_pCachedOperators->m_operators, m_data.m_pMatrix);
    cmTransformOperators(m_pOperators->m_operators, m_data.m_pMatrix);
    cmUpdateOperators(m_pOperators->m_operators);
    if (!m_isFirstFrame) {
        m_data.m_pCachedOperators->Restart();
    }
    m_data.m_pCachedOperators->Evaluate();

    m_pRoot->Update(&m_data);
    m_data.CopyOutputToInput();
    m_pRoot->Sample(&m_data);
    m_pPlant->Apply(&m_data);
    m_data.CopyOutputToInput();
    CopyValuesFromPlant();

    g_cm_timeScale = timeScale;
    m_isFirstFrame = false;
    for (int i = 0; i < m_data.m_pReporters->GetCount(); i++) {
        m_data.m_pReporters->GetValue(i)->Finish();
    }
}

}  // namespace rage
