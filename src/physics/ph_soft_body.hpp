/**
 * ph_soft_body.hpp — lets a cloth take part in the physics of a level
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "ph_inst_behavior.hpp"
#include "ph_verlet_cloth.hpp"

namespace rage {

/**
 * rage::phClothVerletBehavior [vtable @ 0x82079010]. Collects the instances that touch the cloth and moves the cloth
 * once in a step. Its own instance is a sphere around the cloth.
 */
class phClothVerletBehavior : public phInstBehavior {
public:
    /** For an object in a resource file. The instance is set later. It is a part of 0x823D7FC8 in the image. */
    explicit phClothVerletBehavior(const ResourceMap& map);
    ~phClothVerletBehavior() override;                                             // [0] @ 0x82421F20, body @ 0x82421F70

    /** Forgets the instances that touch the cloth. */
    void Reset() override;                                                         // [1] @ 0x823D7C50
    bool GetReservedAfterReset() override { return true; }                         // [2] shared
    void Update(float timeStep) override;                                          // [5] @ 0x82421FD8
    bool AcceptsImpacts(phImpactList* impacts, phInstBehavior* other) override;    // [6] @ 0x82422160
    bool CanActivate() const override { return false; }                            // [7] shared

    phVerletCloth* m_pCloth;    // +0x08
    bool           m_collides;  // +0x0C  false: nothing touches the cloth
    phClothArray   m_instances; // +0x10  that touch the cloth in this step
    phClothArray   m_colliders; // +0x18  of the same instances, or null
};
PH_CHECK_OFFSET32(phClothVerletBehavior, m_instances, 0x10);
static_assert(sizeof(void*) != 4 || sizeof(phClothVerletBehavior) == 0x20, "phClothVerletBehavior");

} // namespace rage
