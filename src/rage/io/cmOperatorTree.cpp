/**
 * cmOperatorTree.cpp — cmOperator nodes: the value tree the parser reads and writes
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_par_internal.hpp"

using namespace rage_par_internal;

/**
 * cmOperator_GetFloat @ 0x8223A5D0 | size: 0x68
 *
 * Reads a floating-point value from a cmOperator node.
 * Type 2 = inline float at +4; type 0 = string → atof; else 0.0.
 */
extern "C" float cmOperator_GetFloat(void* pOperator) {
    auto* op = reinterpret_cast<std::uint8_t*>(pOperator);
    std::uint8_t typeTag = op[8];

    if (typeTag == 2) {
        return *reinterpret_cast<float*>(op + 4);
    }
    if (typeTag == 0) {
        const char* text = reinterpret_cast<const char*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<std::uint32_t*>(op + 4))
        );
        return static_cast<float>(std::atof(text));
    }
    return 0.0f;
}

/**
 * cmOperator_GetBool @ 0x8223A578 | size: 0x58
 *
 * Reads a boolean value from a cmOperator node.
 * Type 3 = inline bool at +4; type 0 = string ('f'/'F'/'0' → false);
 * else false.
 */
extern "C" bool cmOperator_GetBool(void* pOperator) {
    auto* op = reinterpret_cast<std::uint8_t*>(pOperator);
    std::uint8_t typeTag = op[8];

    if (typeTag == 3) {
        return op[4] != 0;
    }
    if (typeTag == 0) {
        const char* text = reinterpret_cast<const char*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<std::uint32_t*>(op + 4))
        );
        char c = text[0];
        return (c != 'f' && c != 'F' && c != '0');
    }
    return false;
}

/**
 * cmOperator_SetName @ 0x82239410 | size: 0x88
 *
 * Sets the owner pointer of a cmOperator payload. If bit 0 of the flags
 * byte (+4) is set, the previous owner is freed first. If duplicateOwner
 * is non-zero, the owner string is duplicated via rage_strDuplicate.
 */
extern "C" void cmOperator_SetName(void* pOperator, void* pOwner, std::uint32_t duplicateOwner) {
    auto* op = reinterpret_cast<std::uint8_t*>(pOperator);
    std::uint8_t flags = op[4];

    // Free old owner if the owned-copy flag (bit 0) is set
    if ((flags & 0x1u) != 0) {
        auto ownerAddr = *reinterpret_cast<std::uintptr_t*>(op);
        if (ownerAddr != 0) {
            rage_free(reinterpret_cast<void*>(ownerAddr));
        }
    }

    if ((duplicateOwner & 0xFFu) != 0) {
        // Duplicate the owner string and mark as owned
        void* copy = rage_strDuplicate(pOwner);
        *reinterpret_cast<std::uintptr_t*>(op) = reinterpret_cast<std::uintptr_t>(copy);
        op[4] |= 0x1u;
    } else {
        // Direct reference, clear owned flag
        *reinterpret_cast<std::uintptr_t*>(op) = reinterpret_cast<std::uintptr_t>(pOwner);
        op[4] &= static_cast<std::uint8_t>(~0x1u);
    }
}

/**
 * datNode_ChangeParent @ 0x8234DA18 | size: 0x60
 *
 * Unlinks a node from its parent's child list (if it has a parent) and makes
 * it the first child of `pRootNode`. Nothing happens when both are the same.
 */
extern "C" void datNode_ChangeParent(void* pNode, void* pRootNode) {
    struct Node {
        std::uint8_t m_unk00[0x14];  // +0x00
        Node* m_pParent;             // +0x14
        Node* m_pNext;               // +0x18
        Node* m_pFirstChild;         // +0x1C
    };
    if (pNode == pRootNode) {
        return;
    }
    Node* node = static_cast<Node*>(pNode);
    Node* root = static_cast<Node*>(pRootNode);

    if (node->m_pParent != nullptr) {
        Node** link = &node->m_pParent->m_pFirstChild;
        while (*link != node) {
            link = &(*link)->m_pNext;
        }
        *link = node->m_pNext;
    }
    node->m_pParent = root;
    node->m_pNext = nullptr;
    node->m_pNext = root->m_pFirstChild;
    root->m_pFirstChild = node;
}

