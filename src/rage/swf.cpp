/**
 * swf.cpp — running Flash movie and its exchange of data with the game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"
#include "platform/host_frame_time.hpp"

rage::swfCONTEXT* g_pSwfContext = nullptr;              // @ 0x82602814
rage::swfFILE* g_pSwfFile = nullptr;                    // @ 0x82602838
rage::swfINSTANCE* g_pSwfRoot = nullptr;                // @ 0x82602828
rage::swfINSTANCE* g_pSwfFocus = nullptr;               // @ 0x8260281C
rage::swfSYMTAB* g_pSwfBuiltins = nullptr;              // @ 0x82602818
rage::swfSCRIPTOBJECT* g_pSwfGlobal = nullptr;          // @ 0x8260282C
rage::swfSCRIPTOBJECT* g_pSwfStage = nullptr;           // @ 0x82602834

rage::atPoolBase* g_pSwfInstancePool = nullptr;         // @ 0x82604C50
rage::atPoolBase* g_pSwfSymbolPool = nullptr;           // @ 0x82604C54
rage::atPoolBase* g_pSwfArrayPool = nullptr;            // @ 0x82604C58
rage::atPoolBase* g_pSwfEventPool = nullptr;            // @ 0x82604C5C
rage::atPoolBase* g_pSwfObjectPool = nullptr;           // @ 0x82604C60
rage::atPoolBase* g_pSwfStringPool = nullptr;           // @ 0x82602844

char g_swfStringBuffer[kSwfStringBufferSize];           // @ 0x82604850
bool g_bSwfTeardown = false;                            // @ 0x825F5CFD
rage::swfINPUT* g_pSwfInput = nullptr;                  // @ 0x82604848

namespace rage {

/**
 * The first Advance has to run a frame, however short the picture is: the first frame makes the variables that the game sets
 * right after loading. On the console each picture runs one.
 */
static float GetTimeBeforeFirstFrame(const swfFILE& file) {
    return 0.99f * 256.0f / static_cast<float>(file.m_frameRateFixed);
}

/** swfCONTEXT::swfCONTEXT @ 0x823F8D08 | size: 0x2E8 */
swfCONTEXT::swfCONTEXT(swfFILE* file, uint16_t instanceCount, uint16_t eventCount, uint16_t symbolCount,
                       uint16_t objectCount, int32_t stringBytes)
    : m_instancePool(sizeof(swfINSTANCE), instanceCount),
      m_eventPool(sizeof(swfINSTANCE::EventNode), eventCount),
      m_symbolPool(sizeof(swfSYMTAB::Symbol), symbolCount),
      m_objectPool(sizeof(swfSCRIPTOBJECT), objectCount),
      m_arrayPool(sizeof(swfSCRIPTARRAY), objectCount),
      m_stringPool(sizeof(swfSTRING), static_cast<uint16_t>(stringBytes / swfSTRING::kPieceLength)),
      m_bAdvancing(false) {
    Bind(false);
    m_pRoot = new swfINSTANCE;
    CreateScopes();
    swfRegisterBuiltins();
    Unbind();
    m_pRoot->SetObject(file);
    m_pRoot->m_bVisible = true;
    m_time = 0.0f;
    m_pFocus = nullptr;
    m_pFile = file;
    m_drawCallback = netCallback();
    if (!hostFrameTime_IsConsoleStep()) {
        m_time = GetTimeBeforeFirstFrame(*file);
    }
}

/** swfCONTEXT::~swfCONTEXT @ 0x823F9B80 | size: 0x128 */
swfCONTEXT::~swfCONTEXT() {
    Bind(true);
    g_bSwfTeardown = true;
    delete m_pRoot;
    g_bSwfTeardown = false;
    delete m_pGlobal;
    delete m_pBuiltins;
    Unbind();
}

void swfCONTEXT::CreateScopes() {
    m_pGlobal = new swfSCRIPTOBJECT;
    g_pSwfGlobal = m_pGlobal;
    m_pStage = new swfSCRIPTOBJECT;
    g_pSwfStage = m_pStage;
    m_pBuiltins = new swfSYMTAB;
    g_pSwfBuiltins = m_pBuiltins;
}

/** swfCONTEXT::Bind @ 0x823F9040 | size: 0x88 */
void swfCONTEXT::Bind(bool withVariables) {
    if (m_bAdvancing) {
        return;
    }
    g_pSwfInstancePool = &m_instancePool;
    g_pSwfEventPool = &m_eventPool;
    g_pSwfSymbolPool = &m_symbolPool;
    g_pSwfObjectPool = &m_objectPool;
    g_pSwfArrayPool = &m_arrayPool;
    g_pSwfStringPool = &m_stringPool;
    if (withVariables) {
        g_pSwfBuiltins = m_pBuiltins;
        g_pSwfGlobal = m_pGlobal;
        g_pSwfStage = m_pStage;
    }
}

/** Leaves the pool of the arrays bound, like the original. */
void swfCONTEXT::Unbind() {
    if (m_bAdvancing) {
        return;
    }
    g_pSwfInstancePool = nullptr;
    g_pSwfEventPool = nullptr;
    g_pSwfSymbolPool = nullptr;
    g_pSwfObjectPool = nullptr;
    g_pSwfStringPool = nullptr;
    g_pSwfBuiltins = nullptr;
    g_pSwfGlobal = nullptr;
    g_pSwfStage = nullptr;
}

