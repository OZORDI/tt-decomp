/**
 * frag_inst_damage.cpp — rage::fragInst: what hits do to it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A hit damages the child that it is on, whose drawable and bound can change then.
 * Impulses that are strong enough break a group off or let the object move.
 */

#include "frag_cache.hpp"
#include "frag_cache_internal.hpp"
#include "frag_events.hpp"

#include "game/creature/pong_creature_inst.hpp"
#include "ph_collider_math.hpp"
#include "ph_contact_groups.hpp"
#include "ph_level.hpp"
#include "ph_world.hpp"
#include "rage/sys_param.hpp"

#include <math.h>
#include <string.h>

extern void*   g_phSimulatorPtr;  // @ 0x825F5BD0
extern void*   g_pPhLevel;        // @ 0x826065E4  the physics level
extern uint8_t g_phBoundTypeDescriptor[];  // @ 0x825D2C78  type descriptor of rage::phBound
extern uint8_t g_phBoundCompositeTypeDescriptor[];  // @ 0x825D2C94  rage::phBoundComposite

void* rage_DynamicCast(void* object, int offset, void* fromType, void* toType,
                       int isReference);                                        // @ 0x82430978  __RTDynamicCast
int   phBoundComposite_CountParts(const void* bound);                      // @ 0x8228E750
int   phBoundComposite_ChildOfPart(const void* composite, int component);  // @ 0x8228F5C8
void  phBoundComposite_SetBound(phBoundCompositeLayout* composite, int index,
                                phBoundLayout* child);                 // @ 0x8228E7B8  sets a child

sysParam PARAM_nofragbreak("nofragbreak");  // @ 0x825CA204

