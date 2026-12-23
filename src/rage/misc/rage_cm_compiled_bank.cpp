/**
 * rage_cm_compiled_bank.cpp — machines from a file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_cm_compiled_bank.hpp"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "rage/fiAsciiTokenizer.hpp"
#include "rage_cm_runner.hpp"

extern "C" void nop_8240E6D0(const char* pFormat, ...);  // debug text, compiled out
/** Whether the next token is this one. Another one stays in the stream. @ 0x822E5908 */
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);
/** Reads up to the end of the line and returns the length. @ 0x822E5A70 */
extern "C" int util_5A70(void* tokenizer, void* buffer, int maxLength, int delimiter, int skipBlanks);

namespace rage {

/** cmPrintMessage @ 0x8217F1A8 | size: 0x5C — for errors in machine files. */
void cmPrintMessage(const char* pFormat, ...) {
    char text[0x110];
    va_list arguments;
    va_start(arguments, pFormat);
    std::vsnprintf(text, sizeof(text), pFormat, arguments);
    va_end(arguments);
    nop_8240E6D0(text);
}

namespace {

constexpr const char* kVersion = "1.6";
constexpr const char* kMachineVersion = "pongcam.1";

/** What kind of cached operator an item describes. */
constexpr int32_t kWithRestartCondition = 2;

/** Reads a token that has no use here. */
void SkipToken(fiAsciiTokenizer& tokenizer) {
    char unused;
    tokenizer.GetToken(&unused, 1);
}

/** Reads one of the tokens of which only the first letter counts. */
template <int kSize>
char ReadLetter(fiAsciiTokenizer& tokenizer) {
    char token[kSize];
    tokenizer.GetToken(token, kSize);
    return token[0];
}

char* DuplicateString(const char* pText) {
    char* const pCopy = new char[std::strlen(pText) + 1];
    std::strcpy(pCopy, pText);
    return pCopy;
}

/** ReadLine @ 0x8217F920 | size: 0xB4 — the next line that is not empty, allocated with new. */
char* ReadLine(fiAsciiTokenizer& tokenizer) {
    char line[0x200];
    while (util_5A70(&tokenizer, line, sizeof(line), '\n', 0) == 0) {
    }
    return DuplicateString(line);
}

bool IsNumber(const char* pText) {
    for (; *pText != '\0'; pText++) {
        if (*pText < '0' || *pText > '9') {
            return false;
        }
    }
    return true;
}

/** The file has either the name of a value or its index. */
int32_t FindValue(const char* pName, const cmValueSet& values) {
    return IsNumber(pName) ? std::atoi(pName) : values.FindIndex(pName);
}

/** Bits 0 to 2 of the number in the file are the flags kWorldSpace, kCommitsAtOnce and kLatched. */
void ReadFlags(fiAsciiTokenizer& tokenizer, cmOperator* pOperator) {
    const int32_t flags = tokenizer.GetInt();
    if ((flags & 1) != 0) {
        pOperator->m_flags |= cmOperator::kWorldSpace;
    }
    if ((flags & 2) != 0) {
        pOperator->m_flags |= cmOperator::kCommitsAtOnce;
    }
    if ((flags & 4) != 0) {
        pOperator->m_flags |= cmOperator::kLatched;
    }
}

template <typename T>
T* CreateProbeOperator(cmProbe* pProbe, cmDimType type) {
    T* const pOperator = new T;
    pOperator->m_outputType = type;
    pOperator->m_pProbe = pProbe;
    return pOperator;
}

/** What a probe has found out, or null for an unknown name. */
cmOperator* CreateProbeOperator(const char* pName, cmProbe* pProbe) {
    if (std::strcmp(pName, "hit") == 0) {
        return CreateProbeOperator<cmHitProbe>(pProbe, CM_DIM_BOOL);
    }
    if (std::strcmp(pName, "depth") == 0) {
        return CreateProbeOperator<cmDepthProbe>(pProbe, CM_DIM_FLOAT);
    }
    if (std::strcmp(pName, "position") == 0) {
        return CreateProbeOperator<cmPositionProbe>(pProbe, CM_DIM_VECTOR);
    }
    if (std::strcmp(pName, "normal") == 0) {
        return CreateProbeOperator<cmNormalProbe>(pProbe, CM_DIM_VECTOR);
    }
    return nullptr;
}

}  // namespace

// ── Values ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCompiledMachineBank::ReadType @ 0x82180CA8 | size: 0x110 */
cmDimType cmCompiledMachineBank::ReadType(fiAsciiTokenizer& tokenizer) {
    switch (ReadLetter<4>(tokenizer)) {
        case 'B': return CM_DIM_BOOL;
        case 'F': return CM_DIM_FLOAT;
        case 'I': return CM_DIM_INT;
        case 'P': return CM_DIM_POINTER;
        case 'V': return CM_DIM_VECTOR;
        default:  return CM_DIM_NONE;
    }
}

/** cmCompiledMachineBank::ReadValue @ 0x8217F278 | size: 0x644 */
bool cmCompiledMachineBank::ReadValue(fiAsciiTokenizer& tokenizer, cmNodePort* pPort) {
    char name[0x40];
    const char letter = ReadLetter<0x10>(tokenizer);
    switch (letter) {
        case 'A': {
            tokenizer.GetToken(name, sizeof(name));
            cmValueSet& parameters = *m_pRunner->m_pParameters;
            const int32_t index = FindValue(name, parameters);
            if (index < 0 || index >= parameters.GetCount()) {
                cmPrintMessage("The .ccm file refers to a parameter (%s) that doesn't exist", name);
                return false;
            }
            *pPort = cmNodePort(parameters.GetValue(index));
            return true;
        }
        case 'C':
            *pPort = cmNodePort(m_pRunner->m_pConstants->m_values[tokenizer.GetInt()]);
            return true;
        case 'D': {
            tokenizer.GetToken(name, sizeof(name));
            cmValueSet& values = *m_pRunner->m_pValues;
            const int32_t index = FindValue(name, values);
            // The original accepts the first index that is too large.
            if (index < 0 || index > values.GetCount()) {
                cmPrintMessage("The .ccm file refers to a DOF (%s) that doesn't exist", name);
                return false;
            }
            *pPort = cmNodePort(values.GetValue(index));
            return true;
        }
        case 'F':
            *pPort = cmNodePort(m_ppOperators[tokenizer.GetInt()]);
            return true;
        case 'G':
            *pPort = cmNodePort(m_pRunner->m_data.m_pCachedOperators->m_operators[tokenizer.GetInt()]);
            return true;
        case 'H':
            *pPort = m_pBlock->m_done;
            return true;
        case 'I':
        case 'T': {
            // Both do the same in the original as well.
            tokenizer.GetToken(name, sizeof(name));
            const cmValueSet& tuning = *m_pRunner->m_data.m_pTuning;
            const int32_t index = FindValue(name, tuning);
            if (index < 0 || index >= tuning.GetCount()) {
                cmPrintMessage(letter == 'I'
                    ? "Indirect tunable %s was in camera description (.ccm) file, but isn't in current code"
                    : "Tunable %s was in camera description (.ccm) file, but isn't in current code", name);
                return false;
            }
            *pPort = cmNodePort(m_pRunner->m_pOperators->CreateTunable(index, &tuning));
            return true;
        }
        case 'L':
            *pPort = cmNodePort(m_pBlock->m_cachedOperators.m_operators[tokenizer.GetInt()]);
            return true;
        case 'R': {
            const cmDimType type = ReadType(tokenizer);
            const int32_t index = tokenizer.GetInt();
            cmControlRef* const pReference = new cmControlRef;
            pReference->m_outputType = type;
            pReference->m_index = index;
            pReference->m_pBlock = m_pBlock;
            *pPort = cmNodePort(pReference);
            return true;
        }
        default:
            return false;
    }
}

/** cmCompiledMachineBank::SkipValue @ 0x8217F8C0 | size: 0x60 */
void cmCompiledMachineBank::SkipValue(fiAsciiTokenizer& tokenizer) {
    ReadLetter<0x10>(tokenizer);
    SkipToken(tokenizer);
}

/** cmCompiledMachineBank::ReadOperator @ 0x8217F9D8 | size: 0xD9C */
cmOperator* cmCompiledMachineBank::ReadOperator(const char* pName, cmBlock* pBlock, fiAsciiTokenizer& tokenizer) {
    if (pName[0] == '*') {
        return ReadSpecialOperator(pName + 1, pBlock, tokenizer);
    }

    cmOperator* const pOperator = m_pRunner->m_pOperators->Create(pName, pBlock);
    if (pOperator == nullptr) {
        cmPrintMessage("Couldn't create operator named '%s'", pName);
        return nullptr;
    }
    const int32_t portCount = tokenizer.GetInt();
    for (int32_t i = 0; i < portCount; i++) {
        cmNodePort port;
        if (!ReadValue(tokenizer, &port)) {
            return nullptr;
        }
        pOperator->SetPort(i, &port);
    }
    cmFinishOperator(pOperator);
    return pOperator;
}

cmOperator* cmCompiledMachineBank::ReadSpecialOperator(const char* pName, cmBlock* pBlock,
                                                       fiAsciiTokenizer& tokenizer) {
    cmOperatorSet* const pOperators = m_pRunner->m_pOperators;
    atArray<cmProbe>& sharedProbes = *m_pRunner->m_data.m_pProbes;

    // The second argument of each is the number of ports.
    if (std::strcmp(pName, "material") == 0) {
        fiAsciiTokenizer_CheckToken(&tokenizer, "2", true);
        const char owner = ReadLetter<4>(tokenizer);
        const int32_t index = tokenizer.GetInt();
        SkipToken(tokenizer);
        const char* const pMaterialName = ReadLine(tokenizer);
        if (owner != 'P' && owner != 'Q') {
            return nullptr;
        }
        cmProbe* const pProbe = owner == 'P' ? &sharedProbes[index] : &pBlock->m_probes[index];
        cmMaterialProbe* const pOperator = CreateProbeOperator<cmMaterialProbe>(pProbe, CM_DIM_BOOL);
        pOperator->m_pMaterialName = pMaterialName;
        return pOperator;
    }

    const bool isGraph = std::strcmp(pName, "graph") == 0;
    if (isGraph || std::strcmp(pName, "print") == 0 || std::strcmp(pName, "sprint") == 0) {
        fiAsciiTokenizer_CheckToken(&tokenizer, isGraph ? "3" : "2", true);
        cmOperator* const pOperator = pOperators->Create(pName, pBlock);
        cmNodePort port;
        for (int32_t i = 0; i < (isGraph ? 2 : 1); i++) {
            if (!ReadValue(tokenizer, &port)) {
                return nullptr;
            }
            pOperator->SetPort(i, &port);
        }
        cmFinishOperator(pOperator);
        SkipToken(tokenizer);
        ReadLine(tokenizer);        // the text to print; the original leaks it
        return pOperator;
    }

    const bool isInfo = std::strcmp(pName, "info") == 0;
    if (isInfo || std::strcmp(pName, "devarg") == 0) {
        fiAsciiTokenizer_CheckToken(&tokenizer, "1", true);
        cmOperator* const pOperator = pOperators->Create(pName, pBlock);
        SkipToken(tokenizer);
        const char* const pText = ReadLine(tokenizer);
        // The original also writes it behind the end of a cmInfo, which has no place for it.
        if (!isInfo) {
            static_cast<cmDevArg*>(pOperator)->m_pName = pText;
        }
        cmFinishOperator(pOperator);
        return pOperator;
    }

    // The rest ask a block or a probe for something. The type of the argument is a letter.
    fiAsciiTokenizer_CheckToken(&tokenizer, "1", true);
    const char owner = ReadLetter<4>(tokenizer);
    const int32_t index = tokenizer.GetInt();

    if (std::strcmp(pName, "active") == 0) {
        if (owner != 'B') {
            nop_8240E6D0("Active operator isn't taking a block argument");
            return nullptr;
        }
        cmBlock* const pSource = m_ppBlocks[index];
        if (pSource->m_pIsRunning == nullptr) {
            pSource->m_pIsRunning = new cmValue(CM_DIM_BOOL);
        }
        cmPassThrough* const pOperator = pOperators->CreatePassThrough();
        cmConnectOperator(pOperator, cmNodePort(pSource->m_pIsRunning));
        return pOperator;
    }
    if (std::strcmp(pName, "startframe") == 0) {
        if (owner != 'B') {
            nop_8240E6D0("StartFrame operator isn't taking a block argument");
            return nullptr;
        }
        const cmValue* const pIsNew = m_ppBlocks[index]->m_pIsNew;
        cmPassThrough* const pOperator = pOperators->CreatePassThrough();
        cmConnectOperator(pOperator, cmNodePort(pIsNew));
        return pOperator;
    }

    if (owner == 'P') {
        return CreateProbeOperator(pName, &sharedProbes[index]);
    }
    return owner == 'Q' ? CreateProbeOperator(pName, &pBlock->m_probes[index]) : nullptr;
}

/** cmCompiledMachineBank::SkipOperator @ 0x82180778 | size: 0x3B4 */
void cmCompiledMachineBank::SkipOperator(fiAsciiTokenizer& tokenizer) {
    char token[0x20];
    tokenizer.GetToken(token, sizeof(token));
    const int32_t portCount = tokenizer.GetInt();
    if (token[0] != '*') {
        for (int32_t i = 0; i < portCount; i++) {
            SkipValue(tokenizer);
        }
        return;
    }

    const char* const pName = token + 1;
    const bool isGraph = std::strcmp(pName, "graph") == 0;
    if (std::strcmp(pName, "material") == 0) {
        SkipToken(tokenizer);
        SkipToken(tokenizer);
        SkipToken(tokenizer);
        tokenizer.SkipLine();
    } else if (isGraph || std::strcmp(pName, "print") == 0 || std::strcmp(pName, "sprint") == 0) {
        if (isGraph) {
            SkipValue(tokenizer);
        }
        SkipValue(tokenizer);
        SkipToken(tokenizer);
        tokenizer.SkipLine();
    } else if (std::strcmp(pName, "devarg") == 0 || std::strcmp(pName, "info") == 0) {
        SkipToken(tokenizer);
        tokenizer.SkipLine();
    } else if (std::strcmp(pName, "active") == 0 || std::strcmp(pName, "startframe") == 0) {
        SkipToken(tokenizer);
        SkipToken(tokenizer);
    } else {
        // Of a probe. ReadSpecialOperator reads one token less here.
        SkipToken(tokenizer);
        SkipToken(tokenizer);
        SkipToken(tokenizer);
    }
}

/** cmCompiledMachineBank::ReadPort @ 0x82180B30 | size: 0x174 */
bool cmCompiledMachineBank::ReadPort(fiAsciiTokenizer& tokenizer, cmBlock* pBlock, cmNodePort* pPort) {
    SkipToken(tokenizer);
    const int32_t operatorCount = tokenizer.GetInt();
    if (operatorCount == 0) {
        return ReadValue(tokenizer, pPort);
    }

    m_ppOperators = new cmOperator*[operatorCount];
    for (int32_t i = 0; i < operatorCount; i++) {
        char name[0x40];
        tokenizer.GetToken(name, sizeof(name));
        m_ppOperators[i] = ReadOperator(name, pBlock, tokenizer);
        if (m_ppOperators[i] == nullptr) {
            return false;
        }
    }
    *pPort = cmNodePort(m_ppOperators[operatorCount - 1]);
    delete[] m_ppOperators;
    return true;
}

// ── Probes ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCompiledMachineBank::ReadSharedProbe @ 0x82181CF0 | size: 0x240 */
bool cmCompiledMachineBank::ReadSharedProbe(fiAsciiTokenizer& tokenizer, int32_t index) {
    const char shape = ReadLetter<0x10>(tokenizer);
    const int32_t unk6C = tokenizer.GetInt();
    cmNodePort start, end, radius;
    switch (shape) {
        case '-': {
            if (!ReadPort(tokenizer, nullptr, &start) || !ReadPort(tokenizer, nullptr, &end)) {
                return false;
            }
            cmProbe& probe = (*m_pRunner->m_data.m_pProbes)[index];
            probe.m_shape = cmProbe::kSegment;
            probe.m_unk6C = unk6C;
            probe.m_end = end;
            probe.m_start = start;
            return true;
        }
        case 'O': {
            if (!ReadPort(tokenizer, nullptr, &start) || !ReadPort(tokenizer, nullptr, &radius)) {
                return false;
            }
            cmProbe& probe = (*m_pRunner->m_data.m_pProbes)[index];
            probe.m_radius = radius;
            probe.m_unk6C = unk6C;
            probe.m_shape = cmProbe::kSphere;
            probe.m_start = start;
            return true;
        }
        case 'U': {
            if (!ReadPort(tokenizer, nullptr, &start) || !ReadPort(tokenizer, nullptr, &end) ||
                !ReadPort(tokenizer, nullptr, &radius)) {
                return false;
            }
            cmProbe& probe = (*m_pRunner->m_data.m_pProbes)[index];
            probe.m_radius = radius;
            probe.m_shape = cmProbe::kSweptSphere;
            probe.m_unk6C = unk6C;
            probe.m_end = end;
            probe.m_start = start;
            return true;
        }
        default:
            return true;
    }
}

/** cmCompiledMachineBank::ReadBlockProbe @ 0x82181AB0 | size: 0x240 */
bool cmCompiledMachineBank::ReadBlockProbe(fiAsciiTokenizer& tokenizer, cmBlock* pBlock) {
    const char shape = ReadLetter<0x10>(tokenizer);
    const int32_t unk6C = tokenizer.GetInt();
    cmNodePort start, end, radius;
    switch (shape) {
        case '-': {
            if (!ReadPort(tokenizer, pBlock, &start) || !ReadPort(tokenizer, pBlock, &end)) {
                return false;
            }
            cmProbe& probe = pBlock->m_probes.Append();
            probe.m_start = start;
            probe.m_end = end;
            probe.m_shape = cmProbe::kSegment;
            probe.m_unk6C = unk6C;
            return true;
        }
        case 'O': {
            if (!ReadPort(tokenizer, pBlock, &start) || !ReadPort(tokenizer, pBlock, &radius)) {
                return false;
            }
            cmProbe& probe = pBlock->m_probes.Append();
            probe.m_start = start;
            probe.m_radius = radius;
            probe.m_shape = cmProbe::kSphere;
            probe.m_unk6C = unk6C;
            return true;
        }
        case 'U': {
            if (!ReadPort(tokenizer, pBlock, &start) || !ReadPort(tokenizer, pBlock, &end) ||
                !ReadPort(tokenizer, pBlock, &radius)) {
                return false;
            }
            cmProbe& probe = pBlock->m_probes.Append();
            probe.m_start = start;
            probe.m_end = end;
            probe.m_radius = radius;
            probe.m_shape = cmProbe::kSweptSphere;
            probe.m_unk6C = unk6C;
            return true;
        }
        default:
            return true;
    }
}

// ── Blocks ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCompiledMachineBank::ReadState @ 0x82181780 | size: 0x330 */
bool cmCompiledMachineBank::ReadState(fiAsciiTokenizer& tokenizer, cmSimple* pSimple, cmMachine* pMachine,
                                      cmStateMachine* pStateMachine) {
    const int32_t blockIndex = tokenizer.GetInt();
    const int32_t portCount = tokenizer.GetInt();
    const int32_t transitionCount = tokenizer.GetInt();

    cmMachine* const pOwner = pSimple != nullptr ? pSimple : pMachine;
    cmStateMachine* const pStates = pSimple != nullptr ? pSimple->m_stateMachines[0] : pStateMachine;
    const int32_t state = pStates->AddState(m_ppBlocks[blockIndex]);

    for (int32_t i = 0; i < portCount; i++) {
        SkipToken(tokenizer);
        tokenizer.GetInt();
        tokenizer.GetInt();
        if (!ReadPort(tokenizer, pOwner, &pStates->m_states[state]->m_ports.Append())) {
            return false;
        }
    }

    for (int32_t i = 0; i < transitionCount; i++) {
        SkipToken(tokenizer);
        const char type = ReadLetter<0x10>(tokenizer);
        const int32_t from = tokenizer.GetInt();
        const int32_t to = tokenizer.GetInt();
        const bool hasCondition = tokenizer.GetInt() != 0;

        cmTransition* pTransition = nullptr;
        if (type == 'E') {          // for the end of the block
            pTransition = pStates->AddTransition(from, to);
            pStates->m_states[from]->m_pNext = pTransition;
        } else if (type == 'R') {
            pTransition = pStates->AddTransition(from, to);
        }
        if (hasCondition) {
            cmNodePort condition;
            if (!ReadPort(tokenizer, pOwner, &condition)) {
                return false;
            }
            pTransition->m_condition = condition;
        }
    }
    return true;
}

/** cmCompiledMachineBank::ReadBlock @ 0x82181F30 | size: 0x498 */
bool cmCompiledMachineBank::ReadBlock(fiAsciiTokenizer& tokenizer, int32_t cachedOperatorCount, int32_t itemCount,
                                      cmBlock* pBlock) {
    cmCachedOperatorList& cachedOperators = pBlock->m_cachedOperators;
    if (cachedOperatorCount > 0) {
        SkipToken(tokenizer);
        for (int32_t i = 0; i < cachedOperatorCount; i++) {
            cachedOperators.Add(ReadType(tokenizer));
            ReadFlags(tokenizer, cachedOperators.m_operators[i]);
        }
    }

    for (int32_t i = 0; i < itemCount; i++) {
        switch (ReadLetter<0x10>(tokenizer)) {
            case 'H': {
                cmNodePort done;
                if (!ReadPort(tokenizer, pBlock, &done)) {
                    return false;
                }
                pBlock->m_done = done;
                break;
            }
            case 'L': {
                const int32_t index = tokenizer.GetInt();
                const int32_t kind = tokenizer.GetInt();
                cmNodePort source;
                if (!ReadPort(tokenizer, pBlock, &source)) {
                    return false;
                }
                cmConnectOperator(cachedOperators.m_operators[index], source);
                if (kind == kWithRestartCondition) {
                    cmNodePort condition;
                    if (!ReadPort(tokenizer, pBlock, &condition)) {
                        return false;
                    }
                    cachedOperators.m_restartConditions[index] = condition;
                }
                break;
            }
            case 'N': {
                const int32_t stateCount = tokenizer.GetInt();
                const uint32_t slotMask = tokenizer.GetInt();
                cmMachine* const pMachine = static_cast<cmMachine*>(pBlock);
                cmStateMachine* const pStateMachine = pMachine->AddStateMachine(slotMask);
                for (int32_t j = 0; j < stateCount; j++) {
                    SkipToken(tokenizer);
                    if (!ReadState(tokenizer, nullptr, pMachine, pStateMachine)) {
                        return false;
                    }
                }
                break;
            }
            case 'P':
                if (!ReadBlockProbe(tokenizer, pBlock)) {
                    return true;    // sic
                }
                break;
            case 'R': {
                char name[0x20];
                tokenizer.GetToken(name, sizeof(name));
                cmReporter* const pReporter = m_pRunner->m_data.m_pReporters->Find(name);
                if (pReporter != nullptr) {
                    cmNodePort port;
                    if (!ReadPort(tokenizer, pBlock, &port)) {
                        return false;
                    }
                    cmBlockReport& report = pBlock->m_reports.Append();
                    report.m_pReporter = pReporter;
                    report.m_port = port;
                    break;
                }
                SkipToken(tokenizer);
                const int32_t operatorCount = tokenizer.GetInt();
                if (operatorCount == 0) {
                    SkipValue(tokenizer);
                }
                for (int32_t j = 0; j < operatorCount; j++) {
                    SkipOperator(tokenizer);
                }
                nop_8240E6D0("Ignoring unused report '%s' in %s block\n", name, pBlock->m_pName);
                break;
            }
            case 'S':
                if (!ReadState(tokenizer, static_cast<cmSimple*>(pBlock), nullptr, nullptr)) {
                    return false;
                }
                break;
            default:
                break;
        }
    }

    for (int32_t i = 0; i < cachedOperatorCount; i++) {
        cachedOperators.m_operators[i]->PassFlagsOn();
    }
    return true;
}

/** cmCompiledMachineBank::ReadAction @ 0x821823C8 | size: 0x1C4 */
bool cmCompiledMachineBank::ReadAction(fiAsciiTokenizer& tokenizer) {
    const int32_t index = tokenizer.GetInt();
    char name[0x40];
    tokenizer.GetToken(name, sizeof(name));
    int32_t itemCount = tokenizer.GetInt();
    itemCount += tokenizer.GetInt();
    const int32_t cachedOperatorCount = tokenizer.GetInt();
    itemCount += cachedOperatorCount;
    itemCount += tokenizer.GetInt();
    tokenizer.GetInt();             // the values that it writes; the code knows them
    ReadLetter<4>(tokenizer);       // when it ends, likewise

    // The action keeps the pointer to its name.
    cmBlock* const pAction = m_pRunner->m_pActions->CreateAction(DuplicateString(name));
    if (pAction == nullptr) {
        cmPrintMessage("Action %s in .ccm camera description not found in code", name);
        return false;
    }
    m_pBlock = pAction;
    m_ppBlocks[index] = pAction;
    return ReadBlock(tokenizer, cachedOperatorCount, itemCount, pAction);
}

/** What the file has about a machine before its items. Expanded inline in the original. */
struct MachineHeader {
    explicit MachineHeader(fiAsciiTokenizer& tokenizer) {
        m_index = tokenizer.GetInt();
        char name[0x40];
        tokenizer.GetToken(name, sizeof(name));
        m_itemCount = tokenizer.GetInt();
        m_itemCount += tokenizer.GetInt();
        m_itemCount += tokenizer.GetInt();
        m_cachedOperatorCount = tokenizer.GetInt();
        m_itemCount += m_cachedOperatorCount;
        m_itemCount += tokenizer.GetInt();
        m_slotMask = tokenizer.GetInt();
        switch (ReadLetter<4>(tokenizer)) {
            case 'i': m_end = CM_BLOCK_ENDS_AT_ONCE; break;
            case '1': m_end = CM_BLOCK_ENDS_WHEN_DONE; break;
            default:  m_end = CM_BLOCK_NEVER_ENDS; break;       // 'l'
        }
        m_pName = DuplicateString(name);
    }

