/**
 * aud_control_group.cpp — Existing rage audio implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "rage_audio.hpp"
#include "game/pong_strings.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

// Dependencies used by this implementation group.

namespace rage {

extern const char g_audControlGroupTypeName_short[];

extern const char g_audControlGroupTypeName[];

extern void rage_free(void* ptr);

} // namespace rage

extern "C" {
extern uint8_t g_audMasterMuteFlag;

extern const float g_audGroupVolumeCeiling;

extern void* g_audCtrlMgrControlListHead;

void* datParser_AppendChildGroup(void* parser, void* parent) __asm__("pongHairData_7AD0_g");

void datParser_RegisterRecord(void* parser, int32_t valueKind, const char* name, void* fieldAddr, int32_t enableFlag,
                              int32_t unused, int32_t zero) __asm__("pongHairData_7B60_g");
}

namespace rage {

extern const char g_str_audControlGroup_field14[];

extern const char g_str_audControlGroup_field1C[];

extern const char g_str_audControlGroup_field20[];

extern const char g_str_audControlGroup_field24[];

extern const char g_str_audControlGroup_field2C[];

extern const char g_str_audControlGroup_field2D[];

extern const char g_str_audControlGroup_field2E[];

extern "C" {
void audControlGroup_Finalize(void* self) __asm__("rage_7630");

void audControlGroup_ApplyDirtyFlags(void* group, uint32_t flags) __asm__("audVoiceStream_2758_g");
}

static void audControlGroup_DestroyBody(void* self);

// ═════════════════════════════════════════════════════════════════════════════
// Batch 4 — audControlGroup accessors, audVoiceSfx/audVoiceStream pause and
//           state query functions (8-32B each)
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// rage::audControlGroup — Group-level audio control accessors
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audControlGroup::GetVolume @ 0x82162528 | size: 0x8
 * Returns the group volume at field offset +0x1C (28).
 */
float audControlGroup::GetVolume() {
    float value;
    std::memcpy(&value, reinterpret_cast<const char*>(this) + 28, sizeof(float));
    return value;
}

/**
 * audControlGroup::GetPitch @ 0x82162530 | size: 0x8
 * Returns the group pitch at field offset +0x24 (36).
 */
float audControlGroup::GetPitch() {
    float value;
    std::memcpy(&value, reinterpret_cast<const char*>(this) + 36, sizeof(float));
    return value;
}

/**
 * audControlGroup::GetTypeNameA @ 0x82162538 | size: 0xC
 * Returns a pointer to a static type name string (g_audControlGroupTypeName_short).
 */
const char* audControlGroup::GetTypeNameA() {
    return g_audControlGroupTypeName_short;
}

/**
 * audControlGroup::GetTypeNameB @ 0x82162548 | size: 0xC
 * Returns a pointer to a static type name string (g_audControlGroupTypeName).
 */
const char* audControlGroup::GetTypeNameB() {
    return g_audControlGroupTypeName;
}

// ═════════════════════════════════════════════════════════════════════════════
// audControlGroup — Effective-Volume Getter
// ═════════════════════════════════════════════════════════════════════════════

// @ 0x82162888 | size: 0x3C
// audControlGroup::GetEffectiveVolume (vfn_8) — returns the base group volume
// at +0x14 unless the master-mute flag is clear AND both of the per-group
// enable bytes at +0x2C / +0x30 are non-zero, in which case the .rdata
// "full-gain" ceiling at 0x8202D110 is returned instead (i.e. the group is
// locked to maximum while both enable lanes are active and the mute is off).
float audControlGroup::GetEffectiveVolume() {
    const uint8_t* self = reinterpret_cast<const uint8_t*>(this);

    float base;
    std::memcpy(&base, self + 0x14, sizeof(base));

    if (g_audMasterMuteFlag != 0) {
        return base;
    }
    if (self[0x30] == 0) {
        return base;
    }
    if (self[0x2C] == 0) {
        return base;
    }
    return g_audGroupVolumeCeiling;
}

