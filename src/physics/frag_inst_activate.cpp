/**
 * frag_inst_activate.cpp — a rage::fragInst gets a collider of its own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "frag_cache_internal.hpp"
#include "game/ball/pong_ball_internal.hpp"
#include "ph_contact_groups.hpp"

namespace rage {

namespace {

constexpr int kRopeCanMove = 7;    // of the rope

/** The entry of an object that is hit now must not be given to another one in this frame. */
void KeepCacheEntry(uint32_t inst) {
    const auto* const breakable = dynamic_cast<const fragInst*>(phGuestPtr<phInst>(inst));
    const uint32_t entry = breakable != nullptr ? breakable->m_pCacheEntry : 0;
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
phInst* fragInst::PrepareForActivation(uint32_t* outCollider, const phImpactList* impacts, const phImpact* impact,
                                       const phContact* contacts) {
    if ((m_flags & kMovesFreely) == 0) {
        return nullptr;
    }
    if ((rage::GetType(this)->m_flags & fragTypeLayout::kNeedsCacheEntry) == 0) {
        return this;
    }

    if (m_pCacheEntry == 0) {
        KeepCacheEntriesOfOthers(phGuestAddress(this), impacts, impact, contacts);
        if (PutIntoCache() == nullptr) {
            return nullptr;
        }
    }
    const fragState& state = phGuestPtr<const fragCacheEntry>(m_pCacheEntry)->m_state;
    void* const rope = phGuestPtr<void>(state.m_pRope);
    if (rope != nullptr && !phGuestVCall<kRopeCanMove, bool>(rope)) {
        return nullptr;
    }
    if (state.m_pBody != 0) {
        phArticulatedCollider* const collider = phGuestPtr<phArticulatedCollider>(state.m_pCollider);
        collider->m_pInstance = phGuestAddress(this);
        collider->ResetFromInstance();
        SetLinksFromPose();
    }
    if (outCollider != nullptr) {
        *outCollider = state.m_pCollider;
    }
    m_flags |= kMovesFreely;
    return this;
}

/** fragInst::AcceptsImpacts (fragInst_vfn_22) @ 0x8211DDB8 | size: 0x3C | slot 22 */
bool fragInst::AcceptsImpacts(const phImpactList* /*impacts*/) {
    if (m_pCacheEntry != 0) {
        phGuestPtr<fragCacheEntry>(m_pCacheEntry)->m_lastFrame = Cache()->m_frame;
    }
    return true;
}

}  // namespace rage
