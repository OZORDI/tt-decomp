/**
 * lvl_level.hpp — a level: the parts of the hall around the table
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Levels are nodes of the scene graph that are loaded as one resource. Their
 * virtual functions are called through the original's tables; the slots are
 * listed in scene/sg_node.hpp and scene/sg_physical.hpp.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/at_array.hpp"
#include "../../scene/sg_physical.hpp"

struct AnimSkeleton;
struct gdLevelData;
class grcTexture;
class grmEdgeModel;
struct fxLvlAnimSet;
namespace rage { struct ResourceMap; }

/** lvlLevelPiece — one part, with its animations [vtables @ 0x8204F43C, 0x8204F4E8 (+0x60)], 0x88 bytes */
struct lvlLevelPiece : sgPhysicalObjectLayout {
    AnimSkeleton* m_pSkeleton;      // +0x80  null = nothing of it moves; owned
    void*         m_unk84;          // +0x84  only moved to its new address

    /** For an object in a resource file. @ 0x82241B30 */
    explicit lvlLevelPiece(const rage::ResourceMap& map);

    lvlLevelPiece* DeletingDestructor(uint32_t flags);      // [0]  @ 0x82241288
    /** Puts the skeleton into the pose of its animations. */
    void Update();                                          // [27] @ 0x82241308
};
static_assert(sizeof(void*) != 4 || sizeof(lvlLevelPiece) == 0x88, "lvlLevelPiece");

/** lvlLevel — all parts of a level [vtable @ 0x8204F4FC], 0x38 bytes */
struct lvlLevel : sgNodeLayout {
    enum Piece {
        // The numbers have these uses in Draw. What the parts show is not established.
        PIECE_0 = 0,
        PIECE_8 = 8,
        PIECE_9 = 9,
        LAST_DRAWN_PIECE = 10,
        PIECE_11 = 11,                  // not drawn by the level; it only stores its matrix
    };

    int32_t                m_pieceCount;        // +0x10
    lvlLevelPiece**        m_pPieces;           // +0x14
    grcTexture*            m_pEnvironmentMap;   // +0x18  see lvlLevelMgr::SetTextures
    grcTexture*            m_pEnvironmentMap2;  // +0x1C
    grcTexture*            m_pGroundMap;        // +0x20
    grcTexture*            m_pFloorShadows;     // +0x24  those that never change, see pongShadowMap
    fxLvlAnimSet*          m_pAnimations;       // +0x28  owned
    bool                   m_isActive;          // +0x2C  the pieces are in the physics level, and drawn
    atArray<grmEdgeModel*> m_edgeModels;        // +0x30  not owned

    /** For an object in a resource file. Gives its textures to the level manager. @ 0x82241C00 */
    explicit lvlLevel(const rage::ResourceMap& map);

    lvlLevel* DeletingDestructor(uint32_t flags);           // [0]  @ 0x82241478
    void Destruct();                                        //      @ 0x822414C8
    void Initialize();                                      // [23] @ 0x82241610
    void Terminate();                                       // [24] @ 0x82241678
    void Reset();                                           // [25] @ 0x822416E0
    void Restart();                                         // [26] @ 0x82241770
    void Update();                                          // [27] @ 0x822417D8
    void Draw();                                            // [29] @ 0x82241850

    /** Puts the pieces into the physics level. Expanded inline in the original. */
    void AddPiecesToLevel();
    /** Takes them out again if the level is active. @ 0x822419C0 */
    void RemoveFromLevel();
    /** Does either of these if the state changes. Expanded inline in the original. */
    void SetActive(bool isActive);

    /**
     * Shows the pieces that can be seen by the camera of the current shot, and
     * tells the bystanders which ones they are. @ 0x82241A28
     */
    void UpdateVisiblePieces(const gdLevelData& data, bool checksCinematic);

private:
    /** Calls a virtual function of every piece. */
    template <int Slot>
    void CallPieces();
};
static_assert(sizeof(void*) != 4 || sizeof(lvlLevel) == 0x38, "lvlLevel");

/**
 * lvlTableTop — the physics of the top of the table, without a drawable
 * [vtables @ 0x8204F204, 0x8204F2B0 (+0x60), whose two functions are empty]
 */
struct lvlTableTop : sgPhysicalObjectLayout {
    static lvlTableTop* Create();                           // expanded inline in the original

    lvlTableTop* DeletingDestructor(uint32_t flags);        // [0]  @ 0x8223FB20
    /** Slot 34 of all physical objects, which is this same function. */
    bool IsVisible() const;                                 // [34] @ 0x8223FB18
    void CreateFixedObject();                               // [39] @ 0x82241E88

    /** Gives the measures of the table to the game: its size, its height and that of the net. @ 0x82241EC8 */
    void PublishTableSize() const;
};
static_assert(sizeof(lvlTableTop) == 0x80, "lvlTableTop");
