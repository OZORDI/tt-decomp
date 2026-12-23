/**
 * fx_ambient_mgr.hpp — fxAmbientMgr, the bystanders and the audience of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "anim/anim_sequence.hpp"
#include "game/data/xml_data_node.hpp"
#include "game/match/pong_context.hpp"
#include "game/pong_draw_bucket.hpp"
#include "game/random_order.hpp"
#include "graphics/fx_lvl_anim.hpp"
#include "rage/animation/anim_frame.hpp"

struct gdLevelData;

// ── Bystanders ──────────────────────────────────────────────────────────────

/** An animation that a bystander knows. The class of the original is not known. */
struct fxAmbientAnimation : AnimSequenceEntry {
    uint8_t             m_unk70[4];     // +0x70
    int32_t             m_piece;        // +0x74  1 + the piece of the level that he belongs to; 0 or less = none
    uint8_t             m_unk78[8];     // +0x78
    fxAmbientAnimation* m_pNext;        // +0x80
};

/** What the manager calls. Prepare, Reset and AddToBuckets go on to the rest of the list by themselves. */
class fxAmbientInterface {
public:
    virtual ~fxAmbientInterface() {}                                        // [0]
    virtual void vfn_1() = 0;                                               // [1]
    /** Connects the skeleton with the place. */
    virtual void Prepare() = 0;                                             // [2]
    virtual void Reset() = 0;                                               // [3]
    /** False if the bystander is hidden or does not know the animation. */
    virtual bool Play(const char* pAnimation, bool isImmediate) = 0;        // [4]
    virtual void Update() = 0;                                              // [5]
    /** Shows a moment of a clip, for a replay. */
    virtual void Pose(const void* pClip, float time) = 0;                   // [6]
    /** Puts it into the buckets of what is to be drawn. */
    virtual void AddToBuckets() = 0;                                        // [7]
};

/** fxAmbient — a bystander of a level. TODO: its functions (0x823874E0 to 0x82387F70) are not here. */
class fxAmbient : public fxAmbientInterface, public pongRenderable {
public:
    /** For an object in a resource file. @ 0x823875C0 */
    explicit fxAmbient(const rage::ResourceMap& map);
    ~fxAmbient() override;                          // [0] @ 0x823874E0
    void vfn_1() override;                          // [1] @ 0x82387968
    void Prepare() override;                        // [2] @ 0x823879A8
    void Reset() override;                          // [3] @ 0x823879E0
    bool Play(const char* pAnimation, bool isImmediate) override;   // [4] @ 0x82387AE0
    void Update() override;                         // [5] @ 0x82387B08
    void Pose(const void* pClip, float time) override;  // [6] @ 0x82387B30
    void AddToBuckets() override;                   // [7] @ 0x82387C08
    void Draw(int bucket) override;                 // [0] of the second vtable  @ 0x82387EC0
    void OnAdded() override;                        // [1] of the second vtable  @ 0x82387E40

    /** The first animation it knows. */
    const fxAmbientAnimation* GetFirstAnimation() const {
        return static_cast<const fxAmbientAnimation*>(m_sequence.m_next);
    }

    const char*   m_pName;              // +0x14
    pongDrawable* m_pDrawable;          // +0x18
    AnimSkeleton* m_pSkeleton;          // +0x1C
    alignas(16) float m_matrix[4][4];   // +0x20
    void*         m_pBoneMatrices[2];   // +0x60  owned; one for each frame being drawn
    uint8_t       m_unk68[8];           // +0x68
    bool          m_isShown;            // +0x70
    AnimSequence  m_sequence;           // +0x74
    fxAmbient*    m_pNext;              // +0xB8
};

/** A bystander that belongs to one of the two characters. The class of the original is not known. */
class fxCharacterAmbient : public fxAmbientInterface, public pongRenderable {
public:
    const char*         m_pName;            // +0x14
    uint8_t             m_unk18[0x58];      // +0x18
    bool                m_isShown;          // +0x70
    uint8_t             m_unk71[0x63];      // +0x71
    bool                m_isOnPosZSide;     // +0xD4  as his player
    fxCharacterAmbient* m_pNext;            // +0xD8
};

// ── Audience ────────────────────────────────────────────────────────────────

/** Animation of a spectator. */
class fxCrowdAnim;

/** All animations for one mood. */
struct fxCrowdAnimSet {
    enum { kMaxAnims = 48 };
    fxCrowdAnim* m_pAnims[kMaxAnims];   // +0x00
    int32_t      m_count;               // +0xC0
};

/** Plays the animations of a spectator one after another. The class of the original is not known. */
struct fxCrowdPlayer {
    /** Adds an animation after the running one. @ 0x82386F38 */
    void Queue(fxCrowdAnim* pAnim);
};

/** The model of a spectator. */
class fxCrowdGfx {
public:
    virtual ~fxCrowdGfx() {}            // [0]
    virtual void vfn_1() = 0;           // [1]
    virtual void vfn_2() = 0;           // [2]
    virtual void vfn_3() = 0;           // [3]
    virtual void Draw() = 0;            // [4] @ 0x823859D0

    uint8_t m_unk04[0x0C];              // +0x04
    int32_t m_unk10;                    // +0x10  another random number for each one
};

/** A spectator. Many are drawn from each. */
struct fxCrowdArchetype {
    uint8_t        m_unk00[0x14];       // +0x00
    int32_t        m_type;              // +0x14  from 1
    bool           m_isShown;           // +0x18
    fxCrowdGfx*    m_pGfx;              // +0x1C
    fxCrowdPlayer* m_pPlayer;           // +0x20
};

