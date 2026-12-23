#include "sg_scene_graph.hpp"

#include "../physics/ph_bound_layout.hpp"

extern "C" {
extern "C" void  rage_free(void* memory);      // @ 0x820C00C0
extern "C" char* rage_strDuplicate(const char* text);  // @ 0x820C29E0
extern "C" void* rage_Alloc(uint32_t byteCount);  // operator new

// sgIterator, in match/scene_iterator.cpp
void sgIter_SkipNonSgNodes(void* iterator);   // @ 0x823DA070 (was pongGameContext_A070), skips nodes that are not an sgNode
void sgIter_Next(void* iterator);             // @ 0x823D9FD0 (was pongGameContext_9FD0_w), moves to the next node
}

void atArray_Clear(void* tree);  // @ 0x821A8070, rage::xmlTree's destructor

/**
 * @ 0x823D9AF8 | size: 0x74
 * The restart and terminate visitors are leaked, as in the original.
 */
void sgSceneGraph_Destructor(void* self) {
    sgSceneGraphLayout* graph = static_cast<sgSceneGraphLayout*>(self);
    graph->m_pVtable = 0x82071D0C;
    rage_free(phGuestPtr(graph->m_pInitialize));
    rage_free(phGuestPtr(graph->m_pReset));
    rage_free(phGuestPtr(graph->m_pUpdate));
    rage_free(phGuestPtr(graph->m_pPostUpdate));
    rage_free(phGuestPtr(graph->m_pDraw));
    rage_free(phGuestPtr(graph->m_pDrawDebug));
    rage_free(phGuestPtr(graph->m_pFileName));
    atArray_Clear(self);
}

/** @ 0x823D9AA8 | size: 0x50 */
void* sgSceneGraph_ScalarDtor(void* self, uint32_t flags) {
    sgSceneGraph_Destructor(self);
    if (flags & 1) {
        rage_free(self);
    }
    return self;
}

static uint32_t CreateVisitor(uint32_t vtable) {
    uint32_t* visitor = static_cast<uint32_t*>(rage_Alloc(sizeof(uint32_t)));  // inlined in the original
    if (visitor != nullptr) {
        *visitor = vtable;
    }
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(visitor));
}

/** @ 0x823D9C48 | size: 0x244 */
void sgSceneGraph_CreateVisitors(void* self) {
    sgSceneGraphLayout* graph = static_cast<sgSceneGraphLayout*>(self);
    graph->m_pInitialize = CreateVisitor(0x82071D4C);
    graph->m_pReset = CreateVisitor(0x82071D5C);
    graph->m_pRestart = CreateVisitor(0x82071D6C);
    graph->m_pUpdate = CreateVisitor(0x82071D7C);
    graph->m_pPostUpdate = CreateVisitor(0x82071D8C);
    graph->m_pDraw = CreateVisitor(0x82071D9C);
    graph->m_pDrawDebug = CreateVisitor(0x82071DAC);
    graph->m_pTerminate = CreateVisitor(0x82071DBC);
}

/** sgSceneGraph_Load @ 0x823D9B70 | size: 0xD8 (was atSingleton_9B70) */
bool sgSceneGraph_Load(void* self) {
    sgSceneGraphLayout* graph = static_cast<sgSceneGraphLayout*>(self);
    const char* name = rage_strDuplicate("scenegraph.xml");
    rage_free(phGuestPtr(graph->m_pFileName));
    graph->m_pFileName = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(name));
    phGuestVCall<13>(self);
    phGuestVCall<12>(self);
    if ((phGuestVCall<1, uint32_t, uint32_t, int, int>(self, graph->m_pFileName, 0, 1) & 0xFF) == 0) {
        return false;
    }
    sgIterator iterator = {graph->m_pRoot, graph->m_pRoot};
    sgIter_SkipNonSgNodes(&iterator);
    phGuestVCall<0, void, sgIterator*>(phGuestPtr(graph->m_pInitialize), &iterator);
    return true;
}

/** @ 0x823D9E90 | size: 0x7C */
void sgTraverse_Run(void* visitor, sgIterator* iterator) {
    iterator->m_pCurrent = iterator->m_pRoot;
    sgIter_SkipNonSgNodes(iterator);
    while (iterator->m_pCurrent != 0) {
        phGuestVCall<1, void, void*>(visitor, phGuestPtr(iterator->m_pCurrent));
        sgIter_Next(iterator);
    }
}

/** @ 0x823D9F10 | size: 0x14 */
void sgTraverseInitialize_Apply(void*, void* node) { phGuestVCall<23>(node); }

/** @ 0x823D9F28 | size: 0x14 */
void sgTraverseReset_Apply(void*, void* node) { phGuestVCall<25>(node); }

/** @ 0x823D9F40 | size: 0x14 */
void sgTraverseRestart_Apply(void*, void* node) { phGuestVCall<26>(node); }

/** @ 0x823D9F58 | size: 0x14 */
void sgTraverseUpdate_Apply(void*, void* node) { phGuestVCall<27>(node); }

/** @ 0x823D9F70 | size: 0x14 */
void sgTraversePostUpdate_Apply(void*, void* node) { phGuestVCall<28>(node); }

/** @ 0x823D9F88 | size: 0x14 */
void sgTraverseDraw_Apply(void*, void* node) { phGuestVCall<29>(node); }

/** @ 0x823D9FA0 | size: 0x14 */
void sgTraverseDrawDebug_Apply(void*, void* node) { phGuestVCall<30>(node); }

/** @ 0x823D9FB8 | size: 0x14 */
void sgTraverseTerminate_Apply(void*, void* node) { phGuestVCall<24>(node); }