// Note: scalar-deleting variant (`operator delete`-style) is dispatched via
// vtable slot 1 (ScalarDtor) which is already lifted further up in this
// file — it runs the state machine, then when called from delete-expression
// context rage_free'd the object through the same `util_1568` epilogue.

// ═════════════════════════════════════════════════════════════════════════════
// audControlGroup — Update + Parameter-Loading
// ═════════════════════════════════════════════════════════════════════════════

// @ 0x82162AD0 | size: 0x74
// audControlGroup::UpdateAllControls (vfn_3) — walks every audControl node
// threaded off g_audCtrlMgrControlListHead (next-ptr at +60, child-parser at
// +56), allocates a matching datParser child group via datParser_AppendChildGroup,
// then dispatches slot 12 on the control (LoadParameters) so each control can
// register its own tunable fields against the new parser record.
//
// Parameter flow matches camViewCS::RegisterParamHooks and fxTrailData::vfn_3:
// the incoming `parserState` pointer is the RAGE tunable-parameter host, and
// each control's LoadParameters writes its fields through datParser_RegisterRecord.
void audControlGroup::UpdateAllControls(void* parserState) {
    uint8_t* control = reinterpret_cast<uint8_t*>(g_audCtrlMgrControlListHead);

    while (control != nullptr) {
        void* childParser = *reinterpret_cast<void**>(control + 56);
        void* record = datParser_AppendChildGroup(parserState, childParser);

        // slot 12 on the control (LoadParameters) — each subclass routes its
        // own tunable fields into the record we just allocated.
        void** ctrlVtbl = *reinterpret_cast<void***>(control);
        using LoadParamsFn = void (*)(void*, void*);
        reinterpret_cast<LoadParamsFn>(ctrlVtbl[12])(control, record);

        control = *reinterpret_cast<uint8_t**>(control + 60);
    }
}

// @ 0x820357D4 — bool/byte field at +46

// @ 0x821629B8 | size: 0x114
// audControlGroup::LoadParameters (vfn_12) — registers the group's seven
// tunable scalars against the incoming datParser record so editor/ini code
// can round-trip them.  The +0 value-kind column matches datParser's type
// enum: 6 = float, 1 = byte/bool.  Offsets map to the group struct:
//    +20 m_volume, +28 m_pitch, +32 m_pan, +36 m_rolloff,
//    +44/+45/+46 three enable/mute bytes.
void audControlGroup::LoadParameters(void* parserRecord) {
    uint8_t* self = reinterpret_cast<uint8_t*>(this);
    constexpr int32_t kKindFloat = 6;
    constexpr int32_t kKindByte = 1;

    datParser_RegisterRecord(parserRecord, kKindFloat, g_str_audControlGroup_field14, self + 20, 1, 0, 0);
    datParser_RegisterRecord(parserRecord, kKindFloat, g_str_audControlGroup_field1C, self + 28, 1, 0, 0);
    datParser_RegisterRecord(parserRecord, kKindFloat, g_str_audControlGroup_field20, self + 32, 1, 0, 0);
    datParser_RegisterRecord(parserRecord, kKindFloat, g_str_audControlGroup_field24, self + 36, 1, 0, 0);
    datParser_RegisterRecord(parserRecord, kKindByte, g_str_audControlGroup_field2C, self + 44, 1, 0, 0);
    datParser_RegisterRecord(parserRecord, kKindByte, g_str_audControlGroup_field2D, self + 45, 1, 0, 0);
    datParser_RegisterRecord(parserRecord, kKindByte, g_str_audControlGroup_field2E, self + 46, 1, 0, 0);
}

