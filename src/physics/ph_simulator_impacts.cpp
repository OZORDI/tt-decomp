/**
 * ph_simulator_impacts.cpp — rage::phSimulator: impulses of the impacts between
 * two instances, reports to the instances, and breaking.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_physics.hpp"
#include "ph_spatial_math.hpp"

#include "game/ball/pong_ball_internal.hpp"

#include <math.h>
#include <string.h>

extern int phBoundComposite_CountParts(const void* bound);  // number of parts @ 0x8228E750

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};

const int kMaxBreakableParts = 128;
const int kMaxNewInstances = 64;
const float kMinApproachSpeed = 1.0e-4f;    // @ 0x8207A0C8, negative
const float kSamePositionDistanceSq = 1.0e-4f;  // @ 0x82079B18
const float kUnsolvedImpulse = 1.0e8f;      // @ 0x8207A050
const float kMinTangentSq = 1.0e-6f;        // @ 0x82079B10
const float kMinResponse = 1.0e-5f;         // @ 0x8202D18C

template <class... Args> uint32_t Invoke(const phFunctor& functor, Args... args) {
    typedef uint32_t (*Function)(const phFunctor*, Args...);
    return reinterpret_cast<Function>(static_cast<uintptr_t>(functor.m_pInvoke))(&functor, args...);
}

pongImpactList* AsPong(phImpactList* impacts) {
    return reinterpret_cast<pongImpactList*>(impacts);
}

int32_t CountImpacts(const phImpactList* impacts, bool contacts) {
    int32_t count = 0;
    for (int32_t i = 0; i < impacts->m_count; i++) {
        count += (impacts->m_impacts[i].m_isContact != 0) == contacts;
    }
    return count;
}

/** First impact after `index` that is not a contact, -1 if there is none. */
int32_t NextOpenImpact(const phImpactList* impacts, int32_t index) {
    for (index++; index < impacts->m_count; index++) {
        if (!impacts->m_impacts[index].m_isContact) {
            return index;
        }
    }
    return -1;
}

/** Whether the simulator still has to give the impact an impulse and it is about the instance. */
bool IsOpenImpactOf(const phImpact& impact, uint32_t instance) {
    return !impact.m_isContact && (impact.m_pInst[0] == instance || impact.m_pInst[1] == instance);
}

} // namespace

// ── Reports ──────────────────────────────────────────────────────────────────

// The default functions of the simulator's functors, and the functions that call
// them. phSimulator::Construct stores their addresses.

/** phInst_OnImpacts (pongXMVMovie_1B20_h) @ 0x822C1B20 | size: 0x10 — calls slot 24 */
void phInst_OnImpacts(void* instance, phImpactList* impacts, void* other) {
    phGuestVCall<24>(instance, impacts, other);
}

/** phImpulseReport::IsAtEnd @ 0x8211CF90 | size: 0x20 */
bool phImpulseReport::IsAtEnd() const {
    return m_index >= m_count;
}

/** phImpulseReport::GetOtherInst @ 0x8211CFB0 | size: 0x60 */
uint32_t phImpulseReport::GetOtherInst() const {
    const uint32_t* insts = m_ppContacts != 0 ? Contact()->m_pInst : Impact()->m_pInst;
    return m_pInst == insts[0] ? insts[1] : insts[0];
}

/** phImpulseReport::GetDepth @ 0x8211D010 | size: 0x38 */
float phImpulseReport::GetDepth() const {
    return m_ppContacts != 0 ? Contact()->m_depth : Impact()->m_depth;
}

/** phInst_OnImpulses (atSingleton_1B30_2h) @ 0x822C1B30 | size: 0x68 — calls slot 26 of the instance with a copy */
void phInst_OnImpulses(const phImpulseReport* event) {
    if (event->m_pInst != 0) {
        phImpulseReport copy = *event;
        phGuestVCall<26>(phGuestPtr(copy.m_pInst), &copy);
    }
}

/** phFunctor_InvokeOnImpacts (atSingleton_4CF0_w) @ 0x822C4CF0 | size: 0x1C */
void phFunctor_InvokeOnImpacts(const phFunctor* functor, void* instance, phImpactList* impacts, void* other) {
    typedef void (*Function)(void*, phImpactList*, void*);
    reinterpret_cast<Function>(static_cast<uintptr_t>(functor->m_pFunction))(instance, impacts, other);
}

