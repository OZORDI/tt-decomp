/**
 * frag_inst_break.cpp — rage::fragInst: how forces spread through its groups, and
 * how a group breaks off
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "frag_cache.hpp"
#include "frag_cache_internal.hpp"
#include "frag_events.hpp"

#include "game/creature/frag_type.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "ph_contact_groups.hpp"
#include "ph_level.hpp"
#include "ph_rope.hpp"
#include "ph_world.hpp"

#include <float.h>

extern void*   g_creatureManager;  // @ 0x826063B8  the manager of breakable objects
extern void*   g_phSimulatorPtr;   // @ 0x825F5BD0
extern void*   lbl_826065E4;       // @ 0x826065E4  the physics level
extern void*   g_networkStatePtr;  // @ 0x8271A36C  here: scales of forces, may be null
extern uint8_t lbl_825D4520[];     // @ 0x825D4520  type descriptor of rage::phInstBehavior
extern uint8_t lbl_825D4544[];     // @ 0x825D4544  rage::phRope

void* rlEvent_Init(void* object, int offset, void* fromType, void* toType,
                   int isReference);                                        // @ 0x82430978  __RTDynamicCast
int   phBoundComposite_ChildOfPart(const void* composite, int component);  // @ 0x8228F5C8

namespace rage {

void phInst_GetMotion(void* object, phVec4* outCentre, phVec4* outVelocity, phVec4* outAngVelocity);  // @ 0x822C9238
void phInst_SetMotion(void* object, const phVec4* centre, const phVec4* velocity,
                      const phVec4* angVelocity);                                                    // @ 0x822C9330

namespace {

const uint8_t kNoGroup = fragTypeGroupLayout::kNone;

// Virtual slots of fragInst
const int kPoseWasChanged = 28;
const int kActivate = 40;
const int kAdd = 41;
const int kGetSkeleton = 53;
const int kPartsBrokeOff = 58;  // empty in fragInst; gets the instance of the parts
const int kLevelUpdateInstance = 11;  // of phLevelNew

/** The object at g_networkStatePtr; only what is used here. */
struct ForceScales {
    uint8_t m_unk00[0x10];  // +0x00
    float   m_transmission;  // +0x10  from a group to the one around it
    float   m_toObject;      // +0x14  from an outermost group to the object
};

const ForceScales* Scales() {
    return static_cast<const ForceScales*>(g_networkStatePtr);
}

/** The function of the manager that is told when parts break off, with its data. */
struct BreakCallback {
    uint32_t m_unk00[3];   // +0x00
    uint32_t m_pFunction;  // +0x0C

    void Call(fragInstLayout* inst, const uint32_t* childBits, fragInstLayout* partInst) {
        typedef void (*Function)(BreakCallback*, fragInstLayout*, const uint32_t*, fragInstLayout*);
        reinterpret_cast<Function>(static_cast<uintptr_t>(m_pFunction))(this, inst, childBits, partInst);
    }
};

phLevelNew* Level() {
    return static_cast<phLevelNew*>(lbl_826065E4);
}

phSimulator* Simulator() {
    return static_cast<phSimulator*>(g_phSimulatorPtr);
}

const fragTypeGroupLayout* Group(const fragTypeLayout* type, int index) {
    return phGuestPtr<const fragTypeGroupLayout>(phGuestPtr<const uint32_t>(type->m_pGroups)[index]);
}

bool IsGroupMissing(const fragState* state, int group) {
    return phGuestPtr<const BitSetLayout>(state->m_pMissingGroups)->Test(group);
}

const phBoundLayout* Bound(const fragInstLayout* inst) {
    return phGuestPtr<const phBoundLayout>(FieldAt<uint32_t>(phGuestPtr(inst->m_pArchetype), 0xC));
}

bool HasTwoParts(const fragCacheEntry* entry, const fragTypeLayout* type) {
    return pongCreatureInst_7BD8_h(reinterpret_cast<const fragChildBits*>(entry),
                                   reinterpret_cast<const fragType*>(type));
}

/** From now on a hit of any force moves it. */
void MoveFreely(fragInstLayout* inst) {
    inst->m_flags |= fragInstLayout::kMovesFreely;
    if (Level()->State(inst->m_levelIndex) == PH_LEVEL_INACTIVE) {
        phGuestVCall<kActivate>(inst, AddressOf(g_phSimulatorPtr));
    }
}

}  // namespace

// ── Forces ──────────────────────────────────────────────────────────────────

