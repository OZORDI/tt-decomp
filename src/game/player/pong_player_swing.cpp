/**
 * pong_player_swing.cpp — Swing input, target calculation and court bounds
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Guest structures are read as PPC32 overlays: pointer fields are 32-bit
 * guest addresses.
 */

#include "pong_player.hpp"

extern void* g_pGameData;      // @ 0x825EAB28
extern void* g_pGlobalClock;   // @ 0x8271A304

extern "C" int  io_Input_poll_9D68(void* inputObj);                             // @ 0x821C9D68
extern void game_AF18(vec3* outDelta, void* physicsBound,
                      const vec3* velocity, const vec3* position);          // @ 0x820CAF18
extern void PostGameMessage(int messageId, int flags, int count, void* data);  // @ 0x8225E6E0 (was pg_E6E0_msg)

extern bool AnimPlayer_PlayClip(void* blender, const void* clipDesc, uint32_t flags);  // @ 0x8224CDF0 (was util_CDF0), false if locked

static constexpr float kZero               = 0.0f;   // @ 0x8202D110
static constexpr float kHalf               = 0.5f;   // @ 0x8202D10C
static constexpr float kNegHalf            = -0.5f;  // @ 0x82079BF8
static constexpr float kSwingInputStrength = 0.1f;   // @ 0x8202CFE8

