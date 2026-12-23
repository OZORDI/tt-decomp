/**
 * pong_creature.hpp - pongCreature, the animated body of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout. Pointers are
 * native, so these structs are not a byte image of guest memory.
 */
#pragma once

#include "physics/ph_physics.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/at_array.hpp"

#include <stdint.h>

struct pongCreatureInst;
struct pongMover;
struct pongHairData;
struct grcTextureDictionary;
class grmModel;
class grmShaderGroup;
struct pcrAnimObserver;
struct pongLookAtController;
struct pongLookAtDriver;

namespace rage {
struct crIKBodyHumanoid;
struct crIKSolverSet;
}

// ---------------------------------------------------------------------------
// Data shared by all creatures of one type
// ---------------------------------------------------------------------------

/** One clip of a creature type (vtable @ 0x82027760). */
struct pongAnimationInfo {
    pongAnimationInfo() = default;
    /** For an object that was loaded as a resource. @ 0x820C8858 */
    explicit pongAnimationInfo(const rage::ResourceMap& map);
    virtual ~pongAnimationInfo();  // [0] @ 0x820C3040
    AnimClip* m_clip = nullptr;    // +0x04
};

/** Chain link of the name lookup table. */
struct CreatureClipNode {
    const char*        m_name;   // +0x00
    pongAnimationInfo* m_entry;  // +0x04
    CreatureClipNode*  m_next;   // +0x08
};

typedef atArray<grmModel*> CreatureLod;

/** What an attachment follows. */
struct AttachmentSource {
    uint8_t m_pad00[0x10];  // +0x00
    float   m_matrix[16];   // +0x10
};

/** The points a simulated part consists of. */
struct AttachmentParticles {
    uint8_t  m_pad00[0x10];              // +0x00
    float  (*m_positions)[4];            // +0x10
    uint16_t m_count;                    // +0x14
    float  (*m_previousPositions)[4];    // +0x18
};

struct AttachmentState {
    AttachmentSource*   m_source;           // +0x00
    uint8_t             m_pad04[8];         // +0x04
    AttachmentParticles m_particles;        // +0x0C
    uint8_t             m_pad28[0x88];      // +0x28
    float             m_rootMatrix[4][4];  // +0xB0
    float             m_unkF0[4];         // +0xF0  receives the position from m_rootMatrix
};

/** A simulated part of the model, such as hair or cloth; which one is not confirmed. */
struct CreatureAttachment {
    uint8_t          m_pad00[0x24];  // +0x00
    AttachmentState* m_state;        // +0x24
    uint8_t          m_pad28[0x2C];  // +0x28
    void*            m_startEvent;   // +0x54  set to wake the thread that simulates it
    uint8_t          m_pad58[4];     // +0x58
    float            m_timeStep;     // +0x5C
    uint8_t          m_isRunning;    // +0x60
    uint8_t          m_pad61[0x1B];  // +0x61
    AnimSkeleton*    m_skeleton;     // +0x7C
};

/** An animation with a name of its own, in CreatureDrawable::m_clips. */
struct DrawableClip {
    AnimClip* m_clip;   // +0x00
    uint32_t  m_unk04;  // +0x04
    void*     m_unk08;  // +0x08
    uint32_t  m_unk0C;  // +0x0C
    void*     m_unk10;  // +0x10
};

struct DrawableClipMap {
    struct Node {
        char*         m_name;   // +0x00
        DrawableClip* m_value;  // +0x04
        Node*         m_next;   // +0x08
    };
    uint32_t m_unk00[2];     // +0x00
    int32_t  m_bucketCount;  // +0x08
    uint32_t m_unk0C;        // +0x0C
    Node**   m_buckets;      // +0x10
};

struct DrawableList {
    struct Node {
        uint32_t m_unk00;       // +0x00
        float    m_unk04;       // +0x04  a random number from 0 to 3 after loading
        uint8_t  m_unk08[0x48];  // +0x08
        Node*    m_next;        // +0x50
    };
    Node* m_first;  // +0x00
    Node* m_last;   // +0x04
};

/** The start of a rage::grmEdgeModel. */
struct DrawableEdgeModel {
    uint32_t m_vtable;       // +0x00
    uint32_t m_unk04;        // +0x04
    void*    m_packets;      // +0x08
    int32_t  m_packetCount;  // +0x0C
};

/** pongDrawable (vtable @ 0x8204DD9C), 0x120 bytes. The part up to +0xC0 is its base class rage::rmcDrawable. */
struct CreatureDrawable {
    uint32_t            m_vtable;        // +0x00
    grmShaderGroup*     m_shaders;       // +0x04
    AnimSkeletonData*   m_skeletonData;  // +0x08
    uint8_t             m_pad0C[0x34];   // +0x0C
    CreatureLod*        m_lods[4];       // +0x40
    uint8_t             m_pad50[0x70];   // +0x50
    DrawableEdgeModel** m_edgeModels;    // +0xC0
    uint16_t            m_edgeModelCount;     // +0xC4
    uint16_t            m_edgeModelCapacity;  // +0xC6
    DrawableClipMap*    m_clips;         // +0xC8
    void**              m_unkCC;         // +0xCC
    uint16_t            m_unkD0;         // +0xD0  number of elements of m_unkCC
    uint16_t            m_unkD2;         // +0xD2
    void*               m_unkD4;         // +0xD4
    CreatureAttachment* m_attachmentA;   // +0xD8
    CreatureAttachment* m_attachmentB;   // +0xDC
    int32_t             m_hairModel;     // +0xE0  index in the first level of detail
    void*               m_unkE4;         // +0xE4
    int32_t             m_hairVertexCount;  // +0xE8
    DrawableList*       m_lists[12];    // +0xEC
    uint32_t            m_unk11C;        // +0x11C
};

