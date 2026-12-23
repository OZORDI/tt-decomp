/**
 * frag_drawable.cpp — rage::fragDrawable, a drawable with bounds, locators and
 * animations
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_drawable.hpp"

#include <new>

#include "ph_heap.hpp"
#include "ph_tokenizer.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"

extern uint8_t g_phBoundRefCounting;                     // @ 0x826064E1
int   phBound_Release(void* bound, int destroyAtZero);    // @ 0x8228CEE0
void  phBoundRef_Construct(void* reference);              // @ 0x823D8108  relocates a pointer to a bound
void* phBound_LoadFile(const char* name);                 // @ 0x8228C3C0
extern "C" int _stricmp(const char* a, const char* b);    // @ 0x82433A40

namespace rage {

// =============================================================================
// Locators
// =============================================================================

namespace {

/** Makes a string of a text that belongs to somebody else. */
struct BorrowedString : ConstString {
    explicit BorrowedString(const char* pText) { m_pText = const_cast<char*>(pText); }
    ~BorrowedString() { m_pText = nullptr; }
};

}  // namespace

/** Whether a name comes before another one. The characters are signed. @ 0x821241B8 | size: 0x68 */
static bool IsBefore(const ConstString& left, const ConstString& right) {
    const char* a = left.m_pText;
    const char* b = right.m_pText;
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return static_cast<signed char>(*a) < static_cast<signed char>(*b);
}

/** fragLocatorMap::Node::Node @ 0x821257F0 (was fragDrawable_CopyData48) | size: 0x88 */
fragLocatorMap::Node::Node(const ConstString& name, const fragLocator& locator)
    : m_locator(locator), m_pParent(nullptr), m_pLeft(nullptr), m_pRight(nullptr) {
    m_name = name;
}

/** The constructor of a pointer to a node is at 0x82125FC0 (size: 0x170), with this one in it. */
fragLocatorMap::Node::Node(const grcResourceMap& map) : m_locator(m_locator), m_name(map) {
    grcResourceMap::PlacePointer(m_pParent);
    grcResourceMap::PlaceObject(m_pLeft);
    grcResourceMap::PlaceObject(m_pRight);
}

fragLocatorMap::fragLocatorMap(const grcResourceMap&) {
    grcResourceMap::PlaceObject(m_pRoot);
    grcResourceMap::PlacePointer(m_pPool);
}

fragLocatorMap::~fragLocatorMap() {
    Clear();
    delete m_pPool;
}

/** fragLocatorMap::Find @ 0x821259A8 | size: 0x8C */
fragLocatorMap::Node* fragLocatorMap::Find(const ConstString& name, Node** pParent) const {
    Node* pLast = nullptr;
    Node* pNode = m_pRoot;
    while (pNode != nullptr) {
        if (IsBefore(name, pNode->m_name)) {
            pLast = pNode;
            pNode = pNode->m_pLeft;
        } else if (IsBefore(pNode->m_name, name)) {
            pLast = pNode;
            pNode = pNode->m_pRight;
        } else {
            break;
        }
    }
    if (pParent != nullptr) {
        *pParent = pLast;
    }
    return pNode;
}

/**
 * fragLocatorMap::Insert @ 0x82125688 | size: 0x100
 * Without a parent the original searches again, which finds nothing: the tree is empty then.
 */
bool fragLocatorMap::Insert(const ConstString& name, const fragLocator& locator) {
    Node* pParent = nullptr;
    if (Find(name, &pParent) != nullptr) {
        return false;
    }
    Node* const pNode = m_pPool != nullptr ? new (m_pPool->Allocate()) Node(name, locator) : new Node(name, locator);
    if (pParent != nullptr) {
        Attach(pNode, pParent);
    } else {
        m_pRoot = pNode;
        m_count = 1;
    }
    return true;
}

/** fragLocatorMap::Attach @ 0x82125788 | size: 0x68 */
void fragLocatorMap::Attach(Node* pNode, Node* pParent) {
    if (IsBefore(pNode->m_name, pParent->m_name)) {
        pParent->m_pLeft = pNode;
    } else {
        pParent->m_pRight = pNode;
    }
    ++m_count;
    pNode->m_pParent = pParent;
}

