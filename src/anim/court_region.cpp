/**
 * court_region.cpp - tree of rounded rectangles on the ground
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "court_region.hpp"

#include <cmath>

/**
 * CourtRegion::IsPointAllowed @ 0x821DA2A0 | size: 0x128
 *
 * The margin shrinks an area on all sides and grows an obstacle.
 */
bool CourtRegion::IsPointAllowed(float x, float z) const {
    if (m_isArea) {
        const float reachX = fmaf(m_sizeX, 0.5f, -m_margin);
        const float reachZ = fmaf(m_sizeZ, 0.5f, -m_margin);
        const bool isInside = x <= m_centerX + reachX && x >= m_centerX - reachX &&
                              z <= m_centerZ + reachZ && z >= m_centerZ - reachZ;
        if (!isInside) {
            return false;
        }
    } else if (!IsPointClear(x, z)) {
        return false;
    }

    for (const CourtRegion* child = m_firstChild; child != nullptr; child = child->m_nextSibling) {
        if (!child->IsPointAllowed(x, z)) {
            return false;
        }
    }
    return true;
}

/** CourtRegion::IsPointClear @ 0x821DA3C8 | size: 0x1A4 */
bool CourtRegion::IsPointClear(float x, float z) const {
    const float halfX = m_sizeX * 0.5f;
    const float halfZ = m_sizeZ * 0.5f;
    const float reachX = m_margin + halfX;
    const float reachZ = m_margin + halfZ;
    if (x >= m_centerX + reachX || x <= m_centerX - reachX ||
        z >= m_centerZ + reachZ || z <= m_centerZ - reachZ) {
        return true;
    }

    // Past a corner the distance to that corner decides.
    float cornerX;
    if (x > m_centerX + halfX) {
        cornerX = m_centerX + halfX;
    } else if (x < m_centerX - halfX) {
        cornerX = m_centerX - halfX;
    } else {
        return false;
    }
    float cornerZ;
    if (z > m_centerZ + halfZ) {
        cornerZ = m_centerZ + halfZ;
    } else if (z < m_centerZ - halfZ) {
        cornerZ = m_centerZ - halfZ;
    } else {
        return false;
    }
    const float offsetX = cornerX - x;
    const float offsetZ = cornerZ - z;
    return fmaf(offsetZ, offsetZ, offsetX * offsetX) >= m_margin * m_margin;
}
