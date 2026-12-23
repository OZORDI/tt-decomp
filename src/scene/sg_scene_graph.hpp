#pragma once
/**
 * sg_scene_graph.hpp — sgSceneGraph and the visitors that walk it.
 *
 * sgSceneGraph (vtable 0x82071D0C) is a rage::xmlTree of sgNodes. A visitor
 * is an object with only a vtable: slot 0 walks a range, slot 1 handles one
 * node by calling a fixed virtual slot of it.
 */

#include "sg_node.hpp"

struct sgSceneGraphLayout {
    uint32_t m_pVtable;       // +0x00
    uint32_t m_pRoot;         // +0x04
    uint8_t  m_unk08[8];      // +0x08
    uint32_t m_pFileName;     // +0x10  owned
    uint32_t m_pInitialize;   // +0x14  the visitors
    uint32_t m_pReset;        // +0x18
    uint32_t m_pRestart;      // +0x1C  the destructor does not free this one
    uint32_t m_pUpdate;       // +0x20
    uint32_t m_pPostUpdate;   // +0x24
    uint32_t m_pDraw;         // +0x28
    uint32_t m_pDrawDebug;    // +0x2C
    uint32_t m_pTerminate;    // +0x30  nor this one
};
static_assert(sizeof(sgSceneGraphLayout) == 0x34, "sgSceneGraphLayout");

/** Pre-order walk of the nodes below and including the root. */
struct sgIterator {
    uint32_t m_pRoot;     // +0x00
    uint32_t m_pCurrent;  // +0x04  null at the end
};

void* sgSceneGraph_ScalarDtor(void* self, uint32_t flags);  // slot 0
void  sgSceneGraph_Destructor(void* self);
void  sgSceneGraph_CreateVisitors(void* self);              // slot 13
/** Reads scenegraph.xml and initializes the nodes. False if there is no such file. */
bool  sgSceneGraph_Load(void* self);

/** Slot 0 of all eight visitors. */
void sgTraverse_Run(void* visitor, sgIterator* iterator);

// Slot 1 of each visitor.
void sgTraverseInitialize_Apply(void* visitor, void* node);
void sgTraverseReset_Apply(void* visitor, void* node);
void sgTraverseRestart_Apply(void* visitor, void* node);
void sgTraverseUpdate_Apply(void* visitor, void* node);
void sgTraversePostUpdate_Apply(void* visitor, void* node);
void sgTraverseDraw_Apply(void* visitor, void* node);
void sgTraverseDrawDebug_Apply(void* visitor, void* node);
void sgTraverseTerminate_Apply(void* visitor, void* node);