/** phFunctor_InvokeOnImpulses (atSingleton_4D10_2h) @ 0x822C4D10 | size: 0x58 */
void phFunctor_InvokeOnImpulses(const phFunctor* functor, const phImpulseReport* event) {
    typedef void (*Function)(phImpulseReport*);
    phImpulseReport copy = *event;
    reinterpret_cast<Function>(static_cast<uintptr_t>(functor->m_pFunction))(&copy);
}

/** BreakFunctor_Invoke @ 0x822C4C98 (was phSimulator_4C98) | size: 0x58 — calls the functor with its own copy of the event */
void BreakFunctor_Invoke(void* functor, const phImpulseReport* event) {
    phImpulseReport copy = *event;
    Invoke(*static_cast<const phFunctor*>(functor), &copy);
}

/** phImpactList_GetInstA @ 0x822944E8 (was phSimulator_44E8_h) | size: 0x2C — instance A of the last impact */
uint32_t phImpactList_GetInstA(const phImpactList* impacts) {
    if (impacts->m_pInst[0] != 0) {
        return impacts->m_pInst[0];
    }
    return impacts->m_impacts[impacts->m_count - 1].m_pInst[0];
}

/** phImpactList_GetInstB @ 0x82294518 (was phSimulator_4518_h) | size: 0x2C — instance B of the last impact */
uint32_t phImpactList_GetInstB(const phImpactList* impacts) {
    if (impacts->m_pInst[1] != 0) {
        return impacts->m_pInst[1];
    }
    return impacts->m_impacts[impacts->m_count - 1].m_pInst[1];
}

/**
 * phSimulator::ReportImpulses @ 0x822C4228 | size: 0xE0 | slot 2
 *
 * Calls m_onImpulses for each of the two instances that the list names itself.
 */
void phSimulator::ReportImpulses(const phImpactList* impacts) {
    const uint32_t instances[2] = {impacts->m_pInst[0], impacts->m_pInst[1]};
    for (uint32_t inst : instances) {
        if (inst != 0) {
            const phImpulseReport event = {0, AddressOf(impacts), inst, 0, impacts->m_count};
            BreakFunctor_Invoke(&m_onImpulses, &event);
        }
    }
}

/**
 * phSimulator::ReportImpacts @ 0x822C40C0 | size: 0x168 | slot 7
 *
 * Calls m_onImpacts for both objects of the list. If the list does not name
 * them, for each pair of instances of the impacts, last to first; a pair that
 * repeats the one before is left out.
 */
void phSimulator::ReportImpacts(phImpactList* impacts) {
    if (impacts->m_pInst[0] != 0 && impacts->m_pInst[1] != 0) {
        const uint32_t instA = impacts->LastInst(0);
        const uint32_t instB = impacts->LastInst(1);
        Invoke(m_onImpacts, phGuestPtr(instA), impacts, phGuestPtr(instB));
        Invoke(m_onImpacts, phGuestPtr(instB), impacts, phGuestPtr(instA));
        return;
    }

    uint32_t previousA = 0;
    uint32_t previousB = 0;
    for (int32_t i = impacts->m_count - 1; i >= 0; i--) {
        const uint32_t instA = impacts->m_impacts[i].m_pInst[0];
        const uint32_t instB = impacts->m_impacts[i].m_pInst[1];
        if (instA != previousA || instB != previousB) {
            Invoke(m_onImpacts, phGuestPtr(instA), impacts, phGuestPtr(instB));
            Invoke(m_onImpacts, phGuestPtr(instB), impacts, phGuestPtr(instA));
            previousA = instA;
            previousB = instB;
        }
    }
}

/**
 * phSimulator::ProcessImpacts @ 0x822C3128 | size: 0x55C | slot 6
 *
 * Hands the impacts to the contact solver; those that it has no room for get
 * an impulse at once. Instances may break (slot 8).
 */
