/**
 * pong_drawable.cpp — Drawable object with what players and levels need
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/pong_drawable.hpp"

#include "game/creature/fx_cloth.hpp"

#include <cstddef>

#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_edge_model.hpp"
#include "rage/grmodel/grm_internal.hpp"

#if defined(__powerpc__)
static_assert(offsetof(pongDrawable, m_edgeModels) == 0xC0, "wrong pongDrawable layout");
static_assert(sizeof(pongDrawable) == 0x120 || sizeof(pongDrawable) == 0x11C, "size of pongDrawable");
#endif

void* phBound_LoadFile(const char* name);    // @ 0x8228C3C0
/** Takes a name map out of the list of all maps and deletes it. */
extern "C" void sysThread_UnlinkAndDestroy(void* pMap);    // @ 0x820C88D8

/** Virtual function 0 is the destructor, which also frees the memory. */
static void DeleteObject(void*& pObject) {
    if (pObject != nullptr) {
        typedef void (*Destructor)(void*, int);
        (**static_cast<Destructor**>(pObject))(pObject, 1);
    }
    pObject = nullptr;
}

/** pongDrawable::pongDrawable @ 0x82222D98 | size: 0x88 */
pongDrawable::pongDrawable()
    : m_pAnimationMap(nullptr), m_pBound(nullptr), m_pShirt(nullptr), m_pShorts(nullptr), m_pHairComb(nullptr),
      m_pCrowdSlots() {
}

/** Inlined in the destructor. */
pongDrawable::CrowdSlot* pongDrawable::CrowdSlotList::RemoveFirst() {
    CrowdSlot* const pSlot = m_pFirst;
    if (pSlot != nullptr) {
        m_pFirst = pSlot->m_pNext;
        pSlot->m_pNext = nullptr;
        if (m_pLast == pSlot) {
            m_pLast = nullptr;
        }
        --m_count;
    }
    return pSlot;
}

/** pongDrawable::~pongDrawable @ 0x82222E70 | size: 0x3A0 */
pongDrawable::~pongDrawable() {
    delete m_pShirt;
    m_pShirt = nullptr;
    delete m_pShorts;
    m_pShorts = nullptr;
    DeleteObject(m_pBound);
    for (grmEdgeModel*& pModel : m_edgeModels) {
        delete pModel;
        pModel = nullptr;
    }
    if (m_pAnimationMap != nullptr) {
        sysThread_UnlinkAndDestroy(m_pAnimationMap);
    }
    m_pAnimationMap = nullptr;
    for (Animation*& pAnimation : m_animations) {
        if (pAnimation != nullptr) {
            void* pClip = pAnimation->m_pClip;
            DeleteObject(pClip);
            delete[] pAnimation->m_pBones;
            rage_free(pAnimation->m_pName);
            delete pAnimation;
        }
        pAnimation = nullptr;
    }
    rage_free(m_pHairComb);
    m_pHairComb = nullptr;
    // The original does not free the lists themselves.
    for (CrowdSlotList* const pList : m_pCrowdSlots) {
        while (pList != nullptr && pList->m_pFirst != nullptr) {
            delete pList->RemoveFirst();
        }
    }
}

/** pongDrawable::LoadSections @ 0x82223210 | size: 0x2E0 */
bool pongDrawable::LoadSections(rage::fiAsciiTokenizer& tokenizer, rmcTypeFileParser* pParser, bool registersLoaders) {
    rmcTypeFileParser ownParser;
    rmcTypeFileParser& parser = pParser != nullptr ? *pParser : ownParser;
    if (registersLoaders) {
        parser.RegisterLoader("shadinggroup", "shadinggroup", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadShaders>(this));
        parser.RegisterLoader("lodgroup", "mesh", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadLodGroup>(this));
        parser.RegisterLoader("skel", "skel", rmcMakeLoader<rmcDrawable, &rmcDrawable::LoadSkeleton>(this));
        parser.RegisterLoader("edge", "edgeset", rmcMakeLoader<pongDrawable, &pongDrawable::LoadEdgeSet>(this));
        parser.RegisterLoader("animation", "anim", rmcMakeLoader<pongDrawable, &pongDrawable::LoadAnimations>(this));
        parser.RegisterLoader("bound", "bound", rmcMakeLoader<pongDrawable, &pongDrawable::LoadBound>(this));
        parser.RegisterLoader("cloth", "shirt", rmcMakeLoader<pongDrawable, &pongDrawable::LoadShirt>(this));
        parser.RegisterLoader("cloth", "shorts", rmcMakeLoader<pongDrawable, &pongDrawable::LoadShorts>(this));
        parser.RegisterLoader("locator", "all", rmcMakeLoader<pongDrawable, &pongDrawable::LoadLocator>(this));
        parser.RegisterLoader("haircomb", "hair", rmcMakeLoader<pongDrawable, &pongDrawable::LoadHairComb>(this));
    }
    return parser.Parse(tokenizer, false);
}

/** pongDrawable::LoadEdgeSet @ 0x822234F0 | size: 0x118 */
void pongDrawable::LoadEdgeSet(const rmcTypeFileParser::Arguments& arguments) {
    rage::fiAsciiTokenizer& tokenizer = *arguments.m_pTokenizer;
    const int count = tokenizer.GetInt();
    m_edgeModels.Resize(static_cast<uint16_t>(count));
    for (int i = 0; i < count; ++i) {
        m_edgeModels[i] = nullptr;
        char name[128];
        tokenizer.GetToken(name, sizeof(name));
        fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, name, "", false, true);
        if (pStream != nullptr) {
            m_edgeModels[i] = grmEdgeModel::Create(pStream, name);
            fiStreamBuf_Close(pStream);
        }
    }
}

/** pongDrawable::LoadBound @ 0x82223840 | size: 0x68 */
void pongDrawable::LoadBound(const rmcTypeFileParser::Arguments& arguments) {
    char name[128];
    arguments.m_pTokenizer->GetToken(name, sizeof(name));
    if (_stricmp(name, "none") != 0) {
        m_pBound = phBound_LoadFile(name);
    }
}
