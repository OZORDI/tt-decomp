/**
 * ph_physics.cpp — small functions whose symbol-map names start with "ph_" and
 * that belong to no physics class: constructors of drawable, scene and audio
 * objects, relocation of loaded pointers, and path and string helpers.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The physics code itself is in ph_math, ph_collision, ph_simulator,
 * ph_archetype, ph_instances, ph_articulated_collider and the ph_bound and
 * ph_joint files.
 */

#include "ph_bound_layout.hpp"
#include "ph_field_access.hpp"
#include "ph_physics_internal.hpp"

extern void util_B8A0(void* drawable);  // rmcDrawable constructor @ 0x8225B8A0
extern bool fiAsciiTokenizer_2110_gen(void* first, void* second, void* third);  // @ 0x82292110
extern "C" void fiAsciiTokenizer_3310_g(void* memory);  // called by the exception destructor @ 0x82433310
void Matrix_FromAxisAngle(phMat44* matrix, float angle, const float* axis);  // @ 0x820C3DA0, ph_bound_misnamed.cpp

extern uint8_t* g_loop_obj_ptr;  // @ 0x825EAB30
extern void* lbl_82606564;       // @ 0x82606564

// =============================================================================
// Strings
// =============================================================================

/** rage_strchr @ 0x824321B0 | size: 0x3C — strchr */
extern "C" const char* rage_strchr(const char* text, int character) {
    const uint8_t wanted = static_cast<uint8_t>(character);
    for (; *text != '\0'; text++) {
        if (static_cast<uint8_t>(*text) == wanted) {
            return text;
        }
    }
    return character == 0 ? text : nullptr;
}

/**
 * phNormalizePath @ 0x820F0908 | size: 0x64
 * Copies a path of at most `size` bytes, in lower case and with forward slashes.
 */
void phNormalizePath(char* out, const char* path, int size) {
    for (int remaining = size - 1; remaining > 0 && *path != '\0'; remaining--) {
        char character = *path++;
        if (character >= 'A' && character <= 'Z') {
            character = static_cast<char>(character + ('a' - 'A'));
        } else if (character == '\\') {
            character = '/';
        }
        *out++ = character;
    }
    *out = '\0';
}

// =============================================================================
// Resource pointers
// =============================================================================

/**
 * ph_AdvanceSegmentedPtr @ 0x820C3870 | size: 0x38
 *
 * Relocates one pointer of an object that was loaded in place. The resource holds
 * the original base address (+0x4), a page size (+0x4C) and, from +0x8, what to
 * add to the pointers into each page. Null stays null.
 */
void ph_AdvanceSegmentedPtr(void* resource, void* pointer) {
    uint32_t& address = *static_cast<uint32_t*>(pointer);
    if (address == 0) {
        return;
    }
    const uint32_t page = (address - FieldAt<uint32_t>(resource, 0x4)) / FieldAt<uint32_t>(resource, 0x4C);
    address += (&FieldAt<uint32_t>(resource, 0x8))[page];
}

/** phAlignUp4 @ 0x820F9598 | size: 0xC */
uint32_t phAlignUp4(uint32_t value) {
    return (value + 3) & ~3u;
}

/** ph_GetSimulationContext @ 0x820F95A8 | size: 0x8 — returns the word at +0x94 */
void* ph_GetSimulationContext(void* object) {
    return PointerAt(object, 0x94);
}

// =============================================================================
// Constructors
// =============================================================================

/** ph_4220 @ 0x82124220 | size: 0xCC — rage::fragDrawable constructor */
void* fragDrawable_Constructor(void* object) {
    util_B8A0(object);

    FieldAt<uint32_t>(object, 0x000) = 0x82033094;
    memset(SubObject(object, 0x100), 0, 0x30);
    FieldAt<uint8_t>(object, 0x112) = 1;

    // Identity matrix at +0xC0. The w lanes of the first three rows are not written.
    for (uint32_t row = 0; row < 3; row++) {
        for (uint32_t column = 0; column < 3; column++) {
            FieldAt<float>(object, 0xC0 + row * 0x10 + column * 4) = row == column ? 1.0f : 0.0f;
        }
    }
    memset(SubObject(object, 0xF0), 0, 0x10);
    return object;
}

