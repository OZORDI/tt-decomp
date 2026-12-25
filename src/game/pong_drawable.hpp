/**
 * pong_drawable.hpp — Drawable object with what players and levels need
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/misc/rage_cm_types.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

namespace rage {
struct phBound;
}

class atListedStringMap;
class fxCloth;
namespace rage {
class grmEdgeModel;
struct crAnimation;
}
using rage::grmEdgeModel;
using rage::crAnimation;

/** 0x120 bytes. [vtable @ 0x8204DD9C] */
class pongDrawable : public rmcDrawable {
public:
    static constexpr int kCrowdSlotListCount = 12;

    /** Clip of the section "animation". 28 bytes. */
    struct Animation {
        crAnimation* m_pClip;                      // +0x00
        int32_t   m_boneCount = 0;              // +0x04
        int32_t*  m_pBones = nullptr;           // +0x08
        bool      m_reservedFlag = false;       // +0x0C  purpose unknown
        bool      m_bIsForRootsOnly = false;    // +0x0D  "rootsonly"
        char*     m_pName = nullptr;            // +0x10
        float     m_reservedAfterName = 0.0f;   // +0x14  purpose unknown
        float     m_time = 0.0f;                // +0x18  where the clip is shown
    };

    /** Place for a spectator, from a locator "CrowdSlot:". 96 bytes. */
    struct CrowdSlot {
        CrowdSlot();                               // inlined

        bool             m_reservedAtStart = false;  // +0x00  purpose unknown
        bool             m_isVisible = false;      // +0x01  in the frame that is being drawn
        bool             m_isTaken = true;         // +0x02  by a spectator
        float            m_randomValue;            // +0x04  random, from 0 to 3
        rage::cmMatrix34 m_matrix;                 // +0x10  the w of the first row is random, see LoadLocator
        CrowdSlot*       m_pNext = nullptr;        // +0x50
    };
    struct CrowdSlotList {
        CrowdSlot* m_pFirst = nullptr;    // +0x00
        CrowdSlot* m_pLast = nullptr;     // +0x04
        int32_t    m_count = 0;           // +0x08

        CrowdSlot* RemoveFirst();
        void Append(CrowdSlot* pSlot);
    };

    pongDrawable();                                                                             // @ 0x82222D98
    /** For an object in a resource file. @ 0x82224AD8 */
    explicit pongDrawable(const rage::ResourceMap& map);
    ~pongDrawable() override;                                                                   // [0] @ 0x82222E20, body @ 0x82222E70

    bool LoadSections(rage::fiBaseTokenizer& tokenizer, rmcTypeFileParser* pParser,
                      bool registersLoaders) override;                                          // [4] @ 0x82223210

    // Each reads a section of the *.type file.
    void LoadEdgeSet(const rmcTypeFileParser::Arguments& arguments);       // @ 0x822234F0
    void LoadBound(const rmcTypeFileParser::Arguments& arguments);         // @ 0x82223840
    // pong_drawable_sections.cpp
    void LoadAnimations(const rmcTypeFileParser::Arguments& arguments);    // @ 0x82223608
    void LoadLocator(const rmcTypeFileParser::Arguments& arguments);       // @ 0x82223A60
    void LoadHairComb(const rmcTypeFileParser::Arguments& arguments);      // @ 0x822240E8
    void LoadShirt(const rmcTypeFileParser::Arguments& arguments);         // @ 0x822244F8
    void LoadShorts(const rmcTypeFileParser::Arguments& arguments);        // @ 0x822247C0

    /** Loads a clip and makes it an animation of some bones. @ 0x82223F28 */
    void AddAnimation(const char* pName, int boneCount, const int32_t* pBones, bool isForRootsOnly);

    atArray<grmEdgeModel*> m_edgeModels;                         // +0xC0
    atListedStringMap*     m_pAnimationMap;                      // +0xC8  name to Animation
    atArray<Animation*>    m_animations;                         // +0xCC
    rage::phBound*         m_pBound;                             // +0xD4
    fxCloth*               m_pShirt;                             // +0xD8
    fxCloth*               m_pShorts;                            // +0xDC
    int32_t                m_hairModel;                          // +0xE0  index in the first level of detail; from the section "haircomb"
    float                (*m_pHairComb)[4];                      // +0xE4  for each vertex a vector; the last number is not set
    int32_t                m_hairVertexCount;                    // +0xE8
    CrowdSlotList*         m_pCrowdSlots[kCrowdSlotListCount];   // +0xEC  null = none
};
