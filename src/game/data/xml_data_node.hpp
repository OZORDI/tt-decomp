/**
 * xml_data_node.hpp — nodes of an XML document and the game data read from it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The XML reader (xml_tree.hpp) creates one object per element, asks it to
 * register its fields, fills them in from the attributes and then calls the
 * "loaded" hooks.
 */
#pragma once

#include <cstdint>

#include <new>

#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// xmlNode  [vtable @ 0x8203AB8C]
//
// A node keeps its first child and its next sibling, so the children of a node
// form a singly linked list. Property 0 is the name of the element, the others
// are its attributes. The empty virtuals all share one empty function.
// ─────────────────────────────────────────────────────────────────────────────
class xmlNode : public datBase {
public:
    xmlNode* m_pParent = nullptr;       // +0x04
    xmlNode* m_pNextSibling = nullptr;  // +0x08
    xmlNode* m_pFirstChild = nullptr;   // +0x0C

    xmlNode() = default;
    /** For an object in a resource file. */
    explicit xmlNode(const rage::ResourceMap& map)
        : m_pParent(m_pParent), m_pNextSibling(m_pNextSibling), m_pFirstChild(m_pFirstChild) {
        rage::Relocate(m_pParent, map);
        rage::Relocate(m_pNextSibling, map);
        rage::Relocate(m_pFirstChild, map);
    }
    xmlNode(const xmlNode&) = delete;
    xmlNode& operator=(const xmlNode&) = delete;

    ~xmlNode() override;                            // [0]  @ 0x821A9420 (deleting: 0x822145D0)
    virtual void PreLoadProperties() {}             // [1]
    virtual void PostLoadProperties() {}            // [2]
    virtual void PostLoadChildren() {}              // [3]
    virtual void PreSave() {}                       // [4]  named by analogy; the game never saves
    virtual void PostSave() {}                      // [5]
    virtual void OnReservedAfterPostSave() {}       // [6] no caller found, purpose unknown
    virtual void OnSecondReservedAfterPostSave() {} // [7] no caller found, purpose unknown
    virtual void OnThirdReservedAfterPostSave() {}  // [8] no caller found, purpose unknown
    virtual void OnFourthReservedAfterPostSave() {} // [9] no caller found, purpose unknown
    virtual void OnReservedBeforeGetNumProperties() {}  // [10] no caller found, purpose unknown
    virtual int GetNumProperties() const = 0;               // [11]
    virtual const char* GetPropertyName(int index) const = 0;   // [12]
    virtual const char* GetPropertyValue(int index) const = 0;  // [13]
    virtual const char* FindPropertyValue(const char* name) const;  // [14] @ 0x821A9F60
    virtual void SetPropertyValue(const char* name, const char* value) = 0; // [15]
    virtual void SetText(const char* text) = 0;             // [16] text between the tags
    virtual void RemoveProperty(int index) = 0;             // [17]
    virtual void InsertProperty(int index) = 0;             // [18]
    virtual const char* GetName() const = 0;                // [19]
    virtual bool IsType(uint32_t typeId) const;             // [20] @ 0x821A9400

    void Unlink();                      // @ 0x821A9EC0
    void AppendTo(xmlNode* parent);     // @ 0x821A9F08
};

// ─────────────────────────────────────────────────────────────────────────────
// xmlNodeString  [vtable @ 0x8203ABEC], 0x18 bytes
//
// An element nobody registered a class for: keeps its attributes as strings.
// The text of the element is the value of property 0.
// ─────────────────────────────────────────────────────────────────────────────
class xmlNodeString : public xmlNode {
public:
    struct Property {
        char* m_pName = nullptr;    // +0x00  owned
        char* m_pValue = nullptr;   // +0x04  owned

        ~Property();
        void Set(const char* name, const char* value);
    };

    struct PropertyArray {
        Property* m_pElements = nullptr;    // +0x00
        uint16_t m_count = 0;               // +0x04
        uint16_t m_capacity = 0;            // +0x06

        ~PropertyArray();
        Property* Append(int growBy);       // @ 0x821AA2C8
        Property* InsertAt(int index);      // @ 0x821AA480
        void RemoveAt(int index);           // @ 0x821AA580
    };

    PropertyArray m_properties;     // +0x10

    explicit xmlNodeString(const char* name);               // @ 0x821AA060
    ~xmlNodeString() override;                              // [0]  @ 0x821AA0C0
    int GetNumProperties() const override;                  // [11] @ 0x8215DD58, shared code
    const char* GetPropertyName(int index) const override;  // [12] @ 0x821AA138
    const char* GetPropertyValue(int index) const override; // [13] @ 0x821AA148
    void SetPropertyValue(const char* name, const char* value) override;    // [15] @ 0x821AA160
    void SetText(const char* text) override;                // [16] @ 0x821AA230
    void RemoveProperty(int index) override;                // [17] @ 0x821AA280
    void InsertProperty(int index) override;                // [18] @ 0x821AA298
    const char* GetName() const override;                   // [19] @ 0x821AA2B0, one function for both classes
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x821AA028
};

}  // namespace rage

