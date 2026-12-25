/**
 * rage_cm_action.hpp — blocks that compute something themselves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_block.hpp"

namespace rage {

/** cmAction — vtable @ 0x82052224, 0x60 bytes. The destructor (0x821793D0) only runs that of cmBlock. */
class cmAction : public cmBlock {
public:
    cmAction(const char* pName, cmBlockEnd end, const uint32_t& slotMask) : cmBlock(pName, end, slotMask) {
        m_type = CM_BLOCK_ACTION;
    }

    void Begin() override;                                  // [2]  @ 0x82260F90
    void End() override;                                    // [3]  @ 0x82260F40
    void Start(const atArray<cmNodePort>* pPorts) override; // [4]  @ 0x82261030
    void BeginSample(cmBlockUpdateData* pData) override;    // [5]  @ 0x82261058
    void Sample(cmBlockUpdateData* pData) override;         // [6]  @ 0x82261088
    virtual void OnBegin() {}                               // [11]
    virtual void OnEnd() {}                                 // [12]
    virtual void OnBeginSample(cmBlockUpdateData* /*pData*/) {}  // [13]
    virtual void OnSample(cmBlockUpdateData* pData) = 0;    // [14]
    virtual bool CanRun() = 0;                              // [15]

    float  ReadPortFloat(int index) const;                  // @ 0x822610B8
    cmVec4 ReadPortVector(int index) const;                 // @ 0x82261148

    bool      m_useFallback = false;                        // +0x58  the action could not run; m_pFallback takes the calls
    cmAction* m_pFallback = nullptr;                        // +0x5C
};

/** cmSimpleAction — an action made of functions. vtable @ 0x8205226C, 0x90 bytes */
class cmSimpleAction : public cmAction {
public:
    typedef cmFunctor<void(cmBlockUpdateData*, cmSimpleAction*)> SampleFunctor;
    typedef cmFunctor<void(cmSimpleAction*)> EndFunctor;

    cmSimpleAction(const char* pName, cmBlockEnd end, const uint32_t& slotMask, const SampleFunctor& sample,
                   const SampleFunctor& beginSample, const EndFunctor& onEnd);  // @ 0x822611D0

    void End() override;                                    // [3]  @ 0x822612A8
    void BeginSample(cmBlockUpdateData* pData) override;    // [5]  @ 0x822612F0
    void Sample(cmBlockUpdateData* pData) override;         // [6]  @ 0x82261290
    void OnSample(cmBlockUpdateData* /*pData*/) override {}
    bool CanRun() override { return true; }

private:
    SampleFunctor m_sample;                                 // +0x60
    SampleFunctor m_beginSample;                            // +0x70
    EndFunctor    m_onEnd;                                  // +0x80
};

/** cmActionCtorBase — makes actions of one kind. */
struct cmActionCtorBase {
    virtual cmBlock* Create(const char* pName) const = 0;   // [0]
};

/** cmActionCtor — for an action with a class of its own. */
template <typename T, cmBlockEnd kEnd, uint32_t kSlotMask>
struct cmActionCtor : public cmActionCtorBase {
    cmBlock* Create(const char* pName) const override { return new T(pName, kEnd, kSlotMask); }
};

/** cmSimpleActionCtor — for an action that is only one function. */
template <cmSimpleAction::SampleFunctor::Function kSample, cmBlockEnd kEnd, uint32_t kSlotMask>
struct cmSimpleActionCtor : public cmActionCtorBase {
    cmBlock* Create(const char* pName) const override {
        const auto doNothing = [](cmBlockUpdateData*, cmSimpleAction*) {};
        const auto endNothing = [](cmSimpleAction*) {};
        return new cmSimpleAction(pName, kEnd, kSlotMask, kSample, +doNothing, +endNothing);
    }
};

/** cmActionFactory — the actions of the game by name. It makes and keeps one of each. vtable @ 0x820522B4, 0x20 bytes */
class cmActionFactory : public cmBlockBank {
public:
    cmActionFactory() : cmBlockBank(CM_BLOCK_ACTION) {}
    ~cmActionFactory() override;                            // [0] @ 0x82261308, body @ 0x82261358

    void Register(const char* pName, const cmActionCtorBase* pCtor);  // @ 0x822615F8
    /** After the last Register. @ 0x82261598 */
    void FinishRegistration();
    /** Null for an unknown name. @ 0x82261420 */
    cmBlock* GetAction(const char* pName);

    /** Makes a new one, even if there is one already. @ 0x822614C8 */
    cmBlock* CreateAction(const char* pName);

private:
    cmNameTable<const cmActionCtorBase*> m_ctors;           // +0x14
};

}  // namespace rage