/**
 * ph_ctor_B3B0 @ 0x8212B3B0 | size: 0xB8
 * rage::sgNode constructor for a node loaded in place: relocates its three links.
 */
void* sgNode_PlaceConstructor(void* node, void* resource) {
    FieldAt<uint32_t>(node, 0x0) = 0x8203AB8C;  // rage::xmlNode
    ph_AdvanceSegmentedPtr(resource, SubObject(node, 0x4));
    ph_AdvanceSegmentedPtr(resource, SubObject(node, 0x8));
    ph_AdvanceSegmentedPtr(resource, SubObject(node, 0xC));
    FieldAt<uint32_t>(node, 0x0) = 0x8203338C;
    return node;
}

/** ph_ctor_C650 @ 0x8213C650 | size: 0xAC — rage::crIKSolverIterativeLimb constructor */
void* crIKSolverIterativeLimb_Constructor(void* solver) {
    FieldAt<uint32_t>(solver, 0x04) = 3;
    FieldAt<uint8_t>(solver, 0x08) = 0;
    FieldAt<uint8_t>(solver, 0x09) = 0;
    memcpy(SubObject(solver, 0x10), phGuestPtr<const void>(0x825CB850), 0x20);
    FieldAt<uint32_t>(solver, 0x00) = 0x82033CC4;
    FieldAt<uint32_t>(solver, 0x30) = 10;
    FieldAt<float>(solver, 0x34) = 0.08726647f;  // 5 degrees
    FieldAt<float>(solver, 0x38) = 0.2617994f;   // 15 degrees
    FieldAt<float>(solver, 0x3C) = 0.75f;
    FieldAt<float>(solver, 0x40) = 0.25f;
    return solver;
}

/**
 * phNamedNode_Init @ 0x82451B58 | size: 0x3C
 * Constructs a list node linked to itself and copies 20 bytes to +0x10.
 */
void* phNamedNode_Init(void* node, const void* data) {
    FieldAt<uint32_t>(node, 0x0) = 0x8200460C;
    FieldAt<uint32_t>(node, 0x4) = AddressOf(node);
    FieldAt<uint32_t>(node, 0x8) = AddressOf(node);
    memcpy(SubObject(node, 0x10), data, 20);
    return node;
}

/** phInitAsciiTokenizer @ 0x820C2DF0 | size: 0x18 — rage::fiAsciiTokenizer constructor */
void* phInitAsciiTokenizer(void* tokenizer) {
    FieldAt<uint32_t>(tokenizer, 0x00) = 0x8202777C;
    FieldAt<uint32_t>(tokenizer, 0xA0) = 0;
    return tokenizer;
}

/** ph_ctor_0460 @ 0x82430460 | size: 0x24 — std::exception destructor; +0x8 tells if the text is owned */
void ph_ctor_0460_Destructor(void* exception) {
    FieldAt<uint32_t>(exception, 0x0) = 0x82059FA8;
    if (FieldAt<uint32_t>(exception, 0x8) != 0) {
        fiAsciiTokenizer_3310_g(PointerAt(exception, 0x4));
    }
}

/**
 * ph_ctor_DCE0 @ 0x821ADCE0 | size: 0xA8
 *
 * Creates a CPeakMeterEffect with the allocator's slot 5 and initialises it
 * through its slot 7. As in the original, a failed allocation is not handled:
 * slot 7 is then called on a null pointer.
 */
int32_t CPeakMeterEffect_Create(void* config, void* allocator, void** outEffect) {
    void* effect = phGuestVCall<5, void*>(allocator, 0x34);
    if (effect != nullptr) {
        FieldAt<uint32_t>(effect, 0x00) = 0x8203B260;
        FieldAt<uint32_t>(effect, 0x04) = 1;
        memset(SubObject(effect, 0x08), 0, 0x18);
        FieldAt<uint32_t>(effect, 0x2C) = 0;
        FieldAt<uint32_t>(effect, 0x30) = 0;
    }
    phGuestVCall<7>(effect, config, allocator);
    *outEffect = effect;
    return 0;
}