    int32_t     m_index;
    const char* m_pName;
    int32_t     m_itemCount;            // cached operators count as well: each has an item for its port
    int32_t     m_cachedOperatorCount;
    uint32_t    m_slotMask;
    cmBlockEnd  m_end;
};

/** cmCompiledMachineBank::ReadSimpleMachine @ 0x82182798 | size: 0x278 */
bool cmCompiledMachineBank::ReadSimpleMachine(fiAsciiTokenizer& tokenizer) {
    const MachineHeader header(tokenizer);
    cmSimple* const pMachine = new cmSimple(header.m_pName, header.m_end, header.m_slotMask);
    pMachine->AddStateMachine(header.m_slotMask);
    AddBlock(pMachine);
    m_pBlock = pMachine;
    m_ppBlocks[header.m_index] = pMachine;
    return ReadBlock(tokenizer, header.m_cachedOperatorCount, header.m_itemCount, pMachine);
}

/** cmCompiledMachineBank::ReadMachine @ 0x82182590 | size: 0x204 */
bool cmCompiledMachineBank::ReadMachine(fiAsciiTokenizer& tokenizer) {
    const MachineHeader header(tokenizer);
    cmGang* const pMachine = CreateMachine(header.m_pName, header.m_end, header.m_slotMask);
    m_pBlock = pMachine;
    m_ppBlocks[header.m_index] = pMachine;
    return ReadBlock(tokenizer, header.m_cachedOperatorCount, header.m_itemCount, pMachine);
}

// ── The file ──────────────────────────────────────────────────────────────────────────────────────────────────────────

/** cmCompiledMachineBank::Load @ 0x82180DB8 | size: 0x9C4 */
bool cmCompiledMachineBank::Load(fiAsciiTokenizer& tokenizer, const char* /*pVersion*/) {
    char version[0x80];
    std::sprintf(version, "%s.%s", kVersion, kMachineVersion);
    char token[0x80];
    tokenizer.GetToken(token, sizeof(token));
    if (std::strcmp(token, "Version") != 0) {
        cmPrintMessage("Couldn't find version info in .ccm file");
        return false;
    }
    tokenizer.GetToken(token, sizeof(token));
    if (std::strcmp(token, version) != 0) {
        cmPrintMessage("Wrong version of camera description (.ccm) file. File version is %s, expecting %s", token,
                       version);
        return false;
    }

    SkipToken(tokenizer);
    const int32_t blockCount = tokenizer.GetInt();
    m_ppBlocks = new cmBlock*[blockCount];

    SkipToken(tokenizer);
    const int32_t cachedOperatorCount = tokenizer.GetInt();

    SkipToken(tokenizer);
    const int32_t probeCount = tokenizer.GetInt();
    for (int32_t i = 0; i < probeCount; i++) {
        m_pRunner->m_data.m_pProbes->Append();
    }

    SkipToken(tokenizer);
    const int32_t constantCount = tokenizer.GetInt();
    cmConstValueSet& constants = *m_pRunner->m_pConstants;
    for (int32_t i = 0; i < constantCount; i++) {
        switch (ReadType(tokenizer)) {
            case CM_DIM_INT:
                constants.AddInt(tokenizer.GetInt());
                break;
            case CM_DIM_FLOAT:
                constants.AddFloat(tokenizer.GetFloat());
                break;
            case CM_DIM_BOOL: {
                char value[0x20];
                tokenizer.GetToken(value, sizeof(value));
                constants.AddBool(std::strcmp(value, "true") == 0);
                break;
            }
            case CM_DIM_VECTOR: {
                cmVec4 value;
                tokenizer.GetVector3NoStage(&value.x);
                constants.AddVector(value);
                break;
            }
            default:
                break;
        }
    }

    cmCachedOperatorList& cachedOperators = *m_pRunner->m_data.m_pCachedOperators;
    if (cachedOperatorCount > 0) {
        SkipToken(tokenizer);
        for (int32_t i = 0; i < cachedOperatorCount; i++) {
            ReadFlags(tokenizer, cachedOperators.Add(ReadType(tokenizer)));
        }
    }

    // A name is followed by '/' and a class if the reporter is needed before its default value is read.
    SkipToken(tokenizer);
    cmReporterTable& reporters = *m_pRunner->m_data.m_pReporters;
    const int32_t reporterCount = tokenizer.GetInt();
    bool hasReporters = false;
    for (int32_t i = 0; i < reporterCount; i++) {
        char name[0x40];
        tokenizer.GetToken(name, sizeof(name));
        const char* pClass = nullptr;
        for (char* p = name; *p != '\0'; p++) {
            if (*p == '/') {
                *p = '\0';
                pClass = p + 1;
            }
        }
        if (pClass != nullptr) {
            hasReporters = true;
            reporters.Add(name, g_pReporterFactory->Create(pClass));
        } else {
            m_reporterNames.Append() = DuplicateString(name);
        }
    }
    reporters.Sort();

    int32_t probeIndex = 0;
    for (int32_t i = 0; i < probeCount + cachedOperatorCount + blockCount; i++) {
        bool isRead = true;
        switch (ReadLetter<4>(tokenizer)) {
            case 'A':
                isRead = ReadAction(tokenizer);
                break;
            case 'G': {
                const int32_t index = tokenizer.GetInt();
                const int32_t kind = tokenizer.GetInt();
                cmNodePort source;
                if (!ReadPort(tokenizer, nullptr, &source)) {
                    return false;
                }
                cmConnectOperator(cachedOperators.m_operators[index], source);
                if (kind == kWithRestartCondition) {
                    cmNodePort condition;
                    if (!ReadPort(tokenizer, nullptr, &condition)) {
                        return false;
                    }
                    cachedOperators.m_restartConditions[index] = condition;
                }
                break;
            }
            case 'N':
                isRead = ReadMachine(tokenizer);
                break;
            case 'P':
                isRead = ReadSharedProbe(tokenizer, probeIndex);
                probeIndex++;
                break;
            case 'S':
                isRead = ReadSimpleMachine(tokenizer);
                break;
            default:
                break;
        }
        if (!isRead) {
            return false;
        }
    }

    SkipToken(tokenizer);
    tokenizer.GetInt();             // the same number of reporters again
    for (int32_t i = 0; i < reporterCount; i++) {
        char name[0x20];
        char className[0x20];
        tokenizer.GetToken(name, sizeof(name));
        tokenizer.GetToken(className, sizeof(className));
        cmNodePort defaultValue;
        if (!ReadPort(tokenizer, nullptr, &defaultValue)) {
            return false;
        }
        cmReporter* pReporter;
        if (hasReporters) {
            pReporter = reporters.Find(name);
        } else {
            pReporter = g_pReporterFactory->Create(className);
            reporters.Add(name, pReporter);
        }
        pReporter->SetDefault(defaultValue);
    }
    reporters.Sort();

    for (int32_t i = 0; i < cachedOperatorCount; i++) {
        cachedOperators.m_operators[i]->PassFlagsOn();
    }
    delete[] m_ppBlocks;
    return true;
}

}  // namespace rage
