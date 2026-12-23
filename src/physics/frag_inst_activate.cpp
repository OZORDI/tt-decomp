/**
 * frag_inst_activate.cpp — a rage::fragInst gets a collider of its own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_cache.hpp"
#include "frag_type_child.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"

extern void*   g_creatureManager;  // @ 0x826063B8  the manager of breakable objects
extern uint8_t lbl_825D2CB8[];     // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t lbl_825D2D9C[];     // @ 0x825D2D9C  type descriptor of rage::fragInst

void* rlEvent_Init(void* object, int sourceOffset, void* sourceType, void* targetType,
                   int isReference);                             // @ 0x82430978  __RTDynamicCast
/** Sets the links of the articulated body from the pose of the instance. @ 0x8211FCD0 */
void fragInst_SetLinksFromPose(rage::fragInstLayout* inst);

namespace rage {

namespace {

constexpr uint32_t kManagerClock = 0x2F0;    // pointer to an object with the number of the frame at +8
constexpr uint32_t kCanMove = 1 << 1;        // in fragInstLayout::m_flags
constexpr uint8_t  kNeedsCacheEntry = 1 << 0;  // in fragTypeLayout::m_flags
constexpr int      kPutIntoCache = 43;       // virtual function of fragInst

// In fragCacheEntry
constexpr uint32_t kBody = 0x1E8;
constexpr uint32_t kCollider = 0x1EC;
constexpr uint32_t kRope = 0x200;
constexpr int      kRopeCanMove = 7;  // virtual function

/** The entry of an object that is hit now must not be given to another one in this frame. */
void KeepCacheEntry(uint32_t inst) {
    if (rlEvent_Init(phGuestPtr<void>(inst), 0, lbl_825D2CB8, lbl_825D2D9C, 0) == nullptr) {
        return;
    }
    const uint32_t entry = phGuestPtr<const fragInstLayout>(inst)->m_pCacheEntry;
    if (entry != 0) {
        phGuestPtr<fragCacheEntry>(entry)->m_lastFrame =
            FieldAt<uint32_t>(PointerAt(g_creatureManager, kManagerClock), 8);
    }
}

/** The other one of two instances. */
uint32_t OtherInst(const uint32_t (&insts)[2], uint32_t inst) {
    return insts[0] == inst ? insts[1] : insts[0];
}

/** Before an entry is searched for: keeps those of the objects that touch this one. */
void KeepCacheEntriesOfOthers(uint32_t inst, const phImpactList* impacts, const phImpact* impact,
                              const phContact* contacts) {
    if (contacts != nullptr) {
        for (const phContact* contact = contacts; contact != nullptr; contact = contact->Next()) {
            const bool isOfInst = contact->m_pInst[0] == inst || contact->m_pInst[1] == inst;
            KeepCacheEntry(isOfInst ? OtherInst(contact->m_pInst, inst) : 0);
        }
    } else if (impacts != nullptr) {
        const phImpact& last = impacts->m_impacts[impacts->m_count - 1];
        const uint32_t first = impacts->m_pInst[0] != 0 ? impacts->m_pInst[0] : last.m_pInst[0];
        if (first == inst) {
            KeepCacheEntry(impacts->m_pInst[1] != 0 ? impacts->m_pInst[1] : last.m_pInst[1]);
        } else {
            KeepCacheEntry(first);
        }
    } else if (impact != nullptr) {
        KeepCacheEntry(OtherInst(impact->m_pInst, inst));
    }
}

}  // namespace

/**
 * fragInst::PrepareForActivation @ 0x82120120 (was fragInst_vfn_30) | size: 0x2E8 [slot 30]
 *
 * Called before the instance starts to move, with what has hit it: at most one of the last three arguments is used.
 * Returns the instance, or null if it cannot move. An articulated object brings its own collider.
 */
fragInstLayout* fragInst_PrepareForActivation(fragInstLayout* inst, uint32_t* outCollider, const phImpactList* impacts,
                                              const phImpact* impact, const phContact* contacts) {
    const uint32_t type =
        inst->m_pTypeHolder != 0 ? FieldAt<uint32_t>(phGuestPtr<void>(inst->m_pTypeHolder), 0x18) : inst->m_pType;
    if ((inst->m_flags & kCanMove) == 0) {
        return nullptr;
    }
    if ((phGuestPtr<const fragTypeLayout>(type)->m_flags & kNeedsCacheEntry) == 0) {
        return inst;
    }

    if (inst->m_pCacheEntry == 0) {
        KeepCacheEntriesOfOthers(phGuestAddress(inst), impacts, impact, contacts);
        if (phGuestVCall<kPutIntoCache, uint32_t>(inst) == 0) {
            return nullptr;
        }
    }
    const void* const entry = phGuestPtr<void>(inst->m_pCacheEntry);
    void* const rope = PointerAt(entry, kRope);
    if (rope != nullptr && !phGuestVCall<kRopeCanMove, bool>(rope)) {
        return nullptr;
    }
    if (FieldAt<uint32_t>(entry, kBody) != 0) {
        pongPhysCollider* const collider = static_cast<pongPhysCollider*>(PointerAt(entry, kCollider));
        collider->m_pInstance = phGuestAddress(inst);
        collider->Reset();
        fragInst_SetLinksFromPose(inst);
    }
    if (outCollider != nullptr) {
        *outCollider = FieldAt<uint32_t>(entry, kCollider);
    }
    inst->m_flags |= kCanMove;
    return inst;
}

}  // namespace rage
