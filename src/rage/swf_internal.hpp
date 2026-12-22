/**
 * swf_internal.hpp — state shared by the files of the Flash player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <algorithm>
#include <cstring>

#include "rage/io_mapper.hpp"
#include "rage/swf.hpp"
#include "rage/swf_definitions.hpp"

extern void rage_debugLog(const char* format, ...);             // @ 0x8240E6D0  empty in the shipped game

namespace rage {

/** Which controller button a Flash key code stands for. */
class swfINPUT {
public:
    static constexpr int kKeyLeft = 1;          // key codes of the Flash button events
    static constexpr int kKeyRight = 2;
    static constexpr int kKeyEnter = 13;
    static constexpr int kKeyUp = 14;
    static constexpr int kKeyDown = 15;
    static constexpr int kKeySpace = 32;
    static constexpr int kKeyCount = 128;
    static constexpr int kDeviceCount = 4;

    swfINPUT();                                 // @ 0x823FACA8

    /** Reads the devices that are connected. @ 0x822EAC20 */
    void Update();

    /** The button of a key, or an empty one when it has none. @ 0x823FB188 */
    ButtonState* GetKey(int key);
    bool IsKeyDown(int key);                    // @ 0x823FB1F0  the original is a copy for kKeyEnter
    bool IsKeyPressed(int key) { return CheckButtonPressed(GetKey(key)); }
    bool IsKeyReleased(int key) { return CheckButtonReleased(GetKey(key)); }

private:
    static constexpr int kButtonCount = 17;

    struct Key {
        int32_t m_device;
        int32_t m_button;                       // -1: no button
    };

    Key m_keys[kKeyCount];                      // +0x000
    int32_t m_deviceCount;                      // +0x400
    ioMapper* m_pMappers[kDeviceCount];         // +0x404
    ButtonState* m_pButtons[kDeviceCount];      // +0x414
    ButtonState m_noButton;                     // +0x424
};

/** Copies a name into a table of 128 names. Returns null when it is full. @ 0x823F9FB0 */
const char* swfInternName(const char* name);

/** Empties the table of swfInternName. */
void swfForgetNames();

/** Runs bytecode, see swf_interpreter.cpp. @ 0x823FF7E8 */
const uint8_t* swfExecute(const uint8_t* code, swfBASE* scope, swfACTIONS* actions, int length,
                          swfVALUE* registers, bool keepStack);

/** Function that a script defined. Runs in the scope of the object it is called on. [vtable @ 0x82075314] */
class swfACTIONFUNC : public swfBASE {
public:
    static constexpr int kMaxNameLength = 0x80;
    static constexpr int kMaxParameters = 8;
    static constexpr int kRegisterCount = 256;
    static constexpr int kMaxConstants = 0x500;

    void GotoFrame(uint16_t frame, bool execute) override;      // [1]  @ 0x823FF4E8
    void NextFrame(bool execute) override;                      // [2]  @ 0x823FF500
    void PrevFrame() override;                                  // [3]  @ 0x823FF518
    void Play() override;                                       // [4]  @ 0x823FF530
    void Stop() override;                                       // [5]  @ 0x823FF548
    void Mark() override;                                       // [6]  @ 0x823FF560
    swfINSTANCE* PlaceChild(uint16_t depth, uint16_t clipDepth, swfOBJECT* object) override;    // [7] @ 0x823FF578
    int GetMemberCount() override;                              // [8]  @ 0x823FF2A8
    bool GetMemberByIndex(int index, char* name, swfVALUE* value) override;     // [9]  @ 0x823FF3C0
    bool GetMember(const swfVALUE& name, swfVALUE& value) override;             // [10] @ 0x823FF2F0
    bool SetMember(const swfVALUE& name, const swfVALUE& value) override;       // [11] @ 0x823FF4A0
    void DeleteMember(const char* name, swfVALUE& oldValue) override;           // [12] @ 0x823FF4B8
    void CallMethod(const char* name, int argumentCount, swfVALUE* arguments,
                    swfVALUE& result) override;                                 // [13] @ 0x823FF4D0
    void Call(int argumentCount, swfVALUE* arguments, swfBASE* self, swfACTIONS* actions) override; // [14] @ 0x823FF590