/** fragLocatorMap::GetNext @ 0x82125F48 (was atSingleton_5F48_2h) | size: 0x78 */
fragLocatorMap::Node* fragLocatorMap::GetNext(Node* pNode) const {
    if (Node* pNext = pNode->m_pRight) {
        while (pNext->m_pLeft != nullptr) {
            pNext = pNext->m_pLeft;
        }
        return pNext;
    }
    Node* pParent = pNode->m_pParent;
    while (pParent != nullptr && pParent->m_pLeft != pNode) {
        pNode = pParent;
        pParent = pNode->m_pParent;
    }
    return pParent;
}

void fragLocatorMap::ReplaceInParent(Node* pNode, Node* pReplacement) {
    Node* const pParent = pNode->m_pParent;
    if (pParent == nullptr) {
        return;
    }
    if (pParent->m_pLeft == pNode) {
        pParent->m_pLeft = pReplacement;
    } else if (pParent->m_pRight == pNode) {
        pParent->m_pRight = pReplacement;
    }
}

/**
 * fragLocatorMap::Remove @ 0x82125DC0 (was atSingleton_5DC0_2hr) | size: 0x188
 * A node with two children is replaced by the next one in order.
 */
void fragLocatorMap::Remove(Node* pNode) {
    Node* pReplacement = pNode->m_pLeft != nullptr ? pNode->m_pLeft : pNode->m_pRight;
    if (pNode->m_pLeft != nullptr && pNode->m_pRight != nullptr) {
        pReplacement = GetNext(pNode);
        Node* const pChild = pReplacement->m_pLeft != nullptr ? pReplacement->m_pLeft : pReplacement->m_pRight;
        if (pChild != nullptr) {
            pChild->m_pParent = pReplacement->m_pParent;
        }
        ReplaceInParent(pReplacement, pChild);

        pReplacement->m_pLeft = pNode->m_pLeft;
        if (pReplacement->m_pLeft != nullptr) {
            pReplacement->m_pLeft->m_pParent = pReplacement;
        }
        pReplacement->m_pRight = pNode->m_pRight;
        if (pReplacement->m_pRight != nullptr) {
            pReplacement->m_pRight->m_pParent = pReplacement;
        }
    }
    if (pReplacement != nullptr) {
        pReplacement->m_pParent = pNode->m_pParent;
    }
    ReplaceInParent(pNode, pReplacement);
    if (m_pRoot == pNode) {
        m_pRoot = pReplacement;
    }
    pNode->m_pParent = nullptr;
    pNode->m_pLeft = nullptr;
    pNode->m_pRight = nullptr;
    --m_count;
}

/** fragLocatorMap::Clear @ 0x82125878 (was atSingleton_5878) | size: 0x130 */
void fragLocatorMap::Clear() {
    Node* pNode = m_pRoot;
    if (pNode == nullptr) {
        return;
    }
    while (pNode->m_pLeft != nullptr) {
        pNode = pNode->m_pLeft;
    }
    while (pNode != nullptr) {
        Node* const pNext = GetNext(pNode);
        Remove(pNode);
        if (m_pPool != nullptr) {
            pNode->~Node();
            m_pPool->Free(pNode);
        } else {
            delete pNode;
        }
        pNode = pNext;
    }
}

// =============================================================================
// Construction
// =============================================================================

fragAnimation::fragAnimation()
    : m_pClip(nullptr), m_pUnk04(nullptr), m_unk04Count(0), m_unk10(0.0f), m_unk14(false), m_bIsRootsOnly(false),
      m_unk16() {
}

/** The constructor of a pointer to an animation is at 0x82125BC8 (size: 0x198), with this one in it. */
fragAnimation::fragAnimation(const grcResourceMap& map) : m_name(map) {
    grcResourceMap::PlaceObject(m_pClip);    // the constructor of the pointer is at 0x8212AF48
    map.Fixup(m_pUnk04);
}

/** The constructor of the pointer is at 0x82125A38 (size: 0x18C), with this one in it. */
fragDrawable::Unk124::Unk124(const grcResourceMap& map) {
    map.Fixup(m_unk00);
    map.Fixup(m_unk04);
}

fragDrawable::Unk124::~Unk124() {
    rage_free(m_unk00);
    rage_free(m_unk04);
}

