/**
 * grc_vertex_format.cpp — What a vertex consists of
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/grc_vertex_format.hpp"

const int32_t g_grcDataFormatSizes[8] = {4, 8, 12, 16, 4, 4, 4, 8};  // @ 0x8202D9A8

/** grcFvf::GetFormat @ 0x820F39E0 | size: 0x5C */
int grcFvf::GetFormat(int channel) const {
    const int bit = channel * 3;
    const int word = bit >> 4;
    const int shift = bit - (word << 4);
    int format = (m_formats[word] >> shift) & 7;
    // The three bits may continue in the next word.
    const int carried = shift - 13;
    if (carried > 0) {
        format |= (m_formats[word + 1] << (3 - carried)) & 7;
    }
    return format;
}

/** grcFvf::GetSize @ 0x820F3A40 | size: 0x70 */
int grcFvf::GetSize(int channel) const {
    return Has(channel) ? g_grcDataFormatSizes[GetFormat(channel)] : 0;
}

/** grcFvf::SetFormat @ 0x82158150 | size: 0x7C */
grcFvf* grcFvf::SetFormat(int channel, uint32_t format) {
    const int bit = channel * 3;
    const int word = bit >> 4;
    const int shift = bit - (word << 4);
    m_formats[word] = static_cast<uint16_t>((m_formats[word] & ~(7u << shift)) | (format << shift));
    const int carried = shift - 13;
    if (carried > 0) {
        m_formats[word + 1] =
            static_cast<uint16_t>((m_formats[word + 1] & ~(7u >> (3 - carried))) | (format >> (3 - carried)));
    }
    return this;
}

/** grcFvf::UpdateStride @ 0x821581D0 | size: 0x6C */
void grcFvf::UpdateStride() {
    const uint32_t channels = m_channels;
    int stride = 0;
    for (int channel = 0; channel < kChannelCount; ++channel) {
        if ((channels & (1u << channel)) != 0) {
            stride += GetSize(channel);
        }
    }
    m_stride = static_cast<uint8_t>(stride);
}

/** grcFvf::SetPosition @ 0x82158040 | size: 0x88 */
void grcFvf::SetPosition(bool isUsed, uint32_t format) {
    SetChannel(kPosition, isUsed, format == kDefaultFormat ? grcdsFloat3 : format);
    m_flags &= ~1;
}

/** grcFvf::SetTangent @ 0x821580C8 | size: 0x88 */
void grcFvf::SetTangent(int index, bool isUsed, uint32_t format) {
    SetChannel(kTangent0 + index, isUsed, format == kDefaultFormat ? grcdsFloat3 : format);
}
