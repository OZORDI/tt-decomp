/**
 * camera_bounds.cpp — keeps the camera of a replay inside the hall
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "camera_bounds.hpp"

#include <cmath>
#include <cstring>

#include "physics/ph_segment_tests.hpp"
#include "rage/animation/anim_math.hpp"

using rage::cmMatrix34;
using rage::cmVec4;

extern void* g_pGameData;                                     // @ 0x825EAB28
void Matrix_RotateLocalZ(phMat44* matrix, float angle);       // @ 0x82175D88
extern "C" void nop_8240E6D0(const char* format, ...);        // debug text, compiled out

namespace {

/** Part of the object at *0x825EAB28. */
struct MatchHallView {
    uint8_t  m_unk00[0x28];
    uint32_t m_hall;                                          // +0x28
};

struct HallBox {
    cmVec4 m_min;
    cmVec4 m_max;
};

constexpr uint32_t kHallCount = 20;

/** The space for the camera in each hall. @ 0x825CAA70 */
constexpr HallBox kHallBoxes[kHallCount] = {
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-10.0f, 0.0f, -11.0f}, {10.0f, 6.0f, 11.0f}},
    {{-5.3f, 0.0f, -9.4f}, {5.5f, 4.0f, 10.0f}},
    {{-4.0f, 0.0f, -8.8f}, {4.7f, 3.0f, 5.7f}},
    {{-5.0f, 0.0f, -6.0f}, {5.0f, 3.2f, 6.0f}},
    {{-5.0f, 0.0f, -7.2f}, {5.0f, 3.8f, 7.5f}},
    {{-4.2f, 0.0f, -6.0f}, {4.2f, 3.0f, 6.0f}},
    {{-4.2f, 0.0f, -5.6f}, {5.4f, 3.0f, 6.0f}},
    {{-7.0f, 0.0f, -7.9f}, {5.5f, 5.0f, 7.0f}},
    {{-5.0f, 0.0f, -6.2f}, {3.4f, 3.5f, 6.2f}},
    {{-5.0f, 0.0f, -9.0f}, {5.0f, 3.0f, 8.4f}},
    {{-4.8f, 0.0f, -9.9f}, {4.6f, 3.0f, 6.9f}},
    {{-4.8f, 0.0f, -6.5f}, {4.6f, 3.0f, 5.5f}},
    {{-3.0f, 0.0f, -6.1f}, {4.9f, 3.0f, 6.1f}},
};

const cmVec4 kWorldUp = {0.0f, 1.0f, 0.0f, 0.0f};             // @ 0x825CB7A0

/** The larger and the smaller of two numbers; the limit if the value is not a number. */
float AtLeast(float value, float limit) { return value - limit >= 0.0f ? value : limit; }
float AtMost(float value, float limit) { return value - limit >= 0.0f ? limit : value; }

cmVec4 Cross(const cmVec4& a, const cmVec4& b) {
    return {std::fma(-a.z, b.y, a.y * b.z), std::fma(-a.x, b.z, a.z * b.x), std::fma(-a.y, b.x, a.x * b.y), 0.0f};
}

bool IsZero(const cmVec4& v) {
    return v.x == 0.0f && v.y == 0.0f && v.z == 0.0f;
}

const phVec4* ToPh(const cmVec4& v) {
    return reinterpret_cast<const phVec4*>(&v);
}

}  // namespace

/** geomBoxes::TestSegmentToBox @ 0x82176138 | size: 0x224 */
bool geomBoxes::TestSegmentToBox(const cmVec4& start, const cmVec4& delta, const cmVec4& boxMin, const cmVec4& boxMax,
                                 bool /*unused*/, cmVec4* pExit) {
    float first, last;
    phVec4 firstNormal, lastNormal;
    int firstSide, lastSide;
    const int hits = phBox_TestSegment(ToPh(start), ToPh(delta), ToPh(boxMin), ToPh(boxMax), &first, &firstNormal,
                                       &firstSide, &last, &lastNormal, &lastSide);
    if (hits == 1) {
        bool isLeaving = false;
        switch (firstSide) {
            case 0: isLeaving = delta.x > 0.0f; break;
            case 1: isLeaving = delta.x < 0.0f; break;
            case 2: isLeaving = delta.y > 0.0f; break;
            case 3: isLeaving = delta.y < 0.0f; break;
            case 4: isLeaving = delta.z > 0.0f; break;
            case 5: isLeaving = delta.z < 0.0f; break;
            default: break;
        }
        if (!isLeaving) {
            return false;
        }
        if (first >= 0.0f) {
            *pExit = start + delta * first;
            return true;
        }
        if (last >= 0.0f) {
            nop_8240E6D0("geomBoxes::TestSegmentToBox() - single hit returned in t2=%f", last);
            *pExit = start + delta * last;
            return true;
        }
        return false;
    }
    if (hits == 2) {
        *pExit = start + delta * (first > last ? first : last);
        return true;
    }
    return false;
}

