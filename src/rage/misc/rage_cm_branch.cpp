/**
 * rage_cm_branch.cpp — cmCond, cmLookup, cmSwitch and the remap operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has a separate copy of every function for each number of choices. The copies were compared word by word
 * and differ only in that number and in the offset of the last port, so one template stands for all of them.
 */
#include "rage_cm_state.hpp"

namespace rage {

// ── cmCond ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCond::RegisterPorts @ 0x8226CC98 | size: 0x40 */
template <int N>
void cmCond<N>::RegisterPorts() {
    this->m_outputType = this->m_aPorts[1].GetDim();
}

template <int N>
const cmNodePort& cmCond<N>::Select() const {
    for (int32_t i = 0; i < N; ++i) {
        if (this->m_aPorts[2 * i].GetBool()) {
            return this->m_aPorts[2 * i + 1];
        }
    }
    return this->m_aPorts[2 * N];
}

// ── cmLookup ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmLookup::RegisterPorts @ 0x8226D840 | size: 0x40 */
template <int N>
void cmLookup<N>::RegisterPorts() {
    this->m_outputType = this->m_aPorts[2].GetDim();
}

template <int N>
const cmNodePort& cmLookup<N>::Select() const {
    const float input = this->m_aPorts[0].GetFloat();
    for (int32_t i = 0; i < N; ++i) {
        if (input <= this->m_aPorts[2 * i + 1].GetFloat()) {
            return this->m_aPorts[2 * i + 2];
        }
    }
    return this->m_aPorts[2 * N + 1];
}

// ── cmSwitch ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmSwitch::RegisterPorts @ 0x8226D840 | size: 0x40 */
template <int N>
void cmSwitch<N>::RegisterPorts() {
    this->m_outputType = this->m_aPorts[2].GetDim();
}

template <int N>
const cmNodePort& cmSwitch<N>::Select() const {
    const int32_t input = this->m_aPorts[0].GetInt();
    for (int32_t i = 0; i < N; ++i) {
        if (input == this->m_aPorts[2 * i + 1].GetInt()) {
            return this->m_aPorts[2 * i + 2];
        }
    }
    return this->m_aPorts[2 * N + 1];
}

// ── cmRemap ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmRemap::RegisterPorts @ 0x8226D840 | size: 0x40 */
template <int N>
void cmRemap<N>::RegisterPorts() {
    this->m_outputType = this->m_aPorts[2].GetDim();
}

/**
 * Finds where the input lies on the curve. The result is between points *pIndex - 1 and *pIndex at the returned
 * fraction; outside the curve the fraction is 1 and *pIndex is the nearest end. Part of both getters in the original.
 */
static float FindSegment(const cmNodePort* pPorts, int32_t numPoints, int32_t* pIndex) {
    const float input = pPorts[0].GetFloat();
    float previousX = pPorts[1].GetFloat();
    if (input < previousX) {
        *pIndex = 0;
        return 1.0f;
    }
    for (int32_t i = 1; i < numPoints; ++i) {
        const float x = pPorts[2 * i + 1].GetFloat();
        if (input < x) {
            *pIndex = i;
            return (input - previousX) / (x - previousX);  // the original also tests for equal x, which cannot occur
        }
        previousX = x;
    }
    *pIndex = numPoints - 1;
    return 1.0f;
}

template <int N>
void cmRemap<N>::EvaluateVector(cmVec4* pOut) {
    int32_t index;
    const float t = FindSegment(this->m_aPorts, N, &index);
    const cmVec4 to = this->m_aPorts[2 * index + 2].GetVector();
    if (t == 1.0f) {
        *pOut = to;
        return;
    }
    const cmVec4 from = this->m_aPorts[2 * index].GetVector();
    *pOut = from + (to - from) * Ease(t);
}

template <int N>
void cmRemap<N>::EvaluateFloat(float* pOut) {
    int32_t index;
    const float t = FindSegment(this->m_aPorts, N, &index);
    const float to = this->m_aPorts[2 * index + 2].GetFloat();
    if (t == 1.0f) {
        *pOut = to;
        return;
    }
    const float from = this->m_aPorts[2 * index].GetFloat();
    *pOut = from + (to - from) * Ease(t);
}

// ── Instantiations ───────────────────────────────────────────────────────────────────────────────────────────────────

template class cmCond<2>;               // 0x8226CCD8 to 0x8226CF1F
template class cmCond<3>;               // 0x8226CF20 to 0x8226D167
template class cmCond<4>;               // 0x8226D168 to 0x8226D3AF
template class cmCond<5>;               // 0x8226D3B0 to 0x8226D5F7
template class cmCond<6>;               // 0x8226D5F8 to 0x8226D83F

template class cmLookup<2>;             // 0x8226D880 to 0x8226DBB7
template class cmLookup<3>;             // 0x8226DBB8 to 0x8226DEEF
template class cmLookup<4>;             // 0x8226DEF0 to 0x8226E227
template class cmLookup<5>;             // 0x8226E228 to 0x8226E55F
template class cmLookup<6>;             // 0x8226E560 to 0x8226E897

template class cmSwitch<2>;             // 0x8226E898 to 0x8226EB07
template class cmSwitch<3>;             // 0x8226EB08 to 0x8226ED77
template class cmSwitch<4>;             // 0x8226ED78 to 0x8226EFE7
template class cmSwitch<5>;             // 0x8226EFE8 to 0x8226F257
template class cmSwitch<6>;             // 0x8226F258 to 0x8226F4C7

template class cmLinearRemap<2>;        // 0x8226F4C8 to 0x8226F6FF
template class cmLinearRemap<3>;        // 0x8226F700 to 0x8226F937
template class cmLinearRemap<4>;        // 0x8226F938 to 0x8226FB6F
template class cmLinearRemap<5>;        // 0x8226FB70 to 0x8226FDA7
template class cmLinearRemap<6>;        // 0x8226FDA8 to 0x8226FFDF

template class cmSmoothRemap<2>;        // 0x8226FFE0 to 0x8227022F
template class cmSmoothRemap<3>;        // 0x82270230 to 0x8227047F
template class cmSmoothRemap<4>;        // 0x82270480 to 0x822706CF
template class cmSmoothRemap<5>;        // 0x822706D0 to 0x8227091F
template class cmSmoothRemap<6>;        // 0x82270920 to 0x82270B6F

}  // namespace rage