void phSimulator::ProcessImpacts(phImpactList* impacts) {
    const int32_t openCount = CountImpacts(impacts, false);
    if (openCount > 1) {
        SkipDuplicates(this, impacts, openCount);
    }
    AsPong(impacts)->ComputeMaterialsAndVelocities();

    const bool isAcceptedA = (Invoke(m_acceptImpacts, phGuestPtr(impacts->LastInst(0)), impacts) & 0xFF) != 0;
    const bool isAcceptedB = (Invoke(m_acceptImpacts, phGuestPtr(impacts->LastInst(1)), impacts) & 0xFF) != 0;
    if (!isAcceptedA || !isAcceptedB) {
        return;
    }
    phGuestVCall<7>(this, impacts);  // ReportImpacts

    int32_t remaining = CountImpacts(impacts, false);
    if (remaining > 1) {
        remaining = SkipDuplicates(this, impacts, remaining);
    }
    impacts->ComputePushes();

    bool isHit[2];
    for (int side = 0; side < 2; side++) {
        isHit[side] = phSimulator_HitInstance(this, impacts, phGuestPtr<pongPhysInst>(impacts->LastInst(side))) != nullptr;
    }
    bool canBreak[2];
    for (int side = 0; side < 2; side++) {
        canBreak[side] = impacts->m_pInst[side] != 0 &&
                         (phGuestVCall<8, uint32_t>(phGuestPtr(impacts->LastInst(side)), isHit[side] ? 1 : 0) & 0xFF) != 0;
    }

    int32_t index = -1;
    for (; remaining > 0; remaining--) {
        index = NextOpenImpact(impacts, index);
        phImpact* impact = &impacts->m_impacts[index];
        void* instB = phGuestPtr(phImpactList_GetInstB(impacts));
        void* instA = phGuestPtr(phImpactList_GetInstA(impacts));
        if (Contacts()->Add(instA, instB, impact, 0) != nullptr) {
            impact->m_isContact = 1;
            impact->m_impulse = kZero;
            impact->m_push[0] = kZero;
            impact->m_push[1] = kZero;
        } else {
            ComputeImpulse(this, impacts, index, 1.0f);
        }
    }

    // sic: impulses are applied only if at least one impact became a contact.
    if (CountImpacts(impacts, true) == 0) {
        return;
    }

    uint32_t breaking[2] = {0, 0};
    if (canBreak[0] || canBreak[1]) {
        uint32_t instances[2];
        int32_t count = 0;
        for (int side = 0; side < 2; side++) {
            if (canBreak[side]) {
                breaking[side] = impacts->LastInst(side);
                instances[count++] = breaking[side];
                impacts->m_pInst[side] = 0;
                impacts->m_pCollider[side] = 0;
            }
        }
        SolveBreaking(impacts, instances, count, nullptr);
    }

    phGuestVCall<2>(this, impacts);  // ReportImpulses
    for (uint32_t instance : breaking) {
        if (instance != 0) {
            const phImpulseReport event = {0, AddressOf(impacts), instance, 0, impacts->m_count};
            BreakFunctor_Invoke(&m_onImpulses, &event);
        }
    }
    impacts->Apply(0, 0, 0, false);
}

// ── Impulses ─────────────────────────────────────────────────────────────────

/**
 * phSimulator::SkipDuplicates (phSimulator_3FA8_wrh) @ 0x822C3FA8 | size: 0x118
 *
 * Of impacts at nearly the same position on one of the objects, keeps the
 * first. Returns how many of `openCount` are left. The first argument is not used.
 */
int32_t phSimulator::SkipDuplicates(void* /*unused*/, phImpactList* impacts, int32_t openCount) {
    int32_t skipped = 0;
    for (int32_t i = 0; i < impacts->m_count - 1; i++) {
        const phImpact& kept = impacts->m_impacts[i];
        if (kept.m_isContact) {
            continue;
        }
        for (int32_t j = i + 1; j < impacts->m_count; j++) {
            phImpact& other = impacts->m_impacts[j];
            if (other.m_isContact) {
                continue;
            }
            alignas(16) const phVec4 differenceA = kept.m_position[0] - other.m_position[0];
            alignas(16) const phVec4 differenceB = kept.m_position[1] - other.m_position[1];
            if (phDot3(differenceA, differenceA) < kSamePositionDistanceSq ||
                phDot3(differenceB, differenceB) < kSamePositionDistanceSq) {
                skipped++;
                other.m_isContact = 1;
                other.m_impulse = kZero;
            }
        }
    }
    return openCount - skipped;
}

