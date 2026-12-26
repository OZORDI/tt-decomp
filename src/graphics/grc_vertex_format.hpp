/**
 * grc_vertex_format.hpp — What a vertex consists of
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "graphics/grc_device.hpp"
#include "platform/layout.h"

namespace rage { struct ResourceMap; }
using grcResourceMap = rage::ResourceMap;

extern const int32_t g_grcDataFormatSizes[8];  // @ 0x8202D9A8  bytes, by grcDataFormat

/** Flexible vertex format: which channels a vertex has, and how each is stored. 20 bytes. */
struct grcFvf {
    enum Channel {
        kPosition = 0,
        kBlendWeights = 1,
        kBlendIndices = 2,
        kNormal = 3,
        kDiffuse = 4,
        kSpecular = 5,
        kTexture0 = 6,    // 8 of them
        kTangent0 = 14,   // 8
        kBinormal0 = 22,  // 8
        kChannelCount = 30,
        kTextureCount = 8,
    };
    /** Instead of a grcDataFormat: the usual one of a channel. */
    enum { kDefaultFormat = 8 };

    uint32_t m_channels;        // +0x00  bit n = channel n
    uint16_t m_formats[6];      // +0x04  3 bits for each channel, a grcDataFormat
    uint8_t  m_stride;          // +0x10  bytes of a vertex
    uint8_t  m_flags;           // +0x11  1 = the position is already transformed
    bool     m_bAligned;        // +0x12  round vertices up to 16 bytes
    uint8_t  m_reservedAfterAligned;  // +0x13  only cleared, purpose unknown

    grcFvf() : m_channels(0), m_formats(), m_stride(0), m_flags(0), m_bAligned(false), m_reservedAfterAligned(0) {}
    /** For an object that a resource file already filled in. */
    explicit grcFvf(const grcResourceMap&) {}

    bool Has(int channel) const { return (m_channels & (1u << channel)) == (1u << channel); }
    /** @ 0x820F39E0 */
    int GetFormat(int channel) const;
    /** Bytes of a channel; 0 if the vertices do not have it. @ 0x820F3A40 */
    int GetSize(int channel) const;

    // The same two, for places where the original has them inline.
    int GetFormatInline(int channel) const {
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
    int GetSizeInline(int channel) const {
        return Has(channel) ? g_grcDataFormatSizes[GetFormatInline(channel)] : 0;
    }

    /** Writes what differs between formats, without zeros, as text. Returns the length. @ 0x82158240 */
    int WriteName(char* pName) const;

    /** @ 0x82158150 */
    grcFvf* SetFormat(int channel, uint32_t format);
    /** @ 0x821581D0 */
    void UpdateStride();
    void SetChannel(int channel, bool isUsed, uint32_t format) {
        SetFormat(channel, format);
        if (isUsed) {
            m_channels |= 1u << channel;
        } else {
            m_channels &= ~(1u << channel);
        }
        UpdateStride();
    }
    /** @ 0x82158040 */
    void SetPosition(bool isUsed, uint32_t format = kDefaultFormat);
    /** @ 0x821580C8 */
    void SetTangent(int index, bool isUsed, uint32_t format = kDefaultFormat);
};
TT_ASSERT_SIZE(grcFvf, 20);
