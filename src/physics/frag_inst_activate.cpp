/**
 * frag_inst_activate.cpp — a rage::fragInst gets a collider of its own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_cache_internal.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "ph_contact_groups.hpp"

extern uint8_t lbl_825D2CB8[];     // @ 0x825D2CB8  type descriptor of rage::phInst
extern uint8_t lbl_825D2D9C[];     // @ 0x825D2D9C  type descriptor of rage::fragInst

void* rage_DynamicCast(void* object, int sourceOffset, void* sourceType, void* targetType,
                       int isReference);                             // @ 0x82430978  __RTDynamicCast

namespace rage {

namespace {

constexpr int kPutIntoCache = 43;  // virtual function of fragInst
constexpr int kRopeCanMove = 7;    // of the rope

/** The entry of an object that is hit now must not be given to another one in this frame. */
void KeepCacheEntry(uint32_t inst) {
    if (rage_DynamicCast(phGuestPtr<void>(inst), 0, lbl_825D2CB8, lbl_825D2D9C, 0) == nullptr) {
        return;
    }
    const uint32_t entry = phGuestPtr<const fragInstLayout>(inst)->m_pCacheEntry;
    if (entry != 0) {
        phGuestPtr<fragCacheEntry>(entry)->m_lastFrame = Cache()->m_frame;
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
    if ((inst->m_flags & fragInstLayout::kMovesFreely) == 0) {
        return nullptr;
    }
    if ((GetType(inst)->m_flags & fragTypeLayout::kNeedsCacheEntry) == 0) {
        return inst;
    }

    if (inst->m_pCacheEntry == 0) {
        KeepCacheEntriesOfOthers(phGuestAddress(inst), impacts, impact, contacts);
        if (phGuestVCall<kPutIntoCache, uint32_t>(inst) == 0) {
            return nullptr;
        }
    }
    const fragState& state = phGuestPtr<const fragCacheEntry>(inst->m_pCacheEntry)->m_state;
    void* const rope = phGuestPtr<void>(state.m_pRope);
    if (rope != nullptr && !phGuestVCall<kRopeCanMove, bool>(rope)) {
        return nullptr;
    }
    if (state.m_pBody != 0) {
        phArticulatedCollider* const collider = phGuestPtr<phArticulatedCollider>(state.m_pCollider);
        collider->m_pInstance = phGuestAddress(inst);
        collider->ResetFromInstance();
        inst->SetLinksFromPose();
    }
    if (outCollider != nullptr) {
        *outCollider = state.m_pCollider;
    }
    inst->m_flags |= fragInstLayout::kMovesFreely;
    return inst;
}

}  // namespace rage