/**
 * ImpactFriction_Solve @ 0x822C3E90 | size: 0x118
 *
 * Impulse in the direction normal + friction * tangent / |tangent| that stops
 * the approach along the normal. Zero, and false, if the objects do not react
 * to it. `response` is the change of the relative velocity per impulse.
 */
bool ImpactFriction_Solve(const phVec4* tangent, float tangentSq, const phVec4* relativeVelocity, const phVec4* normal,
                          float friction, const phMat44* response, phVec4* impulse) {
    alignas(16) phVec4 direction = *normal;
    if (tangentSq > kMinTangentSq) {
        direction = *tangent * (1.0f / sqrtf(tangentSq) * friction) + direction;
    }
    const float change = phDot3(phToWorld(*response, direction), *normal);
    if (!(fabsf(change) >= kMinResponse)) {
        *impulse = kZero;
        return false;
    }
    *impulse = direction * -(phDot3(*relativeVelocity, *normal) / change);
    return true;
}

/**
 * phSimulator::ComputeImpulse (phSimulator_3C58) @ 0x822C3C58 | size: 0x238
 *
 * The impulse that stops the relative velocity at an impact, within the
 * friction, times 1 + restitution. The first and last argument are not used.
 */
void phSimulator::ComputeImpulse(void* /*unused*/, phImpactList* impacts, int32_t index, float /*scale*/) {
    phImpact* impact = &impacts->m_impacts[index];
    impact->m_isContact = 0;

    alignas(16) phMat44 response;
    alignas(16) phMat44 responseB;
    impacts->GetInvMassMatrix(impact, &response, true, 0);
    impacts->GetInvMassMatrix(impact, &responseB, false, 0);
    for (int i = 0; i < 3; i++) {
        response.row[i] = response.row[i] + responseB.row[i];
    }

    if (!(phDot3(impact->m_relativeVelocity, impact->m_normal) < -kMinApproachSpeed)) {
        impact->m_impulse = kZero;
        return;
    }

    alignas(16) const phVec4 change = kZero - impact->m_relativeVelocity;
    alignas(16) phVec4 impulse;
    if (!phMatrix33_SolveRows(&response, &change, &impulse)) {
        impulse.x = kUnsolvedImpulse;
        impulse.y = kUnsolvedImpulse;
        impulse.z = kUnsolvedImpulse;
    }

    const float normalPart = phDot3(impulse, impact->m_normal);
    alignas(16) const phVec4 tangent = impulse - impact->m_normal * normalPart;
    const float tangentSq = phDot3(tangent, tangent);
    const float limit = normalPart * impact->m_friction;
    if (tangentSq > limit * limit) {
        ImpactFriction_Solve(&tangent, tangentSq, &impact->m_relativeVelocity, &impact->m_normal, impact->m_friction,
                             &response, &impulse);
    }
    impact->m_impulse = impulse * (impact->m_restitution + 1.0f);
}

/**
 * phSimulator::RecomputeImpulses (phSimulator_39E8_h) @ 0x822C39E8 | size: 0x198
 *
 * Impulses of the impacts of new instances. Several impacts of one instance
 * share the impulse equally.
 */
void phSimulator::RecomputeImpulses(phImpactList* impacts, const uint32_t* instances, int32_t instanceCount) {
    const int32_t impactCount = impacts->m_count;
    for (int32_t i = 0; i < instanceCount; i++) {
        const uint32_t instance = instances[i];
        int32_t computed = 0;
        for (int32_t j = 0; j < impactCount; j++) {
            if (IsOpenImpactOf(impacts->m_impacts[j], instance)) {
                AsPong(impacts)->ComputeRelativeVelocity(reinterpret_cast<pongImpact*>(&impacts->m_impacts[j]));
                ComputeImpulse(this, impacts, j, 1.0f);
                computed++;
            }
        }
        if (computed <= 1) {
            continue;
        }
        const float share = 1.0f / static_cast<float>(computed);
        for (int32_t j = 0; j < impactCount; j++) {
            if (IsOpenImpactOf(impacts->m_impacts[j], instance)) {
                impacts->m_impacts[j].m_impulse = impacts->m_impacts[j].m_impulse * share;
            }
        }
    }
    if (impacts->m_count > 0) {
        impacts->ComputePushes();
    }
}

