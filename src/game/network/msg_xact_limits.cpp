/**
 * msg_xact_limits.cpp — XACT: limits for the number of instances of cues and categories
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * See msg_xact.hpp for what this code is and where the names come from.
 */

#include "game/network/msg_xact_bank.hpp"

namespace xact {
namespace {

// GlobalSettings slots
constexpr uint32_t kSlotGetCategory       = 0x04;
constexpr uint32_t kSlotGetCategoryLimit  = 0x10;
constexpr uint32_t kSlotGetLimitBehavior  = 0x14;
constexpr uint32_t kSlotGetParentCategory = 0x18;

Cue* CueFromLink(ListNode* link) {
    return reinterpret_cast<Cue*>(reinterpret_cast<uint8_t*>(link) - offsetof(Cue, m_link));
}

/**
 * The cue that has to make room, among those which `matches` accepts and which do not fade out already.
 * Null when there is none. Expanded inline in the original.
 */
template <typename Predicate>
Cue* ChooseCueToReplace(Engine* engine, uint32_t behavior, Predicate matches) {
    Cue* chosen = nullptr;
    for (ListNode* link = engine->m_cues.m_pNext; link != &engine->m_cues; link = link->m_pNext) {
        Cue* const cue = CueFromLink(link);
        if (cue->m_fade.m_direction == Fade::kOut || !matches(cue)) {
            continue;
        }
        if (behavior == kLimitReplaceOldest) {
            return cue;
        }
        const Sound* const sound = cue->m_pSound;
        if (sound == nullptr) {
            continue;
        }
        if (chosen == nullptr ||
            (behavior == kLimitReplaceQuietest
                 ? sound->m_volume < chosen->m_pSound->m_volume
                 : sound->m_pData->m_priority > chosen->m_pSound->m_pData->m_priority)) {
            chosen = cue;
        }
    }
    return chosen;
}

}  // namespace

/** Engine::QueueCue @ 0x82449BD0 | size: 0x4C — the cue plays when DoWork finds that no limit is in the way. */
void Engine::QueueCue(Cue* cue) {
    cue->m_link.Unlink();
    cue->m_link.InsertBefore(&m_queuedCues);
}

/** GlobalSettings::IsCategoryWithin @ 0x8244C718 | size: 0x78 — whether `ancestor` is the category or one above it. */
bool GlobalSettings::IsCategoryWithin(uint16_t category, uint16_t ancestor) {
    while (category != kInvalidIndex) {
        if (category == ancestor) {
            return true;
        }
        category = CallSlot<uint16_t>(this, kSlotGetParentCategory, category);
    }
    return false;
}

/**
 * GlobalSettings::LimitCategoryInstances @ 0x8244D310 | size: 0x3E0
 *
 * Makes room for a sound in the first of its categories, from its own to the outermost, that is full. The sound
 * that has to go fades out while the new one fades in.
 */
LimitResult GlobalSettings::LimitCategoryInstances(Sound* sound) {
    EngineLock lock(m_pEngine);
    const auto getCategory = [&] {
        return CallSlot<const InstanceLimit*>(this, kSlotGetCategory, sound->m_pData->m_category);
    };
    const uint16_t fadeOutTime = getCategory()->m_fadeOutTime;
    const uint16_t fadeInTime = getCategory()->m_fadeInTime;
    const int32_t curve = getCategory()->Curve();

    for (uint16_t category = sound->m_pData->m_category; category != kInvalidIndex;
         category = CallSlot<uint16_t>(this, kSlotGetParentCategory, category)) {
        if (CallSlot<uint8_t>(this, kSlotGetCategoryLimit, category) == kUnlimited) {
            continue;
        }
        const int32_t count = m_pCategoryCounts[category];
        if (count < CallSlot<uint8_t>(this, kSlotGetCategoryLimit, category)) {
            continue;
        }

        const auto behavior = CallSlot<uint32_t>(this, kSlotGetLimitBehavior, category);
        if (behavior == kLimitFail) {
            return kLimitReject;
        }
        if (behavior == kLimitQueue) {
            m_pEngine->QueueCue(sound->m_pCue);
            return kLimitQueued;
        }
        if (behavior > kLimitReplaceLowestPriority) {
            return kLimitPass;
        }
        Cue* const replaced = ChooseCueToReplace(m_pEngine, behavior, [&](const Cue* cue) {
            return cue->m_pSound != nullptr && IsCategoryWithin(cue->m_pSound->m_pData->m_category, category);
        });
        if (replaced == nullptr) {
            continue;
        }
        if (behavior != kLimitReplaceOldest && replaced->m_pSound == sound) {
            return kLimitReject;
        }
        replaced->m_fade.Start(Fade::kOut, fadeOutTime, curve);
        sound->m_pCue->m_fade.Start(Fade::kIn, fadeInTime, curve);
        return kLimitPass;
    }
    return kLimitPass;
}

/**
 * GlobalSettings::LimitCueInstances @ 0x8244D6F0 | size: 0x34C
 * The same for the instances of one cue. The search compares only the index of the cue, not its sound bank.
 */
LimitResult GlobalSettings::LimitCueInstances(Cue* cue) {
    EngineLock lock(m_pEngine);
    const auto getLimit = [&] { return CallSlot<const InstanceLimit*>(cue, kSlotGetLimitData); };
    const uint16_t fadeOutTime = getLimit()->m_fadeOutTime;
    const int32_t curve = getLimit()->Curve();
    if (getLimit()->m_limit == kUnlimited) {
        return kLimitPass;
    }
    const int32_t count = cue->m_pBank->m_pInstanceCounts[cue->m_index];
    if (count < getLimit()->m_limit) {
        return kLimitPass;
    }

    const uint32_t behavior = getLimit()->Behavior();
    if (behavior == kLimitFail) {
        return kLimitReject;
    }
    if (behavior == kLimitQueue) {
        m_pEngine->QueueCue(cue);
        return kLimitQueued;
    }
    if (behavior > kLimitReplaceLowestPriority) {
        return kLimitPass;
    }
    Cue* const replaced = ChooseCueToReplace(m_pEngine, behavior,
                                             [&](const Cue* other) { return other->m_index == cue->m_index; });
    if (replaced == nullptr) {
        return kLimitPass;
    }
    if (behavior != kLimitReplaceOldest && replaced == cue) {
        return kLimitReject;
    }
    replaced->m_fade.Start(Fade::kOut, fadeOutTime, curve);
    CallSlot(cue, kSlotStartFadeIn);
    return kLimitPass;
}

/** GlobalSettings::CanStart @ 0x8244DA40 | size: 0x118 — whether a queued cue is within all limits now. */
bool GlobalSettings::CanStart(Cue* cue) {
    if (CallSlot<int32_t>(cue, kSlotHasInstanceLimit) != 0) {
        const int32_t count = cue->m_pBank->m_pInstanceCounts[cue->m_index];
        if (count >= CallSlot<const InstanceLimit*>(cue, kSlotGetLimitData)->m_limit) {
            return false;
        }
    }
    const Sound* const sound = cue->m_pSound;
    if (sound == nullptr) {
        return true;
    }
    for (uint16_t category = sound->m_pData->m_category; category != kInvalidIndex;
         category = CallSlot<uint16_t>(this, kSlotGetParentCategory, category)) {
        if (CallSlot<uint8_t>(this, kSlotGetCategoryLimit, category) == kUnlimited) {
            continue;
        }
        const int32_t count = m_pCategoryCounts[category];
        if (count >= CallSlot<uint8_t>(this, kSlotGetCategoryLimit, category)) {
            return false;
        }
    }
    return true;
}

}  // namespace xact
