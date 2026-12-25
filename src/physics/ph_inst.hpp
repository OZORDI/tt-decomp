/**
 * ph_inst.hpp — physics instances: an archetype at a place in the world.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * phInst          a rigid object
 * phInstBreakable a base class of rage::fragInst (frag_cache.hpp)
 *
 * The offsets are those of the original, where the vtable pointer has four bytes too.
 */
#pragma once

#include "ph_archetype.hpp"
#include "ph_bound_layout.hpp"
#include "rage/data/dat_base.hpp"

namespace rage {

struct fragBreak;
struct phContact;
struct phImpact;
struct phImpactList;
struct phImpulseReport;

/** rage::phInst [vtable @ 0x8205991C] */
struct phInst : datBase {
    static constexpr uint16_t kNotInLevel = 0xFFFF;

    /** The matrix stays as it is. @ 0x822C8F70 */
    phInst();
    /** For an instance in a resource: only the archetype is relocated. It has no function of its own in the image. */
    explicit phInst(const ResourceMap& map);
    /** Releases the archetype. [0] @ 0x82346400, which also deletes arrays; the destructor itself is @ 0x822C8FD0 */
    ~phInst() override;

    /** 0 for most, 3 for a fragInst. */
    virtual int32_t GetType() const { return 0; }                                                   // [1]  shared
    /** Where the instance was before the last step. An instance that does not know returns its matrix. */
    virtual phMat44* GetLastMatrix() { return &m_matrix; }                                          // [2]  @ 0x823D8CD0
    virtual void SetLastMatrix(const phMat44* /*matrix*/) {}                                        // [3]  shared
    // Without a collider an instance stands still.
    virtual void GetVelocity(phVec4* out);                                                          // [4]  @ 0x822C90F8
    virtual void GetAngVelocity(phVec4* out);                                                       // [5]  the same
    virtual void GetPointVelocity(const phVec4* point, phVec4* out, int32_t part);                  // [6]  @ 0x822C9108
    /** True for a fragInst. */
    virtual bool IsFragInst() const { return false; }                                               // [7]  shared; no caller found, named after the class that returns true
    /** Whether a hit can change more than its motion. Then it is a phInstBreakable. */
    virtual bool CanBreak(bool /*isHit*/) const { return false; }                                   // [8]  shared
    /** At the origin of the instance. */
    virtual void ApplyImpulseAtOrigin(const phVec4* impulse);                                       // [9]  @ 0x822C90B0
    virtual void ApplyImpulse(const phVec4* impulse, const phVec4* position, int32_t part,
                              const phVec4* push);                                                  // [10] @ 0x822C90A0
    virtual void ApplyForce(const phVec4* force, const phVec4* position, int32_t part);             // [11] @ 0x822C90D0
    virtual void ApplyAngImpulse(const phVec4* /*impulse*/, const phVec4* /*position*/,
                                 int32_t /*part*/) {}                                               // [12] shared
    virtual void ApplyTorque(const phVec4* /*torque*/) {}                                           // [13] shared
    virtual void ApplyImpulseWithoutPush(const phVec4* impulse, const phVec4* position, int32_t part);  // [14] @ 0x822C90E0
    virtual void OnImpulse(const phVec4* /*impulse*/, const phVec4* /*position*/, int32_t /*part*/) {}  // [15] shared
    virtual void OnForce(const phVec4* /*force*/, const phVec4* /*position*/, int32_t /*part*/) {}  // [16] shared
    virtual void OnLeftLevel() {}                                                                   // [17] shared
    virtual void OnDeactivated() {}                                                                 // [18] shared
    virtual int32_t GetReservedAfterDeactivated() const { return -1; }                              // [19] shared; no caller found, purpose unknown
    /** Whether it can touch the other object at all. */
    virtual bool AcceptsCollision(const phImpactList* /*impacts*/) { return true; }                 // [20] shared
    virtual bool GetReservedAfterAcceptsCollision() { return true; }                                // [21] shared; no caller found, purpose unknown
    /** The same when the impacts are known. */
    virtual bool AcceptsImpacts(const phImpactList* /*impacts*/) { return true; }                   // [22] shared
    virtual bool GetReservedAfterAcceptsImpacts() { return true; }                                  // [23] shared; no caller found, purpose unknown
    virtual void OnImpacts(phImpactList* /*impacts*/, phInst* /*other*/) {}                         // [24] shared
    virtual void OnReservedAfterImpacts() {}                                                        // [25] shared; no caller found, purpose unknown
    virtual void OnImpulses(phImpulseReport* /*report*/) {}                                         // [26] shared
    virtual void OnReservedAfterImpulses() {}                                                       // [27] shared; no caller found, purpose unknown
    virtual void PoseWasChanged() {}                                                                // [28] shared
    virtual void OnReservedAfterPoseChange() {}                                                     // [29] shared; no caller found, purpose unknown
    /**
     * Called before the instance gets a collider, with what has hit it: at most one of the last three arguments.
     * Returns the instance to use, null if it does not move; an instance can bring its own collider.
     */
    virtual phInst* PrepareForActivation(uint32_t* /*outCollider*/, const phImpactList* /*impacts*/,
                                         const phImpact* /*impact*/, const phContact* /*contacts*/) {
        return this;
    }                                                                                               // [30] shared
    /** Zero: no impulse moves an instance without a collider. */
    virtual void GetInvMassMatrix(phMat44* out, const phVec4* point, const phVec4* impulsePoint, int32_t part,
                                  int32_t impulsePart, const phVec4* axis);                         // [31] @ 0x822C9200

