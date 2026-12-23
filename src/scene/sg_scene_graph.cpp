/**
 * sg_scene_graph.cpp — sgSceneGraph and the visitors that walk it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "sg_scene_graph.hpp"

extern "C" void  rage_free(void* memory);                   // @ 0x820C00C0
extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0
extern "C" void  nop_8240E6D0(const char* format, ...);     // @ 0x8240E6D0, prints a debug message

// ── sgSceneGraph ────────────────────────────────────────────────────────────

/**
 * sgSceneGraph::~sgSceneGraph @ 0x823D9AF8 | size: 0x74
 *
 * The restart and terminate visitors are leaked, as in the original.
 */
sgSceneGraph::~sgSceneGraph() {
    rage_free(m_pInitialize);
    rage_free(m_pReset);
    rage_free(m_pUpdate);
    rage_free(m_pPostUpdate);
    rage_free(m_pDraw);
    rage_free(m_pDrawDebug);
    rage_free(m_pFileName);
}

/** sgSceneGraph::CreateVisitors @ 0x823D9C48 | size: 0x244 */
void sgSceneGraph::CreateVisitors() {
    m_pInitialize = new sgTraverseInitialize;
    m_pReset = new sgTraverseReset;
    m_pRestart = new sgTraverseRestart;
    m_pUpdate = new sgTraverseUpdate;
    m_pPostUpdate = new sgTraversePostUpdate;
    m_pDraw = new sgTraverseDraw;
    m_pDrawDebug = new sgTraverseDrawDebug;
    m_pTerminate = new sgTraverseTerminate;
}

/** sgSceneGraph::Load @ 0x823D9B70 | size: 0xD8 (was atSingleton_9B70) */
bool sgSceneGraph::Load() {
    char* const name = rage_strDuplicate("scenegraph.xml");
    rage_free(m_pFileName);
    m_pFileName = name;
    CreateVisitors();
    AddNodeTypes();
    if (!Load(m_pFileName, 0, 1)) {
        return false;
    }
    Visit(*m_pInitialize);
    return true;
}

// ── Visitors ────────────────────────────────────────────────────────────────

/** sgTraverse::Run @ 0x823D9E90 | size: 0x7C */
void sgTraverse::Run(sgIterator& iterator) {
    for (iterator.Restart(); iterator.GetNode() != nullptr; iterator.Next()) {
        Apply(iterator.GetNode());
    }
}

/** @ 0x823D9F10 | size: 0x14 */
void sgTraverseInitialize::Apply(sgNode* node) { node->Initialize(); }

/** @ 0x823D9F28 | size: 0x14 */
void sgTraverseReset::Apply(sgNode* node) { node->Reset(); }

/** @ 0x823D9F40 | size: 0x14 */
void sgTraverseRestart::Apply(sgNode* node) { node->Restart(); }

/** @ 0x823D9F58 | size: 0x14 */
void sgTraverseUpdate::Apply(sgNode* node) { node->Update(); }

/** @ 0x823D9F70 | size: 0x14 */
void sgTraversePostUpdate::Apply(sgNode* node) { node->PostUpdate(); }

/** @ 0x823D9F88 | size: 0x14 */
void sgTraverseDraw::Apply(sgNode* node) { node->Draw(); }

/** @ 0x823D9FA0 | size: 0x14 */
void sgTraverseDrawDebug::Apply(sgNode* node) { node->DrawDebug(); }

/** @ 0x823D9FB8 | size: 0x14 */
void sgTraverseTerminate::Apply(sgNode* node) { node->Terminate(); }

// ── sgIterator ──────────────────────────────────────────────────────────────

/** sgIterator::FindAfter @ 0x823DA0F8 | size: 0x40 (was pongGameContext_A0F8_h) */
xmlNode* sgIterator::FindAfter(const xmlNode* node) const {
    for (const xmlNode* parent = node->m_pParent; parent != nullptr && parent != m_pRoot; parent = parent->m_pParent) {
        if (parent->m_pNextSibling != nullptr) {
            return parent->m_pNextSibling;
        }
    }
    return nullptr;
}

/** sgIterator::Next @ 0x823D9FD0 | size: 0x9C (was pongGameContext_9FD0_w) */
void sgIterator::Next() {
    xmlNode* next = nullptr;
    if (m_pCurrent != nullptr) {
        if (m_pCurrent->m_pFirstChild != nullptr) {
            next = m_pCurrent->m_pFirstChild;
        } else if (m_pCurrent != m_pRoot) {
            // The first step of FindAfter is expanded inline in the original.
            next = m_pCurrent->m_pNextSibling != nullptr ? m_pCurrent->m_pNextSibling : FindAfter(m_pCurrent);
        }
    }
    m_pCurrent = next;
    SkipOtherNodes();
}

/** sgIterator::SkipOtherNodes @ 0x823DA070 | size: 0x88 (was pongGameContext_A070) */
void sgIterator::SkipOtherNodes() {
    if (m_pCurrent == nullptr) {
        return;
    }
    const auto* const node = static_cast<const xmlDataNode*>(m_pCurrent);
    if (!node->IsType(TYPE_SG_NODE)) {
        nop_8240E6D0("sgIter - Skipping non-sgNode '%s'", node->GetName());
        Next();
    }
}
