/**
 * rage_cm_operator_set.hpp — creates operators by the names that machine files use
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_math.hpp"
#include "rage_cm_name_table.hpp"
#include "rage_cm_operator_list.hpp"
#include "rage_cm_state.hpp"

namespace rage {

class cmBlock;

/** cmOperatorCtorBase — makes operators of one kind. */
struct cmOperatorCtorBase {
    virtual cmOperator* Create() const = 0;                 // [0]
    /** Whether the operator has to be started and updated each frame. */
    virtual bool HasState() const = 0;                      // [1]
};

/** cmOperatorCtor — for an operator that depends only on its ports. */
template <typename T>
struct cmOperatorCtor : public cmOperatorCtorBase {
    cmOperator* Create() const override { return new T; }
    bool HasState() const override { return false; }        // @ 0x8210CAF8
};

/** cmRefreshableCtor — for an operator with a state. */
template <typename T>
struct cmRefreshableCtor : public cmOperatorCtorBase {
    cmOperator* Create() const override { return new T; }
    bool HasState() const override { return true; }         // @ 0x8210CBD0
};

/** cmWorldRefreshableCtor — for an operator whose state is a place in the world. */
template <typename T>
struct cmWorldRefreshableCtor : public cmRefreshableCtor<T> {
    cmOperator* Create() const override {
        cmOperator* const pOperator = new T;
        pOperator->m_flags |= cmOperator::kWorldSpace;
        return pOperator;
    }
};

/** cmApproach2Ctor */
template <typename T, bool kIsAngle, typename T::EaseType kEase>
struct cmApproach2Ctor : public cmOperatorCtorBase {
    cmOperator* Create() const override {
        T* const pOperator = new T;
        pOperator->m_ease = kEase;
        pOperator->m_isAngle = kIsAngle;
        return pOperator;
    }
    bool HasState() const override { return true; }         // @ 0x8210CBD0
};

/** cmWorldApproach2Ctor */
template <typename T, bool kIsAngle, typename T::EaseType kEase>
struct cmWorldApproach2Ctor : public cmApproach2Ctor<T, kIsAngle, kEase> {
    cmOperator* Create() const override {
        cmOperator* const pOperator = cmApproach2Ctor<T, kIsAngle, kEase>::Create();
        pOperator->m_flags |= cmOperator::kWorldSpace;
        return pOperator;
    }
};

/** cmOperatorSet — the known kinds of operators, and the operators that belong to no block. vtable @ 0x82053060 */
class cmOperatorSet {
public:
    cmOperatorSet() { RegisterAll(); }
    virtual ~cmOperatorSet() = default;                     // [0] @ 0x82263098, body @ 0x822630E8

    void Register(const char* pName, const cmOperatorCtorBase* pCtor);  // @ 0x82266558
    /** After the last Register. @ 0x82266410 */
    void FinishRegistration();

    /**
     * Makes an operator, or returns null for an unknown name. If it has a state, it is added to those that the block
     * runs, or to those of the set if there is no block. @ 0x82266470
     */
    cmOperator* Create(const char* pName, cmBlock* pBlock);

    cmPassThrough* CreatePassThrough() { return new cmPassThrough; }    // @ 0x82263148
    /** An operator that reads a value of a set. @ 0x822631D8 */
    cmTunable* CreateTunable(int32_t index, const cmValueSet* pTuningSet);

private:
    void RegisterAll();                                     // @ 0x82263278

    // Each is expanded inline in the original.
    template <typename T>
    void Add(const char* pName) {
        Register(pName, new cmOperatorCtor<T>);
    }
    template <typename T>
    void AddRefreshable(const char* pName) {
        Register(pName, new cmRefreshableCtor<T>);
    }
    template <typename T>
    void AddWorldRefreshable(const char* pName) {
        Register(pName, new cmWorldRefreshableCtor<T>);
    }

    cmNameTable<const cmOperatorCtorBase*> m_ctors;         // +0x04

public:
    cmOperatorArray m_operators;                            // +0x10
};

}  // namespace rage