/** fragDrawable::fragDrawable @ 0x82124220 (was ph_4220) | size: 0xCC. The w of the first three rows is not set. */
fragDrawable::fragDrawable()
    : m_pBound(nullptr), m_pExtraBoundMatrices(nullptr), m_extraBoundCount(0), m_bLoadsSkeleton(true),
      m_pUnk124(nullptr) {
    for (int row = 0; row < 3; ++row) {
        m_boundMatrix.row[row].x = row == 0 ? 1.0f : 0.0f;
        m_boundMatrix.row[row].y = row == 1 ? 1.0f : 0.0f;
        m_boundMatrix.row[row].z = row == 2 ? 1.0f : 0.0f;
    }
    m_boundMatrix.row[3] = {0.0f, 0.0f, 0.0f, 0.0f};
}

fragDrawable* fragDrawable::Create() {
    void* const pMemory = phGuestPtr(phHeap_Allocate(sizeof(fragDrawable)));
    return pMemory != nullptr ? new (pMemory) fragDrawable : nullptr;
}

}  // namespace rage

/** atArray<phBoundLayout*>::atArray @ 0x82125600 | size: 0x84 */
template <> template <> atArray<phBoundLayout*>::atArray(const grcResourceMap& map) {
    map.Fixup(m_data);
    for (int i = 0; i < m_count; ++i) {
        phBoundRef_Construct(&m_data[i]);
    }
}