/**
 * fragInst::SpreadForce @ 0x8211D4C8 (was pongCreatureInst_D4C8_v12) | size: 0x1B0
 *
 * Adds a force on a group to that of the groups in it and around it. `levels` is
 * 0 for the group that was hit, below 0 on the way in and above 0 on the way out.
 */
void fragInstLayout::SpreadForce(float force, float* groupForces, const fragState* state, uint8_t group, int levels,
                                 const fragTypeLayout* type) {
    while (true) {
        const fragTypeGroupLayout* info = Group(type, group);
        if (levels < 0) {
            force *= info->m_forceTransmissionScaleDown;
        }
        if (!IsGroupMissing(state, group)) {
            groupForces[group] += force;
        }
        if (levels <= 0) {
            for (uint8_t i = 0; i < info->m_groupCount; i++) {
                const uint8_t inner = static_cast<uint8_t>(info->m_firstGroup + i);
                if (!IsGroupMissing(state, info->m_firstGroup + i)) {
                    SpreadForce(force, groupForces, state, inner, levels - 1, type);
                }
            }
            if (levels < 0) {
                return;
            }
        }
        force *= info->m_forceTransmissionScaleUp;
        if (Scales() != nullptr) {
            force *= Scales()->m_transmission;
        }
        if (info->m_parentGroup == kNoGroup || IsGroupMissing(state, info->m_parentGroup)) {
            return;
        }
        group = info->m_parentGroup;
        levels++;
    }
}

/**
 * fragInst::GetForceOnObject @ 0x8211D678 (was pongCreatureInst_D678_wrh) | size: 0xE4
 *
 * What is left of a force on a group outside of all groups; 0 if one is missing.
 */
float fragInstLayout::GetForceOnObject(float force, uint8_t group, const fragState* state,
                                       const fragTypeLayout* type) const {
    const bool hasScales = pongCreatureInst_C9C8_w();
    while (true) {
        const fragTypeGroupLayout* info = Group(type, group);
        force = info->m_forceTransmissionScaleUp * force;
        if (hasScales) {
            force = Scales()->m_transmission * force;
        }
        group = info->m_parentGroup;
        if (group == kNoGroup) {
            return Scales() != nullptr ? Scales()->m_toObject * force : force;
        }
        if (IsGroupMissing(state, group)) {
            return 0.0f;
        }
    }
}

// ── Breaking ────────────────────────────────────────────────────────────────

/**
 * fragInst::BreakOff @ 0x82120A98 (was xe_0A98) | size: 0x5F0
 *
 * Gives a group and all groups in it to a new instance. outEntries gets the new
 * entry and that of this instance; it is not set if no part would stay behind.
 * The original does not check whether there was a free entry.
 */
