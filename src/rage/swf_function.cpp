/**
 * swf_function.cpp — functions that the scripts of a Flash movie define
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"

#include <cstring>

rage::swfFUNCTIONLIST g_swfFunctions;                           // @ 0x82715F98
const char* g_swfConstants[rage::swfACTIONFUNC::kMaxConstants]; // @ 0x82604D20
int32_t g_swfConstantCount = 0;                                 // @ 0x826066D8

namespace rage {

// A function object is the scope of its own code: it adds the parameters to
// the object that it is called on and passes everything else to it.

/** swfACTIONFUNC::operator= @ 0x82402FC0 | size: 0xD0 */
swfACTIONFUNC& swfACTIONFUNC::operator=(const swfACTIONFUNC& other) {
    memcpy(m_name, other.m_name, sizeof(m_name));
    m_parameterCount = other.m_parameterCount;
    memcpy(m_parameterNames, other.m_parameterNames, sizeof(m_parameterNames));
    m_registerCount = other.m_registerCount;
    m_registerParameterCount = other.m_registerParameterCount;
    memcpy(m_parameterRegisters, other.m_parameterRegisters, sizeof(m_parameterRegisters));
    m_codeLength = other.m_codeLength;
    m_code = other.m_code;
    m_bUsesRegisters = other.m_bUsesRegisters;
    memcpy(m_constants, other.m_constants, sizeof(m_constants));
    m_constantCount = other.m_constantCount;
    m_pArguments = other.m_pArguments;
    m_pSelf = other.m_pSelf;
    return *this;
}

/** swfACTIONFUNC::GotoFrame @ 0x823FF4E8 | size: 0x18 */
void swfACTIONFUNC::GotoFrame(uint16_t frame, bool execute) {
    m_pSelf->GotoFrame(frame, execute);
}

/** swfACTIONFUNC::NextFrame @ 0x823FF500 | size: 0x18 */
void swfACTIONFUNC::NextFrame(bool execute) {
    m_pSelf->NextFrame(execute);
}

/** swfACTIONFUNC::PrevFrame @ 0x823FF518 | size: 0x18 */
void swfACTIONFUNC::PrevFrame() {
    m_pSelf->PrevFrame();
}

/** swfACTIONFUNC::Play @ 0x823FF530 | size: 0x18 */
void swfACTIONFUNC::Play() {
    m_pSelf->Play();
}

/** swfACTIONFUNC::Stop @ 0x823FF548 | size: 0x18 */
void swfACTIONFUNC::Stop() {
    m_pSelf->Stop();
}

/** swfACTIONFUNC::Mark @ 0x823FF560 | size: 0x18 */
void swfACTIONFUNC::Mark() {
    m_pSelf->Mark();
}

/** swfACTIONFUNC::PlaceChild @ 0x823FF578 | size: 0x18 */
swfINSTANCE* swfACTIONFUNC::PlaceChild(uint16_t depth, uint16_t clipDepth, swfOBJECT* object) {
    return m_pSelf->PlaceChild(depth, clipDepth, object);
}

/** swfACTIONFUNC::GetMemberCount @ 0x823FF2A8 | size: 0x48 */
int swfACTIONFUNC::GetMemberCount() {
    return m_pSelf->GetMemberCount() + m_parameterCount;
}

/** swfACTIONFUNC::GetMemberByIndex @ 0x823FF3C0 | size: 0xE0 */
bool swfACTIONFUNC::GetMemberByIndex(int index, char* name, swfVALUE* value) {
    if (index < m_pSelf->GetMemberCount()) {
        return m_pSelf->GetMemberByIndex(index, name, value);
    }
    const int parameter = index - m_pSelf->GetMemberCount();
    if (parameter >= m_parameterCount) {
        return false;
    }
    strcpy(name, m_parameterNames[parameter]);
    *value = m_pArguments[parameter];
    return true;
}

/** swfACTIONFUNC::GetMember @ 0x823FF2F0 | size: 0xD0 */
bool swfACTIONFUNC::GetMember(const swfVALUE& name, swfVALUE& value) {
    char buffer[0x400];
    const char* const text = name.ToString(buffer, sizeof(buffer));
    for (int i = 0; i < m_parameterCount; ++i) {
        if (strcmp(text, m_parameterNames[i]) == 0) {
            value = m_pArguments[i];
            return true;
        }
    }
    return m_pSelf->GetMember(name, value);
}

