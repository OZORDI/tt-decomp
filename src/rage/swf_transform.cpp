/**
 * swf_transform.cpp — matrices and colour changes of the Flash player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/swf_internal.hpp"
#include "rage/math/rounded_product.hpp"

#include <cmath>

namespace rage {

constexpr float kDegreesPerRadian = 57.2957764f;
constexpr float kRadiansPerDegree = 0.0174532924f;

/** swfMATRIX::SetRotation @ 0x823FA2A0 | size: 0x80 */
void swfMATRIX::SetRotation(float degrees) {
    const float cosine = cosf(degrees * kRadiansPerDegree);
    const float sine = sinf(degrees * kRadiansPerDegree);
    m_a = cosine;
    m_b = sine;
    m_c = -sine;
    m_d = cosine;
    m_x = 0.0f;
    m_y = 0.0f;
}

/** swfMATRIX::SetProduct @ 0x823FA1E0 | size: 0xC0  neither argument may be this matrix */
void swfMATRIX::SetProduct(const swfMATRIX& first, const swfMATRIX& second) {
    m_a = first.m_a * second.m_a + RoundedProduct(first.m_b, second.m_c);
    m_b = first.m_b * second.m_d + RoundedProduct(first.m_a, second.m_b);
    m_c = first.m_d * second.m_c + RoundedProduct(first.m_c, second.m_a);
    m_d = first.m_d * second.m_d + RoundedProduct(first.m_c, second.m_b);
    m_x = first.m_y * second.m_c + RoundedProduct(first.m_x, second.m_a) + second.m_x;
    m_y = first.m_y * second.m_d + RoundedProduct(first.m_x, second.m_b) + second.m_y;
}

void swfCXFORM::SetIdentity() {
    for (int i = 0; i < 4; ++i) {
        m_multiply[i] = 0x40;
        m_add[i] = 0;
    }
}

/** swfCXFORM::SetProduct @ 0x823FAE98 | size: 0x180 */
void swfCXFORM::SetProduct(const swfCXFORM& local, const swfCXFORM& parent, uint32_t rgb, uint8_t alpha) {
    const int scale[4] = {
        static_cast<int>(rgb >> 16 & 0xFF),
        static_cast<int>(rgb >> 8 & 0xFF),
        static_cast<int>(rgb & 0xFF),
        alpha,
    };
    for (int i = 0; i < 4; ++i) {
        m_add[i] = static_cast<int8_t>((local.m_add[i] * parent.m_multiply[i] >> 6) + parent.m_add[i]);
        const int8_t factor = static_cast<int8_t>(local.m_multiply[i] * parent.m_multiply[i] >> 6);
        m_multiply[i] = static_cast<int8_t>(factor * scale[i] / 255);
    }
}

/** swfDRAWSTATE::swfDRAWSTATE @ 0x823FA320 | size: 0x100 */
swfDRAWSTATE::swfDRAWSTATE()
    : m_localMatrix{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
      m_worldMatrix{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f},
      m_color{0xFF, 0xFF, 0xFF, 0xFF},
      m_shear{1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f} {
    m_localColor.SetIdentity();
    m_worldColor.SetIdentity();
}

/** swfDRAWSTATE::UpdateMatrix @ 0x823FB018 | size: 0x138 */
void swfDRAWSTATE::UpdateMatrix() {
    swfMATRIX rotation;
    rotation.SetRotation(m_rotation != 0.0f ? m_rotation : m_placedRotation);

    float scaleX = m_scaleX;
    float scaleY = m_scaleY;
    if (scaleX == 100.0f && scaleY == 100.0f) {
        scaleX = m_placedScaleX;
        scaleY = m_placedScaleY;
    }
    const swfMATRIX scale = {scaleX * 0.01f, 0.0f, 0.0f, scaleY * 0.01f, 0.0f, 0.0f};

    swfMATRIX rotatedShear;
    swfMATRIX result;
    rotatedShear.SetProduct(m_shear, rotation);
    result.SetProduct(scale, rotatedShear);
    m_localMatrix = result;
    m_localMatrix.m_x = m_x + m_placedX;
    m_localMatrix.m_y = m_y + m_placedY;
    m_bMatrixChanged = false;
}

static float InverseLength(float x, float y) {
    const float square = y * y + RoundedProduct(x, x);
    return square == 0.0f ? 0.0f : 1.0f / sqrtf(square);
}

/** swfDRAWSTATE::SetPlacement @ 0x82407C60 | size: 0x230 */
void swfDRAWSTATE::SetPlacement(const swfMATRIX& matrix) {
    m_localMatrix = matrix;
    m_placedRotation = 0.0f;

    // Turn the matrix back until its second row points along the y axis.
    swfMATRIX rest = matrix;
    swfMATRIX rotation;
    for (;;) {
        const float inverseLength = InverseLength(rest.m_d, -rest.m_c);
        const float x = inverseLength * rest.m_d;
        const float y = inverseLength * -rest.m_c;
        const float correction = InverseLength(x, y);
        const float degrees = RoundedProduct(asinf(correction * y), kDegreesPerRadian);
        m_placedRotation += degrees;
        if (!(degrees > 1.0e-6f || degrees < -1.0e-6f)) {
            break;
        }
        rotation.SetRotation(-degrees);
        const swfMATRIX turned = rest;
        rest.SetProduct(turned, rotation);
    }

    m_placedScaleX = rest.m_a * 100.0f;
    m_placedScaleY = rest.m_d * 100.0f;
    m_shear.m_a = 1.0f;
    m_shear.m_b = rest.m_b;
    m_shear.m_c = rest.m_c;
    m_shear.m_d = 1.0f;
    if (rest.m_c < -0.01f || rest.m_c > 0.01f || rest.m_b < -0.01f || rest.m_b > 0.01f) {
        rotation.SetRotation(m_placedRotation * 0.5f);
        const swfMATRIX shear = m_shear;
        m_shear.SetProduct(shear, rotation);
    }

    m_placedX = matrix.m_x;
    m_placedY = matrix.m_y;
    m_bMatrixChanged = true;
    UpdateMatrix();
}

}  // namespace rage