void fragInstLayout::BreakOff(uint32_t* outEntries, const uint8_t* group) {
    const fragTypeLayout* type = GetType(this);
    fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    alignas(16) uint32_t childBits[4] = {};
    alignas(16) uint32_t groupBits[4] = {};
    fragType_CollectGroup(entry, type, *group, childBits, groupBits, kNoGroup);

    bool hasOtherParts = false;
    for (int i = 0; i < type->m_childCount && !hasOtherParts; i++) {
        hasOtherParts = (childBits[i / 32] & 1u << (i % 32)) == 0 && !entry->m_state.IsMissing(i);
    }
    if (!hasOtherParts) {
        // Only this group is left: it counts as missing, but its parts stay.
        phGuestPtr<uint32_t>(phGuestPtr<BitSetLayout>(entry->m_state.m_pMissingGroups)->m_pWords)[*group / 32] |=
            1u << (*group % 32);
        return;
    }

    fragCacheEntry* newEntry = Cache()->Acquire();
    phGuestVCall<kPoseWasChanged>(this);
    entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    newEntry->SetUser(m_pTypeHolder, m_pType, &m_matrix, nullptr, *group, nullptr, &entry->m_state);
    phGuestVCall<kPartsBrokeOff>(this, newEntry->m_pInst);
    phGuestVCall<kAdd>(newEntry->Inst(), 1);
    newEntry->Inst()->m_flags |= kMovesFreely;
    phGuestVCall<kActivate>(newEntry->Inst(), AddressOf(g_phSimulatorPtr));
    outEntries[0] = AddressOf(newEntry);
    if (Level()->State(m_levelIndex) == PH_LEVEL_ACTIVE) {
        alignas(16) phVec4 centre, velocity, angVelocity;
        phInst_GetMotion(this, &centre, &velocity, &angVelocity);
        phInst_SetMotion(newEntry->Inst(), &centre, &velocity, &angVelocity);
    }
    phGuestVCall<kLevelUpdateInstance>(Level(), static_cast<uint32_t>(newEntry->Inst()->m_levelIndex));

    const float mass = phGuestPtr<fragCacheEntry>(m_pCacheEntry)->RemoveParts(childBits, groupBits);
    const float oldRadius = Bound(this)->m_radiusAboutCentroid;
    phGuestPtr<fragCacheEntry>(m_pCacheEntry)->SetMass(mass);
    if (Bound(this)->m_radiusAboutCentroid != oldRadius) {
        Level()->UpdateRadius(m_levelIndex, oldRadius);
    }
    outEntries[1] = m_pCacheEntry;

    PlayBreakEvents(type, Group(type, *group), newEntry->m_pInst);

    entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    if (entry->m_state.m_pConstraints[1] != 0) {
        // What holds the parts holds the new instance from now on.
        phPointConstraint* constraint = phGuestPtr<phPointConstraint>(entry->m_state.m_pConstraints[1]);
        constraint->m_pInst[0] = newEntry->m_pInst;
        constraint->m_ropeVertex = -1;
        newEntry->m_state.m_pConstraints[1] = entry->m_state.m_pConstraints[1];
        entry->m_state.m_pConstraints[1] = 0;
        phRopeLayout* rope = static_cast<phRopeLayout*>(
            rlEvent_Init(phGuestPtr(newEntry->m_state.m_pRope), 0, lbl_825D4520, lbl_825D4544, 0));
        if (rope != nullptr) {
            rope->m_pIgnored[rope->m_ignoredCount] = newEntry->m_pInst;
            rope->m_ignoredCount++;
        }
    }
    entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    if (entry->m_state.m_pConstraints[2] != 0) {
        Simulator()->Contacts()->ReleaseConstraint(phGuestPtr<phPointConstraint>(entry->m_state.m_pConstraints[2]));
    }
    BreakCallback callback = FieldAt<BreakCallback>(g_creatureManager, 0x30C);
    callback.Call(this, childBits, newEntry->Inst());
}

/** Of the children of a group: once for the instance that they were part of, once for the new one. */
void fragInstLayout::PlayBreakEvents(const fragTypeLayout* type, const fragTypeGroupLayout* group, uint32_t partInst) {
    alignas(16) phVec4 position = {FLT_MAX, FLT_MAX, FLT_MAX, 0.0f};
    for (int i = 0; i < group->m_childCount; i++) {
        fragTypeChildLayout* child = const_cast<fragTypeChildLayout*>(GetChild(type, group->m_firstChild + i));
        if (child->m_pBreakEvents == 0 || phGuestPtr<const evtSetLayout>(child->m_pBreakEvents)->m_count == 0) {
            continue;
        }
        const int bone = static_cast<int16_t>(child->m_boneIndex);
        if (bone != -1) {
            const uint32_t skeleton = phGuestVCall<kGetSkeleton, uint32_t>(this);
            position = phGuestPtr<const fragSkeletonLayout>(skeleton)->Bones()[bone].row[3];
        }
        if (position.x == FLT_MAX) {
            const fragInstLayout* parts = phGuestPtr<const fragInstLayout>(partInst);
            position = phTransformPoint(parts->m_matrix, Bound(parts)->m_boxMin);
        }

        evtPlayerLayout* player = &child->m_breakPlayer;
        uint32_t inst = AddressOf(this);
        const int32_t firstChild = group->m_firstChild;
        phAny_SetVector(evtPlayer_GetParameter(player, g_positionEventParameter), &position);
        phAny_SetFragInst(evtPlayer_GetParameter(player, g_instEventParameter), &inst);
        phAny_SetInt(evtPlayer_GetParameter(player, g_childEventParameter), &firstChild);
        phAny_SetInst(evtPlayer_GetParameter(player, g_otherInstEventParameter), &partInst);
        evtPlayer_PlayAtOnce(player);
        phAny_SetFragInst(evtPlayer_GetParameter(player, g_instEventParameter), &partInst);
        evtPlayer_PlayAtOnce(player);
    }
}

/**
 * fragInst::BreakPart @ 0x82120880 (was pongCreatureInst_vfn_35) | size: 0x218 | slot 35
 *
 * Its contacts go to the instance that has the part now.
 */
