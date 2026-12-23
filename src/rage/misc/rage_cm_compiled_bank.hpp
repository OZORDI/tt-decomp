/**
 * rage_cm_compiled_bank.hpp — machines from a file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_machine.hpp"

namespace rage {

class cmMachineRunner;
class cmSimple;
class fiAsciiTokenizer;

/** Debug text about an error in a machine file. @ 0x8217F1A8 */
void cmPrintMessage(const char* pFormat, ...);

/**
 * cmCompiledMachineBank — vtable @ 0x82037DBC, 0x34 bytes.
 *
 * The files have the extension "ccm" and come from a compiler that is not part of the game. They hold tokens without
 * any structure of their own, so a function that fails leaves the rest unreadable. Nothing is freed in that case.
 *
 * The first letter of an item tells what it is:
 *   in the file      A action, G shared cached operator, N machine, P shared probe, S simple machine
 *   in a block       H end condition, L cached operator, N state machine, P probe, R report, S state
 *   as a value       A parameter, C constant, D value of the last frame, F operator just read, G shared cached
 *                    operator, H end condition of the block, I and T tunable, L cached operator of the block,
 *                    R value that the state gives to the block
 */
class cmCompiledMachineBank : public cmMachineBank {
public:
    ~cmCompiledMachineBank() override = default;            // [0] @ 0x8217F208
    /** The machines will use the parts of this runner. */
    void Begin(cmMachineRunner* pRunner) override { m_pRunner = pRunner; }  // [1] @ 0x8217F270

    /** Returns false for a wrong version or an error. The version argument is not used. @ 0x82180DB8 */
    bool Load(fiAsciiTokenizer& tokenizer, const char* pVersion);

private:
    /**
     * Reads the operators that make up a value, or only the value if there are none. The port reads the last one.
     * An operator with a state belongs to the block, or to the operator set without a block. @ 0x82180B30
     */
    bool ReadPort(fiAsciiTokenizer& tokenizer, cmBlock* pBlock, cmNodePort* pPort);
    bool ReadValue(fiAsciiTokenizer& tokenizer, cmNodePort* pPort);                       // @ 0x8217F278
    /** Null if there is an error. @ 0x8217F9D8 */
    cmOperator* ReadOperator(const char* pName, cmBlock* pBlock, fiAsciiTokenizer& tokenizer);
    /** An operator whose name starts with '*' in the file, which is left out here. Part of the function above. */
    cmOperator* ReadSpecialOperator(const char* pName, cmBlock* pBlock, fiAsciiTokenizer& tokenizer);
    void SkipValue(fiAsciiTokenizer& tokenizer);                                          // @ 0x8217F8C0
    void SkipOperator(fiAsciiTokenizer& tokenizer);                                       // @ 0x82180778
    cmDimType ReadType(fiAsciiTokenizer& tokenizer);                                      // @ 0x82180CA8

    bool ReadSharedProbe(fiAsciiTokenizer& tokenizer, int32_t index);                     // @ 0x82181CF0
    bool ReadBlockProbe(fiAsciiTokenizer& tokenizer, cmBlock* pBlock);                    // @ 0x82181AB0

    bool ReadAction(fiAsciiTokenizer& tokenizer);                                         // @ 0x821823C8
    bool ReadSimpleMachine(fiAsciiTokenizer& tokenizer);                                  // @ 0x82182798
    bool ReadMachine(fiAsciiTokenizer& tokenizer);                                        // @ 0x82182590
    bool ReadBlock(fiAsciiTokenizer& tokenizer, int32_t cachedOperatorCount, int32_t itemCount,
                   cmBlock* pBlock);                                                      // @ 0x82181F30
    /** For the only state machine of a simple machine, or for the given one of another machine. @ 0x82181780 */
    bool ReadState(fiAsciiTokenizer& tokenizer, cmSimple* pSimple, cmMachine* pMachine, cmStateMachine* pStateMachine);

    cmMachineRunner* m_pRunner = nullptr;                   // +0x1C
    // These are only used by Load.
    cmOperator**     m_ppOperators = nullptr;               // +0x20  of the value that is being read
    cmBlock**        m_ppBlocks = nullptr;                  // +0x24  by the number that the file gives them
    cmBlock*         m_pBlock = nullptr;                    // +0x28  the one that is being read
    atArray<char*>   m_reporterNames;                       // +0x2C  those without a class; nothing reads them
};

}  // namespace rage
