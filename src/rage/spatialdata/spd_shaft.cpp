/**
 * spd_shaft.cpp — the planes around what a rectangle of the screen shows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/spatialdata/spd_shaft.hpp"

#include "graphics/grc_matrix.hpp"
#include "rage/misc/rage_cm_types.hpp"

namespace rage {

/** Transforms a plane by a rotation and a translation. @ 0x821225A8 | size: 0x100 */
void spdPlane_Transform(phVec4* plane, const phMat44* matrix) {
    const phVec4 point = phTransformPoint(*matrix, phScale3(*plane, plane->w));
    const phVec4 normal = phRotate(*matrix, *plane);
    *plane = {normal.x, normal.y, normal.z, phDot3(normal, point)};
}

// =============================================================================
// rage::spdApical
// =============================================================================

spdApical::spdApical()
    : m_left(0.0f),
      m_right(0.0f),
      m_top(0.0f),
      m_bottom(0.0f),
      m_camera(reinterpret_cast<const phMat44&>(g_identityMatrix)) {
}

/** Takes the matrices and the near plane for m_camera. @ 0x823D5160 | size: 0x1B4 */
void spdApical::UpdateMatrices(const cameraViewport& viewport) {
    // m_viewProjection holds the camera with its fourth column for a moment.
    phMat44& camera = m_viewProjection;
    for (int i = 0; i < 4; i++) {
        const phVec4& row = m_camera.row[i];
        camera.row[i] = {row.x, row.y, row.z, i == 3 ? 1.0f : 0.0f};
    }
    const phVec4& position = camera.row[3];

    phMat44& view = m_view;
    view.row[0] = {camera.row[0].x, camera.row[1].x, camera.row[2].x, 0.0f};
    view.row[1] = {camera.row[0].y, camera.row[1].y, camera.row[2].y, 0.0f};
    view.row[2] = {camera.row[0].z, camera.row[1].z, camera.row[2].z, 0.0f};
    view.row[3] = {-phDot3(camera.row[0], position), -phDot3(camera.row[1], position),
                   -phDot3(camera.row[2], position), 1.0f};
    grcMultiply(reinterpret_cast<cameraMatrix44&>(m_viewProjection), viewport.m_projection,
                reinterpret_cast<const cameraMatrix44&>(view));

    m_nearPlane = {0.0f, 0.0f, 1.0f, -viewport.m_nearClip};
    spdPlane_Transform(&m_nearPlane, &m_camera);
}

/** @ 0x821226A8 | size: 0x88 */
void spdApical::SetCamera(const cameraViewport& viewport, const phMat44& camera) {
    m_camera = camera;
    grcInvert(reinterpret_cast<cmMatrix34&>(m_worldToCamera),
              reinterpret_cast<const cmMatrix34&>(m_camera));
    UpdateMatrices(viewport);
}

/** @ 0x82122730 | size: 0x8 */
void spdApical::SetLeft(float left) {
    m_left = left;
}

/** @ 0x82122738 | size: 0x8 */
void spdApical::SetRight(float right) {
    m_right = right;
}

/** @ 0x82122740 | size: 0x8 */
void spdApical::SetTop(float top) {
    m_top = top;
}

/** @ 0x82122748 | size: 0x8 */
void spdApical::SetBottom(float bottom) {
    m_bottom = bottom;
}

// =============================================================================
// rage::spdShaft
// =============================================================================

/** @ 0x82122798 | size: 0x120 */
spdShaft::spdShaft()
    : m_distance(0.0f),
      m_reservedAfterDistance(0.0f),
      m_tanHalfHorizontal(0.0f),
      m_tanHalfVertical(0.0f),
      m_reservedAfterTangents(0.0f),
      m_reservedBeforeWidth(0.0f),
      m_width(0.0f),
      m_height(0.0f),
      m_reservedAfterVectors(0.0f),
      m_isCacheValid(false),
      m_reservedFlag(false) {
    for (phVec4& vector : m_reservedVectors) {
        vector.x = 0.0f;
        vector.y = 0.0f;
        vector.z = 0.0f;
    }
    for (int i = 0; i < kPlaneCount; i++) {
        m_localPlanes[i] = {};
        m_planes[i] = {};
    }
    for (phVec4& vector : m_reservedAfterPlanes) {
        vector = {};
    }
}

/** @ 0x821228B8 | size: 0x58 */
void spdShaft::SetCamera(const cameraViewport& viewport, const phMat44& camera) {
    spdApical::SetCamera(viewport, camera);
    for (int i = 0; i < kPlaneCount; i++) {
        m_planes[i] = m_localPlanes[i];
        spdPlane_Transform(&m_planes[i], &m_camera);
    }
    m_isCacheValid = false;
}

/**
 * Sets the plane through `point` that has `parallelNormal`, or in perspective that contains the camera and `axis`.
 * Both are in the space of the camera. What is inside is behind the plane in perspective, like behind the near plane,
 * but in front of a plane with `parallelNormal`.
 */
inline void spdShaft::SetPlane(Plane index, const phVec4& point, const phVec4& parallelNormal, const phVec4& axis) {
    const phVec4 normal = m_isParallel ? parallelNormal : phNormalize3(phCross3(point, axis));
    phVec4* plane = &m_localPlanes[index];
    *plane = {normal.x, normal.y, normal.z, phDot3(normal, point)};
    m_planes[index] = *plane;
    spdPlane_Transform(&m_planes[index], &m_camera);
    m_isCacheValid = false;
}

/** @ 0x823D4B68 | size: 0x180 */
void spdShaft::SetLeft(float left) {
    m_left = left;
    const float width = m_tanHalfHorizontal * m_distance * 2.0f;
    const phVec4 point = {left / m_width * width - width * 0.5f, 0.0f, -m_distance, 0.0f};
    SetPlane(kLeft, point, {1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f, 0.0f});
}

/** @ 0x823D4CE8 | size: 0x180 */
void spdShaft::SetRight(float right) {
    m_right = right;
    const float width = m_tanHalfHorizontal * m_distance * 2.0f;
    const phVec4 point = {right / m_width * width - width * 0.5f, 0.0f, -m_distance, 0.0f};
    SetPlane(kRight, point, {-1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f});
}

/** @ 0x823D4E68 | size: 0x180 */
void spdShaft::SetTop(float top) {
    m_top = top;
    const float height = m_tanHalfVertical * m_distance * 2.0f;
    const phVec4 point = {0.0f, -(top / m_height * height - height * 0.5f), -m_distance, 0.0f};
    SetPlane(kTop, point, {0.0f, -1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f, 0.0f});
}

/** @ 0x823D4FE8 | size: 0x178 */
void spdShaft::SetBottom(float bottom) {
    m_bottom = bottom;
    const float height = m_tanHalfVertical * m_distance * 2.0f;
    const phVec4 point = {0.0f, -(bottom / m_height * height - height * 0.5f), -m_distance, 0.0f};
    SetPlane(kBottom, point, {0.0f, 1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f});
}

} // namespace rage
