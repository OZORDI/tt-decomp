/**
 * pong_network_io.hpp — older names of network, UI and message helpers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * These names were given before the functions were understood; each comment
 * says what the function does. The network buffer functions are thin forwards
 * to rage::datBitBuffer (game/network/net_io_bit_buffer.hpp), which new code
 * should use directly. `client` is such a buffer.
 */
#pragma once

#include <stdint.h>

// ── Network buffer: src/game/network/net_io_stream_names.cpp ───────────────

// @ 0x82260448 — WRITES the low bitWidth bits of value; 0 when they do not fit
uint32_t ReadBitsFromStream(void* client, uint32_t value, int bitWidth);

// @ 0x82238AE0 — writes the message header if the buffer is still empty
void BeginNetworkWrite(void* client);

// @ 0x820D6838 / 0x820D68A8 — append a field and update the message length
void WriteUInt8Bits(void* client, uint8_t value, int bitWidth);
void WriteInt8Bits(void* client, int8_t value, int bitWidth);

// ── Strings ────────────────────────────────────────────────────────────────

// @ 0x82228990 (rage_atStringCopy) — looks src up in the string table and
// writes the text to dest as UTF-8, at most maxSize bytes
void CopyNetworkString(const char* src, char* dest, int maxSize);

// @ 0x822FA818 (SinglesNetworkClient_A818_g)
void ComputeNetworkHash(void* client, int value);

// ── Flash movie access: a semaphore, nothing to do with the network ────────

// @ 0x822EB2A8 (snSession_AcquireLock) — takes the Flash semaphore; 1 if this
// call took it, 0 if it was held already or does not exist
uint8_t PollButtonState(void* pageGroup);

// @ 0x822EB1E8 (snSession_BeginOperation) — returns the pointer at +0x5C and
// logs an error when the semaphore is not held
void* GetNetworkClient(void* context);

// @ 0x822EB320 (snSession_ReleaseLock) — releases the Flash semaphore
void InitiateConnection(void* context);

// ── Animation messages: src/game/network/net_io_misc.cpp ───────────────────

/**
 * GetPlayerID @ 0x8225E408 | size: 0x78
 *
 * Player an animation message is addressed to: 0, 1, or -1 for neither.
 *
 * @param client  The message; the target is in the byte at +2
 * @param param   Non-zero to log an error when the result is -1
 */
int GetPlayerID(void* client, uint32_t param);