    phArchetype*   Archetype() const { return phGuestPtr<phArchetype>(m_pArchetype); }
    phBound* Bound() const { return phGuestPtr<phBound>(Archetype()->m_pBound); }
    void SetArchetype(phArchetype* archetype);                                                      // @ 0x822C9030

    /** Of the center of gravity; only for an active instance. @ 0x822C9238 */
    void GetMotion(phVec4* outCenter, phVec4* outVelocity, phVec4* outAngVelocity) const;
    /**
     * Makes the instance, which must be active, turn with `angVelocity` while its
     * point at `center` moves with `velocity`. @ 0x822C9330
     */
    void SetMotion(const phVec4* center, const phVec4* velocity, const phVec4* angVelocity);

    uint32_t m_pArchetype;  // +0x04  phArchetype, counted reference
    uint16_t m_levelIndex;  // +0x08  kNotInLevel outside a level
    uint16_t m_reservedAfterLevelIndex;  // +0x0A  purpose unknown
    uint32_t m_reservedBeforeMatrix;  // +0x0C  purpose unknown
    phMat44  m_matrix;      // +0x10
};
PH_CHECK_OFFSET32(phInst, m_matrix, 0x10);
static_assert(sizeof(void*) != 4 || sizeof(phInst) == 0x50, "phInst");

/**
 * rage::phInstBreakable. The image has no table of it, only that of fragInst: which of the functions
 * from slot 32 on this class adds is inferred from their callers and from where they are in the image.
 */
struct phInstBreakable : phInst {
    phInstBreakable() = default;
    explicit phInstBreakable(const ResourceMap& map) : phInst(map) {}

    virtual float GetReservedBeforeWouldBreak() const { return 0.0f; }                              // [32] shared; no caller found, purpose unknown
    virtual float GetSecondReservedBeforeWouldBreak() const { return 0.0f; }                        // [33] shared; no caller found, purpose unknown
    /** Whether it breaks, and after what part of the impulses, one for each part of the bound. */
    virtual bool WouldBreak(const phVec4* impulses, float* outShare, fragBreak* outBreak) = 0;      // [34]
    virtual void BreakPart(const uint8_t* group) = 0;                                               // [35]
    virtual int32_t BreakAtImpact(phImpactList* impacts, uint32_t* insts, int32_t* instCount, uint32_t* outInsts,
                                  phImpact* oneImpact, const uint8_t* group) = 0;                   // [36]
    // The bound is a composite.
    virtual int32_t CountChildBounds() const;                                                       // [37] @ 0x822C92D8
    virtual phMat44* GetChildMatrix(int32_t index) const;                                           // [38] @ 0x822C9318
};

/** Archetype of an instance whose type is not known where it is used. */
inline phArchetype* phInst_GetArchetype(const void* instance) {
    return static_cast<const phInst*>(instance)->Archetype();
}
/** Bound of the archetype. */
inline phBound* phInst_GetBound(const void* instance) {
    return static_cast<const phInst*>(instance)->Bound();
}

} // namespace rage