namespace {

template <typename T>
T* GuestPtr(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

template <typename T>
T* ReadGuestPtr(const void* object, uint32_t byteOffset) {
    const auto* bytes = static_cast<const uint8_t*>(object);
    return GuestPtr<T>(*reinterpret_cast<const uint32_t*>(bytes + byteOffset));
}

float ReadFloat(const void* object, uint32_t byteOffset) {
    return *reinterpret_cast<const float*>(static_cast<const uint8_t*>(object) + byteOffset);
}

float CallVirtualFloat(void* object, uint32_t slot) {
    using Method = float (*)(void*);
    return reinterpret_cast<Method>(
        ReadGuestPtr<void>(ReadGuestPtr<void>(object, 0), slot * 4))(object);
}

// Two fsel steps: raise to the lower bound, then cap at the upper bound.
float ClampToRange(float value, float lower, float upper) {
    const float raised = (value - lower >= 0.0f) ? value : lower;
    return (raised - upper >= 0.0f) ? upper : raised;
}

}  // namespace

/**
 * pongPlayer_GetBoundSwingData
 *
 * Swing data of the player state that owns a physics bound:
 * bound +0x70 -> +0xBC (player state) -> +0x94. This chain is inlined in
 * 0x820C7038, 0x820C73E8 and 0x820CAB48. Returns null when no swing is set.
 */
pongSwingData* pongPlayer_GetBoundSwingData(const void* physicsBound) {
    const void* owner = ReadGuestPtr<void>(physicsBound, 0x70);
    const void* playerState = ReadGuestPtr<void>(owner, 0xBC);
    return ReadGuestPtr<pongSwingData>(playerState, 0x94);
}

/**
 * pongPlayer_IsLocoStateReady @ 0x820D6AA0 | size: 0xEC
 *
 * True when all of these hold:
 *   - the float at +0x80 is above zero
 *   - bit 0 of the flags at +0x138 is set, and bits 2 and 3 are both clear
 *   - the float at +0x120 is not negative
 *   - the byte at +0x8A is non-zero and the byte at +0x88 is zero
 * NaN in either float gives false.
 */
bool pongPlayer_IsLocoStateReady(void* locoState) {
    const auto* bytes = static_cast<const uint8_t*>(locoState);
    const uint8_t flags = bytes[0x138];

    return ReadFloat(locoState, 0x80) > kZero
        && (flags & 0x01) != 0
        && ReadFloat(locoState, 0x120) >= kZero
        && bytes[0x8A] != 0
        && bytes[0x88] == 0
        && (flags & 0x04) == 0
        && (flags & 0x08) == 0;
}

/**
 * gdGameData_GetPlayerArea @ 0x821C9CD0 (was pongPlayer_9CD0_g) | size: 0x94
 *
 * Computes the X/Z rectangle that a player's position is clamped to.
 *
 * @param courtData    Object at 0x825EAB28: +0x80 is the full X width,
 *                     +0x84 the Z depth and +0x88 a Z offset from the centre
 * @param playerIndex  Selects the side byte at +0x40: non-zero is +Z
 * @param outLower     Receives the lower corner (x, y = 0, z)
 * @param outUpper     Receives the upper corner (x, y = 0, z)
 *
 * Half of the clock object's +0x18 value is added to the Z offset. The fourth
 * float of each output is not written.
 */
extern "C" void gdGameData_GetPlayerArea(void* courtData, int playerIndex,
                                         void* outLower, void* outUpper) {
    auto* lower = static_cast<vec3*>(outLower);
    auto* upper = static_cast<vec3*>(outUpper);

    lower->y = kZero;
    upper->y = kZero;

    const float width = ReadFloat(courtData, 0x80);
    lower->x = width * kNegHalf;
    upper->x = width * kHalf;

    const float halfClockValue = ReadFloat(g_pGlobalClock, 0x18) * kHalf;
    const float depth  = ReadFloat(courtData, 0x84);
    const float offset = ReadFloat(courtData, 0x88);

    if (static_cast<const uint8_t*>(courtData)[playerIndex + 0x40] != 0) {
        lower->z = offset + halfClockValue;
        upper->z = depth + lower->z;
    } else {
        upper->z = -halfClockValue - offset;
        lower->z = upper->z - depth;
    }
}

/**
 * pongPlayer_ComputeSwingStrength @ 0x820D42E0 | size: 0x14C
 *
 * Computes the swing strength, then the target position it leads to:
 * position + direction * 0.5 * strength, clamped to the player's side.
 *
 * Strength by swing type (+0x24):
 *   0      0.0
 *   9      virtual slot 10 of the object at +0xC0, clamped to [0, limit]
 *   other  limit
 */
void pongPlayer_ComputeSwingStrength(void* swingData, float limit,
                                     float* outStrength, vec3* outTarget) {
    const auto* swingBytes = static_cast<const uint8_t*>(swingData);
    const int32_t swingType = *reinterpret_cast<const int32_t*>(swingBytes + 0x24);

    // fsel on -limit: negative limits become 0
    limit = (-limit >= 0.0f) ? 0.0f : limit;

    if (swingType == 0) {
        *outStrength = kZero;
    } else if (swingType == 9) {
        const float value = CallVirtualFloat(ReadGuestPtr<void>(swingData, 0xC0), 10);
        *outStrength = ClampToRange(value, 0.0f, limit);
    } else {
        *outStrength = limit;
    }

    const float strength = *outStrength;
    const auto* direction = reinterpret_cast<const vec3*>(swingBytes + 0x180);
    const void* creature = ReadGuestPtr<void>(swingData, 0x150);
    const auto* position = reinterpret_cast<const vec3*>(
        ReadGuestPtr<uint8_t>(creature, 0xA4) + 0x40);

    outTarget->x    = position->x    + direction->x    * kHalf * strength;
    outTarget->y    = position->y    + direction->y    * kHalf * strength;
    outTarget->z    = position->z    + direction->z    * kHalf * strength;
    outTarget->_pad = position->_pad + direction->_pad * kHalf * strength;

    const int32_t playerIndex = *reinterpret_cast<const int32_t*>(
        static_cast<const uint8_t*>(creature) + 0xCC);
    vec3 lower, upper;
    gdGameData_GetPlayerArea(g_pGameData, playerIndex, &lower, &upper);

    outTarget->x = ClampToRange(outTarget->x, lower.x, upper.x);
    outTarget->z = ClampToRange(outTarget->z, lower.z, upper.z);
}

/**
 * pongPlayer_GetRacketPosition @ 0x820CAB48 | size: 0x130
 *
 * Position of the bound's owner, clamped to the player's side of the court.
 * With no swing in progress, adds the offset that game_AF18 derives from the
 * bound's X/Z velocity at +0x30/+0x34.
 */
void pongPlayer_GetRacketPosition(vec3* out, void* physicsBound) {
    const pongSwingData* swingData = pongPlayer_GetBoundSwingData(physicsBound);

    if (swingData) {
        const void* creature = ReadGuestPtr<void>(swingData, 0x150);
        *out = *reinterpret_cast<const vec3*>(ReadGuestPtr<uint8_t>(creature, 0xA4) + 0x40);
    } else {
        const void* owner = ReadGuestPtr<void>(physicsBound, 0x70);
        const vec3 position = *reinterpret_cast<const vec3*>(
            ReadGuestPtr<uint8_t>(owner, 0xA4) + 0x40);
        *out = position;

        const vec3 velocity = {ReadFloat(physicsBound, 0x30), kZero,
                               ReadFloat(physicsBound, 0x34), 0.0f};
        const vec3 origin = {};
        vec3 delta;
        game_AF18(&delta, physicsBound, &velocity, &origin);

        out->x    = position.x    + delta.x;
        out->y    = position.y    + delta.y;
        out->z    = position.z    + delta.z;
        out->_pad = position._pad + delta._pad;
    }

    const int32_t playerIndex = *reinterpret_cast<const int32_t*>(
        static_cast<const uint8_t*>(physicsBound) + 0x44);
    vec3 lower, upper;
    gdGameData_GetPlayerArea(g_pGameData, playerIndex, &lower, &upper);

    out->x = ClampToRange(out->x, lower.x, upper.x);
    out->z = ClampToRange(out->z, lower.z, upper.z);
}

/**
 * pongAnimState_StartClip @ 0x820DC7A0 | size: 0x140
 *
 * Starts the clip selected by m_frameIndex, unless m_swingPhase is above zero
 * (or NaN) or bit 0 of the halfword at +0x5A is set. When the clip starts and
 * `startTime` is above zero, playback begins at startTime / clip length,
 * clamped to [0, 1]. A successful start posts message 0x1011 with a one-bit
 * mask taken from +0x198.
 *
 * @return true if the clip started
 */
static bool pongAnimState_StartClip(void* animState, float startTime) {
    auto* bytes = static_cast<uint8_t*>(animState);
    const uint16_t stateFlags = *reinterpret_cast<uint16_t*>(bytes + 0x5A);

    if (!(ReadFloat(animState, 0x19C) <= kZero) || (stateFlags & 1) != 0) {
        return false;
    }

    // Entry of the frame array at +4, indexed by m_frameIndex (+0x194)
    const uint32_t frameIndex = *reinterpret_cast<uint32_t*>(bytes + 0x194);
    const void* frame = ReadGuestPtr<void>(ReadGuestPtr<void>(animState, 4), frameIndex * 4);
    void* clip = ReadGuestPtr<void>(frame, 0x10);

    if (!AnimPlayer_PlayClip(bytes + 0x10, clip, 0)) {
        return false;
    }

    if (startTime > kZero) {
        const float length = ReadFloat(clip, 0x0C);
        const float fraction = (length > kZero) ? startTime / length : kZero;
        const float progress = ClampToRange(fraction, 0.0f, 1.0f);
        *reinterpret_cast<float*>(bytes + 0x60) = progress;
        *reinterpret_cast<float*>(bytes + 0x64) = progress;
    }

    const uint32_t slot = *reinterpret_cast<uint32_t*>(bytes + 0x198);
    const uint32_t mask = (slot & 0x20) ? 0u : (1u << (slot & 0x1F));  // PPC slw
    PostGameMessage(0x1011, static_cast<uint8_t>(mask), 0, nullptr);
    return true;
}

/**
 * pongPlayer_ProcessSwingInput @ 0x820C73E8 | size: 0x144
 *
 * Begins a committed swing if the player state can accept one. When the input
 * poll returns 0 the strength and target are stored in the swing data;
 * otherwise only the bound's swing data is flagged. A strength above zero is
 * stored as the swing phase, and any other starts the animation clip.
 *
 * @return true if the swing was recorded or its clip started
 */
bool pongPlayer_ProcessSwingInput(pongPlayer* player, float startTime) {
    auto* playerState = ReadGuestPtr<pongPlayer>(player, 0xBC);
    if (!playerState->CanAcceptSwingInput()) {
        return false;
    }

    float strength = kZero;

    if (static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) == 0) {
        auto* swingData = ReadGuestPtr<pongSwingData>(playerState, 0x94);
        vec3 target = {};
        pongPlayer_ComputeSwingStrength(swingData, kSwingInputStrength, &strength, &target);

        swingData->m_swingStrength = strength;
        swingData->m_bTriggered = 1;
        swingData->m_swingVec[0] = target.x;
        swingData->m_swingVec[1] = target.y;
        swingData->m_swingVec[2] = target.z;
        swingData->m_swingVec[3] = target._pad;
    } else {
        pongSwingData* swingData =
            pongPlayer_GetBoundSwingData(ReadGuestPtr<void>(player, 0xA8));
        if (swingData) {
            swingData->m_bAlternateInput = 1;
        }
    }

    // Checked again because the calls above may change the state
    if (!playerState->CanAcceptSwingInput()) {
        return false;
    }

    uint8_t* animState = ReadGuestPtr<uint8_t>(playerState, 0x88);
    if (strength > kZero) {
        *reinterpret_cast<float*>(animState + 0x19C) = strength;
        return true;
    }
    return pongAnimState_StartClip(animState, startTime);
}
