/**
 * unidentified_routines.cpp — routines whose class has not been identified
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The atSingleton_ names come from the disassembler and carry no meaning.
 */

#include "memory_internal.hpp"

extern int32_t atSingleton_BEF0_wrh(void* self, int32_t value);     // @ 0x824BBEF0
extern void atSingleton_BA68_w(const void* target, int32_t value);  // @ 0x824BBA68
extern void rage_FreePhysicalBlock(void* ptr);                      // @ 0x824ADC40
extern int32_t SinglesNetworkClient_0E18_g(void* self, uint32_t* result, int32_t count);  // @ 0x82260E18
extern "C" void nop_8240E6D0(const char* format, ...);              // @ 0x8240E6D0 — debug print, empty in retail
extern void jumptable_5C20(void* self);                             // @ 0x821C5C20
extern void game_5D80(void* self, uint32_t flag);                   // @ 0x821C5D80
extern void rage_2A78(uint32_t primitiveType, uint32_t vertexCount);  // @ 0x82152A78 — begins a primitive

extern uint8_t* g_dialogQueue;     // @ 0x8271A33C
extern uint8_t g_unk8262F378[];    // @ 0x8262F378 — 128-byte records
extern uint8_t* g_pPlayerRecords;  // @ 0x8271A31C
extern uint8_t* g_pNetworkBase;    // @ 0x8271A7B0
extern uint8_t* g_sceneRenderObj;  // @ 0x82606430
extern uint8_t* g_render_obj_ptr;  // @ 0x825EAB2C

namespace {

/** Copies eight rows of 16 bytes; only the destination has a stride. */
void CopyRows8(uint8_t* dest, const uint8_t* source, uint32_t stride) {
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 4; ++column) {
            reinterpret_cast<uint32_t*>(dest)[column] = reinterpret_cast<const uint32_t*>(source)[column];
        }
        source += 16;
        dest += stride;
    }
}

/** Line through (x0, base) with a 12.20 fixed-point slope, constant below x0. */
struct ClampedLine {
    int32_t m_base;   // +0x00
    int32_t m_slope;  // +0x04
    int32_t m_x0;     // +0x08

    /** Value at `x`, minus `x - x0` above x0. */
    int32_t Offset(int32_t x) const {
        if (x <= m_x0) {
            return m_base;
        }
        const int64_t rise = (static_cast<int64_t>(x - m_x0) * m_slope) >> 20;
        return static_cast<int32_t>(rise) + m_base - x + m_x0;
    }
};

}  // namespace

/**
 * atSingleton_BFE8_w @ 0x824BBFE8 | size: 0x1B0
 *
 * Works out an adjustment for `x`, limits it to 27 signed bits and passes it
 * to the object at 0x8200B944. The adjustment comes from the line at +0xC8
 * when +0x08 is set, from atSingleton_BEF0_wrh when +0x24 is set, or from
 * both in turn when +0x30 is set as well.
 */
void atSingleton_BFE8_w(void* self, int32_t x) {
    const bool useLine = Field<int32_t>(self, 0x08) != 0;
    const bool useMapping = Field<int32_t>(self, 0x24) != 0;
    const auto& line = Field<ClampedLine>(self, 0xC8);

    int32_t adjustment = 0;
    if (useMapping && (!useLine || Field<uint32_t>(self, 0x30) != 0)) {
        const int32_t mapped = atSingleton_BEF0_wrh(self, x);
        adjustment = (useLine ? line.Offset(mapped) : 0) - x + mapped;
    } else if (useLine) {
        adjustment = line.Offset(x);
    }

    constexpr int32_t MINIMUM = -0x04000000;
    constexpr int32_t MAXIMUM = 0x03FFFFFF;
    if (adjustment < MINIMUM) {
        adjustment = MINIMUM;
    } else if (adjustment > MAXIMUM) {
        adjustment = MAXIMUM;
    }
    atSingleton_BA68_w(GuestPointer(0x8200B944), adjustment);
}

/**
 * atSingleton_0F80_w @ 0x824F0F80 | size: 0x68
 *
 * Frees the two blocks at +0x00 and +0x04 and then the object. Returns 0.
 */
