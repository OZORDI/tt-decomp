/**
 * ph_inst_behavior.hpp — moves an instance in a way of its own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "physics/ph_inst.hpp"
#include "rage/data/resource_map.hpp"

namespace rage {

struct phImpact;
struct phImpactList;
struct phPointConstraint;

/**
 * rage::phInstBehavior [vtable @ 0x82065080]. The simulator has a list of them,
 * phSimulator::m_pEntries, and asks them about their instances. The names of
 * the functions are inferred from the callers.
 */
class phInstBehavior {
public:
    phInstBehavior() : m_pInst(nullptr) {}
    /** For an object in a resource file. Expanded inline in the original. */
    explicit phInstBehavior(const ResourceMap& map) : m_pInst(m_pInst) { RelocateObject(m_pInst, map); }
    virtual ~phInstBehavior() = default;                                                   // [0] @ 0x82382560

    virtual void Reset() = 0;                                                              // [1]
    virtual bool GetReservedAfterReset() = 0;                                              // [2] true in all four classes, purpose unknown
    /** Whether an instance without a collider that is awake stays where it is. */
    virtual bool IsAtRest() const { return false; }                                        // [3] shared
    virtual void OnReservedBeforeUpdate() {}                                               // [4] shared; no caller found, purpose unknown
    virtual void Update(float timeStep) = 0;                                               // [5]
    /** Whether the simulator shall handle the impacts of the instance. The other instance can have a behavior too. */
    virtual bool AcceptsImpacts(phImpactList* impacts, phInstBehavior* other) = 0;         // [6]
    /** Whether the simulator can give the instance a collider. */
    virtual bool CanActivate() const = 0;                                                  // [7]
    /** Whether a constraint of the instance is handled as usual. `impact` is the one that would keep it. */
    virtual bool AcceptsConstraint(phPointConstraint* /*constraint*/, float /*invTimeStep*/, phImpact* /*impact*/) {
        return true;
    }                                                                                      // [8] shared
    /** Whether it handles the impacts with a rope, instead of the rope. */
    virtual bool HandlesRopeImpacts() const { return false; }                              // [9] shared

    phInst* m_pInst;    // +0x04
};

} // namespace rage
