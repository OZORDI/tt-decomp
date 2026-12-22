/**
 * court_region.hpp - tree of rounded rectangles on the ground
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * A rectangle in the x/z plane. A region is either an area to stay in or an
 * obstacle to stay out of; all its children must agree as well.
 */
struct CourtRegion {
    uint8_t            m_pad00[8];     // +0x00
    const CourtRegion* m_nextSibling;  // +0x08
    const CourtRegion* m_firstChild;   // +0x0C
    uint8_t            m_isArea;       // +0x10  0 = obstacle
    float              m_margin;       // +0x14
    float              m_centerX;      // +0x18
    float              m_centerZ;      // +0x1C
    float              m_sizeX;        // +0x20
    float              m_sizeZ;        // +0x24

    /** True when a point is allowed by this region and everything below it. @ 0x821DA2A0 */
    bool IsPointAllowed(float x, float z) const;

    /** True when a point is at least m_margin away from the rectangle. @ 0x821DA3C8 */
    bool IsPointClear(float x, float z) const;
};
