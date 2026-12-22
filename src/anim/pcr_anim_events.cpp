/**
 * pcr_anim_events.cpp - events tied to frames of an animation clip
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "anim/pcr_anim_events.hpp"

#include "game/creature/creature_internal.hpp"
#include "game/creature/creature_slots.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "rage/animation/anim_frame.hpp"

#include <cstring>

struct atSingleton;

extern "C" void* atHashMap_Find(void* table, const void* key);   // @ 0x8234C208
extern "C" void atHashMap_Clear(void* table);                    // @ 0x8234C0E0
extern void atArray_Clear(void* tree);                           // @ 0x821A8070  destructor of XmlTree
extern "C" void* rage_Alloc(uint32_t byteCount);                     // @ 0x820DEC88 (was xe_EC88)  operator new
extern void* crAnimation_LoadByName(atSingleton* loader, const char* name, uint8_t cachedOnly);
extern void PostGameMessagef(int messageId, int targets, const char* format, ...);  // @ 0x8225E480 (was pg_E480)
extern void PostGameMessage(int messageId, int targets, int count, void* arguments);  // @ 0x8225E6E0 (was pg_E6E0_msg)

/** Finds the id of a message by name, 0 if there is none. Not decompiled. @ 0x8225EA68 */
extern uint16_t GetMessageIdFromName(const char* messageName);

extern atSingleton* lbl_82606328;  // @ 0x82606328  loader and cache of animations

namespace {

constexpr float kSecondsPerFrame = 0.03333333507180214f;  // @ 0x82079BB8

/**
 * Field type of an int array (vtable @ 0x82028D4C). The original keeps the
 * object in a function-local static @ 0x8271B0D0, destroyed at exit.
 */
void* s_intArrayFieldType = reinterpret_cast<void*>(static_cast<uintptr_t>(0x82028D4C));

/** Message target mask with only this player's bit set. */
int PlayerMask(const pcrAnimObserver* observer) {
    return static_cast<uint8_t>(1u << observer->m_playerIndex);
}

}  // namespace

// ── pcrAnimEvent ────────────────────────────────────────────────────────────

/** pcrAnimEvent::~pcrAnimEvent @ 0x820DE640 | size: 0x50 (body 0x820DE690, size 0x64) */
pcrAnimEvent::~pcrAnimEvent() {
    if (m_phaseCapacity != 0) {
        rage_free(m_phases);
    }
    if (m_frameCapacity != 0) {
        rage_free(m_frames);
    }
}

/** pcrAnimEvent::IsType @ 0x820DE7D8 | size: 0x48 */
bool pcrAnimEvent::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeAnimEvent);
}

/** pcrAnimEvent::RegisterFields @ 0x820DE820 | size: 0x88 */
void pcrAnimEvent::RegisterFields() {
    RegisterSerializedField(this, "Frames", &m_frames, &s_intArrayFieldType, 0);
}

/**
 * pcrAnimEvent::FireIfPassed @ 0x820DE6F8 | size: 0xE0
 *
 * When a loop wraps around, the player sets the previous phase to 0, so
 * events in the last part of the clip are not fired by that update.
 */
bool pcrAnimEvent::FireIfPassed(pcrAnimObserver* observer, float previousPhase, float phase) {
    const float end = ((previousPhase > phase) ? 1.0f : 0.0f) + phase;
    for (int i = 0; i < m_phaseCount; ++i) {
        const float key = m_phases[i];
        if (previousPhase != end && key >= previousPhase && key <= phase) {
            Fire(observer);
            return true;
        }
    }
    return false;
}

// ── Foot sounds ─────────────────────────────────────────────────────────────

/** pcrAnimEventFootAud::~pcrAnimEventFootAud @ 0x820EBD48 | size: 0x5C */
pcrAnimEventFootAud::~pcrAnimEventFootAud() = default;

/** pcrAnimEventFootAud::IsType @ 0x820EBBD8 | size: 0x58 */
bool pcrAnimEventFootAud::IsType(uint32_t typeId) const {
    return typeId == kTypeAnimEventFootAud || pcrAnimEvent::IsType(typeId);
}

/** pcrAnimEventFootAud::RegisterFields @ 0x820EBC30 | size: 0x4C */
void pcrAnimEventFootAud::RegisterFields() {
    pcrAnimEvent::RegisterFields();
    RegisterSerializedField(this, "Volume", &m_volume, &g_floatFieldType, 0);
}

/**
 * pcrAnimEventFootAud::Fire @ 0x820EBC80 | size: 0xC4
 *
 * Sends two values of the mover and the volume. Both mover values change sign
 * for a player on the other side of the table.
 */
void pcrAnimEventFootAud::Fire(pcrAnimObserver* observer) {
    const pongMover* mover = observer->m_creature->m_mover;
    const CreatureSlots* slots = static_cast<const CreatureSlots*>(g_pGameData);
    const float side = slots->m_courtSide[mover->m_creature->m_playerIndex] ? 1.0f : -1.0f;

    PostGameMessagef(GetMessageId(), PlayerMask(observer), "ffff", side * mover->m_inputZ, 0.0f,
                     side * mover->m_inputX, m_volume);
}