int32_t atSingleton_0F80_w(void* self) {
    for (size_t offset = 0; offset <= 4; offset += 4) {
        if (Field<uint32_t>(self, offset) != 0) {
            rage_FreePhysicalBlock(GuestPointer(Field<uint32_t>(self, offset)));
            Field<uint32_t>(self, offset) = 0;
        }
    }
    rage_FreePhysicalBlock(self);
    return 0;
}

/**
 * atSingleton_74C8_p39 @ 0x821C74C8 | size: 0x68
 *
 * Depends on the word at +0x0C of g_dialogQueue: 1 calls jumptable_5C20, 3
 * calls game_5D80 with whether the record selected by +0x214 has its word at
 * +0x38 set, and any other value clears the word at +0x127EC.
 */
void atSingleton_74C8_p39(uint8_t* self) {
    const int32_t state = Field<int32_t>(g_dialogQueue, 0x0C);
    if (state == 1) {
        jumptable_5C20(self);
    } else if (state == 3) {
        const uint32_t recordOffset = Field<uint32_t>(self, 0x214) << 7;
        game_5D80(self, Field<uint32_t>(g_unk8262F378 + recordOffset, 0x38) != 0 ? 1 : 0);
    } else {
        Field<uint32_t>(self, 0x127EC) = 0;
    }
}

/**
 * atSingleton_vfn_0_AC78_1 @ 0x821CAC78 | size: 0x60 (vtable slot 0)
 *
 * Destructor of an object with a second base class at +4. Returns `self`.
 */
void* atSingleton_vfn_0_AC78_1(uint8_t* self, uint32_t flag) {
    Field<uint32_t>(self, 4) = 0x8203CFF4;
    Field<uint32_t>(self, 4) = 0x82027B34;
    Field<uint32_t>(self, 0) = 0x820276C4;
    if ((flag & 1) != 0) {
        rage_free(self);
    }
    return self;
}

/**
 * atSingleton_3270_2h @ 0x82513270 | size: 0x1A8
 *
 * Writes six blocks of 8 by 8 16-bit values to three planes: four to the
 * first (a 16 by 16 square) and one each to the others. This is the layout of
 * a 4:2:0 video macroblock. Strides are in 16-bit values.
 */
void atSingleton_3270_2h(const uint8_t* blocks, uint8_t* plane0, uint8_t* plane1, uint8_t* plane2,
                         uint32_t stride0, uint32_t stride12) {
    CopyRows8(plane0, blocks, stride0 * 2);
    CopyRows8(plane0 + 16, blocks + 0x80, stride0 * 2);
    uint8_t* lowerHalf = plane0 + stride0 * 16;
    CopyRows8(lowerHalf, blocks + 0x100, stride0 * 2);
    CopyRows8(lowerHalf + 16, blocks + 0x180, stride0 * 2);
    CopyRows8(plane1, blocks + 0x200, stride12 * 2);
    CopyRows8(plane2, blocks + 0x280, stride12 * 2);
}

/**
 * atSingleton_2208_w @ 0x824B2208 | size: 0xD0
 *
 * Frees the table of rows at +0x224. Row r (from 1 to the count at +0x22) is
 * an array of r pointers, which are only freed for rows above 6.
 */
void atSingleton_2208_w(uint8_t* self) {
    const auto table = [self]() {
        return static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(self, 0x224)));
    };
    const int32_t rowCount = Field<uint16_t>(self, 0x22);
    if (table() == nullptr) {
        return;
    }

    for (int32_t row = 1; row <= rowCount; ++row) {
        if (row > 6) {
            for (int32_t i = 0; i < row; ++i) {
                void* block = GuestPointer(static_cast<uint32_t*>(GuestPointer(table()[row]))[i]);
                if (block != nullptr) {
                    rage_FreePhysicalBlock(block);
                    static_cast<uint32_t*>(GuestPointer(table()[row]))[i] = 0;
                }
            }
        }
        if (table()[row] != 0) {
            rage_FreePhysicalBlock(GuestPointer(table()[row]));
            table()[row] = 0;
        }
    }

    if (table() != nullptr) {
        rage_FreePhysicalBlock(table());
        Field<uint32_t>(self, 0x224) = 0;
    }
}

