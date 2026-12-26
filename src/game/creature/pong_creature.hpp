/**
 * pong_creature.hpp - pongCreature, the animated body of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout. Pointers are
 * native, so these structs are not a byte image of guest memory.
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "physics/ph_physics.hpp"
#include "physics/ph_update_object.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/at_array.hpp"
#include "rage/at_map.hpp"

#include <stdint.h>

struct pongCreatureInst;
struct pongMover;
struct vec3;
struct pongHairData;
class fxCloth;
class pongDrawable;
struct pcrAnimObserver;
struct pongLookAtController;
struct pongLookAtDriver;
struct netCallback;
struct pongBlender;

namespace rage {
struct Matrix34;
class crIKBodyHumanoid;
class grcTexture;
template <class T> class pgDictionary;
struct crIKSolverSet;
struct phVerletCloth;
}

// ---------------------------------------------------------------------------
// Data shared by all creatures of one type
// ---------------------------------------------------------------------------

/** One clip of a creature type (vtable @ 0x82027760). */
struct pongAnimationInfo : rage::datBase {
    pongAnimationInfo() = default;
    /** For an object that was loaded as a resource. @ 0x820C8858 */
    explicit pongAnimationInfo(const rage::ResourceMap& map);
    ~pongAnimationInfo() override;  // [0] @ 0x820C3040
    crAnimation* m_clip = nullptr;    // +0x04
};

/** Everything the creatures of one type share (vtable @ 0x8202776C). */
struct pongCreatureType : rage::datBase {
    pongCreatureType() = default;
    /** For an object that was loaded as a resource. @ 0x820C30F8 */
    explicit pongCreatureType(const rage::ResourceMap& map);
    ~pongCreatureType() override;  // [0] @ 0x820C2DA0 (body 0x820C2E80)

    int32_t             m_clipCount = 0;       // +0x04
    pongAnimationInfo*  m_clips = nullptr;     // +0x08
    rage::atMap<const char*, pongAnimationInfo*> m_clipsByName;  // +0x0C
    pongDrawable*       m_drawable = nullptr;  // +0x14
    void*               m_fragType = nullptr;  // +0x18  the collision skeleton is only driven when this is set
    void*               m_pSkeletonData = nullptr;  // +0x1C
    uint8_t             m_reservedAfterSkeletonData[0x40];  // +0x20  purpose unknown
    rage::pgDictionary<rage::grcTexture>* m_textures = nullptr;  // +0x60
};

/** Finds a clip of a creature type by name, or nullptr. @ 0x820C2F80 */
pongAnimationInfo* pongCreatureType_FindAnimation(const pongCreatureType* type, const char* name);

// ---------------------------------------------------------------------------
// pongCreature
// ---------------------------------------------------------------------------

/** A teleport that waits for the next update. */
struct PendingTeleport {
    float   m_matrix[16];      // +0x00
    uint8_t m_resetSimulated;  // +0x40
    uint8_t m_skipInstance;    // +0x41
    uint8_t m_wait;            // +0x42  lets one update pass first
};

/**
 * pongCreature  [vtables @ 0x82027AFC and, for the phUpdateObject at +0x10, 0x82027B08]
 *
 * Call the functions of phUpdateObject through a phUpdateObject&: the original uses the second vtable. A call through
 * pongCreature* does the same work, but our compiler then takes the first one, so the tester sees a difference.
 */
struct pongCreature : rage::datBase, phUpdateObject {
    /** For a creature that was loaded as a resource. @ 0x820C8138 */
    explicit pongCreature(const rage::ResourceMap& map);
    ~pongCreature() override;                     // [0] @ 0x820C5398 (body 0x820C53E8), through the second base 0x820C8618

    // The second base
    void Render(int bucket) override;               // [0] @ 0x820C6358
    void SaveDrawData() override;                      // [1] @ 0x820C67C0
    void Reset(rage::phLevelNew* level, rage::phSimulator* simulator) override;  // [3] @ 0x820C6840
    void DrawShadow(bool useThirdLod, float scale) override;  // [5] @ 0x820C60C8
    void DrawMatrix(const phMat44* matrix, int bucket) override;  // [6] @ 0x820C6378
    void FinishUpdate() override;                 // [7] @ 0x820C5D18

