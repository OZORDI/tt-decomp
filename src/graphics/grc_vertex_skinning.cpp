/**
 * grc_vertex_skinning.cpp - moves vertices with a skeleton without a shader
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "graphics/grc_vertex_buffer.hpp"
#include "rage/math/dot_product.hpp"
#include "rage/math/rounded_product.hpp"

#include <cstring>

/**
 * v * matrix, with w = 1. The original does this for directions too, so they get the translation as well.
 * Each lane is one vmsum4fp, so it is rounded once.
 */
static grcVector3 Transform(const grcVector4& v, const float (&matrix)[16]) {
    const grcVector4 point = {v.x, v.y, v.z, 1.0f};
    float result[3];
    for (int column = 0; column < 3; ++column) {
        const grcVector4 lane = {matrix[column], matrix[4 + column], matrix[8 + column], matrix[12 + column]};
        result[column] = rage::DotProduct4(point, lane);
    }
    return {result[0], result[1], result[2]};
}

/** A channel of the vertex at the cursor that is stored as a vector, or 0 if the format does not have it. */
static grcVector4 ReadCursorVector(grcVertexBuffer& buffer, int channel) {
    grcVector4 result = {0.0f, 0.0f, 0.0f, 0.0f};
    if (buffer.m_pFormat->Has(channel)) {
        if (!buffer.m_bLocked) {
            buffer.Lock();
        }
        memcpy(&result, buffer.m_pCursor + buffer.m_offsets[channel], sizeof(result));
    }
    return result;
}

/** grcVertexBuffer::Skin @ 0x82155510 | size: 0x4D8 */
void grcVertexBuffer::Skin(const float (*pMatrices)[16], int /*matrixCount*/, const uint16_t* pBones, int /*unused*/,
                           int count, grcVertexBuffer* pTarget) {
    if (!m_bLocked) {
        Lock();
    }
    MoveCursorToStart();
    grcVertexBuffer& target = pTarget != nullptr ? *pTarget : *this;
    if (pTarget != nullptr) {
        target.MoveCursorToStart();
    }

    for (int i = 0; i < count; ++i) {
        uint32_t bones = 0xFFFFFFFF;    // four indices, packed as a colour
        if (m_pFormat->Has(grcFvf::kBlendIndices)) {
            if (!m_bLocked) {
                Lock();
            }
            memcpy(&bones, m_pCursor + m_offsets[grcFvf::kBlendIndices], sizeof(bones));
        }
        const grcVector4 weights = ReadCursorVector(*this, grcFvf::kBlendWeights);
        const float* const pX = pMatrices[pBones[bones >> 16 & 0xFF]];
        const float* const pY = pMatrices[pBones[bones >> 8 & 0xFF]];
        const float* const pZ = pMatrices[pBones[bones & 0xFF]];
        const float* const pW = pMatrices[pBones[bones >> 24]];
        float matrix[16];
        for (int j = 0; j < 16; ++j) {
            matrix[j] = rage::RoundedProduct(pX[j], weights.x) + rage::RoundedProduct(pY[j], weights.y) +
                        rage::RoundedProduct(pZ[j], weights.z) + rage::RoundedProduct(pW[j], weights.w);
        }

        const grcVector4 position = ReadCursorVector(*this, grcFvf::kPosition);
        const grcVector4 normal = GetCursorNormal();
        const grcVector4 tangent = ReadCursorVector(*this, grcFvf::kTangent0);
        const grcVector3 newPosition = Transform(position, matrix);
        const grcVector3 newNormal = Transform(normal, matrix);
        const grcVector3 newTangent = Transform(tangent, matrix);

        // The fourth number is a leftover without meaning. It is written if the target stores four of them.
        const grcVector4 storedPosition = {newPosition.x, newPosition.y, newPosition.z, position.x};
        const grcVector4 storedNormal = {newNormal.x, newNormal.y, newNormal.z, normal.x};
        const grcVector4 storedTangent = {newTangent.x, newTangent.y, newTangent.z, tangent.x};
        if (target.m_pFormat->Has(grcFvf::kPosition)) {
            if (!target.m_bLocked) {
                target.Lock();
            }
            memcpy(target.m_pCursor + target.m_offsets[grcFvf::kPosition], &storedPosition,
                   target.m_sizes[grcFvf::kPosition]);
        }
        if (target.m_pFormat->Has(grcFvf::kNormal)) {
            if (!target.m_bLocked) {
                target.Lock();
            }
            memcpy(target.m_pCursor + target.m_offsets[grcFvf::kNormal], &storedNormal, sizeof(storedNormal));
        }
        target.SetCursorTangent(0, &storedTangent.x);

        m_pCursor += m_stride;
        if (&target != this) {
            target.m_pCursor += target.m_stride;
        }
    }
}