// ─────────────────────────────────────────────────────────────────────────────
// audControlGroup destructor body  @ 0x82162688 | size: 0x7C
//
// Sets vtable to audControlGroup base, frees the group's name string (+56),
// walks the global singly-linked list (head at g_audCtrlMgrControlListHead,
// next at +60) to find and unlink this node, then calls the finalize helper.
// ─────────────────────────────────────────────────────────────────────────────
static void audControlGroup_DestroyBody(void* self) // @ 0x82162688
{
    uint8_t* raw = static_cast<uint8_t*>(self);

    // Free name string at +56
    void* nameStr = *reinterpret_cast<void**>(raw + 56);
    rage_free(nameStr);

    // Walk singly-linked list to find and unlink self
    void** ppLink = &g_audCtrlMgrControlListHead;
    void* current = *ppLink;

    while (current != nullptr) {
        if (current == self) {
            // Unlink: predecessor's next = self's next
            *ppLink = *reinterpret_cast<void**>(raw + 60);
            audControlGroup_Finalize(self);
            return;
        }
        uint8_t* currentBytes = static_cast<uint8_t*>(current);
        ppLink = reinterpret_cast<void**>(currentBytes + 60);
        current = *ppLink;
    }

    // Fallthrough: unlink and finalize regardless
    *ppLink = *reinterpret_cast<void**>(raw + 60);
    audControlGroup_Finalize(self);
}

// ─────────────────────────────────────────────────────────────────────────────
// audControlGroup::~audControlGroup  [vtable slot 0 @ 0x82162638]
// Scalar-deleting destructor. Calls body, then conditionally frees.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audControlGroup::~audControlGroup @ 0x82162638 | size: 0x50
 *
 * Virtual destructor. Frees name, unlinks from global list, finalizes.
 */
audControlGroup::~audControlGroup() {
    audControlGroup_DestroyBody(this);
}

// ─────────────────────────────────────────────────────────────────────────────
// audControlGroup::ProcessAllControls  [vtable slot 4 @ 0x821628C8]
// Iterates all control groups in the global linked list, clamps master volume
// to [0,1] when not paused, then marks volume/pitch/reverb/pan as dirty.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audControlGroup::ProcessAllControls @ 0x821628C8 | size: 0xF0
 *
 * Walks every audControlGroup in the global linked list.  For each group:
 * clamps the master volume to [0.0, 1.0] when unpaused, then signals dirty
 * flags for volume (1), pitch (4), reverb (8), position (16), and pan (2)
 * so the audio thread picks up the changes.
 */
void audControlGroup::ProcessAllControls() {
    uint8_t* node = static_cast<uint8_t*>(g_audCtrlMgrControlListHead);
    if (node == nullptr) {
        return;
    }

    while (node != nullptr) {
        bool muteActive = (g_audMasterMuteFlag != 0);

        // Load master volume at +20
        float masterVolume;
        std::memcpy(&masterVolume, node + 20, sizeof(float));

        if (!muteActive) {
            // Clamp volume to [0.0, 1.0]
            if (masterVolume < 0.0f) {
                masterVolume = 0.0f;
            } else if (masterVolume > 1.0f) {
                masterVolume = 1.0f;
            }
        }

        // Store clamped volume back
        std::memcpy(node + 20, &masterVolume, sizeof(float));

        // Mark volume dirty
        audControlGroup_ApplyDirtyFlags(node, 1);

        // Mark pitch dirty
        audControlGroup_ApplyDirtyFlags(node, 4);

        // Check reverb volume at +32: update if > 0.0 or NaN
        float reverbVolume;
        std::memcpy(&reverbVolume, node + 32, sizeof(float));
        if (reverbVolume > 0.0f || reverbVolume != reverbVolume) {
            audControlGroup_ApplyDirtyFlags(node, 8);
        }

        // Mark position dirty
        audControlGroup_ApplyDirtyFlags(node, 16);

        // Mark pan dirty
        audControlGroup_ApplyDirtyFlags(node, 2);

        // Advance to next node via +60
        void* nextPtr;
        std::memcpy(&nextPtr, node + 60, sizeof(void*));
        node = static_cast<uint8_t*>(nextPtr);
    }
}

} // namespace rage