    pongCreatureType* m_type;            // +0x0A0
    pongCreatureInst*     m_instance;        // +0x0A4
    pongMover*            m_mover;           // +0x0A8
    AnimSkeleton*         m_skeleton;        // +0x0AC
    crBoneData*             m_headBone;        // +0x0B0  a copy; where others look at
    rage::crIKBodyHumanoid* m_ikBody;        // +0x0B4
    rage::crIKSolverSet*  m_ikSolvers;       // +0x0B8
    pongBlender*      m_blender;             // +0x0BC  the pongBlender
    pcrAnimObserver*      m_animObserver;    // +0x0C0
    uint8_t               m_isInRally;       // +0x0C4
    uint8_t               m_isSwingQueued;   // +0x0C5  "Player %d is queueing a swing"
    int32_t               m_playMode;        // +0x0C8  see pongCreature_SetPlayMode
    int32_t               m_playerIndex;     // +0x0CC
    float                 m_alpha;           // +0x0D0  see pongPlayer::UpdateAlpha
    uint8_t               m_isVisible;       // +0x0D4
    bool                  m_drawsSilhouette;  // +0x0D5  only its shape, in one color
    /** One buffer for each of the two frames, and what was drawn last. */
    float               (*m_skinMatrices[3])[16];  // +0x0D8
    uint8_t               m_reservedAfterSkinMatrices;  // +0x0E4  purpose unknown
    uint8_t               m_hasPendingTeleport;  // +0x0E5
    uint8_t               m_isEmoteStarted;  // +0x0E6
    uint8_t               m_isPointOver;     // +0x0E7
    uint8_t               m_isDrawn;         // +0x0E8  set when it is drawn
    pongHairData*         m_hairData;        // +0x0EC
    uint8_t               m_hasLookAt;       // +0x0F0
    pongLookAtDriver*     m_lookAtDriver;    // +0x0F4
    pongLookAtController* m_lookAtController;  // +0x0F8
    void*                 m_pReservedMemory;  // +0x0FC  freed with the creature, nothing sets it; purpose unknown
    void*                 m_blendShapeController;  // +0x100
    uint8_t               m_paddingBeforeTeleport[0x0C];  // +0x104
    PendingTeleport       m_pendingTeleport;  // +0x110
    uint8_t               m_paddingAfterTeleport[0x0C];  // +0x154
    void**                m_pClothObjects;   // +0x160  the first one is the ball
    uint16_t              m_clothObjectCount;  // +0x164
    uint16_t              m_clothObjectCapacity;  // +0x166  capacity of m_pClothObjects

    void DrawBody(pongDrawable& drawable, const rage::Matrix34& matrix, int bucket) const;
    /** Index in m_skinMatrices. */
    static constexpr int kLastDrawnMatrices = 2;

    void UpdatePose();                            // @ 0x820C69A0
    /** Puts the creature somewhere now; the name is from its debug text. @ 0x820C7A28 */
    void Teleport(const float* matrix, bool resetSimulated, bool notify, bool skipInstance);
    /** Skins the models if the option "cpuskin" asks for it, and sets the blend shapes. @ 0x820C5E68 */
    void UpdateMesh();
    /** Fills the depth buffer before the creature is drawn. @ 0x820C6180 */
    void DrawDepth() const;
    /** Lets the cloths collide with the ball. @ 0x820C58B8 */
    void AddBallToCloth(rage::phVerletCloth* simulation, int unused);
    /** Puts the creature where a replay begins. @ 0x820C5780 */
    void ReplayStarting(bool skipInstance);
    /** Plays the clip of g_creatureAnimationRequests. @ 0x820C7530 */
    void StartEmote(bool resetSimulated);

    // pong_creature_swing.cpp
    void UpdateCreature();                        // @ 0x820C5FB8
    /** Finds the target of the next swing, selects one and starts it if it can. @ 0x820C7038 */
    void ProcessSwingDecision(const uint32_t* swingFlags, bool reselect, bool cancelFirst, const vec3* pTargetVec);
    void SetSwingQueued(bool active);             // @ 0x820C7C78
    /** Starts a swing that does not aim at the ball. @ 0x820C73E8 */
    bool StartJunkSwing(float startTime);
    // pong_player_recovery.cpp
    void StartServe(const netCallback* onRelease, const netCallback* isLocked);            // @ 0x820C7248
    bool IsHoldingBall() const;                   // @ 0x820C7890

    void LookupHashValue(crAnimation** outClip, const int32_t* index) const;    // @ 0x820C79F0
    void FindIndexByKey(int32_t* outIndex, const crAnimation* clip) const;      // @ 0x820C7990
};
PH_CHECK_OFFSET32(pongCreature, m_updateMode, 0x20);   // +0x10 in phDemoObject, which is at +0x10
PH_CHECK_OFFSET32(pongCreature, m_type, 0xA0);
PH_CHECK_OFFSET32(pongCreature, m_blender, 0xBC);
PH_CHECK_OFFSET32(pongCreature, m_playerIndex, 0xCC);
PH_CHECK_OFFSET32(pongCreature, m_lookAtController, 0xF8);
PH_CHECK_OFFSET32(pongCreature, m_pendingTeleport, 0x110);
PH_CHECK_OFFSET32(pongCreature, m_clothObjectCapacity, 0x166);


/** Moves an instance and its creature's pose at once. @ 0x820C8FA8 */
void pongCreatureInst_SetMatrix(pongCreatureInst* instance, const float* matrix);

/**
 * Turns a creature to a rotation about an axis, together with everything that
 * is simulated on it. `change` is the difference to the last rotation.
 * @ 0x820C7F58
 */
void pongCreature_SetRotation(pongCreature* creature, const float* axis, float angle, float change);

/** Where the next animation of a creature starts, and which it is. */
struct CreatureAnimationRequest {
    float m_matrix[4][4];   // +0x00  the identity: the clip says where the creature stands
    const char* m_clipName;  // +0x40  see pongCreatureType
    float m_startTime;      // +0x44  in seconds
    uint8_t m_paddingAfterStartTime[8];  // +0x48
};
extern CreatureAnimationRequest g_creatureAnimationRequests[2];     // @ 0x82619A30, one per player

/** Poses a creature from the recorded frame of a replay. @ 0x820C59C0 */
void pongCreature_UpdateReplay(void* creature);

/** Brings the collision shape in line with the pose. @ 0x820C6B68 */
void pongCreature_UpdateCollisionPose(pongCreature* creature);

void pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode);   // @ 0x820C6CF8
void pongCreature_EnlargeBound(void* creature);                       // @ 0x820C56B0
