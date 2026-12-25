/**
 * rage_cm_block.hpp — the blocks that a camera machine runs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_operator_list.hpp"
#include "rage_cm_reporter.hpp"
#include "rage_cm_state.hpp"
#include "rage_cm_value_set.hpp"

namespace rage {

class cmMachineRunner;
class cmTuningSet;

/** The degrees of freedom that a machine controls, for a camera those of cmCamSlot. */
struct cmDofState {
    cmValueSet* m_pValues;                                  // +0x00
    uint32_t    m_writtenSlots;                             // +0x04  one bit per value
    // Named by their use: the input can be written only while cmSampleCamMotorPlant::Move writes to it. The game never
    // reads them.
    bool        m_canRead;                                  // +0x08
    bool        m_canWrite;                                 // +0x09

    void MarkWritten(uint32_t slots) { m_writtenSlots |= slots; }
};

/** cmBlockUpdateData — what the blocks work on while the machine evaluates one frame. */
struct cmBlockUpdateData {
    /** Makes the output so far the input of the blocks to come. @ 0x82276EB8 */
    void CopyOutputToInput();

    cmDofState*           m_pInput = nullptr;               // +0x00
    cmDofState*           m_pOutput = nullptr;              // +0x04
    cmDofState*           m_pParameters = nullptr;          // +0x08  the values that the game gives to the machine
    cmTuningSet*          m_pTuning = nullptr;              // +0x0C
    atArray<cmProbe>*     m_pProbes = nullptr;              // +0x10
    cmReporterTable*      m_pReporters = nullptr;           // +0x14
    cmCachedOperatorList* m_pCachedOperators = nullptr;     // +0x18
    const cmMatrix34*     m_pMatrix;                        // +0x1C  how the platform moved, or null; set for each frame
    uint32_t              m_flags = 0;                      // +0x20  bits set by All_StartBehindPlayer (0) and
                                                            //        All_TransBearingToHead_MovePlatform (1)
    uint32_t              m_allSlots = 0xFFFFFFFF;          // +0x24  one bit for each value of the output
};

/** When a state ends, apart from the transitions with a condition. */
enum cmBlockEnd : int32_t {
    CM_BLOCK_ENDS_AT_ONCE   = 0,
    CM_BLOCK_ENDS_WHEN_DONE = 1,                            // when m_done is true or has reached 1
    CM_BLOCK_NEVER_ENDS     = 2,
};

enum cmBlockType : int32_t {
    CM_BLOCK_NONE    = -1,
    CM_BLOCK_ACTION  = 0,
    CM_BLOCK_MACHINE = 1,
};

/** A value that a block passes on each frame, 12 bytes. */
struct cmBlockReport {
    cmReporter* m_pReporter;                                // +0x00
    cmNodePort  m_port;                                     // +0x04
};

/** cmBlock — an action or a machine, with the operators that it needs. vtable @ 0x8205678C, 0x58 bytes */
class cmBlock {
public:
    cmBlock(const char* pName, cmBlockEnd end, const uint32_t& slotMask);  // @ 0x82277088
    virtual ~cmBlock();                                     // [0]  @ 0x82277190, body @ 0x822771E0

    virtual void OnReservedBeforeBegin() {}                 // [1] no caller found, purpose unknown
    virtual void Begin() {}                                 // [2]  when the bank starts to be used
    virtual void End();                                     // [3]  @ 0x82277280
    virtual void Start(const atArray<cmNodePort>* pPorts);  // [4]  @ 0x822772A0
    virtual void BeginSample(cmBlockUpdateData* /*pData*/) {}  // [5]  after Start
    virtual void Sample(cmBlockUpdateData* /*pData*/) {}    // [6]  computes the output
    virtual void Update(cmBlockUpdateData* pData);          // [7]  @ 0x82277360  runs the operators
    virtual void OnReservedBeforeStop() {}                  // [8] no caller found, purpose unknown
    virtual void Stop();                                    // [9]  @ 0x82277348
    /** Moves the origin of the world to the given position. */
    virtual void ShiftOrigin(const cmVec4& position);       // [10] @ 0x822774B8

    const char*                m_pName;                     // +0x04
    cmBlockType                m_type = CM_BLOCK_NONE;      // +0x08
    cmBlockEnd                 m_end;                       // +0x0C
    uint32_t                   m_slotMask;                  // +0x10  the values that the block writes
    cmNodePort                 m_done;                      // +0x14
    cmValue*                   m_pIsRunning = nullptr;      // +0x1C  owned; bool, null if nothing reads it
    cmValue*                   m_pIsNew;                    // +0x20  owned; bool, true in the first frame
    cmCachedOperatorList       m_cachedOperators;           // +0x24
    cmOperatorArray            m_operators;                 // +0x34  not owned
    atArray<cmBlockReport>     m_reports;                   // +0x3C  its Append is 0x82274900
    uint32_t                   m_reservedAfterReports = 0;  // +0x44  only cleared, purpose unknown
    uint32_t                   m_reservedBeforeProbes = 0;  // +0x48  the same
    atArray<cmProbe>           m_probes;                    // +0x4C  its Append is 0x82279AD0
    const atArray<cmNodePort>* m_pPorts = nullptr;          // +0x54  null while the block is not running
};

/** A block with a text that is put behind its name, 8 bytes. */
struct cmBlockEntry {
    const char* m_pSuffix = "";                             // +0x00  no caller sets another
    cmBlock*    m_pBlock = nullptr;                         // +0x04
};

/** cmBlockBank — vtable @ 0x820567C0, 0x14 bytes */
class cmBlockBank {
public:
    explicit cmBlockBank(cmBlockType blockType) : m_blockType(blockType) {}  // expanded inline in the original
    virtual ~cmBlockBank();                                 // [0] @ 0x82277548, body @ 0x82277598
    /** Before the first use. Only the banks of machines need the runner. */
    virtual void Begin(cmMachineRunner* pRunner);           // [1] @ 0x822776C8
    /** Empty in the game; named after its only caller, which registers the actions of a factory next. */
    virtual void BeforeRegistration() {}                    // [2]
    virtual void End();                                     // [3] @ 0x82277728

    /** All callers give an empty suffix. @ 0x82277788 */
    void AddBlock(const char* pSuffix, cmBlock* pBlock);
    /** Null for an unknown name. @ 0x82277800 */
    cmBlock* FindBlock(const char* pName) const;

protected:
    static cmBlock* FindBlock(const atArray<cmBlockEntry*>& entries, const char* pName);

    cmBlockType            m_blockType;                     // +0x04  of the blocks; named after its values, never read
    atArray<cmBlockEntry*> m_blocks;                        // +0x08  the blocks are not owned
    uint32_t               m_reservedAfterBlocks = 0;       // +0x10  only cleared, purpose unknown
};

}  // namespace rage