namespace rage {

namespace {

const uint8_t kNoGroup = fragTypeGroupLayout::kNone;
const float   kBrokenHealth = -1.0f;  // @ 0x825C5938  least health of a part that has a damaged form

// Virtual slots
const int kInstGetPointVelocity = 6;
const int kPutIntoCache = 43;
const int kOnCollision = 56;
const int kNoCacheEntryWasFree = 57;
const int kLevelHasRoomFor = 12;           // of phLevelNew
const int kColliderGetPointVelocity = 18;

phLevelNew* Level() {
    return static_cast<phLevelNew*>(g_pPhLevel);
}

float Length(const phVec4& v) {
    const float lengthSq = phDot3(v, v);
    return lengthSq == 0.0f ? 0.0f : sqrtf(lengthSq);
}

bool HasEvents(uint32_t eventSet) {
    return eventSet != 0 && phGuestPtr<const evtSetLayout>(eventSet)->m_count != 0;
}

}  // namespace

// ── Collisions ──────────────────────────────────────────────────────────────

/** Takes what a contact or an impact says about both sides. */
template <class Hit> static void ReadHit(const Hit* hit, uint32_t inst, fragCollision* out) {
    const int side = hit->m_pInst[0] == inst ? 0 : 1;
    out->m_position = hit->m_position[side];
    out->m_normal = side == 0 ? hit->m_normal : phSplat(0.0f) - hit->m_normal;
    out->m_part = hit->m_part[side];
    out->m_element = hit->m_element[side];
    out->m_pOtherInst = hit->m_pInst[1 - side];
    out->m_otherPart = hit->m_part[1 - side];
    out->m_otherElement = hit->m_element[1 - side];
}

/** Velocity of a point of the object; from the collider if it is active. */
static void GetPointVelocity(uint32_t inst, const phVec4* point, phVec4* out, int part) {
    phCollider* collider =
        static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(FieldAt<uint16_t>(phGuestPtr(inst), 0x08));
    if (collider != nullptr) {
        phGuestVCall<kColliderGetPointVelocity>(collider, point, out, part);
    } else {
        phGuestVCall<kInstGetPointVelocity>(phGuestPtr(inst), point, out, part);
    }
}

/**
 * fragInst::OnImpulses @ 0x8211DDF8 (was pongCreatureInst_vfn_26) | size: 0x5F4 | slot 26
 *
 * Makes one collision of all contacts or impacts, with the damage from its speed.
 * It should be the deepest one, but the original takes the second whenever that
 * or a later one is deeper than the first.
 */
void fragInstLayout::OnImpulses(phImpulseReport* report) {
    if (report->m_pInst != AddressOf(this) && report->GetOtherInst() != AddressOf(this)) {
        return;
    }

    int deepest = 0;
    float depth = report->GetDepth();
    for (report->m_index++; !report->IsAtEnd(); report->m_index++) {
        const float nextDepth = report->GetDepth();
        if (nextDepth > depth) {
            depth = nextDepth;
            deepest = 1;
        }
    }
    report->m_index = deepest;

    alignas(16) fragCollision collision;
    if (report->m_ppContacts != 0) {
        ReadHit(report->Contact(), report->m_pInst, &collision);
    } else {
        ReadHit(report->Impact(), report->m_pInst, &collision);
    }
    const phBoundLayout* bound = GetBound(this);
    const phBoundLayout* otherBound = nullptr;
    if (collision.m_pOtherInst != 0) {
        const uint32_t archetype = FieldAt<uint32_t>(phGuestPtr(collision.m_pOtherInst), 0x04);
        otherBound = archetype != 0 ? phGuestPtr<const phBoundLayout>(FieldAt<uint32_t>(phGuestPtr(archetype), 0x0C))
                                    : nullptr;
    }
    if (bound->m_type == PH_BOUND_COMPOSITE) {
        collision.m_part = phBoundComposite_ChildOfPart(bound, collision.m_part);
    }
    if (otherBound != nullptr && otherBound->m_type == PH_BOUND_COMPOSITE) {
        collision.m_otherPart = phBoundComposite_ChildOfPart(otherBound, collision.m_otherPart);
    }

    alignas(16) phVec4 otherVelocity = phSplat(0.0f);
    GetPointVelocity(AddressOf(this), &collision.m_position, &collision.m_velocity, collision.m_part);
    if (collision.m_pOtherInst != 0) {
        GetPointVelocity(collision.m_pOtherInst, &collision.m_position, &otherVelocity, collision.m_otherPart);
    }
    collision.m_speed = -phDot3(collision.m_velocity - otherVelocity, collision.m_normal);
    collision.m_velocity = collision.m_normal * collision.m_speed;
    collision.m_damage = 0.0f;

    float maxDamage = 1.0f;
    float minSpeed = 1.0f;
    float maxSpeed = 1.0f;
    if (Tuning() != nullptr) {
        maxDamage = Tuning()->m_maxCollisionDamage;
        minSpeed = Tuning()->m_minCollisionSpeed;
        maxSpeed = Tuning()->m_maxCollisionSpeed;
    }
    if (collision.m_speed > minSpeed) {
        // Without tuning this is 0 / 0.
        float speed = phSelect(collision.m_speed - minSpeed, collision.m_speed, minSpeed);
        speed = phSelect(speed - maxSpeed, maxSpeed, speed);
        const float share = (speed - minSpeed) / (maxSpeed - minSpeed);
        collision.m_damage = maxDamage * share * share;
        phGuestVCall<kOnCollision>(this, &collision);
    }
}

/**
 * fragType_GetDamageRegion @ 0x821187D8 (was pongCreatureInst_87D8_wrh) | size: 0x1B8
 *
 * Which of 16 regions of the first child a point of the object is in. The limits
 * are shares of the box of the bound: 4 x 2 regions along z and x below 0.8 of
 * the height, 3 behind them, and 5 above.
 */
int fragType_GetDamageRegion(const fragTypeLayout* type, const phVec4* point) {
    const fragTypeChildLayout* child = type->m_pUnkChild != 0
                                           ? phGuestPtr<const fragTypeChildLayout>(type->m_pUnkChild)
                                           : GetChild(type, GetGroup(type, 0)->m_firstChild);
    const phBoundLayout* bound =
        phGuestPtr<const phBoundLayout>(phGuestPtr<const fragDrawableLayout>(child->m_pDrawable)->m_pBound);
    const phVec4 offset = *point - bound->m_boxMin;
    const phVec4 size = bound->m_boxMax - bound->m_boxMin;
    const float x = offset.x / size.x;
    const float y = offset.y / size.y;
    const float z = offset.z / size.z;

    if (y < 0.8f) {
        if (z < 0.8f) {
            const int row = z < 0.2f ? 0 : z < 0.4f ? 1 : z < 0.6f ? 2 : 3;
            return row * 2 + (x > 0.5f ? 1 : 0);
        }
        return x < 0.33f ? 8 : x < 0.66f ? 9 : 10;
    }
    if (z < 0.4f) {
        return 11;
    }
    if (z < 0.6f) {
        return x < 0.33f ? 12 : x < 0.66f ? 13 : 14;
    }
    return 15;
}

/** Plays the events of a collision, with all that is known about it. */
static void PlayCollisionEvents(evtPlayerLayout* player, const fragInstLayout* inst, const fragCollision* collision,
                                const float* oldHealth, const float* health) {
    const uint32_t address = AddressOf(inst);
    phAny_SetVector(evtPlayer_GetParameter(player, g_hitPositionEventParameter), &collision->m_position);
    phAny_SetVector(evtPlayer_GetParameter(player, g_hitNormalEventParameter), &collision->m_normal);
    phAny_SetVector(evtPlayer_GetParameter(player, g_hitVelocityEventParameter), &collision->m_velocity);
    phAny_SetFloat(evtPlayer_GetParameter(player, g_hitSpeedEventParameter), &collision->m_speed);
    phAny_SetFloat(evtPlayer_GetParameter(player, g_hitDamageEventParameter), &collision->m_damage);
    phAny_SetFloat(evtPlayer_GetParameter(player, g_hitOldHealthEventParameter), oldHealth);
    phAny_SetFloat(evtPlayer_GetParameter(player, g_hitHealthEventParameter), health);
    phAny_SetFragInst(evtPlayer_GetParameter(player, g_hitInstEventParameter), &address);
    phAny_SetInt(evtPlayer_GetParameter(player, g_hitPartEventParameter), &collision->m_part);
    phAny_SetInt(evtPlayer_GetParameter(player, g_hitElementEventParameter), &collision->m_element);
    phAny_SetInst(evtPlayer_GetParameter(player, g_hitOtherInstEventParameter), &collision->m_pOtherInst);
    phAny_SetInt(evtPlayer_GetParameter(player, g_hitOtherPartEventParameter), &collision->m_otherPart);
    phAny_SetInt(evtPlayer_GetParameter(player, g_hitOtherElementEventParameter), &collision->m_otherElement);
    evtPlayer_PlayAtOnce(player);
}

/** Computes the mass again after a change of the parts, and tells the level about a new radius. */
static void UpdateMass(fragCacheEntry* entry, const fragTypeLayout* type) {
    const float oldRadius = phGuestPtr<const phBoundLayout>(entry->m_pBound)->m_radiusAboutCentroid;
    entry->SetMass(fragState::GetMass(entry, type, &entry->m_state));
    if (oldRadius != phGuestPtr<const phBoundLayout>(entry->m_pBound)->m_radiusAboutCentroid) {
        Level()->UpdateRadius(entry->Inst()->m_levelIndex, oldRadius);
    }
}

/** Damages the object as a whole. Returns the health that is left. */
static float DamageObject(fragInstLayout* inst, const fragTypeLayout* type, const fragTypeChildLayout* child,
                          float damage) {
    const float loss = damage / child->m_damageHealth;
    float least = 0.0f;
    if (child->m_pDamagedDrawable != 0) {
        if (inst->m_damageHealth > 0.0f && loss > inst->m_damageHealth) {
            phInst_SetArchetype(inst, phGuestPtr(type->m_pDamagedArchetype));
        }
        least = kBrokenHealth;
    }
    inst->m_damageHealth -= loss;
    if (inst->m_damageHealth < least) {
        inst->m_damageHealth = least;
    }
    return inst->m_damageHealth;
}

/** Damages one child. Returns the health that is left, of the region of the child if it has regions. */
static float DamageChild(const fragInstLayout* inst, fragCacheEntry* entry, const fragTypeLayout* type, int index,
                         const phVec4& position, float damage) {
    const fragTypeChildLayout* child = GetChild(type, index);
    float* healths = phGuestPtr<float>(entry->m_state.m_pDamageHealth);
    const float loss = damage / child->m_damageHealth;
    float least = 0.0f;
    if (child->m_pDamagedDrawable != 0) {
        if (healths[index] > 0.0f && loss > healths[index]) {
            const uint32_t bound = phGuestPtr<const fragDrawableLayout>(child->m_pDamagedDrawable)->m_pBound;
            phBoundComposite_SetBound(phGuestPtr<phBoundCompositeLayout>(entry->m_pBound), index,
                                      phGuestPtr<phBoundLayout>(bound));
            UpdateMass(entry, type);
        }
        least = kBrokenHealth;
    }
    if (GetGroup(type, 0)->m_firstChild == index && type->m_damageRegions > 1) {
        alignas(16) const phVec4 point = phToLocal(inst->m_matrix, position - inst->m_matrix.row[3]);
        index += fragType_GetDamageRegion(type, &point);
    }

    healths[index] -= loss;
    if (healths[index] < least) {
        if ((child->m_flags & fragTypeChildLayout::kDisappearsWhenDead) != 0) {
            phGuestPtr<uint32_t>(phGuestPtr<BitSetLayout>(entry->m_state.m_pMissingChildren)->m_pWords)[index / 32] |=
                1u << (index % 32);
            ReleaseBound(&phGuestPtr<uint32_t>(phGuestPtr<phBoundCompositeLayout>(entry->m_pBound)->m_pChildren)[index]);
            UpdateMass(entry, type);
        } else {
            healths[index] = least;
        }
    }
    return healths[index];
}

/**
 * fragInst::OnCollision @ 0x8211E3F0 (was pongCreatureInst_vfn_56) | size: 0x858 | slot 56
 *
 * Damages the child, or the object as a whole without a cache entry, and plays
 * the collision events of the child and of the object.
 */
void fragInstLayout::OnCollision(const fragCollision* collision) {
    const fragTypeLayout* type = GetType(this);
    fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    float damage = collision->m_damage;
    if (Tuning() != nullptr) {
        damage = Tuning()->m_damage * damage;
    }

    float oldHealth = 1.0f;
    float health = 1.0f;
    if (entry == nullptr) {
        const fragTypeChildLayout* child = type->m_pUnkChild != 0
                                               ? phGuestPtr<const fragTypeChildLayout>(type->m_pUnkChild)
                                               : GetChild(type, 0);
        if (child != nullptr) {
            oldHealth = health = m_damageHealth;
            if (damage > child->m_minDamageForce) {
                health = DamageObject(this, type, child, damage);
            }
        }
    } else {
        fragTypeChildLayout* child = const_cast<fragTypeChildLayout*>(GetChild(type, collision->m_part));
        oldHealth = health = phGuestPtr<const float>(entry->m_state.m_pDamageHealth)[collision->m_part];
        if (damage > child->m_minDamageForce) {
            health = DamageChild(this, entry, type, collision->m_part, collision->m_position, damage);
        }
        if (HasEvents(child->m_pCollisionEvents)) {
            PlayCollisionEvents(&child->m_collisionPlayer, this, collision, &oldHealth, &health);
        }
    }
    if (HasEvents(type->m_pCollisionEvents)) {
        PlayCollisionEvents(const_cast<evtPlayerLayout*>(&type->m_collisionPlayer), this, collision, &oldHealth,
                            &health);
    }
}

// ── Breaking ────────────────────────────────────────────────────────────────

/**
 * fragInst::WouldBreak @ 0x8211D760 (was pongCreatureInst_vfn_34) | size: 0x658 | slot 34
 *
 * First whether an object that is held in place gets loose, then which group has
 * the largest force relative to its strength.
 */
bool fragInstLayout::WouldBreak(const phVec4* impulses, float* outShare, fragBreak* outBreak) {
    if (PARAM_nofragbreak.IsSet()) {
        return false;
    }
    const fragTypeLayout* type = GetType(this);
    const float minMoveForce = type->m_minMoveForce;
    if (m_pCacheEntry == 0 && (type->m_flags & fragTypeLayout::kNeedsCacheEntry) == 0) {
        outBreak->m_group = kNoGroup;
        const phBoundLayout* bound = GetBound(this);
        float force = 0.0f;
        for (int i = 0; i < phBoundComposite_CountParts(bound); i++) {
            force += Length(impulses[i]);
        }
        if (Tuning() != nullptr) {
            force = Tuning()->m_objectForce * force;
        }
        if (minMoveForce >= 0.0f && force >= minMoveForce) {
            *outShare = minMoveForce / force;
            return true;
        }
        return false;
    }

    // To break it needs an entry, and at least one more for the parts.
    if (m_pCacheEntry == 0 && phGuestVCall<kPutIntoCache, uint32_t>(this) == 0) {
        return false;
    }
    fragCacheEntry* entry = phGuestPtr<fragCacheEntry>(m_pCacheEntry);
    const fragState* state = &entry->m_state;
    entry->m_lastFrame = Cache()->m_frame;
    if (!phGuestVCall<kLevelHasRoomFor, bool>(Level(), 1)) {
        return false;
    }
    if (Cache()->CountAvailable() < 1) {
        phGuestVCall<kNoCacheEntryWasFree>(this);
        return false;
    }

    const int groupCount = type->m_groupCount;
    if ((m_flags & kMovesFreely) == 0 && minMoveForce >= 0.0f) {
        memset(outBreak->m_groupForces, 0, groupCount * sizeof(float));
        const void* composite = rage_DynamicCast(GetBound(this), 0, g_phBoundTypeDescriptor, g_phBoundCompositeTypeDescriptor, 0);
        const int partCount = phBoundComposite_CountParts(composite);
        float total = 0.0f;
        float forceOnObject = 0.0f;
        for (int i = 0; i < partCount; i++) {
            const float force = Length(impulses[i]);
            total += force;
            const int child = phBoundComposite_ChildOfPart(composite, i);
            if (forceOnObject <= minMoveForce && !state->IsMissing(child)) {
                forceOnObject += GetForceOnObject(force, GetChild(type, child)->m_groupIndex, state, type);
            }
        }
        if (forceOnObject > minMoveForce) {
            outBreak->m_group = kNoGroup;
            *outShare = minMoveForce / total;
            return true;
        }
    }

    memset(outBreak->m_groupForces, 0, groupCount * 2 * sizeof(float));  // only the first half is used
    const bool canBreak = FieldAt<uint8_t>(g_creatureManager, 0x308) == 0;
    const void* composite = rage_DynamicCast(GetBound(this), 0, g_phBoundTypeDescriptor, g_phBoundCompositeTypeDescriptor, 0);
    const int partCount = phBoundComposite_CountParts(composite);
    float total = 0.0f;
    for (int i = 0; i < partCount; i++) {
        const uint8_t group = GetChild(type, phBoundComposite_ChildOfPart(composite, i))->m_groupIndex;
        if (IsGroupMissing(state, group) || !(GetGroup(type, group)->m_strength >= 0.0f)) {
            continue;
        }
        float force = Length(impulses[i]);
        if (fragTuning_IsSet()) {
            force = Tuning()->m_breakForce * force;
        }
        total += force;
        if (canBreak && force > 0.0f) {
            SpreadForce(force, outBreak->m_groupForces, state, group, 0, type);
        }
    }

    uint8_t weakest = kNoGroup;
    float largestRatio = 0.0f;
    for (int i = 0; i < groupCount; i++) {
        const float ratio = outBreak->m_groupForces[i] / GetGroup(type, i)->m_strength;
        if (ratio > 1.0f && ratio > largestRatio) {
            weakest = static_cast<uint8_t>(i);
            largestRatio = ratio;
        }
    }
    if (weakest == kNoGroup) {
        return false;
    }
    *outShare = GetGroup(type, weakest)->m_strength / total;
    outBreak->m_group = weakest;
    return true;
}

}  // namespace rage
