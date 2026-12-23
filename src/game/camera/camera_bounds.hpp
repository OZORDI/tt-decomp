/**
 * camera_bounds.hpp — keeps the camera of a replay inside the hall
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/misc/rage_cm_types.hpp"

/** Which of the three sides of a box count, by axis. */
struct boxSides {
    bool m_x;
    bool m_y;
    bool m_z;
};

/** geomBoxes — the name is from a message of the original. */
struct geomBoxes {
    /**
     * Where a line that starts in a box leaves it. A line that starts outside and passes through the box gives the
     * point at which it leaves. False, and no point, if it does neither.
     * @ 0x82176138
     */
    static bool TestSegmentToBox(const rage::cmVec4& start, const rage::cmVec4& delta, const rage::cmVec4& boxMin,
                                 const rage::cmVec4& boxMax, bool unused, rage::cmVec4* pExit);
};

/**
 * Moves a position into a box, but only across the sides that count. Its height has to be above a cone around the
 * table instead of the bottom of the box. True if it had to be moved.
 * @ 0x82176360
 */
bool LimitCameraPosition(const rage::cmVec4& position, const rage::cmVec4& boxMin, const rage::cmVec4& boxMax,
                         const boxSides& minSides, const boxSides& maxSides, rage::cmVec4* pResult);

/**
 * The camera at a place inside the hall of the match that looks at the same point of the wall and has the same roll.
 * It is the same camera if it is inside already.
 * @ 0x82175E38
 */
rage::cmMatrix34 KeepCameraInHall(const rage::cmMatrix34& camera, const boxSides& minSides, const boxSides& maxSides);