/** pcrAnimEventFootContact::GetTypeName @ 0x820DEAD8 | size: 0xC */
const char* pcrAnimEventFootContact::GetTypeName() const {
    return "pcrAnimEventFootContact";
}

/** pcrAnimEventFootContact::GetMessageId @ 0x820EBDA8 | size: 0x8 */
int pcrAnimEventFootContact::GetMessageId() const {
    return 0x180E;
}

/** pcrAnimEventFootScuff::GetTypeName @ 0x820DEAE8 | size: 0xC */
const char* pcrAnimEventFootScuff::GetTypeName() const {
    return "pcrAnimEventFootScuff";
}

/** pcrAnimEventFootScuff::GetMessageId @ 0x820EBDB0 | size: 0x8 */
int pcrAnimEventFootScuff::GetMessageId() const {
    return 0x1811;
}

/** pcrAnimEventFootStep::GetTypeName @ 0x820DEAF8 | size: 0xC */
const char* pcrAnimEventFootStep::GetTypeName() const {
    return "pcrAnimEventFootStep";
}

/** pcrAnimEventFootStep::GetMessageId @ 0x820EBDB8 | size: 0x8 */
int pcrAnimEventFootStep::GetMessageId() const {
    return 0x180F;
}

/** pcrAnimEventFootStomp::GetTypeName @ 0x820DEB08 | size: 0xC */
const char* pcrAnimEventFootStomp::GetTypeName() const {
    return "pcrAnimEventFootStomp";
}

/** pcrAnimEventFootStomp::GetMessageId @ 0x820EBDC0 | size: 0x8 */
int pcrAnimEventFootStomp::GetMessageId() const {
    return 0x1810;
}

// ── Messages ────────────────────────────────────────────────────────────────

/** pcrAnimEventMsg::~pcrAnimEventMsg @ 0x820EBDC8 | size: 0x68 */
pcrAnimEventMsg::~pcrAnimEventMsg() {
    rage_free(m_messageName);
}

/** pcrAnimEventMsg::PostLoadProperties @ 0x820EBED8 | size: 0x54 */
void pcrAnimEventMsg::PostLoadProperties() {
    xmlDataNode::PostLoadProperties();
    m_messageId = GetMessageIdFromName(m_messageName);
    if (m_messageId == 0) {
        nop_8240E6D0("Could not find message %s", m_messageName);
    }
}

/** pcrAnimEventMsg::IsType @ 0x820EBE30 | size: 0x58 */
bool pcrAnimEventMsg::IsType(uint32_t typeId) const {
    return typeId == kTypeAnimEventMsg || pcrAnimEvent::IsType(typeId);
}

/** pcrAnimEventMsg::RegisterFields @ 0x820EBE88 | size: 0x4C */
void pcrAnimEventMsg::RegisterFields() {
    pcrAnimEvent::RegisterFields();
    RegisterSerializedField(this, "MsgName", &m_messageName, &g_stringFieldType, 0);
}

/** pcrAnimEventMsg::GetTypeName @ 0x820DEB18 | size: 0xC */
const char* pcrAnimEventMsg::GetTypeName() const {
    return "pcrAnimEventMsg";
}

/** pcrAnimEventMsg::Fire @ 0x820EBF30 | size: 0x20 */
void pcrAnimEventMsg::Fire(pcrAnimObserver* observer) {
    if (m_messageId != 0) {
        Post(observer);
    }
}

/** pcrAnimEventMsg::Post @ 0x820EBF50 | size: 0x20 */
void pcrAnimEventMsg::Post(pcrAnimObserver* observer) {
    PostGameMessage(m_messageId, PlayerMask(observer), 0, nullptr);
}

/** pcrAnimEventMsg_s::~pcrAnimEventMsg_s @ 0x820EBF70 | size: 0x7C */
pcrAnimEventMsg_s::~pcrAnimEventMsg_s() {
    rage_free(m_payload);
}

/** pcrAnimEventMsg_s::IsType @ 0x820EBFF0 | size: 0x1C */
bool pcrAnimEventMsg_s::IsType(uint32_t typeId) const {
    return typeId == kTypeAnimEventMsgStr || pcrAnimEventMsg::IsType(typeId);
}

/** pcrAnimEventMsg_s::RegisterFields @ 0x820EC010 | size: 0x74 */
void pcrAnimEventMsg_s::RegisterFields() {
    pcrAnimEventMsg::RegisterFields();
    RegisterSerializedField(this, "PayloadStr", &m_payload, &g_stringFieldType, 0);
}

/** pcrAnimEventMsg_s::GetTypeName @ 0x820DEB28 | size: 0xC */
const char* pcrAnimEventMsg_s::GetTypeName() const {
    return "pcrAnimEventMsg_s";
}

/**
 * pcrAnimEventMsg_s::Post @ 0x820EC088 | size: 0x4C
 *
 * The string travels as 32-bit words, terminator included.
 */