// =============================================================================
// Audio
// =============================================================================

/**
 * phStateMachineUpdate (ph_0CC0) @ 0x82470CC0 | size: 0x1C0
 *
 * Runs one step of an audio converter and returns by how much its output position
 * (+0x8) advanced; 0 if the output is full or the input used up. When a parameter
 * changed (+0x50), the routine is chosen again from the table at 0x82006AF8 by
 * rate ratio, mode (+0xC) and format (+0xD). The names of these fields are
 * inferred from their use here.
 */
int phStateMachineUpdate(void* converter) {
    const uint32_t outputPosition = FieldAt<uint32_t>(converter, 0x8);
    if (outputPosition >= FieldAt<uint32_t>(converter, 0x4) ||
        FieldAt<uint32_t>(converter, 0x1C) >= FieldAt<uint32_t>(converter, 0x18)) {
        return 0;
    }

    uint32_t& changes = FieldAt<uint32_t>(converter, 0x50);
    uint32_t& routine = FieldAt<uint32_t>(converter, 0x4C);
    if (changes != 0) {
        if ((changes & 3) != 0) {
            const uint32_t inputRate = FieldAt<uint32_t>(converter, 0x10);
            const uint32_t outputRate = FieldAt<uint32_t>(converter, 0x20);
            const uint32_t flags = FieldAt<uint32_t>(converter, 0x54);
            FieldAt<float>(converter, 0x2C) = static_cast<float>(inputRate) / static_cast<float>(outputRate);

            uint32_t rateClass = 0;
            if ((flags & 1) != 0) {
                if (inputRate == outputRate) {
                    rateClass = 1;
                } else if (inputRate * 2 == outputRate) {
                    rateClass = 2;
                }
            }
            if ((flags & 0x80) == 0) {
                rateClass += 3;
            }

            const uint32_t format = FieldAt<uint8_t>(converter, 0xD);
            const bool hasColumn = format == 1 || format == 2 || format == 4 || format == 6;
            const uint32_t column = hasColumn ? format / 2 + 1 : 0;
            const uint32_t row = rateClass * 4 + FieldAt<uint8_t>(converter, 0xC);
            routine = g_phStateTransitionTable[row * 5 + column];
        }
        changes = 0;
    }

    typedef void (*Routine)(void*);
    reinterpret_cast<Routine>(static_cast<uintptr_t>(routine))(converter);
    return static_cast<int>(FieldAt<uint32_t>(converter, 0x8) - outputPosition);
}

/**
 * atSingleton_0100_p39 @ 0x82460100 | size: 0x48
 *
 * Steps through a circular list whose links are stored at an offset (+0x8) into
 * the objects. `object` is the current object or 0 to start at the head; returns
 * the object after it, or before it if `forward` is 0, and 0 at the end.
 */
uint32_t atSingleton_0100_p39(void* list, uint32_t object, int forward) {
    const uint32_t linkOffset = FieldAt<uint32_t>(list, 0x8);
    const uint32_t* link = object != 0 ? phGuestPtr<const uint32_t>(object + linkOffset)
                                       : static_cast<const uint32_t*>(list);
    const uint32_t next = link[forward != 0 ? 0 : 1];
    return next == AddressOf(list) ? 0 : next - linkOffset;
}

// =============================================================================
// Drawing
// =============================================================================

/** phMaterialMgrImpl_AE20_p46 @ 0x8222AE20 | size: 0x60 — calls slot 7 of each enabled entry */
extern "C" void phMaterialMgrImpl_UpdateActive(void* manager) {
    struct Entry {
        uint8_t  m_isEnabled;
        uint8_t  m_unk01[3];
        uint32_t m_pObject;
    };
    Entry* entries = &FieldAt<Entry>(manager, 0x4);
    for (int32_t i = 0; i < FieldAt<int32_t>(manager, 0x24); i++) {
        if (entries[i].m_isEnabled) {
            phGuestVCall<7>(phGuestPtr<void>(entries[i].m_pObject));
        }
    }
}