/**
 * datString_Set @ 0x820CEC58 | size: 0x40
 *
 * Replaces a heap-backed string value. Duplicates the input text, frees the
 * old string at self+0, and stores the new pointer.
 */
extern "C" void datString_Set(void* pStringValue, const char* pText) {
    void* newStr = rage_strDuplicate(const_cast<char*>(const_cast<char*>(pText)));
    auto* storage = reinterpret_cast<std::uintptr_t*>(pStringValue);
    void* oldStr = reinterpret_cast<void*>(*storage);
    rage_free(oldStr);
    *storage = reinterpret_cast<std::uintptr_t>(newStr);
}

/**
 * cmOperator_SetData @ 0x8234D8C0 | size: 0x68
 *
 * Gives the node a private copy of `valueSize` bytes and marks it as holding
 * inline data.
 */
extern "C" void cmOperator_SetData(void* pOperator, const void* pValueData, std::uint32_t valueSize) {
    auto* node = static_cast<cmOperatorArrayPayload32*>(pOperator);
    void* buffer = rage_Alloc(valueSize);
    node->m_pValueBuffer = static_cast<Address32>(reinterpret_cast<std::uintptr_t>(buffer));
    std::memcpy(buffer, pValueData, valueSize);
    node->m_valueSize = valueSize;
    node->m_hasInlineValue = 1;
}

/** Allocates a node with every field cleared; null if the allocation fails. */
static cmOperatorArrayPayload32* NewOperatorNode() {
    auto* node = static_cast<cmOperatorArrayPayload32*>(rage_Alloc(sizeof(cmOperatorArrayPayload32)));
    InitializeArrayOperator(node);
    return node;
}

/**
 * cmOperator_CreateInt @ 0x8234DBC0 | size: 0xC0
 *
 * Returns a new node named `pName` whose "value" attribute is an integer.
 * The original takes two arguments; `flags` is not read.
 */
extern "C" void* cmOperator_CreateInt(void* pName, int value, int flags) {
    (void)flags;
    cmOperatorArrayPayload32* node = NewOperatorNode();
    cmOperator_SetName(node, pName, 0);
    cmOperator_SetInt(node, "value", value);
    return node;
}

/**
 * cmOperator_CreateFloat @ 0x8234DAE0 | size: 0xE0
 *
 * Returns a new node named `pName` whose "value" attribute is a float.
 */
extern "C" void* cmOperator_CreateFloat(void* pName, float value) {
    cmOperatorArrayPayload32* node = NewOperatorNode();
    cmOperator_SetName(node, pName, 0);
    cmOperator_SetFloat(node, "value", value);
    return node;
}

static void* CreateVectorNode(void* pName, const float* value, int componentCount) {
    static const char* const COMPONENT_NAMES[] = {"x", "y", "z", "w"};
    cmOperatorArrayPayload32* node = NewOperatorNode();
    cmOperator_SetName(node, pName, 0);
    for (int i = 0; i < componentCount; ++i) {
        cmOperator_SetFloat(node, COMPONENT_NAMES[i], value[i]);
    }
    return node;
}

/** cmOperatorCtor_DD88_w @ 0x8234DD88 | size: 0xD8 — node with attributes x, y. */
extern "C" void* cmOperator_CreateVector2(void* pName, const float* value) {
    return CreateVectorNode(pName, value, 2);
}

/** cmOperatorCtor_DE60_w @ 0x8234DE60 | size: 0xF0 — node with attributes x, y, z. */
extern "C" void* cmOperator_CreateVector3(void* pName, const float* value) {
    return CreateVectorNode(pName, value, 3);
}

/** cmOperatorCtor_DF50_w @ 0x8234DF50 | size: 0x108 — node with attributes x, y, z, w. */
extern "C" void* cmOperator_CreateVector4(void* pName, const float* value) {
    return CreateVectorNode(pName, value, 4);
}

/**
 * cmOperator_CreateString @ 0x8234DC80 | size: 0x108
 *
 * Returns a new node named `pOwner` with the attribute content="ascii" and a
 * copy of the text (without its terminator) as inline data. The original
 * takes two arguments; `flags` is not read.
 */