    char m_name[kMaxNameLength];                                // +0x0004  empty for a function without a name
    int32_t m_parameterCount = 0;                               // +0x0084
    char m_parameterNames[kMaxParameters][kMaxNameLength];      // +0x0088  not used with registers
    int32_t m_registerCount = 0;                                // +0x0488  not read
    int32_t m_registerParameterCount = 0;                       // +0x048C
    int32_t m_parameterRegisters[kRegisterCount];               // +0x0490
    int32_t m_codeLength = 0;                                   // +0x0890
    const uint8_t* m_code;                                      // +0x0894
    bool m_bUsesRegisters = false;                              // +0x0898
    const char* m_constants[kMaxConstants];                     // +0x089C  those that were valid at the definition
    int32_t m_constantCount;                                    // +0x1C9C
    swfVALUE* m_pArguments;                                     // +0x1CA0  of the current call
    swfBASE* m_pSelf;                                           // +0x1CA4  of the current call
};

/** The functions that were defined with DefineFunction. */
struct swfFUNCTIONLIST {
    ~swfFUNCTIONLIST() { delete[] m_pFunctions; }

    /** Makes room for one more and returns it. @ 0x824032F0 */
    swfACTIONFUNC& Append();

    swfACTIONFUNC* m_pFunctions = nullptr;                      // +0x00
    uint16_t m_count = 0;                                       // +0x04
    uint16_t m_capacity = 0;                                    // +0x06
};

/** Takes the top of the stack; 0 when it is empty. @ 0x82403270 */
swfVALUE swfPopValue();

void swfRegisterBuiltins();                                     // @ 0x823FDFA8

}  // namespace rage

// ─── Current context ─────────────────────────────────────────────────────────

extern rage::swfCONTEXT* g_pSwfContext;                         // @ 0x82602814
extern rage::swfFILE* g_pSwfFile;                               // @ 0x82602838
extern rage::swfINSTANCE* g_pSwfRoot;                           // @ 0x82602828
extern rage::swfINSTANCE* g_pSwfFocus;                          // @ 0x8260281C
extern rage::swfSYMTAB* g_pSwfBuiltins;                         // @ 0x82602818
extern rage::swfSCRIPTOBJECT* g_pSwfGlobal;                     // @ 0x8260282C
extern rage::swfSCRIPTOBJECT* g_pSwfStage;                      // @ 0x82602834

extern rage::atPoolBase* g_pSwfInstancePool;                    // @ 0x82604C50
extern rage::atPoolBase* g_pSwfSymbolPool;                      // @ 0x82604C54
extern rage::atPoolBase* g_pSwfArrayPool;                       // @ 0x82604C58
extern rage::atPoolBase* g_pSwfEventPool;                       // @ 0x82604C5C
extern rage::atPoolBase* g_pSwfObjectPool;                      // @ 0x82604C60
extern rage::atPoolBase* g_pSwfStringPool;                      // @ 0x82602844

// ─── Script state ────────────────────────────────────────────────────────────

constexpr int kSwfStringBufferSize = 0x400;
extern char g_swfStringBuffer[kSwfStringBufferSize];            // @ 0x82604850
constexpr int kSwfStackSize = 96;
extern rage::swfVALUE g_swfStack[kSwfStackSize];                // @ 0x82715C98
extern int32_t g_swfStackDepth;                                 // @ 0x82604D1C
extern const char* g_swfConstants[rage::swfACTIONFUNC::kMaxConstants];
                                                                                     // @ 0x82604D20
extern int32_t g_swfConstantCount;                              // @ 0x826066D8
extern rage::swfFUNCTIONLIST g_swfFunctions;                    // @ 0x82715F98
extern bool g_bSwfTeardown;                                     // @ 0x825F5CFD  set while the instances are deleted

using swfCOMMANDHANDLER = void (*)(const char* command, rage::swfVALUE* arguments);
extern swfCOMMANDHANDLER g_flashCommandHandler;                 // @ 0x826066D4

// ─── Input ───────────────────────────────────────────────────────────────────

extern rage::swfINPUT* g_pSwfInput;                             // @ 0x82604848

// ─── Drawing ─────────────────────────────────────────────────────────────────

extern "C" {
// Device states: the wanted values, and those of the last draw call.
constexpr int kGrcStateUnk18 = 6;
constexpr int kGrcStateUnk24 = 9;
extern int32_t g_grcState[22];                                  // @ 0x825EBBD8
extern int32_t g_grcDeviceState[22];                            // @ 0x825EBB80
extern uint32_t g_grmShaderFx_flushRequired;                    // @ 0x825EBB1C  one bit per state that differs
extern uint32_t g_grmShaderFx_forceResetFlag;                   // @ 0x825EBAB4  four bits per texture group
void hudFlashBase_B138_g();                                     // @ 0x8215B138  sends the states that differ
void hudFlashBase_76F8_g(int group, int stage, void* texture);  // @ 0x820F76F8  selects a texture
}

