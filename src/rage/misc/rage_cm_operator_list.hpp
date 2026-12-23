/**
 * rage_cm_operator_list.hpp — the operators that a block of a camera machine runs each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/at_array.hpp"
#include "rage_cm_base.hpp"

namespace rage {

typedef atArray<cmOperator*> cmOperatorArray;

/** Starts the state of all operators afresh. An operator starts those that it reads first. @ 0x822720B8 */
void cmStartOperators(cmOperatorArray& operators);
/**
 * cmTransformOperators @ 0x82272150 | size: 0x68 — moves the stored vectors of all operators.
 *
 * The original passes one more argument on, which is 1 if the whole world moves and 0 otherwise.
 * No operator reads it.
 */
template <typename T>
void cmTransformOperators(atArray<T*>& operators, const cmMatrix34* pMatrix) {
    for (T* pOperator : operators) {
        pOperator->TransformState(pMatrix);
    }
}
/**
 * Advances all operators by one frame. Except for those with kCommitsAtOnce, an operator reads
 * the state that the others had before. @ 0x822721B8
 */
void cmUpdateOperators(cmOperatorArray& operators);

/** Connects the first port of an operator that needs no other. @ 0x8217F138 */
cmOperator* cmConnectOperator(cmOperator* pOperator, const cmNodePort& port);
/** The same for an operator with three ports. @ 0x82183B50 */
cmOperator* cmConnectOperator(cmOperator* pOperator, const cmNodePort& port0, const cmNodePort& port1,
                              const cmNodePort& port2);
/** For an operator whose ports have all been set. @ 0x82270FE8 */
void cmFinishOperator(cmOperator* pOperator);

/**
 * cmCachedOperator — reads its port once per frame and keeps the value. vtable @ 0x8205627C, 0x20 bytes
 *
 * With kLatched, the value of the last frame can be given again when the block starts anew.
 */
class cmCachedOperator : public cmNaryOperator<1> {
public:
    explicit cmCachedOperator(int32_t dim);                 // @ 0x82271690
    ~cmCachedOperator() override;                           // [0] @ 0x82271778

    // The functions at the first address only jump to the second one.
    void EvaluatePointer(void** ppOut) override;            // @ 0x82271898, 0x822724B8
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x822718A8, 0x82272658
    void EvaluateBool(bool* pOut) override;                 // @ 0x82271890, 0x822723E8
    void EvaluateFloat(float* pOut) override;               // @ 0x822718A0, 0x82272588
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x82271898, 0x822724B8
    void RegisterPorts() override {}

    // The list runs these operators itself, so a walk through the graph of a value ends here.
    bool VisitStart() override { return false; }                                // @ 0x8210CAF8
    bool VisitUpdate() override { return false; }                               // @ 0x8210CAF8
    bool VisitAddFlags(const uint32_t* /*pFlags*/) override { return false; }   // @ 0x8210CAF8

    /** Passes kLatched and kCommitsAtOnce on to all operators that it reads. @ 0x822717F0 */
    void PassFlagsOn();

    cmValue* m_pLastValue;                                  // +0x18  owned
    cmValue* m_pValue;                                      // +0x1C  owned

private:
    void EnsureEvaluated();
};

/** cmCachedOperatorList — the cached operators of a block, with the condition to start each anew. */
class cmCachedOperatorList {
public:
    ~cmCachedOperatorList();                                // @ 0x822718B0

    /** Adds an operator that caches a port, and returns the port to use instead. @ 0x822719B0 */
    cmNodePort Add(const cmNodePort& port);
    /** Adds an operator that has yet to be connected. @ 0x82271AB0 */
    cmCachedOperator* Add(int32_t dim);

    /** Keeps the values of this frame. @ 0x82272030 */
    void StoreLastValues();
    /** Starts those anew whose condition is true. @ 0x82271B60 */
    void Restart();
    /** Gets the values of this frame. @ 0x82271EF0 */
    void Evaluate();
    /** Forgets the values of this frame. Expanded inline in the original. */
    void Invalidate() {
        for (cmCachedOperator* pOperator : m_operators) {
            pOperator->m_flags &= ~cmOperator::kEvaluated;
        }
    }

    atArray<cmCachedOperator*> m_operators;                 // +0x00  owned
    atArray<cmNodePort>        m_restartConditions;         // +0x08  unconnected: never. Its Append is 0x822722B0
};

}  // namespace rage
