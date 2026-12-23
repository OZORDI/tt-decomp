/**
 * xml_tree.cpp — the XML reader
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "../../game/data/xml_tree.hpp"

#include <cstring>
#include <strings.h>

#include "at_string.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/memory/alternate_allocator.hpp"

extern "C" {
char* rage_strDuplicate(const char* text);              // @ 0x820C29E0
void rage_free(void* memory);                           // @ 0x820C00C0
}
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

namespace {

// Only for error messages, which the shipped game does not print.
const char* s_fileName;     // @ 0x825EBD24
int s_line;                 // @ 0x825EBD28

// Exist while a file is read. The node being created gets a copy of the text.
atString* s_pNameBuffer;    // @ 0x82606438
atString* s_pValueBuffer;   // @ 0x8260643C

constexpr int kEndOfFile = -1;

/** Added to a character that was written as an entity, so that it is not taken for markup. */
constexpr int kEntity = 0x100;

bool IsSpace(int c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

/**
 * ReadChar @ 0x821A94A0 | size: 0x208
 *
 * The next character of the file, or kEndOfFile. An unknown entity becomes a
 * question mark. The character after the letters of an entity is dropped
 * whether or not it is a semicolon.
 */
int ReadChar(fiStreamBuf* stream) {
    unsigned char c;
    if (fiStreamBuf_Read(stream, &c, 1) != 1) {
        return kEndOfFile;
    }
    if (c == '&') {
        char entity[8];
        int length = 0;
        while (fiStreamBuf_Read(stream, &c, 1) == 1 && c >= 'a' && c <= 'z') {
            if (length < 7) {
                entity[length++] = static_cast<char>(c);
            }
        }
        entity[length] = '\0';
        if (strcmp(entity, "lt") == 0) {
            return kEntity + '<';
        }
        if (strcmp(entity, "gt") == 0) {
            return kEntity + '>';
        }
        if (strcmp(entity, "apos") == 0) {
            return kEntity + '\'';
        }
        if (strcmp(entity, "quot") == 0) {
            return kEntity + '"';
        }
        if (strcmp(entity, "amp") == 0) {
            return kEntity + '&';
        }
        return kEntity + '?';
    }
    if (c == '\n') {
        ++s_line;
    }
    return c;
}

void AppendChar(atString* string, int c) {
    const char text[2] = {static_cast<char>(c), '\0'};
    string->Append(text, 1);
}

/** Skips to the next '>' or the end of the file. */
void SkipTag(fiStreamBuf* stream) {
    int c;
    do {
        c = ReadChar(stream);
    } while (c != kEndOfFile && c != '>');
}

void ReportExpected(const char* format) {
    rage_debugLog(format, s_fileName, s_line);
}

/**
 * Reads attributes up to the end of the tag and hands them to the node.
 * Expanded inline in the original. Returns the character that ended the list:
 * '/', '>' or kEndOfFile.
 */
int ReadAttributes(fiStreamBuf* stream, xmlNode* node, int c) {
    for (;;) {
        while (IsSpace(c)) {
            c = ReadChar(stream);
        }
        if (c == kEndOfFile || c == '/' || c == '>') {
            return c;
        }

        {
            AlternateAllocatorScope alternateAllocator;
            s_pNameBuffer->Clear();
            s_pValueBuffer->Clear();
            do {
                AppendChar(s_pNameBuffer, c);
                c = ReadChar(stream);
            } while (c != kEndOfFile && c != '=');
        }
        c = ReadChar(stream);
        if (c != '"') {
            ReportExpected("(%s,%d) : Expected '=' here.");
            continue;
        }
        c = ReadChar(stream);
        {
            AlternateAllocatorScope alternateAllocator;
            while (c != kEndOfFile && c != '"') {
                AppendChar(s_pValueBuffer, c);
                c = ReadChar(stream);
            }
        }
        c = ReadChar(stream);
        node->SetPropertyValue(s_pNameBuffer->c_str(), s_pValueBuffer->c_str());
    }
}

/**
 * ReadNode @ 0x821A96A8 | size: 0x628
 *
 * Reads one element with everything in it. Comments and declarations end at
 * the first '>'. Text goes to the parent. Returns null at the end of the
 * parent's children: at a closing tag, whose name is not checked, after text,
 * or at the end of the file.
 */
xmlNode* ReadNode(fiStreamBuf* stream, XmlNodeType::CreateFn create, XmlTree* tree, xmlNode* parent) {
    int c = ' ';
    for (;;) {
        while (IsSpace(c)) {
            c = ReadChar(stream);
        }
        if (c != '<') {
            if (parent != nullptr) {
                {
                    AlternateAllocatorScope alternateAllocator;
                    s_pValueBuffer->Clear();
                    while (c != kEndOfFile && c != '<') {
                        AppendChar(s_pValueBuffer, c);
                        c = ReadChar(stream);
                    }
                }
                parent->SetText(s_pValueBuffer->c_str());
            }
            return nullptr;
        }

        c = ReadChar(stream);
        if (c == '/') {
            SkipTag(stream);
            return nullptr;
        }
        if (c != '?' && c != '!') {
            break;
        }
        SkipTag(stream);
        c = ReadChar(stream);
    }

    {
        AlternateAllocatorScope alternateAllocator;
        s_pNameBuffer->Clear();
        while (c != kEndOfFile && c != '/' && c != '>' && !IsSpace(c)) {
            AppendChar(s_pNameBuffer, c);
            c = ReadChar(stream);
        }
    }
    xmlNode* const node = create(parent, tree, s_pNameBuffer->c_str());
    node->PreLoadProperties();

    if (c == '/') {
        if (ReadChar(stream) == '>') {
            node->PostLoadProperties();
            return node;
        }
        // As in the original, PostLoadProperties is not called here.
        ReportExpected("(%s,%d) : Expected '/>' here.");
    } else if (c == '>') {
        node->PostLoadProperties();
        ReadChar(stream);   // the line end; as in the original, whatever it is
    } else {
        c = ReadAttributes(stream, node, c);
        node->PostLoadProperties();
        if (c == '/') {
            if (ReadChar(stream) == '>') {
                return node;
            }
            ReportExpected("(%s,%d) : Expected '/>' here.");
        } else if (c != '>') {
            ReportExpected("(%s,%d) : Expected '>' here.");
        }
    }

    xmlNode** link = &node->m_pFirstChild;
    while (xmlNode* const child = ReadNode(stream, create, tree, node)) {
        *link = child;
        child->m_pParent = node;
        link = &child->m_pNextSibling;
    }
    node->PostLoadChildren();
    return node;
}

/** @ 0x821A81F8 | size: 0x20 */
xmlNode* CreateNodeOfTree(xmlNode* parent, XmlTree* tree, const char* name) {
    return tree->CreateNode(parent, name);
}

/**
 * LoadFile @ 0x821A9CD0 | size: 0x1F0
 *
 * Reads name.xml and returns its first element, or null when there is no such
 * file. Like the original it always uses CreateNodeOfTree, not `create`.
 */
xmlNode* LoadFile(const char* name, XmlNodeType::CreateFn create, XmlTree* tree, int unused, int isReadOnly) {
    (void)create;
    fiStreamBuf* const stream = fiStreamBuf_OpenAll(&g_assetManager, name, "xml", unused, isReadOnly);
    if (stream == nullptr) {
        return nullptr;
    }
    s_line = 1;
    s_fileName = name;
    {
        AlternateAllocatorScope alternateAllocator;
        s_pNameBuffer = new atString;
        s_pValueBuffer = new atString;
    }
    xmlNode* const root = ReadNode(stream, CreateNodeOfTree, tree, nullptr);
    {
        AlternateAllocatorScope alternateAllocator;
        delete s_pNameBuffer;
        delete s_pValueBuffer;
    }
    s_pNameBuffer = nullptr;
    s_pValueBuffer = nullptr;
    fiStreamBuf_Close(stream);
    return root;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// XmlNodeType
// ─────────────────────────────────────────────────────────────────────────────

/** Part of the array delete, 0x820C2980. */
XmlNodeType::~XmlNodeType() {
    rage_free(m_pName);
}

void XmlNodeType::SetName(const char* name) {
    char* const copy = rage_strDuplicate(name);
    rage_free(m_pName);
    m_pName = copy;
}

// ─────────────────────────────────────────────────────────────────────────────
// XmlTree
// ─────────────────────────────────────────────────────────────────────────────

/** XmlTree::~XmlTree @ 0x821A8070 | size: 0xA8 (deleting destructor: 0x821A8020) */
XmlTree::~XmlTree() {
    delete m_pRoot;
}

XmlNodeTypeArray::~XmlNodeTypeArray() {
    delete[] m_pElements;
}

/** XmlTree::Load @ 0x821A8180 | size: 0x78 — replaces the document; false when there is no such file. */
bool XmlTree::Load(const char* name, int unused, int isReadOnly) {
    delete m_pRoot;
    m_pRoot = LoadFile(name, CreateNodeOfTree, this, unused, isReadOnly);
    return m_pRoot != nullptr;
}

/** XmlTree::AddNodeType @ 0x821A8218 | size: 0x50 */
void XmlTree::AddNodeType(const char* name, XmlNodeType::CreateFn create) {
    XmlNodeType* const type = m_nodeTypes.Append(16);
    type->SetName(name);
    type->m_pCreate = create;
    type->m_unk08 = nullptr;
}

/** XmlTree::FindNodeType @ 0x821A8268 | size: 0x80 — ignores case. */
XmlNodeType* XmlTree::FindNodeType(const char* name) {
    for (int i = 0; i < m_nodeTypes.m_count; ++i) {
        if (strcasecmp(name, m_nodeTypes.m_pElements[i].m_pName) == 0) {
            return &m_nodeTypes.m_pElements[i];
        }
    }
    return nullptr;
}

/** XmlTree::CreateStringNode @ 0x821A82E8 | size: 0x74 */
xmlNode* XmlTree::CreateStringNode(xmlNode* parent, const char* name) {
    (void)parent;
    return new xmlNodeString(name);
}

/** XmlTree::CreateNode @ 0x821A8360 | size: 0x78 */
xmlNode* XmlTree::CreateNode(xmlNode* parent, const char* name) {
    if (const XmlNodeType* const type = FindNodeType(name)) {
        if (xmlNode* const node = type->m_pCreate(parent, this, name)) {
            return node;
        }
    }
    return CreateStringNode(parent, name);
}

/** XmlTree::Remove @ 0x821A83D8 | size: 0x8 */
void XmlTree::Remove(xmlNode* node) {
    node->Unlink();
}

/** XmlTree::InsertAfter @ 0x821A83E0 | size: 0x6C */
void XmlTree::InsertAfter(xmlNode* sibling, xmlNode* node) {
    Remove(node);
    if (sibling != node) {
        node->Unlink();
        node->m_pParent = sibling->m_pParent;
        node->m_pNextSibling = sibling->m_pNextSibling;
        sibling->m_pNextSibling = node;
    }
}

/** XmlTree::InsertLast @ 0x821A8450 | size: 0x54 */
void XmlTree::InsertLast(xmlNode* parent, xmlNode* node) {
    Remove(node);
    node->AppendTo(parent);
}

/** XmlTree::LoadInto @ 0x821A84A8 | size: 0x5C — adds the contents of a file as the first child. */
xmlNode* XmlTree::LoadInto(xmlNode* parent, const char* name) {
    xmlNode* const node = LoadFile(name, CreateNodeOfTree, this, 0, 1);
    InsertFirst(parent, node);
    return node;
}

/** XmlTree::InsertFirst @ 0x821A8508 | size: 0x68 */
void XmlTree::InsertFirst(xmlNode* parent, xmlNode* node) {
    Remove(node);
    if (parent != node) {
        node->Unlink();
        node->m_pParent = parent;
        node->m_pNextSibling = parent->m_pFirstChild;
        parent->m_pFirstChild = node;
    }
}

/** XmlTree::GetNodeName @ 0x821A8570 | size: 0x18 */
const char* XmlTree::GetNodeName(xmlNode* node) {
    return node->GetName();
}

/** XmlNodeTypeArray::Append @ 0x821A8588 | size: 0x190 — a new entry at the end; grows by `growBy` when full. */
XmlNodeType* XmlNodeTypeArray::Append(int growBy) {
    if (m_count == m_capacity) {
        m_capacity = static_cast<uint16_t>(m_capacity + growBy);
        XmlNodeType* const grown = new XmlNodeType[m_capacity];
        for (int i = 0; i < m_count; ++i) {
            grown[i].SetName(m_pElements[i].m_pName);
            grown[i].m_pCreate = m_pElements[i].m_pCreate;
            grown[i].m_unk08 = m_pElements[i].m_unk08;
        }
        delete[] m_pElements;
        m_pElements = grown;
    }
    return &m_pElements[m_count++];
}