void pcrAnimEventMsg_s::Post(pcrAnimObserver* observer) {
    const uint32_t wordCount = (static_cast<uint32_t>(strlen(m_payload)) + 4) / 4;
    PostGameMessage(m_messageId, PlayerMask(observer), static_cast<uint8_t>(wordCount), m_payload);
}

// ── pcrAnimObserved ─────────────────────────────────────────────────────────

/** pcrAnimObserved::~pcrAnimObserved @ 0x820CECA8 | size: 0x7C */
pcrAnimObserved::~pcrAnimObserved() {
    if (m_eventCapacity != 0) {
        rage_free(m_events);
    }
    rage_free(m_animName);
}

/** pcrAnimObserved::IsType @ 0x820CED38 | size: 0x48 */
bool pcrAnimObserved::IsType(uint32_t typeId) const {
    return IsTypeOrBase(typeId, kTypeAnimObserved);
}

/** pcrAnimObserved::RegisterFields @ 0x820CED80 | size: 0x64 */
void pcrAnimObserved::RegisterFields() {
    RegisterSerializedField(this, "AnimName", &m_animName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "Mutex", &m_isExclusive, &g_boolFieldType, 0);
}

/** pcrAnimObserved::GetTypeName @ 0x820CED28 | size: 0xC */
const char* pcrAnimObserved::GetTypeName() const {
    return "pcrAnimObserved";
}

/**
 * pcrAnimObserved::PostLoadChildren @ 0x820CEDE8 | size: 0x24C
 *
 * Collects the child events and turns their key frames into phases of the
 * clip. The clip must already be loaded.
 */
void pcrAnimObserved::PostLoadChildren() {
    AnimClip* clip = static_cast<AnimClip*>(crAnimation_LoadByName(lbl_82606328, m_animName, 1));
    if (clip == nullptr) {
        nop_8240E6D0("pcrAnimObserved - Can't find anim '%s'.", m_animName);
    }

    int eventCount = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (child->IsType(kTypeAnimEvent)) {
            ++eventCount;
        } else {
            nop_8240E6D0("Non-pcrAnimEvent child! (%s)", child->GetName());
        }
    }

    if (m_eventCapacity == 0) {
        m_eventCapacity = static_cast<uint16_t>(eventCount);
        m_events = eventCount
            ? static_cast<pcrAnimEvent**>(rage_Alloc(eventCount * sizeof(pcrAnimEvent*))) : nullptr;
    }
    m_eventCount = static_cast<uint16_t>(eventCount);

    int eventIndex = 0;
    for (xmlDataNode* child = m_pFirstChild; child != nullptr; child = child->m_pNextSibling) {
        if (!child->IsType(kTypeAnimEvent)) {
            continue;
        }
        pcrAnimEvent* event = static_cast<pcrAnimEvent*>(child);
        event->m_clip = clip;
        if (clip != nullptr) {
            rage_free(event->m_phases);
            event->m_phases = event->m_frameCount
                ? static_cast<float*>(rage_Alloc(event->m_frameCount * sizeof(float))) : nullptr;
            event->m_phaseCount = event->m_frameCount;
            event->m_phaseCapacity = event->m_frameCount;

            for (int i = 0; i < event->m_frameCount; ++i) {
                float phase = 0.0f;
                if (clip->m_duration > 0.0f) {
                    phase = static_cast<float>(event->m_frames[i]) * kSecondsPerFrame / clip->m_duration;
                }
                event->m_phases[i] = phase;
            }
        }
        m_events[eventIndex++] = event;
    }
}

// ── pcrAnimObserver ─────────────────────────────────────────────────────────

/** pcrAnimObserverHash::~pcrAnimObserverHash @ 0x820CF038 | size: 0x7C */
pcrAnimObserverHash::~pcrAnimObserverHash() {
    atArray_Clear(&m_tree);
    atHashMap_Clear(&m_observedByClip);
    rage_free(m_name);
}

/** pcrAnimObserver::~pcrAnimObserver @ 0x820CF3A8 | size: 0x78 */
pcrAnimObserver::~pcrAnimObserver() {
    if (m_fileCapacity != 0) {
        rage_free(m_files);
    }
}

/**
 * pcrAnimObserver::OnClipPlayed @ 0x820CF420 | size: 0x178
 *
 * All files are searched, unless an exclusive entry fires an event.
 */
void pcrAnimObserver::OnClipPlayed(const char* clipName, float previousPhase, float phase) {
    for (int fileIndex = 0; fileIndex < m_fileCount; ++fileIndex) {
        pcrAnimObserved* const* entry = static_cast<pcrAnimObserved* const*>(
            atHashMap_Find(&m_files[fileIndex]->m_observedByClip, clipName));
        if (entry == nullptr) {
            continue;
        }

        const pcrAnimObserved* observed = *entry;
        bool anyFired = false;
        for (int i = 0; i < observed->m_eventCount; ++i) {
            anyFired |= observed->m_events[i]->FireIfPassed(this, previousPhase, phase);
            if (anyFired && observed->m_isExclusive) {
                break;
            }
        }
        if (anyFired && observed->m_isExclusive) {
            return;
        }
    }
}