namespace rage {

/** fragDrawable::fragDrawable @ 0x82125358 (was ke_5358) | size: 0x138 */
fragDrawable::fragDrawable(const grcResourceMap& map)
    : rmcDrawable(map), m_extraBounds(map), m_locators(map), m_skeletonType(map), m_animations(map) {
    phBoundRef_Construct(&m_pBound);
    grcResourceMap::PlaceObject(m_pUnk124);
    for (int i = 0; i < m_animations.GetCount(); ++i) {
        grcResourceMap::PlaceObject(m_animations[i]);
    }
    map.Fixup(m_pExtraBoundMatrices);
}

/** fragDrawable::fragDrawable @ 0x82125490 (was ke_5490) | size: 0x170 */
fragDrawable::fragDrawable(const grcResourceMap& map, grmShaderGroup* pShaders)
    : rmcDrawable(map, pShaders), m_extraBounds(map), m_locators(map), m_skeletonType(map), m_animations(map) {
    phBoundRef_Construct(&m_pBound);
    grcResourceMap::PlaceObject(m_pUnk124);
    map.Fixup(m_pExtraBoundMatrices);
}

/** Drops the reference to a bound, or deletes it if references are not counted. */
static void ReleaseBound(phBoundLayout* pBound) {
    if (pBound == nullptr) {
        return;
    }
    if (g_phBoundRefCounting != 0) {
        phBound_Release(pBound, 1);
    } else {
        phGuestVCall<0>(pBound, 1);
    }
}

/** fragDrawable::~fragDrawable @ 0x821242F0 | size: 0x50, body @ 0x82124340 | size: 0x200 */
fragDrawable::~fragDrawable() {
    ReleaseBound(m_pBound);
    for (int i = 0; i < m_extraBoundCount; ++i) {
        ReleaseBound(m_extraBounds[i]);
    }
    rage_free(m_pExtraBoundMatrices);
    delete m_pUnk124;
}

// =============================================================================
// Loading
// =============================================================================

/** fragDrawable::Load @ 0x82124F70 | size: 0x4. A jump to the function of rmcDrawable. */
bool fragDrawable::Load(const char* pName, rmcTypeFileParser* pParser, bool registersLoaders) {
    return rmcDrawable::Load(pName, pParser, registersLoaders);
}

/** fragDrawable::Load @ 0x82125268 | size: 0xEC */
bool fragDrawable::Load(fiAsciiTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) {
    static rmcTypeFileParser s_parser;    // @ 0x82727264
    if (pParser == nullptr) {
        pParser = &s_parser;
        pParser->Reset();
    }
    if (registersLoaders) {
        RegisterLoaders(3, pParser);
    }
    pParser->m_bIsVerbose = false;
    return rmcDrawable::Load(tokenizer, pParser, false);
}

/** fragDrawable::RegisterLoaders @ 0x82124F78 (was ph_4F78) | size: 0x2F0 */
rmcTypeFileParser* fragDrawable::RegisterLoaders(int /*unused*/, rmcTypeFileParser* pParser) {
    static rmcTypeFileParser s_parser;    // @ 0x8271B5D4
    if (pParser == nullptr) {
        pParser = &s_parser;
        pParser->Reset();
    }
    pParser->RegisterLoader("bound", "all", rmcMakeLoader<fragDrawable, &fragDrawable::LoadBound>(this));
    pParser->RegisterLoader("locator", "all", rmcMakeLoader<fragDrawable, &fragDrawable::LoadLocator>(this));
    pParser->RegisterLoader("bonetag", "all", rmcMakeLoader<fragDrawable, &fragDrawable::LoadBoneTag>(this));
    pParser->RegisterLoader("shadinggroup", "shadinggroup", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadShaders>(this));
    pParser->RegisterLoader("lodgroup", "mesh", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadLodGroup>(this));
    pParser->RegisterLoader("edge", "edge", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadEdges>(this));
    pParser->RegisterLoader("animation", "anim", rmcMakeLoader<fragDrawable, &fragDrawable::LoadAnimations>(this));
    pParser->RegisterLoader("skeletontype", "all", rmcMakeLoader<fragDrawable, &fragDrawable::LoadSkeletonType>(this));
    if (m_bLoadsSkeleton) {
        pParser->RegisterLoader("skel", "skel", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadSkeleton>(this));
    }
    return pParser;
}

/**
 * fragDrawable::LoadBound @ 0x82124A90 (was ph_4A90) | size: 0x2A0
 * The first bound is that of the drawable. More than kMaxExtraBounds others overrun the arrays.
 */
void fragDrawable::LoadBound(const rmcTypeFileParser::Arguments& arguments) {
    phBoundLayout** ppBound = &m_pBound;
    phMat44* pMatrix = &m_boundMatrix;
    if (m_pBound != nullptr) {
        if (m_extraBounds.GetCapacity() == 0) {
            m_extraBounds.Resize(kMaxExtraBounds);
            for (phBoundLayout*& pExtraBound : m_extraBounds) {
                pExtraBound = nullptr;
            }
            m_pExtraBoundMatrices = new phMat44[kMaxExtraBounds];
        }
        ppBound = &m_extraBounds[m_extraBoundCount];
        pMatrix = &m_pExtraBoundMatrices[m_extraBoundCount];
        ++m_extraBoundCount;
    }

    fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    char name[128];
    tokenizer.GetToken(name, sizeof(name));
    if (_stricmp(name, "none") != 0) {
        *ppBound = static_cast<phBoundLayout*>(phBound_LoadFile(name));
    }

    phVec4& position = pMatrix->row[3];
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "<", false)) {
        fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "<", true);
        position.x = tokenizer.GetFloat();
        position.y = tokenizer.GetFloat();
        position.z = tokenizer.GetFloat();
        fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, ">", true);
    } else {
        position = {0.0f, 0.0f, 0.0f, 0.0f};
    }
    if (fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "<", false)) {
        fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, "<", true);
        float rotation[4];
        for (float& component : rotation) {
            component = tokenizer.GetFloat();
        }
        Quat_Normalize(rotation);
        Quat_ToMatrix(&pMatrix->row[0].x, rotation);
        fiAsciiTokenizer_CheckTokenNoCase(&tokenizer, ">", true);
    } else {
        for (int row = 0; row < 3; ++row) {
            pMatrix->row[row].x = row == 0 ? 1.0f : 0.0f;
            pMatrix->row[row].y = row == 1 ? 1.0f : 0.0f;
            pMatrix->row[row].z = row == 2 ? 1.0f : 0.0f;
        }
    }
}

/**
 * fragDrawable::LoadAnimations @ 0x821245E0 (was pongNetMessageHolder_45E0_w) | size: 0x248
 * The words "autoplay" and "hide" are allowed, but have no effect.
 */
