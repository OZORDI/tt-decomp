/**
 * rm_ptx.hpp — particle effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An rmPtxEmitter (*.rmptxemitter) has a place in the world and a list of rmPtxSystems. A system makes the particles
 * of one rmPtxBirth (*.rmptx), which says how they start and how they change. The class names are in the image, except
 * for those of the particles, their pool and the keys.
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "graphics/grc_sprite.hpp"
#include "platform/layout.h"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/misc/rage_cm_types.hpp"

namespace rage {
class grmShader;
class grmShaderGroup;
}
using rage::grmShader;
using rage::grmShaderGroup;
struct grcSpriteFrame;
namespace rage {
class datParser;
}

/** State of the particles from a part of their life on. All values change at a constant rate. */
struct rmPtxKey {
    grcSpriteKey m_sprite;            // +0x00  m_time is the part of the life, from 0 to 1
    float m_acceleration[4];          // +0x50
    float m_accelerationRate[4];      // +0x60
    float m_drag[4];                  // +0x70  part of the speed that is lost in a second
    float m_dragRate[4];              // +0x80

    /** Sets the rates so that the values become those of the next key in time. @ 0x824291C0 */
    void ComputeRates(const rmPtxKey& next);
};
static_assert(sizeof(rmPtxKey) == 0x90, "rmPtxKey");

namespace rage {

/** The keys of an rmPtxBirth, sorted by time. [vtable @ 0x82079A88] */
class rmPtxKeyframe : public rage::datBase {
public:
    ~rmPtxKeyframe() override = default;                                        // [0] @ 0x82429488

    /** Changes the key with this time, or adds one. size is half the width, half the height and the angle.
     *  @ 0x82429E88 */
    void Add(float time, const rage::cmVec4& size, const rage::cmVec4& color, const rage::cmVec4& acceleration,
             const rage::cmVec4& drag);
    void ComputeRates();                                                        // @ 0x8242A038

    atArray<rmPtxKey> m_keys;         // +0x04  its Append is 0x8242A098
};

}  // namespace rage

using rage::rmPtxKeyframe;

/** One particle. The numbers of its neighbors in a list are those of the array of the pool. */
struct rmPtxParticle {
    static constexpr uint16_t kNone = 0xFFFF;

    uint16_t m_next;                  // +0x00  the one that was added before this one
    uint16_t m_previous;              // +0x02  the one that was added after this one, or the head of the list
    float    m_position[3];           // +0x04
    float    m_positionW;             // +0x10  copied but never set
    float    m_velocity[3];           // +0x14
    float    m_velocityW;             // +0x20
    float    m_inverseLife;           // +0x24
    float    m_age;                   // +0x28  part of its life, from 0 to 1
    uint8_t  m_frame;                 // +0x2C  number in g_grcSpriteFrames
    uint8_t  m_key;                   // +0x2D  the last key that was passed
    uint16_t m_isNew;                 // +0x2E  bit 0: it does not move until the next update

    /** Removes it from its list. @ 0x82429168 */
    void Unlink(rmPtxParticle* pParticles);
    /** Adds a particle to the list with this head. @ 0x8242B5A8 */
    void Link(rmPtxParticle& particle, rmPtxParticle* pParticles);
};
static_assert(sizeof(rmPtxParticle) == 0x30, "rmPtxParticle");

/** All particles. The heads of the lists are particles too. */
struct rmPtxPool {
    static constexpr int kParticleCount = 5000;

    rmPtxParticle* m_pParticles = nullptr;     // +0x00
    rmPtxParticle* m_pUnused = nullptr;        // +0x04  head of the list of those that no system has
    rmPtxParticle* m_pFirst = nullptr;         // +0x08

    /** Two more are made for the heads of the two lists. @ 0x8242B620 */
    void Init(int particleCount);
    rmPtxParticle* Get(uint16_t number) const {
        return number != rmPtxParticle::kNone ? &m_pParticles[number] : nullptr;
    }
};

namespace rage {

/** Kind of particles. 176 bytes. [vtable @ 0x82079A94] */
class rmPtxBirth : public rage::datBase {
public:
    rmPtxBirth() : m_ShaderGroup(nullptr), m_pShader(nullptr), m_pFrames(nullptr) {}
    ~rmPtxBirth() override;                                                     // [0] @ 0x82429438, body @ 0x824294F8
    virtual bool LoadShader(const char* pName);                                 // [1] @ 0x824298E0

