/**
 * par_tree.hpp — trees of named elements, as they are in an XML or RBF file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstdlib>

#include "rage/at_array.hpp"

struct fiStreamBuf;

namespace rage {

class parStreamIn;
class parStreamOut;

/** One attribute of an element, 0xC bytes. */
class parAttribute {
public:
    enum Type : uint8_t { TYPE_STRING, TYPE_INT, TYPE_FLOAT, TYPE_BOOL };

    parAttribute() = default;
    parAttribute(const parAttribute&) = delete;
    parAttribute& operator=(const parAttribute&) = delete;
    ~parAttribute();                                        // @ 0x8223A258

    /** Without a copy the text has to live as long as the attribute. */
    void SetName(const char* name, bool copy);              // @ 0x8223A2E8
    void SetString(const char* text, bool copy);            // @ 0x8223A370
    void SetInt(int value);                                 // @ 0x8223A410
    void SetFloat(float value);                             // @ 0x8223A488
    void SetBool(bool value);                               // @ 0x8223A500

    /* The number in a string attribute is read from its text. A number of the other kind gives 0. */
    int GetInt() const {                                    // inlined by the original
        return m_type == TYPE_INT ? m_int : m_type == TYPE_STRING ? atoi(m_string) : 0;
    }
    /** Keeps the number instead of the text. */
    int ConvertToInt() {                                    // inlined by the original
        SetInt(GetInt());
        return m_int;
    }
    float GetFloat() const;                                 // @ 0x8223A5D0
    bool GetBool() const;                                   // @ 0x8223A578  a text is true unless it starts with f, F or 0

    /** The text of a string attribute itself, or else the value written into `buffer`. */
    const char* ToString(char* buffer) const;               // @ 0x8223A638

    const char* GetName() const { return m_name; }
    Type GetType() const { return m_type; }
    const char* GetString() const { return m_string; }
    /** The value as it is, for callers that know the type. */
    int GetRawInt() const { return m_int; }
    float GetRawFloat() const { return m_float; }
    bool GetRawBool() const { return m_bool; }

private:
    friend class parElement;
    enum Flags : uint8_t { OWNS_NAME = 1, OWNS_STRING = 2 };

    void FreeString();

    const char* m_name = nullptr;   // +0x00
    union {
        const char* m_string = nullptr;
        int m_int;
        float m_float;
        bool m_bool;
    };                              // +0x04
    Type m_type = TYPE_STRING;      // +0x08
    uint8_t m_flags = 0;            // +0x09
};

/** The version of the structure that an element was written from. */
struct parVersion {
    uint32_t m_unused : 6;
    uint32_t m_major : 10;
    uint32_t m_minor : 16;

    parVersion() : m_unused(0), m_major(0), m_minor(0) {}
    parVersion(int major, int minor)
        : m_unused(0), m_major(static_cast<uint32_t>(major)), m_minor(static_cast<uint32_t>(minor)) {}
    bool IsSet() const { return m_major != 0 || m_minor != 0; }
};

/** The name and the attributes of an element, 0x14 bytes. */
class parElement {
public:
    parElement() = default;
    parElement(const parElement&) = delete;
    ~parElement();                                          // @ 0x82239100
    void operator=(const parElement& other);                // @ 0x822391D8

    void SetName(const char* name, bool copy);                                          // @ 0x82239410
    void AddAttribute(const char* name, const char* text, bool copyName, bool copyText);  // @ 0x82239498
    void AddAttribute(const char* name, bool value, bool copyName);                     // @ 0x82239548
    void AddAttribute(const char* name, int value, bool copyName);                      // @ 0x822395F0
    void AddAttribute(const char* name, float value, bool copyName);                    // @ 0x82239698
    /** By name, to make FindAttribute faster. */
    void SortAttributes();                                                              // @ 0x82239748
    /** Null if there is none. */
    parAttribute* FindAttribute(const char* name) const;                                // @ 0x822397A8
    void Reset();                                                                       // @ 0x82239988

    const char* GetName() const { return m_name; }
    int GetAttributeCount() const { return m_attributes.GetCount(); }
    parAttribute& GetAttribute(int index) { return *m_attributes[index]; }
    const parAttribute& GetAttribute(int index) const { return *m_attributes[index]; }

private:
    enum Flags : uint8_t { OWNS_NAME = 1, IS_SORTED = 2 };

    parAttribute* NewAttribute(const char* name, bool copyName);

    const char* m_name = nullptr;           // +0x00
    uint8_t m_flags = 0;                    // +0x04
    atArray<parAttribute*> m_attributes;    // +0x08

public:
    parVersion m_version;                   // +0x10
};

/** An element with its children and its data, 0x2C bytes. */
class parTreeNode : public parElement {
public:
    parTreeNode() = default;
    /** Takes the node out of its tree and deletes its children. */
    ~parTreeNode();                                         // @ 0x8234D928

    /* Nodes with one value. The name is not copied. */
    static parTreeNode* CreateFloat(const char* name, float value);             // @ 0x8234DAE0
    static parTreeNode* CreateInt(const char* name, int value);                 // @ 0x8234DBC0
    static parTreeNode* CreateString(const char* name, const char* text);       // @ 0x8234DC80  the text is copied
    static parTreeNode* CreateVector2(const char* name, const float* value);    // @ 0x8234DD88
    static parTreeNode* CreateVector3(const char* name, const float* value);    // @ 0x8234DE60
    static parTreeNode* CreateVector4(const char* name, const float* value);    // @ 0x8234DF50

    void SetData(const void* data, uint32_t size);          // @ 0x8234D8C0  the data is copied
    /** Moves the node to the front of the parent's children. */
    void InsertAsChildOf(parTreeNode* parent);              // @ 0x8234DA18
    /** Moves the node behind the previous one. */
    void InsertAsSiblingOf(parTreeNode* previous);          // @ 0x8234DA78

    parTreeNode* m_parent = nullptr;    // +0x14
    parTreeNode* m_next = nullptr;      // +0x18
    parTreeNode* m_child = nullptr;     // +0x1C  the first one
    char* m_data = nullptr;             // +0x20
    uint32_t m_dataSize = 0;            // +0x24
    bool m_hasData = false;             // +0x28

private:
    void Unlink();
};

/** The contents of a file, 0x14 bytes. */
class parTree {
public:
    parTree() = default;
    parTree(const parTree&) = delete;
    parTree& operator=(const parTree&) = delete;
    ~parTree();                                             // @ 0x8234AEA0

    static parTree* LoadTree(parStreamIn* stream);                      // @ 0x8234AF90
    static bool SaveTree(parStreamOut* stream, const parTree* tree);    // @ 0x8234B3D0

    parTreeNode* m_root = nullptr;          // +0x00
    atArray<char*> m_names;                 // +0x04  names that the nodes point to

private:
    void OnBeginElement(const parElement& element, bool isLeaf);        // @ 0x8234B1F8
    void OnEndElement(bool isLeaf);                                     // @ 0x8234B2E8
    void OnData(const char* data, int size, bool isIncomplete);         // @ 0x8234B308

    parTreeNode* m_current = nullptr;       // +0x0C  the open element while a file is loaded
    parTreeNode* m_lastClosed = nullptr;    // +0x10
};

} // namespace rage