extern "C" void* cmOperator_CreateString(void* pOwner, const char* pText, int flags) {
    (void)flags;
    cmOperatorArrayPayload32* node = NewOperatorNode();
    cmOperator_SetName(node, pOwner, 0);
    cmOperator_SetLabel(node, "content", "ascii", 0, 0);
    const std::uint32_t textLength =
        pText != nullptr ? static_cast<std::uint32_t>(std::strlen(pText)) : 0u;
    cmOperator_SetData(node, pText, textLength);
    return node;
}

/**
 * cmOperator_FindChild @ 0x822397A8 | size: 0x1E0
 *
 * Searches for a child cmOperator node by name within the operator's children.
 * Uses binary search when the sorted flag (bit 1 of +4) is set, otherwise
 * falls back to linear search. The child array is at +8 (uint32 pointer array)
 * with count at +12 (uint16). Each child's first field (+0) is its name string.
 */
extern "C" void* cmOperator_FindChild(const void* pOperator, const char* pNodeName) {
    auto* op = reinterpret_cast<const std::uint8_t*>(pOperator);
    std::uint8_t flags = op[4];
    bool isSorted = (flags & 0x2u) != 0;

    if (isSorted) {
        // Binary search path
        std::uint16_t childCount = *reinterpret_cast<const std::uint16_t*>(op + 12);
        auto* childArray = reinterpret_cast<std::uintptr_t*>(
            static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(op + 8))
        );

        // Initialize temp search context
        std::uint8_t tempCtx[16] = {};
        cmOperator_SetPrimaryName(tempCtx, pNodeName, 0);

        // Binary search over sorted child array
        std::uintptr_t* searchBase = childArray;
        int remaining = static_cast<int>(childCount);

        while (remaining > 0) {
            int mid = remaining / 2;
            std::uintptr_t* midPtr = searchBase + mid;
            void* child = reinterpret_cast<void*>(*midPtr);
            const char* childName = reinterpret_cast<const char*>(
                *reinterpret_cast<std::uintptr_t*>(child)
            );

            // Compare strings byte by byte
            const char* a = childName;
            const char* b = pNodeName;
            int cmp = 0;
            while (true) {
                int ca = static_cast<unsigned char>(*a);
                int cb = static_cast<unsigned char>(*b);
                cmp = ca - cb;
                if (ca == 0 || cmp != 0) break;
                ++a;
                ++b;
            }

            if (cmp < 0) {
                // Child name < search name → search upper half
                searchBase = midPtr + 1;
                remaining = remaining - mid - 1;
            } else {
                // Child name >= search name → search lower half
                remaining = mid;
            }
        }

        // Final check at the converged position
        std::uintptr_t* endPtr = childArray + childCount;
        if (searchBase < endPtr) {
            void* child = reinterpret_cast<void*>(*searchBase);
            const char* childName = reinterpret_cast<const char*>(
                *reinterpret_cast<std::uintptr_t*>(child)
            );

            const char* a = childName;
            const char* b = pNodeName;
            int cmp = 0;
            while (true) {
                int ca = static_cast<unsigned char>(*a);
                int cb = static_cast<unsigned char>(*b);
                cmp = ca - cb;
                if (ca == 0 || cmp != 0) break;
                ++a;
                ++b;
            }

            if (cmp == 0) {
                cmOperator_ClearName(tempCtx);
                return child;
            }
        }

        cmOperator_ClearName(tempCtx);
        return nullptr;
    }

    // Linear search path (unsorted)
    std::uint16_t childCount = *reinterpret_cast<const std::uint16_t*>(op + 12);
    if (childCount == 0) {
        return nullptr;
    }

    auto* childArray = reinterpret_cast<std::uintptr_t*>(
        static_cast<std::uintptr_t>(*reinterpret_cast<const std::uint32_t*>(op + 8))
    );

    for (std::uint16_t i = 0; i < childCount; ++i) {
        void* child = reinterpret_cast<void*>(childArray[i]);
        if (child == nullptr) {
            continue;
        }

        const char* childName = reinterpret_cast<const char*>(
            *reinterpret_cast<std::uintptr_t*>(child)
        );

        // Compare strings
        const char* a = childName;
        const char* b = pNodeName;
        bool match = true;
        while (true) {
            if (*a != *b) { match = false; break; }
            if (*a == '\0') break;
            ++a;
            ++b;
        }

        if (match) {
            return child;
        }
    }

    return nullptr;
}