/**
 * ResetViewBound (phBoundCapsule_C2C8_fw) @ 0x8230C2C8 | size: 0x138
 *
 * Passes a matrix to slot 32 of every object in one of two lists; which list
 * depends on byte +0x240 of the game loop. The matrix is the identity or, with
 * `angle`, a rotation about the y axis with the translation (0, -20, 0).
 */
extern "C" void ResetViewBound(void* /*unused*/, const float* angle) {
    const uint32_t listOffset = g_loop_obj_ptr[0x240] != 0 ? 0x4C : 0x40;
    const void* list = PointerAt(lbl_82606564, listOffset);
    const int32_t count = FieldAt<int32_t>(list, 0x10);
    for (int32_t i = 0; i < count; i++) {
        void* object = nullptr;
        if (i < FieldAt<int32_t>(list, 0x10)) {
            object = PointerAt(PointerAt(list, 0x14), i * 4u);
        }

        phMat44 matrix = {};
        matrix.row[0].x = 1.0f;
        matrix.row[1].y = 1.0f;
        matrix.row[2].z = 1.0f;
        if (angle != nullptr) {
            const float yAxis[3] = { 0.0f, 1.0f, 0.0f };
            Matrix_FromAxisAngle(&matrix, *angle, yAxis);
            matrix.row[3].x = 0.0f;
            matrix.row[3].y = -20.0f;
            matrix.row[3].z = 0.0f;
        }
        phGuestVCall<32>(object, static_cast<const phMat44*>(&matrix));
    }
}

/**
 * fragDrawable_0AA0_2h @ 0x820F0AA0 | size: 0xAC
 *
 * Appends a record to an owner's chain. The table has two arrays of 8-byte
 * entries with their lengths: owners (+0x0, +0x4) and records (+0x8, +0xC). An
 * owner gets its entry, whose index it keeps at +0x8, with its first record.
 */
extern "C" void fragDrawable_0AA0_2h(void* table, void* owner, uint32_t value, void* tag) {
    struct Entry {
        uint32_t m_value;  // the owner, or the record's value
        uint16_t m_first;  // first record of an owner, or the record's tag
        uint16_t m_last;   // last record of an owner, or the next record
    };

    Entry* owners = static_cast<Entry*>(PointerAt(table, 0x0));
    Entry* records = static_cast<Entry*>(PointerAt(table, 0x8));
    uint16_t& ownerCount = FieldAt<uint16_t>(table, 0x4);
    uint16_t& recordCount = FieldAt<uint16_t>(table, 0xC);

    uint32_t& ownerIndex = FieldAt<uint32_t>(owner, 0x8);
    if (ownerIndex == 0) {
        ownerIndex = ownerCount++;
        owners[ownerIndex] = { AddressOf(owner), 0, 0 };
    }

    Entry& ownerEntry = owners[ownerIndex];
    const uint16_t recordIndex = recordCount;
    if (ownerEntry.m_last != 0) {
        records[ownerEntry.m_last].m_last = recordIndex;
    }
    ownerEntry.m_last = recordIndex;
    if (ownerEntry.m_first == 0) {
        ownerEntry.m_first = recordIndex;
    }

    recordCount++;
    records[recordIndex] = { value, static_cast<uint16_t>(AddressOf(tag)), 0 };
}

/** ph_20D0 @ 0x822920D0 | size: 0x40 — forwards to 0x82292110 */
bool ph_20D0(void* first, void* second, void* third) {
    return fiAsciiTokenizer_2110_gen(first, second, third);
}

/** rage::phSleep slot 1 @ 0x822DD238 | size: 0xC */
void rage::phSleep::Activate() {
    m_unk04 = 1;
}