/** Everything the creatures of one type share (vtable @ 0x8202776C). */
struct pongCreatureType {
    pongCreatureType() = default;
    /** For an object that was loaded as a resource. @ 0x820C30F8 */
    explicit pongCreatureType(const rage::ResourceMap& map);
    virtual ~pongCreatureType();  // [0] @ 0x820C2DA0 (body 0x820C2E80)

    int32_t             m_clipCount = 0;       // +0x04
    pongAnimationInfo*  m_clips = nullptr;     // +0x08
    CreatureClipNode**  m_buckets = nullptr;   // +0x0C  hash map from clip name to clip
    uint16_t            m_bucketCount = 0;     // +0x10
    uint16_t            m_entryCount = 0;      // +0x12
    CreatureDrawable*   m_drawable = nullptr;  // +0x14
    void*               m_unk18 = nullptr;     // +0x18  the collision skeleton is only driven when this is set
    void*               m_unk1C = nullptr;     // +0x1C
    uint8_t             m_pad20[0x40];         // +0x20
    grcTextureDictionary* m_textures = nullptr;  // +0x60
};

/** Finds a clip of a creature type by name, or nullptr. @ 0x820C2F80 */
pongAnimationInfo* game_2F80(const pongCreatureType* type, const char* name);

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
 * Vtables @ 0x82027AFC and, for the phUpdateObject part, 0x82027B08. The
 * methods of that part are given the whole creature here; the original passes
 * the address of m_update. Slot 6 (0x820C6378), which draws the creature, is not
 * decompiled.
 */
struct pongCreature {
    void**                m_vtable;          // +0x000
    uint8_t               m_pad004[0x0C];    // +0x004
    phUpdateObject        m_update;          // +0x010
    pongCreatureType* m_type;            // +0x0A0
    pongCreatureInst*     m_instance;        // +0x0A4
    pongMover*            m_mover;           // +0x0A8
    AnimSkeleton*         m_skeleton;        // +0x0AC
    AnimBone*             m_headBone;        // +0x0B0  a copy; where others look at
    rage::crIKBodyHumanoid* m_ikBody;        // +0x0B4
    rage::crIKSolverSet*  m_ikSolvers;       // +0x0B8
    void*                 m_animBlock;       // +0x0BC  blenders, see 0x820CBBC8
    pcrAnimObserver*      m_animObserver;    // +0x0C0
    uint8_t               m_unkC4;           // +0x0C4
    uint8_t               m_unkC5;           // +0x0C5
    uint8_t               m_padC6[2];        // +0x0C6
    int32_t               m_unkC8;           // +0x0C8  2 or 3 while the mover may be bound to a place
    int32_t               m_playerIndex;     // +0x0CC
    uint8_t               m_padD0[8];        // +0x0D0
    float               (*m_skinMatrices[3])[16];  // +0x0D8  one buffer per frame in flight
    uint8_t               m_unkE4;           // +0x0E4
    uint8_t               m_hasPendingTeleport;  // +0x0E5
    uint8_t               m_unkE6;           // +0x0E6
    uint8_t               m_unkE7;           // +0x0E7
    uint8_t               m_padE8[4];        // +0x0E8
    pongHairData*         m_hairData;        // +0x0EC
    uint8_t               m_hasLookAt;       // +0x0F0
    uint8_t               m_padF1[3];        // +0x0F1
    pongLookAtDriver*     m_lookAtDriver;    // +0x0F4
    pongLookAtController* m_lookAtController;  // +0x0F8
    void*                 m_unkFC;           // +0x0FC
    void*                 m_unk100;          // +0x100
    uint8_t               m_pad104[0x0C];    // +0x104
    PendingTeleport       m_pendingTeleport;  // +0x110
    uint8_t               m_pad154[0x0C];    // +0x154
    void*                 m_unk160;          // +0x160
    uint16_t              m_unk164;          // +0x164
    uint16_t              m_unk166;          // +0x166  capacity of m_unk160

    /** Finishes a creature that was loaded as a resource. @ 0x820C8138 */
    void Restore(const rage::ResourceMap& map);

    void ScalarDeletingDtor(int flags);           // [0] @ 0x820C5398
    void Destruct();                              // @ 0x820C53E8

    void UpdateAtOrigin(int arg);                 // update slot 0 @ 0x820C6358
    void StoreSkinMatrices();                     // update slot 1 @ 0x820C67C0
    void Reset(void* world, void* scene);         // update slot 3 @ 0x820C6840
    void DrawShadow(bool useThirdLod);            // update slot 5 @ 0x820C60C8
    void FinishUpdate();                          // update slot 7 @ 0x820C5D18

    void UpdatePose();                            // @ 0x820C69A0
    /** Puts the creature where a replay begins. @ 0x820C5780 */
    void ReplayStarting(bool skipInstance);
    /** Plays the clip of g_creatureAnimationRequests. @ 0x820C7530 */
    void StartEmote(bool resetSimulated);

    void LookupHashValue(AnimClip** outClip, const int32_t* index) const;    // @ 0x820C79F0
    void FindIndexByKey(int32_t* outIndex, const AnimClip* clip) const;      // @ 0x820C7990
};

/** Moves an instance and its creature's pose at once. @ 0x820C8FA8 */
void pongCreature_8FA8_g(pongCreatureInst* instance, const float* matrix);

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
    uint8_t m_pad48[8];     // +0x48
};
extern CreatureAnimationRequest g_creatureAnimationRequests[2];     // @ 0x82619A30, one per player

/** Poses a creature from the recorded frame of a replay. @ 0x820C59C0 */
void pongCreature_59C0_g(void* creature);

/** Brings the collision shape in line with the pose. @ 0x820C6B68 */
void pongCreature_6B68_g(pongCreature* creature);