using rage::xmlNode;
using rage::xmlNodeString;

// ─────────────────────────────────────────────────────────────────────────────
// xmlRoot  [vtable @ 0x8204E28C] — a "root" element, which only has children
// ─────────────────────────────────────────────────────────────────────────────
class xmlRoot : public xmlNode {
public:
    int GetNumProperties() const override { return 1; }     // [11] @ 0x8210CBD0, shared code
    const char* GetPropertyName(int index) const override;  // [12] @ 0x82227AC0
    const char* GetPropertyValue(int index) const override; // [13] @ 0x82227AB0
    void SetPropertyValue(const char* /*name*/, const char* /*value*/) override {}  // [15]
    void SetText(const char* /*text*/) override {}          // [16]
    void RemoveProperty(int /*index*/) override {}          // [17]
    void InsertProperty(int /*index*/) override {}          // [18]
    const char* GetName() const override { return GetPropertyName(0); }    // [19] @ 0x82227AC0
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x82227B50

    /** Finds a root node again in a loaded resource; its children are lost. @ 0x820CFB88 */
    static void Restore(const rage::ResourceMap& map, xmlNode*& root) {
        rage::Relocate(root, map);
        if (root != nullptr)
            new (root) xmlRoot;
    }
};

namespace rage {

// ─────────────────────────────────────────────────────────────────────────────
// xmlNodeStruct  [vtable @ 0x820282EC]
//
// Base class of the game data. Its attributes are the fields that
// AddValues names; they are registered just before they are read, in one
// list shared by all nodes, and forgotten as soon as they have been read.
// ─────────────────────────────────────────────────────────────────────────────
class xmlNodeStruct : public xmlNode {
public:
    /** How a field is read and written. There is one constant object per kind of field.  [vtable @ 0x82027D6C] */
    class Type {
    public:
        constexpr Type() = default;
        virtual ~Type() = default;                                      // [0] @ 0x820DDA20, shared by all types
        virtual bool Load(void* field, const char* text) const = 0;     // [1] false when the text is not valid
        virtual void Save(char* text, const void* field) const = 0;     // [2]
    };
    template <typename T> class xmlNodeStructArray;     // in xml_field_types.hpp

    xmlNodeStruct() = default;
    explicit xmlNodeStruct(const ResourceMap& map) : xmlNode(map) {}

    void PreLoadProperties() override;                      // [1]  @ 0x821A88D0
    void PostLoadProperties() override;                     // [2]  @ 0x821A8988
    void PreSave() override;                                // [4]  @ 0x821A88E0
    void PostSave() override;                               // [5]  @ 0x821A8988
    int GetNumProperties() const override;                  // [11] @ 0x821A9020
    const char* GetPropertyName(int index) const override;  // [12] @ 0x821A9038
    const char* GetPropertyValue(int index) const override; // [13] @ 0x821A9068
    void SetPropertyValue(const char* name, const char* value) override;    // [15] @ 0x821A9148
    void SetText(const char* /*text*/) override {}          // [16]
    void RemoveProperty(int /*index*/) override {}          // [17]
    void InsertProperty(int /*index*/) override {}          // [18]
    const char* GetName() const override { return GetPropertyName(0); }    // [19] @ 0x821AA2B0, see xmlNodeString
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x821A8898
    virtual void AddValues() = 0;                      // [21]
    virtual const char* GetTypeName() const = 0;            // [22] name of the XML element
};

}  // namespace rage

// Tells the XML reader where to store an attribute. @ 0x821A8F58
void RegisterSerializedField(void* object, const char* name, void* field, const void* type, int flags);

// Type ids are variables that hold their own address, so the game compares
// against these constants.
enum : uint32_t {
    TYPE_XML_NODE_STRING = 0x825C8034,  // xmlNodeString
    TYPE_XML_NODE_BASE_A = 0x825C803C,  // xmlNodeStruct
    TYPE_XML_NODE_BASE_B = 0x825C8038,  // xmlNode
    TYPE_XML_ROOT        = 0x825C5870,  // xmlRoot
};

// What every IsType override does.
inline bool IsTypeOrBase(uint32_t typeId, uint32_t ownTypeId) {
    return typeId == ownTypeId || typeId == TYPE_XML_NODE_BASE_A || typeId == TYPE_XML_NODE_BASE_B;
}