/** swfACTIONFUNC::SetMember @ 0x823FF4A0 | size: 0x18 */
bool swfACTIONFUNC::SetMember(const swfVALUE& name, const swfVALUE& value) {
    return m_pSelf->SetMember(name, value);
}

/** swfACTIONFUNC::DeleteMember @ 0x823FF4B8 | size: 0x18 */
void swfACTIONFUNC::DeleteMember(const char* name, swfVALUE& oldValue) {
    m_pSelf->DeleteMember(name, oldValue);
}

/** swfACTIONFUNC::CallMethod @ 0x823FF4D0 | size: 0x18 */
void swfACTIONFUNC::CallMethod(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result) {
    m_pSelf->CallMethod(name, argumentCount, arguments, result);
}

/** Makes `constants` the current ones and copies the old ones to `saved`. @ 0x823FF770 | size: 0x78 */
static void SwapConstants(const char* const* constants, int count, const char** saved, int* savedCount) {
    if (saved != nullptr) {
        for (int i = 0; i < g_swfConstantCount; ++i) {
            saved[i] = g_swfConstants[i];
        }
        *savedCount = g_swfConstantCount;
    }
    for (int i = 0; i < count; ++i) {
        g_swfConstants[i] = constants[i];
    }
    g_swfConstantCount = count;
}

/** swfACTIONFUNC::Call @ 0x823FF590 | size: 0x1E0 */
void swfACTIONFUNC::Call(int, swfVALUE* arguments, swfBASE* self, swfACTIONS* actions) {
    m_pArguments = arguments;
    m_pSelf = self;
    if (!m_bUsesRegisters) {
        swfExecute(m_code, this, actions, m_codeLength, nullptr, true);
        return;
    }

    swfVALUE registers[kRegisterCount];
    registers[1] = swfVALUE(static_cast<swfBASE*>(this));
    for (int i = 0; i < m_registerParameterCount; ++i) {
        registers[m_parameterRegisters[i]] = arguments[i];
    }
    GetMember(swfVALUE("_root"), registers[m_registerParameterCount + 3]);
    GetMember(swfVALUE("_parent"), registers[m_registerParameterCount + 4]);
    GetMember(swfVALUE("_global"), registers[m_registerParameterCount + 5]);

    const char* savedConstants[kMaxConstants];
    int savedCount = kMaxConstants;
    SwapConstants(m_constants, m_constantCount, savedConstants, &savedCount);
    swfExecute(m_code, this, actions, m_codeLength, registers, true);
    if (savedCount > 0) {
        memcpy(g_swfConstants, savedConstants, savedCount * sizeof(savedConstants[0]));
    }
    g_swfConstantCount = savedCount;
}

/** swfFUNCTIONLIST::Append @ 0x824032F0 | size: 0x170 */
swfACTIONFUNC& swfFUNCTIONLIST::Append() {
    if (m_count == m_capacity) {
        m_capacity = static_cast<uint16_t>(m_capacity + 16);
        swfACTIONFUNC* const functions = new swfACTIONFUNC[m_capacity];
        for (uint16_t i = 0; i < m_count; ++i) {
            functions[i] = m_pFunctions[i];
        }
        delete[] m_pFunctions;
        m_pFunctions = functions;
    }
    return m_pFunctions[m_count++];
}

/** swfACTIONS::CallFunction @ 0x82403090 | size: 0x1E0 */
void swfACTIONS::CallFunction(const char* name, int argumentCount, swfVALUE* arguments, swfVALUE& result,
                              swfBASE* scope) {
    if (strcmp(name, "clearInterval") == 0) {
        rage_DebugLog("clearInterval not implemented\n");
        return;
    }

    swfVALUE member;
    if (scope != nullptr && scope->GetMember(swfVALUE(name), member)) {
        const int oldDepth = g_swfStackDepth;
        member.m_object->Call(argumentCount, arguments, scope, this);
        if (g_swfStackDepth > oldDepth) {
            result = swfPopValue();
        }
        return;
    }

    for (int i = 0; i < g_swfFunctions.m_count; ++i) {
        swfACTIONFUNC& function = g_swfFunctions.m_pFunctions[i];
        if (strcmp(name, function.m_name) == 0) {
            const int oldDepth = g_swfStackDepth;
            function.Call(argumentCount, arguments, scope, this);
            if (g_swfStackDepth > oldDepth) {
                result = swfPopValue();
            }
            return;
        }
    }
    rage_DebugLog("Function %s not found\n", name);
}

}  // namespace rage