// ── Breaking ─────────────────────────────────────────────────────────────────

/**
 * phSimulator::FindWeakestInst @ 0x822C3800 | size: 0x1E8
 *
 * Sums the impulses on every part of each instance and asks the instance
 * (slot 34) how close it is to breaking. Returns the instance with the lowest
 * score below 1, or null, and stores that score. An instance writes the parts
 * that would break to `scratchParts`, which becomes `bestParts` if it is the
 * weakest so far.
 */
phInst* phSimulator::FindWeakestInst(const phImpactList* impacts, const uint32_t* instances, int32_t instanceCount,
                                     float* outScore, uint32_t /*unused*/, uint32_t* bestParts, uint32_t* scratchParts) {
    phInst* weakest = nullptr;
    *outScore = 1.0f;

    for (int32_t i = 0; i < instanceCount; i++) {
        phInst* inst = phGuestPtr<phInst>(instances[i]);

        // The original logs when a composite has more parts than fit.
        int partCount = 1;
        void* bound = PointerAt(PointerAt(inst, 4), 0xC);
        if (FieldAt<uint8_t>(bound, 4) == PH_BOUND_COMPOSITE) {
            partCount = phBoundComposite_CountParts(bound);
            if (partCount > kMaxBreakableParts) {
                partCount = kMaxBreakableParts;
            }
        }

        alignas(16) phVec4 partImpulses[kMaxBreakableParts];
        memset(partImpulses, 0, sizeof(partImpulses[0]) * (partCount > 1 ? partCount : 1));

        const uint32_t instAddress = AddressOf(inst);
        for (int32_t j = 0; j < impacts->m_count; j++) {
            const phImpact& impact = impacts->m_impacts[j];
            int32_t part;
            if (impact.m_pInst[0] == instAddress) {
                part = impact.m_part[0];
            } else if (impact.m_pInst[1] == instAddress) {
                part = impact.m_part[1];
            } else {
                continue;
            }
            if (part >= 0 && part < partCount) {
                partImpulses[part] = partImpulses[part] + impact.m_impulse;
            }
        }

        float score;
        if ((phGuestVCall<34, uint32_t>(inst, partImpulses, &score, *scratchParts) & 0xFF) && score < *outScore) {
            *outScore = score;
            const uint32_t parts = *scratchParts;
            *scratchParts = *bestParts;
            *bestParts = parts;
            weakest = inst;
        }
    }
    return weakest;
}

/**
 * phSimulator::SolveBreaking (3688) @ 0x822C3688 | size: 0x178
 *
 * Breaks the weakest instance, if any breaks (slot 36): the part of the impulse
 * that it can bear is applied and the rest is computed again for the new
 * instances.
 *
 * The original also has code for a single impact instead of a list. It was
 * compiled for the null pointer that the only caller passes and is left out.
 */
void phSimulator::SolveBreaking(phImpactList* impacts, const uint32_t* instances, int32_t instanceCount,
                                phImpact* /*unused*/) {
    uint32_t partsA[kMaxBreakableParts];
    uint32_t partsB[kMaxBreakableParts];
    uint32_t bestParts = AddressOf(partsA);
    uint32_t scratchParts = AddressOf(partsB);
    float score;
    phInst* weakest = FindWeakestInst(impacts, instances, instanceCount, &score, 0, &bestParts, &scratchParts);
    if (weakest == nullptr) {
        return;
    }
    impacts->ApplyScaledImpulses(weakest, score);

    uint32_t newInstances[kMaxNewInstances];
    const int32_t newCount = phGuestVCall<36, int32_t>(weakest, impacts, instances, &instanceCount, newInstances, 0,
                                                       phGuestPtr(bestParts));
    RecomputeImpulses(impacts, newInstances, newCount);
}

} // namespace rage
