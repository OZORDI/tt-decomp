/**
 * par_tree.cpp — trees of elements, and how files become trees and trees files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/par_tree.hpp"

#include <cstring>

#include "rage/par_stream.hpp"

namespace rage {

/** Takes the node out of its parent's list. The caller sets the links of the node. Inlined by the original. */
void parTreeNode::Unlink() {
    if (m_parent != nullptr) {
        parTreeNode** link = &m_parent->m_child;
        while (*link != this) {
            link = &(*link)->m_next;
        }
        *link = m_next;
    }
}

/** rage::parTreeNode::SetData @ 0x8234D8C0 | size: 0x68 — does not free the data the node had. */
void parTreeNode::SetData(const void* data, uint32_t size) {
    m_data = new char[size];
    memcpy(m_data, data, size);
    m_dataSize = size;
    m_hasData = true;
}

/** rage::parTreeNode::~parTreeNode @ 0x8234D928 | size: 0xF0 */
parTreeNode::~parTreeNode() {
    Unlink();
    m_next = nullptr;
    m_parent = nullptr;
    delete[] m_data;
    while (m_child != nullptr) {
        delete m_child;
    }
}

/** rage::parTreeNode::InsertAsChildOf @ 0x8234DA18 | size: 0x60 */
void parTreeNode::InsertAsChildOf(parTreeNode* parent) {
    if (parent == this) {
        return;
    }
    Unlink();
    m_parent = parent;
    m_next = parent->m_child;
    parent->m_child = this;
}

/** rage::parTreeNode::InsertAsSiblingOf @ 0x8234DA78 | size: 0x68 */
void parTreeNode::InsertAsSiblingOf(parTreeNode* previous) {
    if (previous == this) {
        return;
    }
    Unlink();
    m_parent = previous->m_parent;
    m_next = previous->m_next;
    previous->m_next = this;
}

/** rage::parTreeNode::CreateFloat @ 0x8234DAE0 | size: 0xE0 */
parTreeNode* parTreeNode::CreateFloat(const char* name, float value) {
    parTreeNode* const node = new parTreeNode;
    node->SetName(name, false);
    node->AddAttribute("value", value, false);
    return node;
}

/** rage::parTreeNode::CreateInt @ 0x8234DBC0 | size: 0xC0 */
parTreeNode* parTreeNode::CreateInt(const char* name, int value) {
    parTreeNode* const node = new parTreeNode;
    node->SetName(name, false);
    node->AddAttribute("value", value, false);
    return node;
}

/** rage::parTreeNode::CreateString @ 0x8234DC80 | size: 0x108 — the data has no terminator. */
parTreeNode* parTreeNode::CreateString(const char* name, const char* text) {
    parTreeNode* const node = new parTreeNode;
    node->SetName(name, false);
    node->AddAttribute("content", "ascii", false, false);
    node->SetData(text, text != nullptr ? static_cast<uint32_t>(strlen(text)) : 0);
    return node;
}

/** rage::parTreeNode::CreateVector2 @ 0x8234DD88 | size: 0xD8 */
parTreeNode* parTreeNode::CreateVector2(const char* name, const float* value) {
    parTreeNode* const node = new parTreeNode;
    node->SetName(name, false);
    node->AddAttribute("x", value[0], false);
    node->AddAttribute("y", value[1], false);
    return node;
}

/** rage::parTreeNode::CreateVector3 @ 0x8234DE60 | size: 0xF0 */
parTreeNode* parTreeNode::CreateVector3(const char* name, const float* value) {
    parTreeNode* const node = CreateVector2(name, value);
    node->AddAttribute("z", value[2], false);
    return node;
}

/** rage::parTreeNode::CreateVector4 @ 0x8234DF50 | size: 0x108 */
parTreeNode* parTreeNode::CreateVector4(const char* name, const float* value) {
    parTreeNode* const node = CreateVector3(name, value);
    node->AddAttribute("w", value[3], false);
    return node;
}

/** rage::parTree::~parTree @ 0x8234AEA0 | size: 0xEC */
parTree::~parTree() {
    for (int i = 0; i < m_names.GetCount(); ++i) {
        delete[] m_names[i];
    }
    delete m_root;
}

/** rage::parTree::LoadTree @ 0x8234AF90 | size: 0x264 */
parTree* parTree::LoadTree(parStreamIn* stream) {
    parTree* const tree = new parTree;
    stream->m_onBeginElement = {tree, &parTree::OnBeginElement};
    stream->m_onEndElement = {tree, &parTree::OnEndElement};
    stream->m_onData = {tree, &parTree::OnData};
    stream->m_names = &tree->m_names;
    stream->ReadWithCallbacks();
    return tree;
}

/** rage::parTree::OnBeginElement @ 0x8234B1F8 | size: 0xEC */
void parTree::OnBeginElement(const parElement& element, bool /*isLeaf*/) {
    parTreeNode* const node = new parTreeNode;
    static_cast<parElement&>(*node) = element;

    if (m_root == nullptr) {
        m_root = node;
    } else if (m_lastClosed != nullptr) {
        node->InsertAsSiblingOf(m_lastClosed);
        m_lastClosed = nullptr;
    } else {
        node->InsertAsChildOf(m_current);
    }
    m_current = node;
}

/** rage::parTree::OnEndElement @ 0x8234B2E8 | size: 0x1C */
void parTree::OnEndElement(bool /*isLeaf*/) {
    m_lastClosed = m_current;
    if (m_current != nullptr) {
        m_current = m_current->m_parent;
    }
}

/** rage::parTree::OnData @ 0x8234B308 | size: 0xC4 — appends to the data of the open element. */
void parTree::OnData(const char* data, int size, bool /*isIncomplete*/) {
    m_current->m_hasData = true;
    char* const oldData = m_current->m_data;
    const uint32_t oldSize = m_current->m_dataSize;
    const uint32_t newSize = oldSize + static_cast<uint32_t>(size);

    m_current->m_data = new char[newSize + 1];
    if (oldData != nullptr) {
        memcpy(m_current->m_data, oldData, oldSize);
    }
    memcpy(m_current->m_data + oldSize, data, static_cast<uint32_t>(size));
    m_current->m_data[newSize] = '\0';
    m_current->m_dataSize = newSize;
    delete[] oldData;
}

/** rage::parTree::SaveTree @ 0x8234B3D0 | size: 0x13C */
bool parTree::SaveTree(parStreamOut* stream, const parTree* tree) {
    stream->WriteHeader();

    const parTreeNode* node = tree->m_root;
    bool isClosed = false;      // the element of `node` is written, with its children
    while (node != nullptr) {
        if (!isClosed) {
            if (node->m_child != nullptr) {
                stream->WriteBeginElement(*node);
                node = node->m_child;
                continue;
            }
            if (node->m_hasData) {
                stream->WriteBeginElement(*node);
                stream->WriteData(node->m_data, static_cast<int>(node->m_dataSize), true, parStream::CONTENT_NONE);
                stream->WriteEndElement(*node);
            } else {
                stream->WriteLeafElement(*node);
            }
        }

        if (node->m_next != nullptr) {
            node = node->m_next;
            isClosed = false;
        } else {
            node = node->m_parent;
            if (node != nullptr) {
                stream->WriteEndElement(*node);
            }
            isClosed = true;
        }
    }
    return true;
}

} // namespace rage