/** fxCrowdManager — the audience of a level. Vtable 0x8206B538.
 *  TODO: its functions (0x8238AAD8 to 0x8238BDC8) are not here. */
class fxCrowdManager {
public:
    enum { kArchetypeCount = 12, kTypeCount = 4, kMoodCount = 18, kMaxChoices = 4 };

    /** For an object in a resource file. @ 0x8238AB28 */
    explicit fxCrowdManager(const rage::ResourceMap& map);
    virtual ~fxCrowdManager();                      // [0] @ 0x8238AAD8

    void Update();                                  // @ 0x8238AE10
    /** Chooses the next mood. @ 0x8238B5F0 */
    void OnMessage(const pongMessage* pMessage);
    /** Chooses the spectators, more for a character that is popular here. @ 0x8238BDC8 */
    void ChooseSpectators();

    int32_t           m_moods[kMaxChoices];         // +0x04  the next ones, -1 = none
    int32_t           m_moodCount;                  // +0x14
    float             m_moodWeights[kMaxChoices];   // +0x18
    bool              m_unk28;                      // +0x28
    bool              m_hasFavourite;               // +0x29  the audience prefers a character
    int32_t           m_size;                       // +0x2C  1: full crowd, 0: small crowd
    randomOrder*      m_pOrder30;                   // +0x30
    randomOrder*      m_pOrder34;                   // +0x34
    int32_t           m_unk38;                      // +0x38
    fxCrowdArchetype* m_pArchetypes[kArchetypeCount];   // +0x3C
    int32_t           m_archetypeCount;             // +0x6C
    fxCrowdAnimSet*   m_pAnims[kTypeCount][kMoodCount]; // +0x70
};

// ── Manager ─────────────────────────────────────────────────────────────────

/**
 * fxAmbientMgr — vtables @ 0x8206A8FC and, for the messages, 0x8206A980, 0x60 bytes
 *
 * A node of the scene that the game data names. It loads the bystanders and
 * the audience of a level and moves and draws them. They are parts of the
 * buffers and thus never freed on their own.
 */
class fxAmbientMgr : public xmlDataNode, public pongMessageSink {
public:
    ~fxAmbientMgr() override;                               // [0]  @ 0x8237DC60
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x8237DB10
    void RegisterFields() override;                         // [21] @ 0x8237E490
    const char* GetTypeName() const override { return "fxAmbientMgr"; }     // [22] @ 0x8237DB48
    virtual void Initialize();                              // [23] @ 0x8237DCE8
    virtual void Terminate();                               // [24] @ 0x8237DE60
    virtual void Reset();                                   // [25] @ 0x8237DF88
    virtual void Update();                                  // [27] @ 0x8237E128
    virtual void Draw();                                    // [29] @ 0x8237E3A0

    void OnMessage(const pongMessage* pMessage) override;   // [1] of the second vtable  @ 0x8237E518

    /** Loads what belongs to the level of the match, unless it is there. @ 0x8237E630 */
    void LoadLevel();
    /** Loads the bystanders of one level after another. @ 0x8237E788 */
    void LoadAllAmbients();
    /** Chooses the audience and connects the bystanders with their places. @ 0x8237EAF8 */
    void PrepareMatch();

    /** Lets a bystander of the level play an animation. False if there is none. @ 0x8237E8E8 */
    bool PlayAnimation(const char* pName, const char* pAnimation, bool isImmediate);
    /** Starts an animation of a part of the level again. False if there is none. @ 0x8237E810 */
    bool RestartLevelAnimation(const char* pAnimation);
    /** Shows or hides all bystanders. With the option -noambients that does nothing, unless isForced. @ 0x8237E958 */
    void ShowAll(bool isShown, bool isForced);

    fxAmbient*          m_pAmbients = nullptr;              // +0x14  list
    fxCrowdManager*     m_pCrowd = nullptr;                 // +0x18
    fxLvlAnimSet*       m_pLevelAnimations = nullptr;       // +0x1C  belongs to the level
    fxCharacterAmbient* m_pCharacterAmbients[2] = {};       // +0x20  lists, by player
    int32_t             m_level = -1;                       // +0x28  the loaded one
    float               m_ambientBufferSize = 0.0f;         // +0x2C  "LvlAmbBufferSize", in MB
    void*               m_pAmbientBuffer = nullptr;         // +0x30
    int32_t             m_ambientVersion;                   // +0x34  of the resource file
    float               m_crowdBufferSize = 0.0f;           // +0x38  "CrowdAmbBufferSize"
    void*               m_pCrowdBuffer = nullptr;           // +0x3C
    int32_t             m_crowdVersion;                     // +0x40
    float               m_characterBufferSize = 0.0f;       // +0x44  "AmbientBufferSize"
    void*               m_pCharacterBuffer = nullptr;       // +0x48  only if the size is not 0
    uint32_t            m_unk4C[4] = {};                    // +0x4C
    uint32_t            m_visiblePieces = 0;                // +0x5C  of the level, a bit for each

private:
    /** Lets the judge point to the side of the player who gets a point. @ 0x8237EBC8 */
    void ShowPoint(const pongMessage* pMessage);
    void LoadAmbients(const gdLevelData& level);            // @ 0x8237E9F0
    void LoadCrowd(const gdLevelData& level);               // @ 0x8237ED28
};

extern void* g_pAmbientMgr;     // @ 0x8260668C  fxAmbientMgr

inline fxAmbientMgr* GetAmbientManager() {
    return static_cast<fxAmbientMgr*>(g_pAmbientMgr);
}