void fragInstLayout::BreakPart(const uint8_t* group) {
    const fragTypeLayout* type = GetType(this);
    if (m_pCacheEntry == 0 && type->m_groupCount <= 1) {
        MoveFreely(this);
        m_flags |= kMovesFreely;
        return;
    }
    uint32_t entries[2] = {};
    if (*group != kNoGroup) {
        BreakOff(entries, group);
    }
    if (entries[0] == 0) {
        MoveFreely(this);
        return;
    }

    const fragCacheEntry* newEntry = phGuestPtr<const fragCacheEntry>(entries[0]);
    const fragCacheEntry* oldEntry = phGuestPtr<const fragCacheEntry>(entries[1]);
    phSimulator* simulator = Simulator();
    for (int i = 0; i < type->m_childCount; i++) {
        uint32_t owner = 0;
        if (!newEntry->m_state.IsMissing(i)) {
            owner = newEntry->m_pInst;
        } else if (oldEntry != nullptr && !oldEntry->m_state.IsMissing(i)) {
            continue;
        }
        if (owner != AddressOf(this)) {
            simulator->Contacts()->ReplaceInstance(this, i, phGuestPtr(owner), i);
        }
    }
}

/**
 * fragInst::BreakAtImpact @ 0x82120408 (was pongCreatureInst_vfn_36) | size: 0x474 | slot 36
 *
 * Takes the instance out of the list of those that can break and puts those that
 * still can back in. The impacts, one or all of the list, go to the instances
 * that have the parts now. Returns how many of outInsts have impacts; an instance
 * that did not come apart does not count although it is set.
 */
int fragInstLayout::BreakAtImpact(phImpactList* impacts, uint32_t* insts, int32_t* instCount, uint32_t* outInsts,
                                  phImpact* oneImpact, const uint8_t* group) {
    const fragTypeLayout* type = GetType(this);
    pongCreatureInst_9420_h(insts, this, instCount);
    if (m_pCacheEntry == 0 && (type->m_flags & fragTypeLayout::kUnkBit0) == 0) {
        MoveFreely(this);
        m_flags |= kMovesFreely;
        outInsts[0] = AddressOf(this);
        return 1;
    }

    if (impacts != nullptr) {
        // The impacts name the instances from now on.
        if (AddressOf(this) == impacts->m_pInst[0]) {
            impacts->m_pInst[0] = 0;
            impacts->m_pCollider[0] = 0;
        } else if (AddressOf(this) == impacts->m_pInst[1]) {
            impacts->m_pInst[1] = 0;
            impacts->m_pCollider[1] = 0;
        }
    }
    uint32_t entries[2] = {};
    if (*group != kNoGroup) {
        BreakOff(entries, group);
    }
    if (entries[0] == 0) {
        MoveFreely(this);
        if (HasTwoParts(phGuestPtr<const fragCacheEntry>(m_pCacheEntry), type)) {
            insts[*instCount] = AddressOf(this);
            ++*instCount;
        }
        outInsts[0] = AddressOf(this);
        return 0;
    }

    const fragCacheEntry* newEntry = phGuestPtr<const fragCacheEntry>(entries[0]);
    const fragCacheEntry* oldEntry = phGuestPtr<const fragCacheEntry>(entries[1]);
    bool hasImpacts[2] = {};
    phImpact* impact = oneImpact != nullptr ? oneImpact : impacts->m_impacts;
    for (int i = 0; i < (oneImpact != nullptr ? 1 : impacts->m_count); i++, impact++) {
        int side;
        if (impact->m_pInst[0] == AddressOf(this)) {
            side = 0;
        } else if (impact->m_pInst[1] == AddressOf(this)) {
            side = 1;
        } else {
            continue;
        }
        const uint8_t part = static_cast<uint8_t>(impact->m_part[side]);
        const uint8_t child = static_cast<uint8_t>(phBoundComposite_ChildOfPart(Bound(this), part));
        uint32_t owner = newEntry->m_pInst;
        if (!newEntry->m_state.IsMissing(child)) {
            hasImpacts[0] = true;
        } else if (oldEntry != nullptr && !oldEntry->m_state.IsMissing(child)) {
            hasImpacts[1] = true;
            owner = oldEntry->m_pInst;
        }
        impact->m_pInst[side] = owner;
    }

    for (int i = 0; i < 2; i++) {
        if (hasImpacts[i]) {
            const fragCacheEntry* entry = phGuestPtr<const fragCacheEntry>(entries[i]);
            *outInsts++ = entry->m_pInst;
            if (HasTwoParts(entry, type)) {
                insts[*instCount] = entry->m_pInst;
                ++*instCount;
            }
        }
    }
    return hasImpacts[0] + hasImpacts[1];
}

}  // namespace rage
