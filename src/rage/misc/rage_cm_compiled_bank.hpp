/**
 * rage_cm_compiled_bank.hpp — machines from a file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage_cm_machine.hpp"

namespace rage {

class cmMachineRunner;
class fiAsciiTokenizer;

/** cmCompiledMachineBank — vtable @ 0x82037DBC, 0x34 bytes. The files have the extension "ccm". */
class cmCompiledMachineBank : public cmMachineBank {
public:
    ~cmCompiledMachineBank() override = default;            // [0] @ 0x8217F208
    /** The machines will use the parts of this runner. */
    void Begin(cmMachineRunner* pRunner) override { m_pRunner = pRunner; }  // [1] @ 0x8217F270

    /** Returns false if the file is not of the given version. */
    bool Load(fiAsciiTokenizer& tokenizer, const char* pVersion);  // TODO: 0x82180DB8, 0x9C4 bytes

    cmMachineRunner* m_pRunner = nullptr;                   // +0x1C
    uint32_t         m_unk20 = 0;                           // +0x20
    uint32_t         m_unk24 = 0;                           // +0x24
    uint32_t         m_unk28 = 0;                           // +0x28
    atArray<void*>   m_unk2C;                               // +0x2C
};

}  // namespace rage
