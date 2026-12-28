/**
 * sn_gamer_data.cpp — what the consoles tell each other about a gamer that joins a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "platform/platform.h"
#include "rage/network/sn_gamer_data.hpp"

namespace rage {
namespace {

// Widths in a message
constexpr int kSlotTypeBits = 3;
constexpr int kDataSizeBits = 10;
constexpr int kSlotCountBits = 16;
constexpr int kSessionTypeBits = 4;

bool ReadBool(datBitBuffer& buffer, bool& value) {
    uint32_t bit;
    const bool isRead = buffer.ReadU32(&bit, 1);
    value = bit != 0;
    return isRead;
}

/** Changes the nonce even if the buffer is at its end. Inlined in the original. */
bool ReadNonce(datBitBuffer& buffer, uint64_t& nonce) {
    uint64_t value;
    const bool isRead = buffer.ReadU64(&value);
    nonce = value;
    return isRead;
}

/**
 * If the buffer ends here, the slot type is the upper half of the nonce: the original reads both into the
 * same place on the stack. Whoever receives a join request does not notice that it is too short. Inlined in
 * the original.
 */
bool ReadSlotType(datBitBuffer& buffer, uint64_t nonce, int32_t& slotType) {
    int32_t value = static_cast<int32_t>(nonce >> 32);
    const bool isRead = buffer.ReadS32(&value, kSlotTypeBits);
    slotType = value;
    return isRead;
}

} // namespace

// ── snGamerData ─────────────────────────────────────────────────────────────

/** snGamerData::snGamerData @ 0x823B3FD8 | size: 0x70 */
snGamerData::snGamerData() : datBitBuffer{} {
    m_pAllocator = &g_netDefaultBufferAllocator;
    Clear();
    SetStorage(m_storage, kMaxBits);
}

/** snGamerData::snGamerData @ 0x823EC008 | size: 0x60. The copy of the buffer has its bits on the heap. */
snGamerData::snGamerData(const snGamerData& other) {
    InitCopy(&other);
    std::memcpy(m_storage, other.m_storage, sizeof(m_storage));
}

/** snGamerData::operator= @ 0x823A9B98 | size: 0x60 */
snGamerData& snGamerData::operator=(const snGamerData& other) {
    Assign(&other);
    std::memmove(m_storage, other.m_storage, sizeof(m_storage));
    return *this;
}

void snGamerData::Set(const datBitBuffer* data) {
    SetNumBits(0);
    if (data != nullptr) {
        WriteBitRange(data->m_pReadData, data->m_baseBit, data->m_numBits);
    }
}

// ── snJoinInfo ──────────────────────────────────────────────────────────────

/** snJoinInfo::Set @ 0x823DD328 | size: 0xA0 */
void snJoinInfo::Set(const netGamerId& gamerId, uint64_t nonce, const rlPeerDescriptor& address, int32_t slotType,
                     const datBitBuffer* data) {
    m_gamerId = gamerId;
    m_nonce = nonce;
    m_address = address;
    m_slotType = slotType;
    m_data.Set(data);
}

/** AppendJoinInfo @ 0x823E91F0 | size: 0xB0 */
bool AppendJoinInfo(datBitBuffer& buffer, const snJoinInfo& info) {
    return AppendGamerId(buffer, info.m_gamerId) && buffer.AppendU64(info.m_nonce) &&
           buffer.AppendBytes(&info.m_address, sizeof(info.m_address)) == sizeof(info.m_address) &&
           buffer.AppendSigned(info.m_slotType, kSlotTypeBits);
}

/** snJoinInfo::Read @ 0x823DD258 | size: 0xD0 */
bool snJoinInfo::Read(datBitBuffer& buffer) {
    return ReadGamerId(buffer, m_gamerId) && ReadNonce(buffer, m_nonce) &&
           buffer.ReadBytes(&m_address, sizeof(m_address)) == sizeof(m_address) &&
           ReadSlotType(buffer, m_nonce, m_slotType);
}

// ── snJoinReply ─────────────────────────────────────────────────────────────