    /** Reads a file. Null if it cannot be read. @ 0x824297C0 */
    static rmPtxBirth* Create(const char* pName, grmShaderGroup* pShaderGroup);
    /** The key for a part of the life. Behind the last key it is the first one. Expanded inline in the original. */
    int FindKey(float time) const;

    grmShaderGroup* m_ShaderGroup;             // +0x04  name from its debug text
    grmShader*      m_pShader;                 // +0x08
    grcSpriteFrame* m_pFrames;                 // +0x0C  parts of the texture; drawing uses those of grc_sprite.cpp instead
    rmPtxKeyframe   m_keyframe;                // +0x10
    rage::cmVec4    m_positionVariance;        // +0x20  "PositionVar"
    rage::cmVec4    m_velocity;                // +0x30  "Velocity"
    rage::cmVec4    m_velocityVariance;        // +0x40  "VelocityVar"
    uint8_t         m_reservedVector[0x10];    // +0x50  purpose unknown
    float           m_life;                    // +0x60  "Life", in seconds
    float           m_lifeVariance;            // +0x64  "LifeVar"
    float           m_rate;                    // +0x68  "Rate"
    float           m_minShadow;               // +0x6C  "MinShadowMod", not used
    char            m_name[40];                // +0x70
    int32_t         m_startFrame;              // +0x98  "StartTextureTile"
    int32_t         m_endFrame;                // +0x9C  "EndTextureTile"
    int32_t         m_columnCount;             // +0xA0  "NumTextureTilesX"
    int32_t         m_rowCount;                // +0xA4  "NumTextureTilesY"
    int32_t         m_maxParticles;            // +0xA8  "NumPoints"
    bool            m_hasAngles;               // +0xAC
    bool            m_recycles;                // +0xAD  "Recycle": the oldest particle is used again when there are too many
    bool            m_usesShadowBox;           // +0xAE  "UseShadowBox", not used
    bool            m_isAnimated;              // +0xAF  the frame depends on the age and is not random; nothing sets it

private:
    void CreateFrames();                                                        // @ 0x82429600
    void AddValues(rage::datParser& parser);                                    // @ 0x82429968
    bool Read(const char* pName);                                               // @ 0x82429B60
};

}  // namespace rage

using rage::rmPtxBirth;
TT_ASSERT_SIZE(rmPtxBirth, 0xB0);

namespace rage {

/** The particles of one kind of an emitter. 80 bytes. [vtable @ 0x82079AA4] */
class rmPtxSystem {
public:
    rmPtxSystem() : m_pOldest(nullptr), m_pPool(nullptr), m_pBirth(nullptr), m_position(), m_velocity(),
                    m_remainder(0.0f), m_count(0), m_maxCount(0xFFFF), m_reservedAfterCounts(0) {}
    virtual ~rmPtxSystem();                                                     // [0] @ 0x8242A1C8, body @ 0x8242A218
    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    /** The same with the birth's vectors turned by a matrix. @ 0x8242A610 */
    virtual void Emit(int count, const rage::cmMatrix34& matrix, float seconds);  // [2]
    /** Makes particles that are `seconds` old. @ 0x8242A7B8 */
    virtual void Emit(int count, float seconds);                                // [1]
    virtual void Update(float seconds);                                         // [3] @ 0x8242AF50
    /** Moves one particle. @ 0x8242ACC8 */
    virtual void UpdateParticle(rmPtxParticle& particle, float seconds);        // [4]
    virtual void Draw();                                                        // [5] @ 0x8242B290
    /** Removes all particles. @ 0x8242AB58 */
    virtual void Reset();                                                       // [6]
    virtual void OnReservedAfterReset() {}                                      // [7] no caller found, purpose unknown
    virtual void Load(const char* pName, grmShaderGroup* pShaderGroup);         // [8] @ 0x8242B358
    virtual void DrawParticles();                                               // [9] @ 0x8242B398

    /** Takes a head for its list from the pool, which the first system makes. @ 0x82429078 */
    void AttachToPool();

