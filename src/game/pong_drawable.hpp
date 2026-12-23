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

class atStringMap;
class fxCloth;
class grmEdgeModel;
struct AnimClip;

/** 0x120 bytes. [vtable @ 0x8204DD9C] */
class pongDrawable : public rmcDrawable {
public:
    static constexpr int kCrowdSlotListCount = 12;

    /** Clip of the section "animation". 28 bytes. */
    struct Animation {
        AnimClip* m_pClip;             // +0x00
        int32_t   m_boneCount;         // +0x04
        int32_t*  m_pBones;            // +0x08
        bool      m_unk0C;             // +0x0C
        bool      m_bIsForRootsOnly;   // +0x0D  "rootsonly"
        char*     m_pName;             // +0x10
        float     m_unk14;             // +0x14
        float     m_time;              // +0x18  where the clip is shown
    };

    /** Place for a spectator, from a locator "CrowdSlot:". 96 bytes. */
    struct CrowdSlot {
        bool             m_unk00;        // +0x00
        bool             m_isVisible;    // +0x01  in the frame that is being drawn
        bool             m_isTaken;      // +0x02  by a spectator
        float            m_unk04;        // +0x04  random, from 0 to 3
        rage::cmMatrix34 m_matrix;       // +0x10
        CrowdSlot*       m_pNext;        // +0x50
    };
    struct CrowdSlotList {
        CrowdSlot* m_pFirst;    // +0x00
        CrowdSlot* m_pLast;     // +0x04
        int32_t    m_count;     // +0x08

        CrowdSlot* RemoveFirst();
    };

    pongDrawable();                                                                             // @ 0x82222D98
    /** For an object in a resource file. @ 0x82224AD8 */
    explicit pongDrawable(const rage::ResourceMap& map);
    ~pongDrawable() override;                                                                   // [0] @ 0x82222E20, body @ 0x82222E70

    bool LoadSections(rage::fiAsciiTokenizer& tokenizer, rmcTypeFileParser* pParser,
                      bool registersLoaders) override;                                          // [4] @ 0x82223210

    // Each reads a section of the *.type file.
    void LoadEdgeSet(const rmcTypeFileParser::Arguments& arguments);       // @ 0x822234F0
    void LoadBound(const rmcTypeFileParser::Arguments& arguments);         // @ 0x82223840
    // TODO: these are not decompiled yet.
    void LoadAnimations(const rmcTypeFileParser::Arguments& arguments);    // @ 0x82223608
    void LoadLocator(const rmcTypeFileParser::Arguments& arguments);       // @ 0x82223A60
    void LoadHairComb(const rmcTypeFileParser::Arguments& arguments);      // @ 0x822240E8
    void LoadShirt(const rmcTypeFileParser::Arguments& arguments);         // @ 0x822244F8
    void LoadShorts(const rmcTypeFileParser::Arguments& arguments);        // @ 0x822247C0

    atArray<grmEdgeModel*> m_edgeModels;                         // +0xC0
    atStringMap*           m_pAnimationMap;                      // +0xC8  name to Animation
    atArray<Animation*>    m_animations;                         // +0xCC
    void*                  m_pBound;                             // +0xD4  the phBound
    fxCloth*               m_pShirt;                             // +0xD8
    fxCloth*               m_pShorts;                            // +0xDC
    int32_t                m_hairModel;                          // +0xE0  index in the first level of detail; from the section "haircomb"
    void*                  m_pHairComb;                          // +0xE4  16 bytes for each point
    int32_t                m_hairVertexCount;                    // +0xE8
    CrowdSlotList*         m_pCrowdSlots[kCrowdSlotListCount];   // +0xEC  null = none
};
