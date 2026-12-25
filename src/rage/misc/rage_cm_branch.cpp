/**
 * rage_cm_branch.cpp — cmCond, cmLookup, cmSwitch and the remap operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has a separate copy of every function for each number of choices. The copies were compared word by word
 * and differ only in that number and in the offset of the last port, so one template stands for all of them.
 */
#include "rage_cm_state.hpp"

#include "rage/math/scaled_sum.hpp"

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
template <int N, class Compare>
void cmLookup<N, Compare>::RegisterPorts() {
    this->m_outputType = this->m_aPorts[2].GetDim();
}

template <int N, class Compare>
const cmNodePort& cmLookup<N, Compare>::Select() const {
    const float input = this->m_aPorts[0].GetFloat();
    for (int32_t i = 0; i < N; ++i) {
        if (Compare()(input, this->m_aPorts[2 * i + 1].GetFloat())) {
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
template <class Operator, int N>
void cmRemap<Operator, N>::RegisterPorts() {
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

template <class Operator, int N>
void cmRemap<Operator, N>::EvaluateVector(cmVec4* pOut) {
    int32_t index;
    const float t = FindSegment(this->m_aPorts, N, &index);
    const cmVec4 to = this->m_aPorts[2 * index + 2].GetVector();
    if (t == 1.0f) {
        *pOut = to;
        return;
    }
    const cmVec4 from = this->m_aPorts[2 * index].GetVector();
    *pOut = AddScaled(from, to - from, Operator::Ease(t));
}

template <class Operator, int N>
void cmRemap<Operator, N>::EvaluateFloat(float* pOut) {
    int32_t index;
    const float t = FindSegment(this->m_aPorts, N, &index);
    const float to = this->m_aPorts[2 * index + 2].GetFloat();
    if (t == 1.0f) {
        *pOut = to;
        return;
    }
    const float from = this->m_aPorts[2 * index].GetFloat();
    *pOut = from + (to - from) * Operator::Ease(t);
}

// ── Instantiations ───────────────────────────────────────────────────────────────────────────────────────────────────
//
// The addresses are those of EvaluatePointer, EvaluateVector, EvaluateBool, EvaluateFloat and EvaluateInteger. The
// two remap classes have only EvaluateVector and EvaluateFloat; their other getters are the empty function 0x8240E6D0.

template class cmCond<2>;  // 0x8226CEB0, 0x8226CE28, 0x8226CDB8, 0x8226CD48, 0x8226CCD8
template class cmCond<3>;  // 0x8226D0F8, 0x8226D070, 0x8226D000, 0x8226CF90, 0x8226CF20
template class cmCond<4>;  // 0x8226D340, 0x8226D2B8, 0x8226D248, 0x8226D1D8, 0x8226D168
template class cmCond<5>;  // 0x8226D588, 0x8226D500, 0x8226D490, 0x8226D420, 0x8226D3B0
template class cmCond<6>;  // 0x8226D7D0, 0x8226D748, 0x8226D6D8, 0x8226D668, 0x8226D5F8

template class cmLookup<2, cmCmp_less_equal>;  // 0x8226DB18, 0x8226D9C0, 0x8226DA78, 0x8226D920, 0x8226D880
template class cmLookup<3, cmCmp_less_equal>;  // 0x8226DE50, 0x8226DCF8, 0x8226DDB0, 0x8226DC58, 0x8226DBB8
template class cmLookup<4, cmCmp_less_equal>;  // 0x8226E188, 0x8226E030, 0x8226E0E8, 0x8226DF90, 0x8226DEF0
template class cmLookup<5, cmCmp_less_equal>;  // 0x8226E4C0, 0x8226E368, 0x8226E420, 0x8226E2C8, 0x8226E228
template class cmLookup<6, cmCmp_less_equal>;  // 0x8226E7F8, 0x8226E6A0, 0x8226E758, 0x8226E600, 0x8226E560

template class cmSwitch<2>;  // 0x8226EA90, 0x8226E988, 0x8226EA18, 0x8226E910, 0x8226E898
template class cmSwitch<3>;  // 0x8226ED00, 0x8226EBF8, 0x8226EC88, 0x8226EB80, 0x8226EB08
template class cmSwitch<4>;  // 0x8226EF70, 0x8226EE68, 0x8226EEF8, 0x8226EDF0, 0x8226ED78
template class cmSwitch<5>;  // 0x8226F1E0, 0x8226F0D8, 0x8226F168, 0x8226F060, 0x8226EFE8
template class cmSwitch<6>;  // 0x8226F450, 0x8226F348, 0x8226F3D8, 0x8226F2D0, 0x8226F258

template class cmLinearRemap<2>;  // 0x8226F5C8, 0x8226F4C8
template class cmLinearRemap<3>;  // 0x8226F800, 0x8226F700
template class cmLinearRemap<4>;  // 0x8226FA38, 0x8226F938
template class cmLinearRemap<5>;  // 0x8226FC70, 0x8226FB70
template class cmLinearRemap<6>;  // 0x8226FEA8, 0x8226FDA8

template class cmSmoothRemap<2>;  // 0x822700F0, 0x8226FFE0
template class cmSmoothRemap<3>;  // 0x82270340, 0x82270230
template class cmSmoothRemap<4>;  // 0x82270590, 0x82270480
template class cmSmoothRemap<5>;  // 0x822707E0, 0x822706D0
template class cmSmoothRemap<6>;  // 0x82270A30, 0x82270920

}  // namespace rage
