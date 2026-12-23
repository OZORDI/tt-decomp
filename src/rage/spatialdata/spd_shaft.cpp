/**
 * spd_shaft.cpp — the planes around what a rectangle of the screen shows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/spatialdata/spd_shaft.hpp"

#include "graphics/grc_matrix.hpp"

extern "C" void rage_free(void* ptr);  // @ 0x820C00C0

namespace rage {

static constexpr uint32_t kVtableApical = 0x82032F48;
static constexpr uint32_t kVtableShaft = 0x82032F68;

/** Transforms a plane by a rotation and a translation. @ 0x821225A8 | size: 0x100 */
void spdPlane_Transform(phVec4* plane, const phMat44* matrix) {
    const phVec4 point = phTransformPoint(*matrix, phScale3(*plane, plane->w));
    const phVec4 normal = phRotate(*matrix, *plane);
    *plane = {normal.x, normal.y, normal.z, phDot3(normal, point)};
}

// =============================================================================
// rage::spdApical
// =============================================================================

/** @ 0x82122750 | size: 0x48 */
void* spdApical_Delete(spdApicalLayout* apical, uint32_t flags) {
    apical->m_pVtable = kVtableApical;
    if ((flags & 1) != 0) {
        rage_free(apical);
    }
    return apical;
}

/** Takes the matrices for m_camera. The object has to be a spdShaft. @ 0x823D5160 | size: 0x1B4 */
void spdApical_UpdateMatrices(spdApicalLayout* apical, const cameraViewport* viewport) {
    // m_viewProjection holds the camera with its fourth column for a moment.
    phMat44& camera = apical->m_viewProjection;
    for (int i = 0; i < 4; i++) {
        const phVec4& row = apical->m_camera.row[i];
        camera.row[i] = {row.x, row.y, row.z, i == 3 ? 1.0f : 0.0f};
    }
    const phVec4& position = camera.row[3];

    phMat44& view = apical->m_view;
    view.row[0] = {camera.row[0].x, camera.row[1].x, camera.row[2].x, 0.0f};
    view.row[1] = {camera.row[0].y, camera.row[1].y, camera.row[2].y, 0.0f};
    view.row[2] = {camera.row[0].z, camera.row[1].z, camera.row[2].z, 0.0f};
    view.row[3] = {-phDot3(camera.row[0], position), -phDot3(camera.row[1], position),
                   -phDot3(camera.row[2], position), 1.0f};
    grcMultiply(reinterpret_cast<cameraMatrix44&>(apical->m_viewProjection), viewport->m_projection,
                reinterpret_cast<const cameraMatrix44&>(view));

    phVec4* nearPlane = &static_cast<spdShaftLayout*>(apical)->m_nearPlane;
    *nearPlane = {0.0f, 0.0f, 1.0f, -viewport->m_nearClip};
    spdPlane_Transform(nearPlane, &apical->m_camera);
}

/** @ 0x821226A8 | size: 0x88 */
void spdApical_SetCamera(spdApicalLayout* apical, const cameraViewport* viewport, const phMat44* camera) {
    apical->m_camera = *camera;
    grcInvert(reinterpret_cast<cmMatrix34&>(apical->m_worldToCamera),
              reinterpret_cast<const cmMatrix34&>(apical->m_camera));
    spdApical_UpdateMatrices(apical, viewport);
}

/** @ 0x82122730 | size: 0x8 */
void spdApical_SetLeft(spdApicalLayout* apical, float left) {
    apical->m_left = left;
}

/** @ 0x82122738 | size: 0x8 */
void spdApical_SetRight(spdApicalLayout* apical, float right) {
    apical->m_right = right;
}

/** @ 0x82122740 | size: 0x8 */
void spdApical_SetTop(spdApicalLayout* apical, float top) {
    apical->m_top = top;
}

/** @ 0x82122748 | size: 0x8 */
void spdApical_SetBottom(spdApicalLayout* apical, float bottom) {
    apical->m_bottom = bottom;
}

// =============================================================================
// rage::spdShaft
// =============================================================================