namespace {

/** Record filled in by atSingleton_01B0_h; "home" is the player it reports first. */
struct MatchResult {
    uint32_t m_unk00;           // +0x00
    int32_t m_total;            // +0x04 — sum of the two counts below
    uint32_t m_homeHistory[8];  // +0x08
    uint32_t m_awayHistory[8];  // +0x28
    int32_t m_homeCount;        // +0x48
    int32_t m_awayCount;        // +0x4C
    uint16_t m_homeUnk50;       // +0x50
    uint16_t m_awayUnk52;       // +0x52
    uint32_t m_outcome;         // +0x54 — 0 none, 1 home side, 2 away side, 3 neither
};
static_assert(sizeof(MatchResult) == 0x58, "MatchResult size mismatch");

/** Part of the object at g_render_obj_ptr read here: two players' counts. */
struct MatchCounts {
    uint8_t m_pad00[0x1C];
    int32_t m_count[2];        // +0x1C
    uint32_t m_history[2][8];  // +0x24
    uint8_t m_pad64[4];        // +0x64
    int32_t m_unk68;           // +0x68 — 0 or 1 names a player
};
static_assert(sizeof(MatchCounts) == 0x6C, "MatchCounts size mismatch");

}  // namespace

/**
 * atSingleton_01B0_h @ 0x823A01B0 | size: 0x238
 *
 * Fills in a match result with the home player's figures first. With
 * `includeOutcome` it also says which side the word at +0x68 of the counts
 * names.
 */
void atSingleton_01B0_h(uint8_t* out, uint32_t includeOutcome) {
    auto* result = reinterpret_cast<MatchResult*>(out);

    // The original computes the record address even for an index above 3,
    // where it ends up at 0xA5C.
    const uint32_t playerIndex = Field<uint32_t>(g_pPlayerRecords, 4);
    uint8_t* player = playerIndex <= 3 ? g_pNetworkBase + playerIndex * 0xAE0 + 0x18DA0 : nullptr;
    void* client = GuestPointer(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(player)) + 0xA5C);

    uint32_t value;
    const uint32_t saved = Field<uint32_t>(client, 0x1C);
    Field<uint32_t>(client, 0x1C) = 0x30;
    SinglesNetworkClient_0E18_g(client, &value, 6);
    Field<uint32_t>(client, 0x1C) = saved;
    result->m_unk00 = value;

    // The home player is the first of the two whose word at +0x1D8 is zero.
    void* home = GuestPointer(Field<uint32_t>(g_sceneRenderObj, 0x74));
    if (Field<int32_t>(home, 0x1D8) != 0) {
        home = GuestPointer(Field<uint32_t>(g_sceneRenderObj, 0x78));
        if (Field<int32_t>(home, 0x1D8) != 0) {
            nop_8240E6D0("No home player set");
            home = nullptr;  // read regardless
        }
    }
    const int homeIndex = Field<uint32_t>(home, 0x1D4) == 0 ? 0 : 1;
    const int awayIndex = 1 - homeIndex;

    const auto* counts = reinterpret_cast<const MatchCounts*>(g_render_obj_ptr);
    result->m_total = counts->m_count[0] + counts->m_count[1];
    memcpy(result->m_homeHistory, counts->m_history[homeIndex], sizeof(result->m_homeHistory));
    memcpy(result->m_awayHistory, counts->m_history[awayIndex], sizeof(result->m_awayHistory));
    result->m_homeCount = counts->m_count[homeIndex];
    result->m_awayCount = counts->m_count[awayIndex];

    constexpr uint32_t PLAYER_WORDS[2] = {0x1DBBC, 0x1F4B4};
    result->m_homeUnk50 = static_cast<uint16_t>(Field<uint32_t>(g_pNetworkBase, PLAYER_WORDS[homeIndex]));
    result->m_awayUnk52 = static_cast<uint16_t>(Field<uint32_t>(g_pNetworkBase, PLAYER_WORDS[awayIndex]));

    result->m_outcome = 0;
    if ((includeOutcome & 0xFF) != 0) {
        if (counts->m_unk68 == 0 || counts->m_unk68 == 1) {
            result->m_outcome = counts->m_unk68 == homeIndex ? 1 : 2;
        } else {
            result->m_outcome = 3;
        }
    }
}

