/**
 * rage_cm_base.hpp — base classes of the rage::cm* operators.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the class names come from the binary (RTTI). Method names, and the bases cmEvaluatedOperator and
 * cmSourceOperator, are descriptive.
 *
 * Operators:
 *   rage_cm_types.hpp          values, ports, port signatures and helpers    rage_cm.cpp
 *   rage_cm_base.hpp           cmOperator and the generic port handling      rage_cm.cpp
 *   rage_cm_math.hpp           operators that depend only on their inputs    rage_cm_arithmetic.cpp, rage_cm_logic.cpp,
 *                                                                            rage_cm_vector.cpp
 *   rage_cm_state.hpp          selection, state, approaches and probes       rage_cm_branch.cpp, rage_cm_state.cpp,
 *                                                                            rage_cm_approach.cpp, rage_cm_probe.cpp
 *   rage_cm_animation.hpp      operators that read an animation              rage_cm_animation.cpp
 *
 * The machines that hold and run them:
 *   rage_cm_operator_set.hpp   creates operators by name                     rage_cm_operator_set.cpp
 *   rage_cm_operator_list.hpp  the operators of a block                      rage_cm_operator_list.cpp
 *   rage_cm_block.hpp          cmBlock and cmBlockBank                       rage_cm_block.cpp
 *   rage_cm_action.hpp         blocks that compute something                 rage_cm_action.cpp
 *   rage_cm_machine.hpp        blocks that are state machines                rage_cm_machine.cpp
 *   rage_cm_compiled_bank.hpp  machines from a file                          rage_cm_compiled_bank.cpp
 *   rage_cm_runner.hpp         runs the root block once per frame            rage_cm_runner.cpp
 *   rage_cm_motor_plant.hpp    what a machine moves                          rage_cm_motor_plant.cpp
 *   rage_cm_reporter.hpp       values for the game                           rage_cm_reporter.cpp
 *   rage_cm_value_set.hpp      arrays of values                              rage_cm_value_set.cpp
 *   rage_cm_tuning_set.hpp     tuning values in files                        rage_cm_tuning_set.cpp
 *   rage_cm_name_table.hpp     finds things by name
 */
#pragma once

#include "rage_cm_types.hpp"

#include <cmath>

namespace rage {

/** a + b * s, rounded once for each number as the vector unit does it. */
inline cmVec4 cmMulAdd(const cmVec4& a, const cmVec4& b, float s) {
    return {std::fma(b.x, s, a.x), std::fma(b.y, s, a.y), std::fma(b.z, s, a.z), std::fma(b.w, s, a.w)};
}

class cmOperator;

// ── cmFunctor ────────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * cmFunctor — a function to call later, with or without an object that it gets as its first argument. 16 bytes.
 * The physics use the same type (phFunctor in ph_world.hpp); its name is not in the image.
 */
template <class Signature>
class cmFunctor;

template <class Result, class... Args>
class cmFunctor<Result(Args...)> {
public:
    typedef Result (*Function)(Args...);

    cmFunctor(Function pFunction)
        : m_pFunction(reinterpret_cast<AnyFunction>(pFunction)), m_pObject(nullptr), m_pInvoke(Invoke) {}

    template <class Object>
    cmFunctor(Object* pObject, Result (*pFunction)(Object*, Args...))
        : m_pFunction(reinterpret_cast<AnyFunction>(pFunction)), m_functionRest(0), m_pObject(pObject),
          m_pInvoke(InvokeWithObject<Object>) {}

    Result operator()(Args... args) const { return m_pInvoke(*this, args...); }

private:
    typedef void (*AnyFunction)();

    /** One copy for each number of arguments: 0x8217F120 for one, 0x8225EB38 for two. */
    static Result Invoke(const cmFunctor& functor, Args... args) {
        return reinterpret_cast<Function>(functor.m_pFunction)(args...);
    }

    /** @ 0x823999E0 for one argument */
    template <class Object>
    static Result InvokeWithObject(const cmFunctor& functor, Args... args) {
        typedef Result (*ObjectFunction)(Object*, Args...);
        return reinterpret_cast<ObjectFunction>(functor.m_pFunction)(static_cast<Object*>(functor.m_pObject), args...);
    }

    AnyFunction m_pFunction;                                // +0x00
    uint32_t    m_functionRest;                             // +0x04  room for a pointer to a member function; not set without an object
    void*       m_pObject;                                  // +0x08
    Result    (*m_pInvoke)(const cmFunctor& functor, Args... args);  // +0x0C
};

/**
 * cmPortVisitor — callback for walking a graph. It receives each upstream operator and returns whether to continue into
 * that operator's own ports.
 */
typedef cmFunctor<bool(cmOperator* pOperator)> cmPortVisitor;

// ── cmOperator ───────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * cmOperator — base of every node in an operator graph. The virtual functions are in vtable order; the number in
 * brackets is the slot.
 * vtable @ 0x82056224
 */
class cmOperator {
public:
    enum Flags : uint32_t {
        kWorldSpace    = 0x01,  // TransformState moves the stored vectors
        kLatched       = 0x02,  // cmCachedOperator: keeps the value of the last frame for a new start
        kCommitsAtOnce = 0x04,  // CommitState directly follows Update, see cmUpdateOperators
        kStarted       = 0x08,  // Start has run
        kStarting      = 0x10,  // set while EnsureStarted runs Start
        kEvaluated     = 0x20,  // cmCachedOperator: the value of this frame is there
    };