/** @ 0x82122798 | size: 0x120 */
void spdShaft_Constructor(spdShaftLayout* shaft) {
    shaft->m_left = 0.0f;
    shaft->m_right = 0.0f;
    shaft->m_top = 0.0f;
    shaft->m_bottom = 0.0f;
    shaft->m_camera = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {}}};
    shaft->m_distance = 0.0f;
    shaft->m_unk134 = 0.0f;
    shaft->m_tanHalfHorizontal = 0.0f;
    shaft->m_tanHalfVertical = 0.0f;
    shaft->m_unk140 = 0.0f;
    shaft->m_unk144 = 0.0f;
    shaft->m_width = 0.0f;
    shaft->m_height = 0.0f;
    shaft->m_pVtable = kVtableShaft;
    for (phVec4& vector : shaft->m_unk290) {
        vector.x = 0.0f;
        vector.y = 0.0f;
        vector.z = 0.0f;
    }
    shaft->m_unk2B0 = 0.0f;
    for (int i = 0; i < spdShaftLayout::kPlaneCount; i++) {
        shaft->m_localPlanes[i] = {};
        shaft->m_planes[i] = {};
    }
    for (phVec4& vector : shaft->m_unk210) {
        vector = {};
    }
    shaft->m_unk2C0 = 0;
    shaft->m_unk2C1 = 0;
}

/** @ 0x821228B8 | size: 0x58 */
void spdShaft_SetCamera(spdShaftLayout* shaft, const cameraViewport* viewport, const phMat44* camera) {
    spdApical_SetCamera(shaft, viewport, camera);
    for (int i = 0; i < spdShaftLayout::kPlaneCount; i++) {
        shaft->m_planes[i] = shaft->m_localPlanes[i];
        spdPlane_Transform(&shaft->m_planes[i], &shaft->m_camera);
    }
    shaft->m_unk2C0 = 0;
}

/**
 * Sets the plane through `point` that has `parallelNormal`, or in perspective that contains the camera and `axis`.
 * Both are in the space of the camera. What is inside is behind the plane in perspective, like behind the near plane,
 * but in front of a plane with `parallelNormal`.
 */
static inline void SetPlane(spdShaftLayout* shaft, spdShaftLayout::Plane index, const phVec4& point,
                            const phVec4& parallelNormal, const phVec4& axis) {
    const phVec4 normal = shaft->m_isParallel != 0 ? parallelNormal : phNormalize3(phCross3(point, axis));
    phVec4* plane = &shaft->m_localPlanes[index];
    *plane = {normal.x, normal.y, normal.z, phDot3(normal, point)};
    shaft->m_planes[index] = *plane;
    spdPlane_Transform(&shaft->m_planes[index], &shaft->m_camera);
    shaft->m_unk2C0 = 0;
}

/** @ 0x823D4B68 | size: 0x180 */
void spdShaft_SetLeft(spdShaftLayout* shaft, float left) {
    shaft->m_left = left;
    const float width = shaft->m_tanHalfHorizontal * shaft->m_distance * 2.0f;
    const phVec4 point = {left / shaft->m_width * width - width * 0.5f, 0.0f, -shaft->m_distance, 0.0f};
    SetPlane(shaft, spdShaftLayout::kLeft, point, {1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, -1.0f, 0.0f, 0.0f});
}

/** @ 0x823D4CE8 | size: 0x180 */
void spdShaft_SetRight(spdShaftLayout* shaft, float right) {
    shaft->m_right = right;
    const float width = shaft->m_tanHalfHorizontal * shaft->m_distance * 2.0f;
    const phVec4 point = {right / shaft->m_width * width - width * 0.5f, 0.0f, -shaft->m_distance, 0.0f};
    SetPlane(shaft, spdShaftLayout::kRight, point, {-1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f});
}

/** @ 0x823D4E68 | size: 0x180 */
void spdShaft_SetTop(spdShaftLayout* shaft, float top) {
    shaft->m_top = top;
    const float height = shaft->m_tanHalfVertical * shaft->m_distance * 2.0f;
    const phVec4 point = {0.0f, -(top / shaft->m_height * height - height * 0.5f), -shaft->m_distance, 0.0f};
    SetPlane(shaft, spdShaftLayout::kTop, point, {0.0f, -1.0f, 0.0f, 0.0f}, {-1.0f, 0.0f, 0.0f, 0.0f});
}

/** @ 0x823D4FE8 | size: 0x178 */
void spdShaft_SetBottom(spdShaftLayout* shaft, float bottom) {
    shaft->m_bottom = bottom;
    const float height = shaft->m_tanHalfVertical * shaft->m_distance * 2.0f;
    const phVec4 point = {0.0f, -(bottom / shaft->m_height * height - height * 0.5f), -shaft->m_distance, 0.0f};
    SetPlane(shaft, spdShaftLayout::kBottom, point, {0.0f, 1.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f, 0.0f});
}

} // namespace rage