/** Clears the colour, or the depth and stencil. */
void grcClear(bool clearColor, uint32_t color, bool clearDepth, float depth, uint32_t stencil);  // @ 0x8214F088

inline void grcSetState(int state, int32_t value) {
    g_grcState[state] = value;
    if (g_grcDeviceState[state] == value) {
        g_grmShaderFx_flushRequired &= ~(1u << state);
    } else {
        g_grmShaderFx_flushRequired |= 1u << state;
    }
}

inline void grcFlushStates() {
    if (g_grmShaderFx_flushRequired != 0 || g_grmShaderFx_forceResetFlag != 0) {
        hudFlashBase_B138_g();
    }
}

extern float g_swfScreenScaleX;                                 // @ 0x82602824
extern float g_swfScreenScaleY;                                 // @ 0x8260283C
extern uint16_t g_swfMaskDepth;                                 // @ 0x826066CC  last depth the mask covers
extern void (*g_pSwfSetTexture)(grcTexture* texture);           // @ 0x82602820
extern void (*g_pSwfFixTexture)(const rage::datResourceMap& map, grcTexture** texture);    // @ 0x82602830
extern void (*g_pSwfReleaseTexture)(grcTexture* texture);       // @ 0x825C2D64
extern void (*g_pSwfPlaySound)(const char* name, bool loop);    // @ 0x825C2D68
extern void (*g_pSwfStopSound)(const char* name);               // @ 0x825C2D6C

// ─── Allocation from the pools of the current context ────────────────────────