void fragDrawable::LoadAnimations(const rmcTypeFileParser::Arguments& arguments) {
    fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    char word[64];
    tokenizer.GetToken(word, sizeof(word));
    tokenizer.GetToken(word, sizeof(word));
    const int count = tokenizer.GetInt();
    m_animations.Create(static_cast<uint16_t>(count));
    for (int i = 0; i < count; ++i) {
        m_animations[i] = nullptr;
    }

    for (int i = 0; i < count; ++i) {
        char name[64];
        tokenizer.GetToken(word, sizeof(word));
        tokenizer.GetToken(name, sizeof(name));
        const int numberCount = tokenizer.GetInt();
        tokenizer.GetToken(word, sizeof(word));
        int32_t* const pNumbers = static_cast<int32_t*>(__builtin_alloca(numberCount * sizeof(int32_t)));
        for (int j = 0; j < numberCount; ++j) {
            pNumbers[j] = tokenizer.GetInt();
        }
        fiAsciiTokenizer_CheckToken(&tokenizer, "autoplay", true);
        fiAsciiTokenizer_CheckToken(&tokenizer, "hide", true);
        const bool isRootsOnly = fiAsciiTokenizer_CheckToken(&tokenizer, "rootsonly", true);
        AddAnimation(name, numberCount, pNumbers, isRootsOnly);
    }
    tokenizer.GetToken(word, sizeof(word));
}

/** fragDrawable::AddAnimation @ 0x82124828 (was rage_4828) | size: 0x1C4. There must be room for it. */
void fragDrawable::AddAnimation(const char* name, int count, const int32_t* pNumbers, bool isRootsOnly) {
    fragAnimation* const pAnimation = new fragAnimation;
    pAnimation->m_pClip = new AnimClip;
    pAnimation->m_pClip->Load(name, 0, false);
    pAnimation->m_name = name;
    pAnimation->m_unk04Count = count;
    pAnimation->m_pUnk04 = new int32_t[count];
    for (int i = 0; i < count; ++i) {
        pAnimation->m_pUnk04[i] = pNumbers[i];
    }
    pAnimation->m_bIsRootsOnly = isRootsOnly;
    m_animations.Append() = pAnimation;
}

/** fragDrawable::LoadBoneTag @ 0x821249F0 (was rage_49F0) | size: 0xA0 */
void fragDrawable::LoadBoneTag(const rmcTypeFileParser::Arguments& arguments) {
    fragLocator locator = {};
    locator.m_bone = arguments.m_pTokenizer->GetInt();
    m_locators.Insert(BorrowedString(arguments.m_pEntity), locator);
}

/**
 * fragDrawable::LoadLocator @ 0x82124D30 (was fragDrawable_4D30) | size: 0x1C0
 * What is in square brackets behind the locator is skipped.
 */
void fragDrawable::LoadLocator(const rmcTypeFileParser::Arguments& arguments) {
    fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    fragLocator locator = {};
    char word[64];
    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
    locator.m_bone = tokenizer.GetInt();
    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
    tokenizer.GetVector3NoStage(&locator.m_offset.x);
    word[0] = '\0';
    tokenizer.GetToken(word, sizeof(word));
    tokenizer.GetVector3NoStage(&locator.m_rotation.x);

    if (fiAsciiTokenizer_CheckToken(&tokenizer, "[", false)) {
        fiAsciiTokenizer_CheckToken(&tokenizer, "[", true);
        while (!fiAsciiTokenizer_CheckToken(&tokenizer, "]", false)) {
            char skipped[256];
            tokenizer.GetToken(skipped, sizeof(skipped));
        }
        fiAsciiTokenizer_CheckToken(&tokenizer, "]", true);
    }
    m_locators.Insert(BorrowedString(arguments.m_pEntity), locator);
}

/** fragDrawable::LoadSkeletonType @ 0x82124EF0 | size: 0x80 */
void fragDrawable::LoadSkeletonType(const rmcTypeFileParser::Arguments& arguments) {
    char name[128];
    arguments.m_pTokenizer->GetToken(name, sizeof(name));
    if (_stricmp(name, "none") != 0) {
        m_skeletonType = name;
    }
}

/** fragDrawable::FindLocator @ 0x82124540 | size: 0xA0 */
const fragLocator* fragDrawable::FindLocator(const char* name) const {
    const fragLocatorMap::Node* const pNode = m_locators.Find(BorrowedString(name), nullptr);
    return pNode != nullptr ? &pNode->m_locator : nullptr;
}

}  // namespace rage