namespace {

/** Vertex of the immediate-mode renderer. */
struct ImmediateVertex {
    float m_position[3];  // +0x00
    float m_unk0C[3];     // +0x0C — a normal, going by its place
    uint32_t m_color;     // +0x18
    float m_unk1C[2];     // +0x1C — a texture coordinate, going by its place
};
static_assert(sizeof(ImmediateVertex) == 0x24, "ImmediateVertex size mismatch");

/** State of the primitive being built, at 0x825EBA6C. */
struct ImmediateState {
    float m_unk0C_x;            // +0x00 (0x825EBA6C)
    float m_unk1C_y;            // +0x04
    uint32_t m_nextVertex;      // +0x08 — place for the next vertex, or null
    float m_unk1C_x;            // +0x0C
    uint32_t m_unk10;           // +0x10
    float m_unk0C_y;            // +0x14
    uint32_t m_active;          // +0x18 (0x825EBA84)
    int32_t m_vertexCount;      // +0x1C (0x825EBA88)
    float m_unk0C_z;            // +0x20
};
static_assert(sizeof(ImmediateState) == 0x24, "ImmediateState size mismatch");

/** 2D transform: x' = x*m[0] + y*m[2] + m[4], y' = x*m[1] + y*m[3] + m[5]. */
struct Transform2D {
    float m[6];
};

}  // namespace

/**
 * atSingleton_3D90_v12 @ 0x82403D90 | size: 0x290
 *
 * Draws a shape stored as a list of pen commands, such as a vector-font
 * character. Commands are words, ended by 0:
 *   1 dx dy   draw a line from the pen to pen + (dx, dy)
 *   2 x y     move the pen to origin + (x, y)
 *   3, 4, 5   skip one argument
 */
void atSingleton_3D90_v12(void* shape, float originX, float originY, float scale) {
    // State of the immediate-mode renderer.
    auto& state = *static_cast<ImmediateState*>(GuestPointer(0x825EBA6C));
    const auto& transform = *static_cast<const Transform2D*>(GuestPointer(0x82606120));
    const auto& screenScaleX = *static_cast<const float*>(GuestPointer(0x82602824));
    const auto& screenScaleY = *static_cast<const float*>(GuestPointer(0x8260283C));
    const auto& color = *static_cast<const uint32_t*>(GuestPointer(0x825CA604));
    const auto& device = *static_cast<const uint32_t*>(GuestPointer(0x825EB988));

    const auto addVertex = [&](float penX, float penY) {
        if (state.m_active == 0 || state.m_nextVertex != 0) {
            const float x = penX * scale;
            const float y = penY * scale;
            const float* m = transform.m;
            auto* vertex = static_cast<ImmediateVertex*>(GuestPointer(state.m_nextVertex));
            state.m_nextVertex += sizeof(ImmediateVertex);
            vertex->m_position[0] = (m[2] * y + m[0] * x + m[4]) * screenScaleX;
            vertex->m_position[1] = (m[3] * y + m[1] * x + m[5]) * screenScaleY;
            vertex->m_position[2] = 0.0f;
            vertex->m_unk0C[0] = state.m_unk0C_x;
            vertex->m_unk0C[1] = state.m_unk0C_y;
            vertex->m_unk0C[2] = state.m_unk0C_z;
            vertex->m_color = color;
            vertex->m_unk1C[0] = state.m_unk1C_x;
            vertex->m_unk1C[1] = state.m_unk1C_y;
        }
        ++state.m_vertexCount;
    };

    const auto endPrimitive = [&]() {
        if (state.m_nextVertex != 0) {
            state.m_nextVertex = 0;
            // Commit the inline vertices by restoring the device's write
            // pointer from the end position saved at +0x3554.
            void* d3dDevice = GuestPointer(device);
            Field<uint32_t>(d3dDevice, 0) = Field<uint32_t>(d3dDevice, 0x3554);
        }
        state.m_active = 0;
    };

    float penX = originX;
    float penY = originY;
    const auto* command = static_cast<const uint32_t*>(GuestPointer(Field<uint32_t>(shape, 0)));
    while (*command != 0) {
        const uint32_t code = *command++;
        const auto* arguments = reinterpret_cast<const float*>(command);
        switch (code) {
            case 1:
                rage_2A78(1, 2);
                addVertex(penX, penY);
                penX += arguments[0];
                penY += arguments[1];
                addVertex(penX, penY);
                endPrimitive();
                command += 2;
                break;
            case 2:
                penX = originX + arguments[0];
                penY = originY + arguments[1];
                command += 2;
                break;
            case 3:
            case 4:
            case 5:
                command += 1;
                break;
            default:
                break;
        }
    }
}
