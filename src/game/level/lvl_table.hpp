/**
 * lvl_table.hpp — the table with its net
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "physics/environment_cloth.hpp"
#include "physics/ph_collider.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "scene/sg_physical.hpp"

struct pongBallInstance;
struct vec3;
namespace rage { struct ResourceMap; }

/**
 * lvlTable — a part of a level that is loaded by itself [vtables @ 0x8204F624, 0x8204F6D4 (+0x60)]
 *
 * There are two nets. The shader of the table can bend the net of the drawable
 * after a hit; that is the one the game uses. With the option -clothnet the net
 * is made of three simulated cloths instead. In both cases HitNet starts the
 * movement.
 */
struct lvlTable : sgPhysicalObject {
    enum { CLOTH_COUNT = 3 };

    phVec4   m_hitPosition;             // +0x80
    phVec4   m_hitVelocity;             // +0x90
    float    m_strength;                // +0xA0  of the movement, 0 = the net hangs still
    float    m_timeSinceHit;            // +0xA4
    uint32_t m_reserved;                // +0xA8  purpose unknown; the table never uses it
    // Parameters of the shader; -1 = the table has no net that can be bent.
    grmShaderGroupVar m_penetrationVar;     // +0xAC  "netPenetration"
    grmShaderGroupVar m_centerVar;          // +0xB0  "netCenterPoint"
    grmShaderGroupVar m_impactVectorVar;    // +0xB4  "netImpactVec"
    grmShaderGroupVar m_impactPointVar;     // +0xB8  "netImpactPoint"
    grmShaderGroupVar m_upperLeftVar;       // +0xBC  "netUpperLeft"
    grmShaderGroupVar m_lowerRightVar;      // +0xC0  "netLowerRight"
    grmShaderGroupVar m_positiveRangeVar;   // +0xC4  "posImpactRange"
    grmShaderGroupVar m_negativeRangeVar;   // +0xC8  "negImpactRange"
    grmShaderGroupVar m_sizeVar;            // +0xCC  "netSize"
    grmShaderGroupVar m_constraintsVar;     // +0xD0  "netConstraints"
    float    m_penetration;             // +0xD4  how far the net is pushed out now
    uint8_t  m_wasHit;                  // +0xD8  set by a hit (named by its use); no reader known
    uint32_t m_pCloths[CLOTH_COUNT];    // +0xDC  environmentCloth, owned; the first one is moved by m_penetration
    bool     m_usesClothNet;            // +0xE8
    // What the cloths can touch: one sphere that follows the ball. Its radius changes.
    rage::phClothArray m_instances;     // +0xEC
    rage::phClothArray m_colliders;     // +0xF4
    uint32_t m_pSphereCollider;         // +0xFC  phCollider, owned like the next three
    uint32_t m_pSphereInstance;         // +0x100  phInst
    uint32_t m_pSphereBound;            // +0x104  phBoundSphere
    uint32_t m_pSphereArchetype;        // +0x108  phArchetype

    /** For an object in a resource file. @ 0x82243A68 */
    explicit lvlTable(const rage::ResourceMap& map);

    ~lvlTable() override;                                   // [0]  @ 0x82242000 (body 0x82242050)
    void Update() override;                                 // [27] @ 0x822421A0
    virtual void DrawNet();                                 // [41] @ 0x822433A8
    using sgPhysicalObject::Render;
    void Render(int bucket) override;                         // [0] of the renderable  @ 0x822432A0

    /** The ball hits the net in this time, or has hit it if the time is negative. @ 0x822436E8 */
    void HitNet(float timeUntilHit, const vec3& position, const vec3& velocity);

    /** Looks up the parameters of the shader, and sets the collision flags. @ 0x82243580 */
    void FindShaderVars();

private:
    // Parts of Update.
    void UpdateStrength(float timeStep);
    void SetShaderVars(float timeStep);
    void UpdateBentCloth(pongBallInstance& ball, float ballSpeed, float timeStep);
    void UpdateFreeCloth(int cloth, pongBallInstance& ball, const phVec4& ballVelocity, float ballSpeed, float timeStep);

    static void SlowBallBehindTable(const pongBallInstance& ball);

    environmentClothLayout* Cloth(int index) const { return phGuestPtr<environmentClothLayout>(m_pCloths[index]); }
    void MoveSphere(const phMat44& matrix, const phMat44& lastMatrix);
    void SetSphereRadius(float radius);
    phBoundSphere* SphereBound() const;
};
static_assert(sizeof(void*) != 4 || offsetof(lvlTable, m_hitPosition) == 0x80, "lvlTable");
static_assert(sizeof(void*) != 4 || offsetof(lvlTable, m_penetrationVar) == 0xAC, "lvlTable");
static_assert(sizeof(void*) != 4 || offsetof(lvlTable, m_pCloths) == 0xDC, "lvlTable");
static_assert(sizeof(void*) != 4 || offsetof(lvlTable, m_instances) == 0xEC, "lvlTable");
static_assert(sizeof(void*) != 4 || offsetof(lvlTable, m_pSphereArchetype) == 0x108, "lvlTable");
