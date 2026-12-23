#include "sg_scene_graph.hpp"

#include "../physics/ph_bound_layout.hpp"

extern "C" {
extern "C" void  rage_free(void* memory);      // @ 0x820C00C0
extern "C" char* rage_strDuplicate(const char* text);  // @ 0x820C29E0
extern "C" void* rage_Alloc(uint32_t byteCount);  // operator new
extern "C" void  nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0, prints a debug message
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

void sgSceneGraph_Create() {
    sgSceneGraphLayout* const graph = new sgSceneGraphLayout();     // zeroes
    graph->m_pVtable = 0x82059254;      // gmSceneGraph, the class that the game derives
    g_pSceneGraph = graph;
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
    sgIterator iterator(graph->m_pRoot);
    phGuestVCall<0, void, sgIterator*>(phGuestPtr(graph->m_pInitialize), &iterator);
    return true;
}

/** @ 0x823D9E90 | size: 0x7C */
void sgTraverse_Run(void* visitor, sgIterator* iterator) {
    iterator->Restart();
    while (iterator->m_pCurrent != 0) {
        phGuestVCall<1, void, void*>(visitor, phGuestPtr(iterator->m_pCurrent));
        iterator->Next();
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

/** sgIterator::FindAfter @ 0x823DA0F8 | size: 0x40 (was pongGameContext_A0F8_h) */
uint32_t sgIterator::FindAfter(uint32_t node) const {
    for (uint32_t parent = phGuestPtr<sgNodeLayout>(node)->m_pParent; parent != 0 && parent != m_pRoot;
         parent = phGuestPtr<sgNodeLayout>(parent)->m_pParent) {
        const uint32_t sibling = phGuestPtr<sgNodeLayout>(parent)->m_pNextSibling;
        if (sibling != 0) {
            return sibling;
        }
    }
    return 0;
}

/** sgIterator::Next @ 0x823D9FD0 | size: 0x9C (was pongGameContext_9FD0_w) */
void sgIterator::Next() {
    uint32_t next = 0;
    if (m_pCurrent != 0) {
        const sgNodeLayout* const node = phGuestPtr<sgNodeLayout>(m_pCurrent);
        if (node->m_pFirstChild != 0) {
            next = node->m_pFirstChild;
        } else if (m_pCurrent != m_pRoot) {
            // The first step of FindAfter is expanded inline in the original.
            next = node->m_pNextSibling != 0 ? node->m_pNextSibling : FindAfter(m_pCurrent);
        }
    }
    m_pCurrent = next;
    SkipOtherNodes();
}

/** sgIterator::SkipOtherNodes @ 0x823DA070 | size: 0x88 (was pongGameContext_A070) */
void sgIterator::SkipOtherNodes() {
    if (m_pCurrent == 0) {
        return;
    }
    void* const node = phGuestPtr(m_pCurrent);
    if (!phGuestVCall<20, bool>(node, g_sgNode_typeId)) {
        nop_8240E6D0("sgIter - Skipping non-sgNode '%s'", phGuestVCall<19, const char*>(node));
        Next();
    }
}
