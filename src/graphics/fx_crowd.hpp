/**
 * fx_crowd.hpp — the audience of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "fx_crowd_anim.hpp"
#include "fx_crowd_gfx.hpp"
#include "game/camera/replay_data.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/random_order.hpp"
#include "rage/data/dat_base.hpp"

struct pongMessage;

/** fxCrowdArchetype — a spectator, who sits at many places [vtable @ 0x8206B024], 0x24 bytes */
struct fxCrowdArchetype : rage::xmlNodeStruct {
    fxCrowdArchetype() = default;
    /** For an object in a resource file. @ 0x823864D0 */
    explicit fxCrowdArchetype(const rage::ResourceMap& map);
    ~fxCrowdArchetype() override;                   // [0]  @ 0x82386480, body @ 0x823865E8

    bool IsType(uint32_t typeId) const override;    // [20] @ 0x82386428
    void AddValues() override;                 // [21] @ 0x823866A8
    const char* GetTypeName() const override;       // [22] @ 0x82386470

    /** Shows the pose of a moment of a replay. @ 0x82386710 */
    void ShowReplayPose(const replayCrowdSample::ClipTime& clip, const replayCrowdSample::ClipTime& nextClip,
                        float weight);
    /** What a replay needs to show this moment again. @ 0x823867E8 */
    void GetReplaySample(replayCrowdSample::ClipTime& clip, replayCrowdSample::ClipTime& nextClip, float& weight) const;
    /** The series of the animation that was started last, or his own. From 0. Expanded inline in the original. */
    int32_t GetSeries() const;
    int32_t GetPart() const { return m_pPlayer != nullptr ? m_pPlayer->m_part : fxCrowdAnim::kIn; }
    float GetWeight() const { return m_pPlayer != nullptr ? m_pPlayer->m_weight : 0.0f; }

    char*          m_pName = nullptr;       // +0x10  "Name"
    int32_t        m_series = 0;            // +0x14  "Series"  from 1; of the idle animations he may use
    bool           m_isShown = false;       // +0x18
    fxCrowdGfx*    m_pGfx = nullptr;        // +0x1C  owned
    fxCrowdPlayer* m_pPlayer = nullptr;     // +0x20  owned
};
static_assert(sizeof(void*) != 4 || sizeof(fxCrowdArchetype) == 0x24, "fxCrowdArchetype");

/** The animations of a series for one mood. */
struct fxCrowdAnimSet {
    enum { kMaxAnims = 48 };

    const fxCrowdAnim* GetRandom() const { return m_pAnims[g_random.GetInt() % m_count]; }

    fxCrowdAnim* m_pAnims[kMaxAnims];    // +0x00
    int32_t      m_count;                // +0xC0
};

/** fxCrowdManager [vtable @ 0x8206B538], 0x190 bytes. All objects are in resource files. */
class fxCrowdManager : public rage::datBase {
public:
    enum { kArchetypeCount = 12, kSeriesCount = 4, kMaxChoices = 4 };

    explicit fxCrowdManager(const rage::ResourceMap& map);      //     @ 0x8238AB28
    fxCrowdManager(const fxCrowdManager&) = delete;
    fxCrowdManager& operator=(const fxCrowdManager&) = delete;
    ~fxCrowdManager() override;                                 // [0] @ 0x8238AAD8, body @ 0x8238ACE0

    void Update();                                              // @ 0x8238AE10
    /** Chooses the next mood. @ 0x8238B5F0 */
    void OnMessage(const pongMessage* pMessage);
    /** Chooses the places that are taken, more for characters that are known here. @ 0x8238BDC8 */
    void ChooseSpectators();

    int32_t           m_moods[kMaxChoices];                     // +0x04  the next ones, an fxCrowdMood each
    int32_t           m_moodCount;                              // +0x14
    float             m_moodWeights[kMaxChoices];               // +0x18  part of the audience, all together 1
    bool              m_reservedFlag;                           // +0x28  only cleared, by fxAmbientMgr::Reset; purpose unknown
    bool              m_isRowdy;                                // +0x29  the audience prefers one of the characters
    int32_t           m_size;                                   // +0x2C  1: full crowd, 0: small crowd
    aRandomizer*      m_pArchetypeOrder;                        // +0x30  of the archetypes; owned
    aRandomizer*      m_pUnusedOrder;                           // +0x34  is shuffled but not used; owned
    void*             m_pReservedAfterOrders;                   // +0x38  always null
    fxCrowdArchetype* m_pArchetypes[kArchetypeCount];           // +0x3C  owned
    int32_t           m_archetypeCount;                         // +0x6C
    fxCrowdAnimSet*   m_pAnims[kSeriesCount][kCrowdMoodCount];  // +0x70  owned, but not the animations in them

private:
    /** Lets parts of the audience react as m_moods and m_moodWeights tell. @ 0x8238B0B0 */
    void StartMoods();
    /** Lets everybody react, some of them less or more than asked for. @ 0x8238B2F0 */
    void StartMood(int32_t mood);
    /** Lets the next spectator react. Expanded inline in the original. */
    void StartOne(int32_t mood);
    /** The moods for the bits of a message. Returns their number. @ 0x8238B988 */
    int32_t GetMoods(uint32_t bits, int32_t* pMoods) const;
    /** Finds out how large and how loud the audience is. @ 0x8238BB68 */
    void ChooseSize();
};
static_assert(sizeof(void*) != 4 || sizeof(fxCrowdManager) == 0x190, "fxCrowdManager");
