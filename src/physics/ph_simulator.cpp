/**
 * ph_simulator.cpp — rage::phSimulator.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_field_access.hpp"
#include "ph_physics.hpp"

#include <string.h>

namespace rage {

extern "C" {
void rage_14F0(void* simulator);  // destructor body @ 0x822C14F0
extern "C" void rage_free(void* memory);
}

extern int phBoundComposite_CountParts(const void* bound);  // number of parts @ 0x8228E750

namespace {

const uint32_t kInvalidHandle = 0xFFFF;
const uint8_t kBoundTypeComposite = 9;
const int kMaxBreakableParts = 128;

typedef uint32_t (*HandleMethod)(void*);

uint32_t FirstActiveHandle(void* level) {
    return VirtualSlot<HandleMethod>(level, 15)(level);
}

uint32_t NextActiveHandle(void* level) {
    return VirtualSlot<HandleMethod>(level, 16)(level);
}

void* InstanceFromHandle(void* level, uint32_t handle) {
    typedef void* (*Method)(void*, uint32_t);
    return VirtualSlot<Method>(level, 4)(level, handle);
}

void AddImpulse(float* total, const float* impulse) {
    for (int i = 0; i < 4; i++) {
        total[i] += impulse[i];
    }
}

} // namespace

/** phSimulator::dtor @ 0x822C14A0 | size: 0x50  [vtable slot 0] — scalar deleting destructor */
phSimulator* phSimulator::dtor(uint32_t flags) {
    rage_14F0(this);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/**
 * phSimulator::scalarDtor @ 0x822C4C18 | size: 0x80  [vtable slot 1]
 *
 * Runs one simulation step: slots 3, 4 and 5 in order. Returns the result of
 * slot 3. The name is a wrong guess; the function is not a destructor.
 */
uint32_t phSimulator::scalarDtor(float timeStep) {
    typedef uint32_t (*TimedMethod)(phSimulator*, float);
    typedef void (*Method)(phSimulator*);

    const uint32_t result = VirtualSlot<TimedMethod>(this, 3)(this, timeStep);
    VirtualSlot<Method>(this, 4)(this);
    VirtualSlot<TimedMethod>(this, 5)(this, timeStep);
    return result;
}

/**
 * phSimulator::preStep @ 0x822C1D18 | size: 0x1E4  [vtable slot 3]
 *
 * First phase of a step over the active instances of the level. The optional
 * first pass runs slot 2 of each rigid sleep object and wakes it (slot 1) when
 * that returns false; the second updates the instances (slot 5) that have no
 * sleep object or whose sleep object is in state 1. Returns 1 when the step was
 * skipped.
 *
 * The object at +0x60 of an instance is taken to be its phSleep, from the way
 * its state at +4 is used.
 */
uint32_t phSimulator::preStep(float timeStep) {
    typedef void (*Method)(void*);
    typedef void (*TimedMethod)(void*, float);
    typedef uint8_t (*TimedQuery)(void*, float);
    typedef void (*HandleUpdate)(void*, uint32_t);

    VirtualSlot<Method>(m_pLevel, 17)(m_pLevel);
    if (m_unk0D != 0) {
        return 1;
    }

    if (m_unk0C != 0) {
        for (uint32_t handle = FirstActiveHandle(m_pLevel); handle != kInvalidHandle;
             handle = NextActiveHandle(m_pLevel)) {
            void* sleep = PointerAt(InstanceFromHandle(m_pLevel, handle), 0x60);
            if (sleep == nullptr) {
                continue;
            }
            const uint32_t state = FieldAt<uint32_t>(sleep, 4);
            if ((state == 0 || state == 2) && !VirtualSlot<TimedQuery>(sleep, 2)(sleep, timeStep)) {
                VirtualSlot<Method>(sleep, 1)(sleep);
            }
        }
    }

    for (uint32_t handle = FirstActiveHandle(m_pLevel); handle != kInvalidHandle;
         handle = NextActiveHandle(m_pLevel)) {
        void* inst = InstanceFromHandle(m_pLevel, handle);
        const void* sleep = PointerAt(inst, 0x60);
        if (sleep == nullptr || FieldAt<uint32_t>(sleep, 4) == 1) {
            VirtualSlot<TimedMethod>(inst, 5)(inst, timeStep);
        }
        VirtualSlot<HandleUpdate>(m_pLevel, 11)(m_pLevel, handle);
    }
    return 0;
}

/**
 * phSimulator_1CB0_p45 @ 0x822C1CB0 | size: 0x68
 *
 * Calls slot 5 of every instance in the simulator's own list.
 */
void phSimulator_1CB0_p45(phSimulator* simulator, float timeStep) {
    typedef void (*TimedMethod)(void*, float);
    for (int i = 0; i < simulator->m_instanceCount; i++) {
        void* inst = simulator->m_pInstances[i];
        VirtualSlot<TimedMethod>(inst, 5)(inst, timeStep);
    }
}

// =============================================================================
// Breaking
// =============================================================================

struct phBreakEvent {
    uint32_t m_unk00;
    uint32_t m_pImpacts;
    uint32_t m_pInst;
    uint32_t m_unk0C;
    uint32_t m_impactCount;
};

/**
 * phSimulator_4C98 @ 0x822C4C98 | size: 0x58
 *
 * Calls the functor with its own copy of the event.
 */
void phSimulator_4C98(void* functor, const phBreakEvent* event) {
    typedef void (*Callback)(void*, phBreakEvent*);
    phBreakEvent copy = *event;
    reinterpret_cast<Callback>(PointerAt(functor, 0xC))(functor, &copy);
}

/** phSimulator_44E8_h @ 0x822944E8 | size: 0x2C — instance A of the last impact */
uint32_t phSimulator_44E8_h(const phImpactList* impacts) {
    if (impacts->m_pInstA != 0) {
        return impacts->m_pInstA;
    }
    return impacts->m_impacts[static_cast<int32_t>(impacts->m_count) - 1].m_pInstA;
}

/** phSimulator_4518_h @ 0x82294518 | size: 0x2C — instance B of the last impact */
uint32_t phSimulator_4518_h(const phImpactList* impacts) {
    if (impacts->m_pInstB != 0) {
        return impacts->m_pInstB;
    }
    return impacts->m_impacts[static_cast<int32_t>(impacts->m_count) - 1].m_pInstB;
}

/**
 * phSimulator::vfn_2 @ 0x822C4228 | size: 0xE0  [vtable slot 2]
 *
 * Reports the list to the callback at +0x70, once for each of the two
 * instances that the list names explicitly.
 */
void phSimulator::vfn_2(const phImpactList* impacts) {
    const uint32_t instances[2] = {impacts->m_pInstA, impacts->m_pInstB};
    for (uint32_t inst : instances) {
        if (inst != 0) {
            const phBreakEvent event = {0, AddressOf(impacts), inst, 0, impacts->m_count};
            phSimulator_4C98(m_breakCallback, &event);
        }
    }
}

/**
 * phSimulator::FindWeakestInst @ 0x822C3800 | size: 0x1E8
 *
 * Sums the impulses on every part of each instance and asks the instance
 * (slot 34) how close it is to breaking. Returns the instance with the lowest
 * score below 1, or null, and stores that score. The two pair pointers are
 * swapped every time a new minimum is found.
 */
phInst* phSimulator::FindWeakestInst(const phImpactList* impacts, phInst** instances, int32_t instanceCount,
                                     float* outScore, uint32_t /*unused*/, uint32_t* pairA, uint32_t* pairB) {
    typedef uint8_t (*BreakScoreMethod)(phInst*, const float (*)[4], float*, uint32_t);

    phInst* weakest = nullptr;
    *outScore = 1.0f;

    for (int32_t i = 0; i < instanceCount; i++) {
        phInst* inst = instances[i];

        // The original logs when a composite has more parts than fit.
        int partCount = 1;
        void* bound = PointerAt(PointerAt(inst, 4), 0xC);
        if (FieldAt<uint8_t>(bound, 4) == kBoundTypeComposite) {
            partCount = phBoundComposite_CountParts(bound);
            if (partCount > kMaxBreakableParts) {
                partCount = kMaxBreakableParts;
            }
        }

        alignas(16) float partImpulses[kMaxBreakableParts][4];
        memset(partImpulses, 0, sizeof(partImpulses[0]) * (partCount > 1 ? partCount : 1));

        const uint32_t instAddress = AddressOf(inst);
        for (int32_t j = 0; j < static_cast<int32_t>(impacts->m_count); j++) {
            const phImpact& impact = impacts->m_impacts[j];
            int32_t part;
            if (impact.m_pInstA == instAddress) {
                part = impact.m_partA;
            } else if (impact.m_pInstB == instAddress) {
                part = impact.m_partB;
            } else {
                continue;
            }
            if (part >= 0 && part < partCount) {
                AddImpulse(partImpulses[part], impact.m_impulse);
            }
        }

        float score;
        if (VirtualSlot<BreakScoreMethod>(inst, 34)(inst, partImpulses, &score, *pairB) && score < *outScore) {
            *outScore = score;
            const uint32_t previousB = *pairB;
            *pairB = *pairA;
            *pairA = previousB;
            weakest = inst;
        }
    }
    return weakest;
}

} // namespace rage