    uint32_t       m_reservedBeforeParticles[3];  // +0x04  not set by the constructor; purpose unknown
    rmPtxParticle* m_pParticles;               // +0x10  head of the list, the newest one follows
    rmPtxParticle* m_pOldest;                  // +0x14
    rmPtxPool*     m_pPool;                    // +0x18
    rmPtxBirth*    m_pBirth;                   // +0x1C
    rage::cmVec4   m_position;                 // +0x20
    rage::cmVec4   m_velocity;                 // +0x30  added to that of the birth; nothing sets it
    float          m_remainder;                // +0x40  part of a particle that is still to be made
    uint16_t       m_count;                    // +0x44
    uint16_t       m_maxCount;                 // +0x46
    int32_t        m_reservedAfterCounts;      // +0x48  purpose unknown

private:
    /** Gives a particle its first values. @ 0x8242A290 */
    void InitParticle(rmPtxParticle& particle) const;
    /** Moves a particle, which is not yet at the end of its life. Expanded inline in the original. */
    void Move(rmPtxParticle& particle, float seconds, bool moves) const;
    /** Gives a particle back. */
    void Remove(rmPtxParticle& particle);
    bool HasRoom(int count) const;
};

}  // namespace rage

using rage::rmPtxSystem;

TT_ASSERT_OFFSET(rmPtxSystem, m_pBirth, 0x1C);
TT_ASSERT_SIZE(rmPtxSystem, 0x50);

/** How many particles are made in a second, from a part of the emitter's cycle on. */
struct rmPtxRateKey {
    float m_time;                     // +0x00
    float m_rate;                     // +0x04
    float m_slope;                    // +0x08
};

/** Sorted by time. */
struct rmPtxRates {
    atArray<rmPtxRateKey> m_keys;     // +0x00  its Append is 0x82428F68

    /** Changes the key with this time, or adds one. @ 0x82428DC8 */
    void Add(float time, float rate);
    void ComputeSlopes();                                                       // @ 0x82428EF8
    /** Expanded inline in the original. */
    float GetRate(float time) const;
};

/** An emitter of particles of several kinds. 224 bytes. */
class rmPtxEmitter {
public:
    struct Entry {
        rmPtxSystem* m_pSystem;       // +0x00
        rmPtxRates*  m_pRates;        // +0x04  used instead of the rate of the birth
    };
    /** Owns an entry, but not what the entry has. */
    struct EntryPtr {
        Entry* m_pEntry = nullptr;

        ~EntryPtr() { delete m_pEntry; }
        void Set(Entry* pEntry) {
            delete m_pEntry;
            m_pEntry = pEntry;
        }
        Entry* operator->() const { return m_pEntry; }
    };

    rmPtxEmitter();
    ~rmPtxEmitter();

    /** Reads a file. Null if it cannot be read. The second argument is not used. @ 0x82427EC0 */
    static rmPtxEmitter* Create(const char* pName, grmShaderGroup* pShaderGroup);

    /** Stops and removes all particles. @ 0x82428738 */
    void Reset();
    /** Starts, and lets 30 seconds pass. @ 0x82428838 */
    void Start();
    void Update(float seconds);                                                 // @ 0x824288C0

    atArray<EntryPtr> m_entries;               // +0x00
    rage::cmMatrix34  m_matrix;                // +0x10
    rage::cmMatrix34  m_lastMatrix;            // +0x50  of the last update; only the position is up to date
    const rage::cmMatrix34* m_pMatrix;         // +0x90  replaces m_matrix; may be null
    const rage::cmVec4*     m_pPosition;       // +0x94  replaces the position of the matrix; may be null
    char              m_name[40];              // +0x98
    float             m_time;                  // +0xC0  part of the cycle, from 0 to 1
    float             m_inverseLife;           // +0xC4  "InvLife"
    float             m_timeWarp;              // +0xC8  "TimeWarp"
    int32_t           m_loopCount;             // +0xCC  "Loop", -1 = without end
    int32_t           m_loopsLeft;             // +0xD0
    int32_t           m_particleCount;         // +0xD4
    bool              m_isEmitting;            // +0xD8
    bool              m_turnsParticles;        // +0xD9  with the matrix; nothing sets it

private:
    bool Load(const char* pName);                                               // @ 0x82428288
    /** Shares the births and the rates with an emitter that was read before. @ 0x824280C8 */
    void CopyFrom(const rmPtxEmitter& other);
};
TT_ASSERT_SIZE(rmPtxEmitter, 0xE0);

extern grmShaderGroup g_rmPtxShaderGroup;      // @ 0x8271A2A4  stays empty
extern uint32_t       g_rmPtxLock;             // @ 0x82606318  while emitters are updated or drawn
extern rmPtxPool*     g_pRmPtxPool;            // @ 0x8260631C
extern int32_t        g_rmPtxSystemCount;      // @ 0x82606320  how many systems were ever made
