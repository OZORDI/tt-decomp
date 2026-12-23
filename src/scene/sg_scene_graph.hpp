/**
 * sg_scene_graph.hpp — sgSceneGraph and the visitors that walk it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/data/xml_tree.hpp"
#include "sg_node.hpp"

/** Pre-order walk of the nodes below and including the root. */
struct sgIterator {
    explicit sgIterator(xmlNode* root) : m_pRoot(root), m_pCurrent(root) { SkipOtherNodes(); }

    /** Goes back to the root. Expanded inline in the original. */
    void Restart() {
        m_pCurrent = m_pRoot;
        SkipOtherNodes();
    }
    void Next();                                // @ 0x823D9FD0
    /** Moves to the next node that is an sgNode, starting with the current one. @ 0x823DA070 */
    void SkipOtherNodes();
    sgNode* GetNode() const { return static_cast<sgNode*>(m_pCurrent); }

    xmlNode* m_pRoot;     // +0x00
    xmlNode* m_pCurrent;  // +0x04  null at the end

private:
    /** The node that follows a node's subtree. @ 0x823DA0F8 */
    xmlNode* FindAfter(const xmlNode* node) const;
};

/** Calls one function for each node of a range. */
class sgTraverse {
public:
    virtual void Run(sgIterator& iterator);     // [0] @ 0x823D9E90
    virtual void Apply(sgNode* node) = 0;       // [1]
};

class sgTraverseInitialize : public sgTraverse {    // [vtable @ 0x82071D4C]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9F10
};

class sgTraverseReset : public sgTraverse {         // [vtable @ 0x82071D5C]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9F28
};

class sgTraverseRestart : public sgTraverse {       // [vtable @ 0x82071D6C]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9F40
};

class sgTraverseUpdate : public sgTraverse {        // [vtable @ 0x82071D7C]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9F58
};

class sgTraversePostUpdate : public sgTraverse {    // [vtable @ 0x82071D8C]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9F70
};

class sgTraverseDraw : public sgTraverse {          // [vtable @ 0x82071D9C]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9F88
};

class sgTraverseDrawDebug : public sgTraverse {     // [vtable @ 0x82071DAC]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9FA0
};

class sgTraverseTerminate : public sgTraverse {     // [vtable @ 0x82071DBC]
public:
    void Apply(sgNode* node) override;              // @ 0x823D9FB8
};

/** sgSceneGraph — [vtable @ 0x82071D0C], 0x34 bytes: the tree of the nodes of a game */
class sgSceneGraph : public XmlTree {
public:
    ~sgSceneGraph() override;               // [0]  @ 0x823D9AA8 (body 0x823D9AF8)

    virtual void AddNodeTypes() {}          // [12]
    virtual void CreateVisitors();          // [13] @ 0x823D9C48

    /** Reads scenegraph.xml and initializes the nodes. False if there is no such file. @ 0x823D9B70 */
    bool Load();
    using XmlTree::Load;

    /** Has a visitor handle all nodes. Expanded inline in the original. */
    void Visit(sgTraverse& visitor) {
        sgIterator iterator(m_pRoot);
        visitor.Run(iterator);
    }

    char* m_pFileName = nullptr;            // +0x10  owned
    sgTraverseInitialize* m_pInitialize = nullptr;  // +0x14
    sgTraverseReset* m_pReset = nullptr;    // +0x18
    sgTraverseRestart* m_pRestart;          // +0x1C  not set by the constructor, not freed
    sgTraverseUpdate* m_pUpdate = nullptr;  // +0x20
    sgTraversePostUpdate* m_pPostUpdate = nullptr;  // +0x24
    sgTraverseDraw* m_pDraw = nullptr;      // +0x28
    sgTraverseDrawDebug* m_pDrawDebug = nullptr;  // +0x2C
    sgTraverseTerminate* m_pTerminate;      // +0x30  the same
};
static_assert(sizeof(void*) != 4 || sizeof(sgSceneGraph) == 0x34, "sgSceneGraph");

extern sgSceneGraph* g_pSceneGraph;     // @ 0x8271A820  the scene graph of the game, a gmSceneGraph