/** snJoinReply::Write @ 0x823EFB78 | size: 0xD8 */
bool snJoinReply::Write(datBitBuffer& buffer) const {
    return AppendGamerId(buffer, m_gamerId) && buffer.AppendU64(m_nonce) && buffer.AppendBool(m_isAccepted) &&
           AppendGamerData(buffer, m_data) && (!m_isAccepted || buffer.AppendSigned(m_slotType, kSlotTypeBits));
}

/** snJoinReply::Read @ 0x823EFC50 | size: 0xF8 */
bool snJoinReply::Read(datBitBuffer& buffer) {
    return ReadGamerId(buffer, m_gamerId) && ReadNonce(buffer, m_nonce) && ReadBool(buffer, m_isAccepted) &&
           ReadGamerData(buffer, m_data) && (!m_isAccepted || buffer.ReadS32(&m_slotType, kSlotTypeBits));
}

// ── Other values ────────────────────────────────────────────────────────────

/** AppendGamerId @ 0x823F3E78 | size: 0x70 */
bool AppendGamerId(datBitBuffer& buffer, const netGamerId& id) {
    return buffer.AppendString(id.m_name) > 0 && buffer.AppendU64(id.m_id);
}

/** ReadGamerId @ 0x823F3EE8 | size: 0x70 */
bool ReadGamerId(datBitBuffer& buffer, netGamerId& id) {
    return buffer.ReadString(id.m_name) > 0 && buffer.ReadU64(&id.m_id);
}

/** AppendGamerData @ 0x823E92A8 | size: 0xA0 */
bool AppendGamerData(datBitBuffer& buffer, const snGamerData& data) {
    const int numBits = data.m_numBits;
    return buffer.AppendUnsigned(static_cast<uint32_t>(numBits), kDataSizeBits) &&
           buffer.AppendBits(data.m_pReadData, data.m_baseBit, numBits) == numBits;
}

/** ReadGamerData @ 0x823E9348 | size: 0x88 */
bool ReadGamerData(datBitBuffer& buffer, snGamerData& data) {
    data.SetNumBits(0);
    uint32_t numBits;
    return buffer.ReadU32(&numBits, kDataSizeBits) && numBits <= snGamerData::kMaxBits &&
           buffer.ReadBitRange(&data, static_cast<int>(numBits)) == static_cast<int>(numBits);
}

/** AppendConfig @ 0x823F3C88 | size: 0xF8 */
bool AppendConfig(datBitBuffer& buffer, const rlSession::Config& config) {
    const int size = config.m_attributes.GetSize();
    return buffer.AppendSigned(config.m_publicSlots, kSlotCountBits) &&
           buffer.AppendSigned(config.m_privateSlots, kSlotCountBits) &&
           buffer.AppendSigned(config.m_type, kSessionTypeBits) && buffer.AppendUnsigned(config.m_flags, 32) &&
           buffer.AppendU64(config.m_arbitrationNonce) && buffer.AppendUnsigned(static_cast<uint32_t>(size), 32) &&
           buffer.AppendBytes(&config.m_attributes, size) == size;
}

/** ReadConfig @ 0x823F3D80 | size: 0xF8 */
bool ReadConfig(datBitBuffer& buffer, rlSession::Config& config) {
    int32_t type;
    uint32_t size;
    // The original does not check the size either.
    if (!buffer.ReadS32(&config.m_publicSlots, kSlotCountBits) ||
        !buffer.ReadS32(&config.m_privateSlots, kSlotCountBits) || !buffer.ReadS32(&type, kSessionTypeBits) ||
        !buffer.ReadU32(&config.m_flags, 32) || !buffer.ReadU64(&config.m_arbitrationNonce) ||
        !buffer.ReadU32(&size, 32) ||
#if !TT_PLATFORM_XBOX360
        size > sizeof(config.m_attributes) ||
#endif
        buffer.ReadBytes(&config.m_attributes, static_cast<int>(size)) != static_cast<int>(size)) {
        return false;
    }
    config.m_type = type;
    return true;
}

} // namespace rage
