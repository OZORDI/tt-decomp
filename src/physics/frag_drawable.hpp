/**
 * frag_drawable.hpp — rage::fragDrawable, a drawable with bounds, locators and
 * animations: what a breakable object or one of its parts looks like
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Its sections in a *.type file, besides those of rmcDrawable. A word in capitals is read, but may be any word:
 *   bound { entity file < x y z > < x y z w >  ... }        the position and the rotation may be left out
 *   locator { name BONE 3 OFFSET x y z ROTATION x y z [ ... ]  ... }
 *   bonetag { name 3  ... }
 *   animation { anim { COUNT 1  NAME file 2 { 0 1 autoplay hide rootsonly  ... } }
 *   skeletontype { entity name }
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "rage/at_array.hpp"
#include "rage/at_pool.hpp"
#include "rage/const_string.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

namespace rage {
struct crAnimation;
}
using rage::crAnimation;

namespace rage {

/** A named place on an object. 48 bytes in the original. */
struct fragLocator {
    phVec4  m_offset;      // +0x00  w is not set
    phVec4  m_rotation;    // +0x10  three numbers of the file; w is not set
    int32_t m_bone;        // +0x20  the number behind the name of a bone tag
    int32_t m_reservedAfterBone[3];    // +0x24  0, purpose unknown
};

/** The locators by name: a binary tree, which is not balanced. The name of the class is made up. */
class fragLocatorMap {
public:
    /** 64 bytes in the original. */
    struct Node {
        /** @ 0x821257F0 */
        Node(const ConstString& name, const fragLocator& locator);
        /** For a node in a resource, with all nodes below it. */
        explicit Node(const grcResourceMap& map);

        fragLocator m_locator;    // +0x00
        ConstString m_name;       // +0x30
        Node*       m_pParent;    // +0x34
        Node*       m_pLeft;      // +0x38  names before this one
        Node*       m_pRight;     // +0x3C
    };

    fragLocatorMap() : m_pRoot(nullptr), m_count(0), m_pPool(nullptr) {}
    explicit fragLocatorMap(const grcResourceMap& map);
    ~fragLocatorMap();
    fragLocatorMap(const fragLocatorMap&) = delete;
    fragLocatorMap& operator=(const fragLocatorMap&) = delete;

    /** Null without a locator of this name. *pParent, if wanted, gets the last node on the way. @ 0x821259A8 */
    Node* Find(const ConstString& name, Node** pParent) const;
    /** False if there is one of this name already. @ 0x82125688 */
    bool Insert(const ConstString& name, const fragLocator& locator);
    /** Takes a node out of the tree without deleting it. @ 0x82125DC0 */
    void Remove(Node* pNode);
    /** Deletes all nodes. m_pRoot and m_count are 0 then. @ 0x82125878 */
    void Clear();

private:
    /** The node with the next name, or null. @ 0x82125F48 */
    Node* GetNext(Node* pNode) const;
    /** Puts pReplacement, which may be null, where the parent of pNode refers to it. */
    static void ReplaceInParent(Node* pNode, Node* pReplacement);
    /** @ 0x82125788 */
    void Attach(Node* pNode, Node* pParent);

    Node*        m_pRoot;    // +0x00
    int32_t      m_count;    // +0x04
    atLargePool* m_pPool;    // +0x08  null = the nodes come from the heap. Nothing in the game sets it.
};

/** An animation of a drawable. 24 bytes in the original. The name is made up. */
struct fragAnimation {
    fragAnimation();
    explicit fragAnimation(const grcResourceMap& map);

    crAnimation*   m_pClip;           // +0x00
    int32_t*    m_pNumbers;        // +0x04  numbers from the file
    int32_t     m_numberCount;     // +0x08
    ConstString m_name;            // +0x0C
    float       m_reservedAfterName;  // +0x10  0, purpose unknown
    bool        m_reservedFlag;    // +0x14  false, purpose unknown
    bool        m_bIsRootsOnly;    // +0x15
    bool        m_reservedFlagsAtEnd[2];  // +0x16  false, purpose unknown
};

/** [vtable @ 0x82033094] */
class fragDrawable : public rmcDrawable {
public:
    fragDrawable();                                     // @ 0x82124220
    /** For an object in a resource file. @ 0x82125358 */
    explicit fragDrawable(const grcResourceMap& map);
    /** The same with the shaders of another object. It does not construct the animations. @ 0x82125490 */
    fragDrawable(const grcResourceMap& map, grmShaderGroup* pShaders);
    ~fragDrawable() override;                           // [0] @ 0x821242F0, body @ 0x82124340

    /** Memory from the heap that the thread uses now. Null without memory. */
    static fragDrawable* Create();

    bool Load(fiBaseTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) override;  // [2] @ 0x82125268
    bool Load(const char* pName, rmcTypeFileParser* pParser, bool registersLoaders) override;   // [3] @ 0x82124F70
    /** Null without a locator of this name. */
    virtual const fragLocator* FindLocator(const char* name) const;                             // [16] @ 0x82124540

    // Each reads a section of the *.type file.
    void LoadBound(const rmcTypeFileParser::Arguments& arguments);           // @ 0x82124A90
    void LoadAnimations(const rmcTypeFileParser::Arguments& arguments);      // @ 0x821245E0
    void LoadBoneTag(const rmcTypeFileParser::Arguments& arguments);         // @ 0x821249F0
    void LoadLocator(const rmcTypeFileParser::Arguments& arguments);         // @ 0x82124D30
    void LoadSkeletonType(const rmcTypeFileParser::Arguments& arguments);    // @ 0x82124EF0

    phMat44                 m_boundMatrix;            // +0x0C0
    phBound*          m_pBound;                 // +0x100
    atArray<phBound*> m_extraBounds;            // +0x104  the count is that of the memory, see m_extraBoundCount
    phMat44*                m_pExtraBoundMatrices;    // +0x10C
    uint16_t                m_extraBoundCount;        // +0x110
    bool                    m_bLoadsSkeleton;         // +0x112  true
    bool                    m_reservedAfterLoadsSkeleton;  // +0x113  false; nothing known reads it, purpose unknown
    fragLocatorMap          m_locators;               // +0x114
    ConstString             m_skeletonType;           // +0x120

private:
    static constexpr int kMaxExtraBounds = 64;

    /** Two blocks of memory. Nothing in the game makes this object. */
    struct ReservedBlocks {
        explicit ReservedBlocks(const grcResourceMap& map);
        ~ReservedBlocks();

        void* m_pFirst;   // +0x00
        void* m_pSecond;  // +0x04
    };

    /** Uses a parser of its own if there is none. unused is always 3. Returns the parser. @ 0x82124F78 */
    rmcTypeFileParser* RegisterLoaders(int unused, rmcTypeFileParser* pParser);
    /** @ 0x82124828 */
    void AddAnimation(const char* name, int count, const int32_t* pNumbers, bool isRootsOnly);

    ReservedBlocks*         m_pReservedBlocks;        // +0x124  purpose unknown
    atArray<fragAnimation*> m_animations;             // +0x128  the destructor does not delete the animations
};

}  // namespace rage