/** swfCONTEXT::Advance @ 0x823F90C8 | size: 0x170 */
void swfCONTEXT::Advance(float seconds, bool onlyOne, bool updateInput) {
    m_time += seconds;
    Bind(true);
    m_bAdvancing = true;
    const float frameTime = 256.0f / static_cast<float>(m_pFile->m_frameRateFixed);
    while (m_time >= frameTime) {
        if (updateInput) {
            g_pSwfInput->Update();
        }

        g_pSwfContext = this;
        g_pSwfFile = m_pFile;
        g_pSwfRoot = m_pRoot;
        g_pSwfFocus = m_pFocus;
        m_pRoot->UpdateFocus();
        m_pRoot->Update();
        m_pFocus = g_pSwfFocus;
        g_pSwfFile = nullptr;
        g_pSwfFocus = nullptr;
        g_pSwfRoot = nullptr;
        g_pSwfContext = nullptr;

        // With pictures of another length than on the console the rest must not get lost.
        m_time = onlyOne && hostFrameTime_IsConsoleStep() ? 0.0f : m_time - frameTime;
    }
    m_bAdvancing = false;
    Unbind();
}

/** swfCONTEXT::Draw @ 0x823F9238 | size: 0x48 */
void swfCONTEXT::Draw() {
    g_pSwfContext = this;
    m_pFile->Draw(m_pRoot, m_pFocus);
    g_pSwfContext = nullptr;
}

/**
 * swfCONTEXT::Restart @ 0x823F9868 | size: 0x298
 * Does not register the built-in classes again, so `Math` and the others are
 * missing afterwards.
 */
void swfCONTEXT::Restart() {
    Bind(true);
    g_bSwfTeardown = true;
    delete m_pRoot;
    g_bSwfTeardown = false;
    delete m_pBuiltins;
    delete m_pGlobal;

    m_symbolPool.Reset();
    m_objectPool.Reset();
    m_arrayPool.Reset();
    m_stringPool.Reset();
    m_instancePool.Reset();
    m_eventPool.Reset();

    m_pRoot = new swfINSTANCE;
    m_pRoot->SetObject(m_pFile);
    m_pRoot->m_bVisible = true;
    CreateScopes();
    Unbind();
    if (!hostFrameTime_IsConsoleStep()) {
        m_time = GetTimeBeforeFirstFrame(*m_pFile);
    }
}

// ─── Variables ───────────────────────────────────────────────────────────────

/** swfCONTEXT::FindVariable @ 0x823F9280 | size: 0x98 */
swfVALUE* swfCONTEXT::FindVariable(const char* name) {
    Bind(true);
    swfVALUE* const variable = g_pSwfGlobal->m_members.Find(name);
    Unbind();
    return variable;
}

/** swfCONTEXT::FindOrAddVariable @ 0x823F9318 | size: 0xB8 */
swfVALUE* swfCONTEXT::FindOrAddVariable(const char* name) {
    Bind(true);
    swfSYMTAB& variables = g_pSwfGlobal->m_members;
    swfVALUE* variable = variables.Find(name);
    if (variable == nullptr) {
        variables.Insert(name, swfVALUE(0));
        variable = variables.Find(name);
    }
    Unbind();
    return variable;
}

/** swfCONTEXT::ReadInt @ 0x823F9808 | size: 0x60 */
bool swfCONTEXT::ReadInt(const char* name, int32_t* value) {
    const swfVALUE* const variable = FindVariable(name);
    if (variable == nullptr) {
        return false;
    }
    *value = variable->ToInt();
    return true;
}

static bool IsValidIndex(swfBASE* array, int index) {
    swfVALUE length;
    array->GetMember(swfVALUE("length"), length);
    return index >= 0 && index < length.ToInt();
}

/** swfCONTEXT::GetArrayElement @ 0x823F93D0 | size: 0xE8 */
bool swfCONTEXT::GetArrayElement(const char* name, int index, swfVALUE& value) {
    const swfVALUE* const variable = FindVariable(name);
    if (variable == nullptr) {
        rage_DebugLog("global array [%s] does not exist", name != nullptr ? name : "NULL");
    }
    swfBASE* const array = variable->m_object;
    return IsValidIndex(array, index) ? array->GetMember(swfVALUE(index), value) : false;
}

/** swfCONTEXT::SetArrayElement @ 0x823F94B8 | size: 0x148 */
bool swfCONTEXT::SetArrayElement(const char* name, int index, const swfVALUE& value) {
    const swfVALUE* const variable = FindVariable(name);
    if (variable == nullptr) {
        rage_DebugLog("global array [%s] does not exist", name != nullptr ? name : "NULL");
    }
    Bind(true);
    swfBASE* const array = variable->m_object;
    const bool result = IsValidIndex(array, index) ? array->SetMember(swfVALUE(index), value) : false;
    Unbind();
    return result;
}

/** swfCONTEXT::GetArrayElement @ 0x823F9600 | size: 0xD0 */
bool swfCONTEXT::GetArrayElement(const char* name, int row, int column, swfVALUE& value) {
    swfVALUE rowArray;
    if (!GetArrayElement(name, row, rowArray)) {
        return false;
    }
    return IsValidIndex(rowArray.m_object, column) ? rowArray.m_object->GetMember(swfVALUE(column), value) : false;
}

/** swfCONTEXT::SetArrayElement @ 0x823F96D0 | size: 0x138 */
bool swfCONTEXT::SetArrayElement(const char* name, int row, int column, const swfVALUE& value) {
    swfVALUE rowArray;
    if (!GetArrayElement(name, row, rowArray)) {
        return false;
    }
    Bind(true);
    swfBASE* const array = rowArray.m_object;
    const bool result = IsValidIndex(array, column) ? array->SetMember(swfVALUE(column), value) : false;
    Unbind();
    return result;
}

}  // namespace rage