/** LimitCameraPosition @ 0x82176360 | size: 0x180 (was phBoundCapsule_6360_wrh) */
bool LimitCameraPosition(const cmVec4& position, const cmVec4& boxMin, const cmVec4& boxMax, const boxSides& minSides,
                         const boxSides& maxSides, cmVec4* pResult) {
    constexpr cmVec4 kConeSize = {4.7f, 2.2f, 6.0f, 0.0f};    // @ 0x825CACF0
    constexpr float kMaxDistance = 2.0f;

    // The farther from the table, the higher.
    const float distanceX = AtMost(AtLeast(std::fabs(position.x) / kConeSize.x, 0.0f), kMaxDistance);
    const float distanceZ = AtMost(AtLeast(std::fabs(position.z) / kConeSize.z, 0.0f), kMaxDistance);
    const float minHeight = AtLeast(kConeSize.y * distanceX, kConeSize.y * distanceZ);

    *pResult = position;
    if (minSides.m_x) {
        pResult->x = AtLeast(pResult->x, boxMin.x);
    }
    if (minSides.m_y) {
        pResult->y = AtLeast(pResult->y, minHeight);
    }
    if (minSides.m_z) {
        pResult->z = AtLeast(pResult->z, boxMin.z);
    }
    if (maxSides.m_x) {
        pResult->x = AtMost(pResult->x, boxMax.x);
    }
    if (maxSides.m_y) {
        pResult->y = AtMost(pResult->y, boxMax.y);
    }
    if (maxSides.m_z) {
        pResult->z = AtMost(pResult->z, boxMax.z);
    }
    return !(position.x == pResult->x && position.y == pResult->y && position.z == pResult->z);
}

/** KeepCameraInHall @ 0x82175E38 | size: 0x300 (was phBoundCapsule_5E38_g) */
cmMatrix34 KeepCameraInHall(const cmMatrix34& camera, const boxSides& minSides, const boxSides& maxSides) {
    constexpr float kViewDistance = 50.0f;
    cmMatrix34 result = camera;
    const cmVec4* const pRows = camera.m_aRows;
    const cmVec4& position = pRows[3];

    const uint32_t hall = static_cast<const MatchHallView*>(g_pGameData)->m_hall;
    if (hall >= kHallCount) {
        return result;
    }
    const HallBox& box = kHallBoxes[hall];
    if (!LimitCameraPosition(position, box.m_min, box.m_max, minSides, maxSides, &result.m_aRows[3])) {
        return result;
    }

    // The roll is the angle between the camera's right and a level one.
    cmVec4 levelRight = Cross(kWorldUp, pRows[2]);
    levelRight = IsZero(levelRight) ? pRows[0] : levelRight * (1.0f / std::sqrt(cmDot3(levelRight, levelRight)));
    cmVec4 levelBack = Cross(kWorldUp, pRows[1]);
    if (IsZero(levelBack)) {
        levelBack = pRows[2];
    }
    const float cosine = AtMost(AtLeast(cmDot3(levelRight, pRows[0]), -1.0f), 1.0f);
    const float angle = static_cast<float>(std::acos(cosine));
    const float roll = cmDot3(levelBack, pRows[2]) < 0.0f ? -angle : angle;

    // Look at the same point of the wall.
    const cmVec4 delta = pRows[2] * -kViewDistance;
    cmVec4 target = position + delta;
    geomBoxes::TestSegmentToBox(position, delta, box.m_min, box.m_max, true, &target);
    const cmVec4 direction = target - result.m_aRows[3];
    Matrix_LookAlong(&result.m_aRows[0].x, &direction.x, &kWorldUp.x);
    Matrix_RotateLocalZ(reinterpret_cast<phMat44*>(&result), roll);
    return result;
}