namespace rage {

inline void* swfSTRING::operator new(size_t) noexcept { return g_pSwfStringPool->Allocate(); }

inline void* swfSYMTAB::Symbol::operator new(size_t) noexcept { return g_pSwfSymbolPool->Allocate(); }
inline void swfSYMTAB::Symbol::operator delete(void* memory) { g_pSwfSymbolPool->Free(memory); }

inline void* swfSCRIPTOBJECT::operator new(size_t) noexcept { return g_pSwfObjectPool->Allocate(); }
inline void swfSCRIPTOBJECT::operator delete(void* memory) { g_pSwfObjectPool->Free(memory); }

inline void* swfSCRIPTARRAY::operator new(size_t) noexcept { return g_pSwfArrayPool->Allocate(); }
inline void swfSCRIPTARRAY::operator delete(void* memory) { g_pSwfArrayPool->Free(memory); }

inline void* swfINSTANCE::operator new(size_t) noexcept { return g_pSwfInstancePool->Allocate(); }
inline void swfINSTANCE::operator delete(void* memory) { g_pSwfInstancePool->Free(memory); }

inline void* swfINSTANCE::EventNode::operator new(size_t) noexcept { return g_pSwfEventPool->Allocate(); }
inline void swfINSTANCE::EventNode::operator delete(void* memory) { g_pSwfEventPool->Free(memory); }

// ─── Inline parts of swfSTRING ───────────────────────────────────────────────

inline char* swfSTRING::CopyTo(char* buffer) const {
    char* end = buffer;
    for (const swfSTRING* piece = this; piece != nullptr; piece = piece->m_pNext) {
        memcpy(end, piece->m_text, kPieceLength);
        end += kPieceLength;
    }
    *end = '\0';
    return buffer;
}

inline void swfSTRING::Mark() {
    swfSTRING* piece = this;
    if ((reinterpret_cast<uintptr_t>(piece->m_pNext) & 1) != 0) {
        return;
    }
    do {
        swfSTRING* const next = piece->m_pNext;
        piece->m_pNext = reinterpret_cast<swfSTRING*>(reinterpret_cast<uintptr_t>(next) | 1);
        piece = next;
    } while (piece != nullptr);
}

// ─── Inline parts of swfCXFORM ───────────────────────────────────────────────

inline uint32_t swfCXFORM::Apply(uint32_t color, uint8_t alpha) const {
    const auto applyChannel = [this](int channel, uint32_t value) {
        const int changed = ((static_cast<int>(value & 0xFF) * m_multiply[channel]) >> 6) + (m_add[channel] << 2);
        return static_cast<uint32_t>(std::clamp(changed, 0, 255));
    };
    const uint32_t newAlpha = applyChannel(3, color >> 24) * alpha / 255;
    return newAlpha << 24 | applyChannel(0, color >> 16) << 16 | applyChannel(1, color >> 8) << 8 |
           applyChannel(2, color);
}

// ─── Inline parts of swfFONT ─────────────────────────────────────────────────

inline int swfFONT::FindGlyph(uint16_t character) const {
    if (character < 128) {
        return m_asciiGlyphs[character];
    }
    for (int i = 0; i < m_glyphCount; ++i) {
        if (m_pCharacters[i] == character) {
            return i;
        }
    }
    return 0;
}

inline float swfFONT::GetAdvance(int glyph) const {
    return m_pAdvances != nullptr ? m_pAdvances[glyph] : kDefaultAdvance;
}

inline const swfFONTSHEET* swfFONT::FindSheet(int size) const {
    for (int i = 0; i < m_sheetCount; ++i) {
        if (m_pSheets[i]->m_size == size) {
            return m_pSheets[i];
        }
    }
    return nullptr;
}

// ─── Inline parts of swfINSTANCE ─────────────────────────────────────────────

inline void swfINSTANCE::SetObject(swfOBJECT* object) {
    m_pObject = object;
    if (object != nullptr && object->IsTimeline()) {
        const int frameCount = static_cast<swfSPRITE*>(object)->m_frameCount;
        if (frameCount != 0 && m_frame >= frameCount) {
            rage_debugLog("Resetting current frame to 0: frame [%d/%d] is invalid for new object.",
                          m_frame, frameCount);
            m_frame = 0;
        }
    }
}

inline swfDRAWSTATE::~swfDRAWSTATE() {
    if (m_pText != nullptr) {
        m_pText->Free();
    }
}

inline void swfACTIONS::Run(swfBASE* scope) {
    swfExecute(m_code, scope, this, 0, nullptr, false);
}

inline void swfACTIONS::Release() {
    if (--m_referenceCount == 0) {
        ::operator delete(this);
    }
}

inline swfINSTANCE** swfINSTANCE::FindChildLink(uint16_t depth) {
    swfINSTANCE** link = &m_pFirstChild;
    while (*link != nullptr && (*link)->m_depth < depth) {
        link = &(*link)->m_pNextSibling;
    }
    return link;
}

inline swfINSTANCE* swfINSTANCE::FindChild(uint16_t depth) const {
    for (swfINSTANCE* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->m_depth == depth) {
            return child;
        }
        if (child->m_depth > depth) {
            break;
        }
    }
    return nullptr;
}

inline uint16_t swfINSTANCE::GetTotalDepth() const {
    uint16_t depth = m_depth;
    for (const swfINSTANCE* parent = m_pParent; parent != nullptr; parent = parent->m_pParent) {
        depth = static_cast<uint16_t>(depth + parent->m_depth);
    }
    return depth;
}

// ─── Inline constructors for the images of definitions ───────────────────────

inline swfCMD_DoAction::swfCMD_DoAction(const datResourceMap& map) {
    map.Fix(m_pActions);
}

inline swfCMD_DoInitAction::swfCMD_DoInitAction(const datResourceMap& map) {
    map.Fix(m_pActions);
}

inline swfBITMAP::swfBITMAP(const datResourceMap& map) {
    g_pSwfFixTexture(map, &m_pTexture);
}

inline swfTEXT::swfTEXT(const datResourceMap& map) {
    map.Fix(m_pRecords);
}

inline swfEDITTEXT::swfEDITTEXT(const datResourceMap& map) {
    if (m_textLength == 0) {
        m_text = const_cast<char*>("");
    } else {
        map.Fix(m_text);
    }
    map.Fix(m_variableName);
}

// ─── Inline parts of swfSYMTAB ───────────────────────────────────────────────

inline swfSYMTAB::~swfSYMTAB() {
    Symbol* symbol = m_pFirst;
    m_pFirst = nullptr;
    m_pLast = nullptr;
    while (symbol != nullptr) {
        Symbol* const next = symbol->m_pNext;
        delete symbol;
        symbol = next;
    }
}

inline int swfSYMTAB::GetCount() const {
    int count = 0;
    for (const Symbol* symbol = m_pFirst; symbol != nullptr; symbol = symbol->m_pNext) {
        ++count;
    }
    return count;
}

}  // namespace rage