    virtual ~cmOperator() = default;  // [0]  @ 0x8227CBA0

    // Getters. Only the one that matches m_outputType gives a meaningful result.
    virtual void EvaluatePointer(void** ppOut) = 0;  // [1]
    virtual void EvaluateVector(cmVec4* pOut) = 0;  // [2]
    virtual void EvaluateBool(bool* pOut) = 0;  // [3]
    virtual void EvaluateFloat(float* pOut) = 0;  // [4]
    virtual void EvaluateInteger(int32_t* pOut) = 0;  // [5]

    virtual void Start() { m_flags |= kStarted; }                     // [6]  @ 0x82270F40  sets the initial state
    virtual bool VisitStart() { Start(); return true; }               // [7]  @ 0x82270F58
    virtual void EnsureStarted();                                     // [8]  @ 0x82270EC0
    virtual void TransformState(const cmMatrix34* /*pMatrix*/) {}     // [9]
    virtual void Update() {}                                          // [10] advances the state by one frame
    virtual bool VisitUpdate() { Update(); return true; }             // [11] @ 0x82270F88
    virtual void AddFlags(const uint32_t* pFlags) { m_flags |= *pFlags; }                      // [12] @ 0x82183BF0
    virtual bool VisitAddFlags(const uint32_t* pFlags) { AddFlags(pFlags); return true; }      // [13] @ 0x82270FB8
    virtual void CommitState() {}                                     // [14] makes the updated state readable
    virtual void SetPort(int32_t index, const cmNodePort* pPort) = 0; // [15]
    virtual void RegisterPorts() = 0;                                 // [16] sets m_outputType from the port types
    virtual void AllocateState() {}                                   // [17]
    virtual void VisitPorts(cmPortVisitor* pVisitor) = 0;             // [18]

    int32_t  m_outputType = CM_DIM_NONE;  // +0x04  cmDimType
    uint32_t m_flags = 0;                 // +0x08

protected:
    void TransformValue(cmValue* pValue, const cmMatrix34* pMatrix) const;
};

void cmVisitPort(const cmNodePort& port, cmPortVisitor* pVisitor);  // @ 0x82271038
/** VisitStart for all operators that a port reads. Expanded inline in the original. */
void cmVisitPortToStart(const cmNodePort& port);
/** VisitUpdate for all operators that a port reads. Expanded inline in the original. */
void cmVisitPortToUpdate(const cmNodePort& port);

/**
 * cmEvaluatedOperator — getters for the types an operator does not produce. The original reports an error in debug
 * builds and leaves the output unwritten.
 */
class cmEvaluatedOperator : public cmOperator {
public:
    void EvaluatePointer(void** ppOut) override;  // @ 0x82262268
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x82262258
    void EvaluateBool(bool* pOut) override;  // @ 0x82262248
    void EvaluateFloat(float* pOut) override;  // @ 0x82262238
    void EvaluateInteger(int32_t* pOut) override;  // @ 0x82262228
};

/** cmSourceOperator — operator without ports. */
class cmSourceOperator : public cmEvaluatedOperator {
public:
    void SetPort(int32_t /*index*/, const cmNodePort* /*pPort*/) override {}
    void VisitPorts(cmPortVisitor* /*pVisitor*/) override {}
};

// Whether the port types equal the signature's inputs.
bool cmMatchPorts(const cmNodePort* pPorts, int32_t numPorts, const cmPortSignature& signature);

/** cmNaryOperator — operator with a fixed number of ports. */
template <int N>
class cmNaryOperator : public cmEvaluatedOperator {
public:
    static constexpr int kNumPorts = N;

    cmNodePort m_aPorts[N];      // +0x0C
    int32_t    m_numPorts = N;   // +0x0C + N * 8

    void SetPort(int32_t index, const cmNodePort* pPort) override { m_aPorts[index] = *pPort; }  // @ 0x82270B70

    // @ 0x82184B58, 0x82185E68, 0x82185EA8 for N = 1, 2 and 3
    // @ 0x82270C10, 0x82270B90, 0x82270C50, 0x82270D10, 0x82270BD0 for N = 5, 6, 7, 8 and 9
    // @ 0x82270D50, 0x82270C90, 0x82270D90, 0x82270CD0, 0x82270DD0 for N = 10, 11, 12, 13 and 14
    void VisitPorts(cmPortVisitor* pVisitor) override {
        for (const cmNodePort& port : m_aPorts) {
            cmVisitPort(port, pVisitor);
        }
    }

protected:
    // Sets m_outputType and returns true if the port types equal the signature's inputs.
    // @ 0x821854C8, 0x82185698 and 0x82185868 for N = 1, 2 and 3
    bool MatchSignature(const cmPortSignature& signature);

    // Takes the first signature that matches the connected ports. If none does, m_outputType is left alone.
    template <int NumSignatures>
    void ChooseSignature(const cmPortSignature (&aSignatures)[NumSignatures]) {
        for (const cmPortSignature signature : aSignatures) {
            if (MatchSignature(signature)) {
                return;
            }
        }
    }
};

/** cmUnaryOperator — operator with one port. Named in the type information of the derived classes. */
class cmUnaryOperator : public cmNaryOperator<1> {};

/** cmBinaryOperator — operator with two ports. Named in the type information of the derived classes. */
class cmBinaryOperator : public cmNaryOperator<2> {};

}  // namespace rage
