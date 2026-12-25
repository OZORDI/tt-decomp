/**
 * ph_articulated_collider_state.cpp — render and sampler state accessors of the
 * Xbox 360 Direct3D device (0x82353A30-0x82355DF0).
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * These functions are not physics: symbols.txt groups them under
 * phArticulatedCollider, but signature matching identifies the per-sampler
 * getters as D3DDevice_GetSamplerState_*. The file keeps its name because it
 * was split from ph_articulated_collider.cpp.
 *
 * The names follow the D3DRS_ and D3DSAMP_ states of the Xbox 360 Direct3D: the
 * functions sit in the order of the two tables of states that the device has.
 * The name of the pair at +0x2F5C (SRGBWriteEnable) is inferred.
 *
 * Setters change the shadow copy of a GPU register and set a bit in one of the
 * 64-bit dirty masks at +0x20, +0x28 and +0x30, so that the register is sent
 * with the next draw. Float states pass as the bit pattern in an integer.
 */

#include "ph_field_access.hpp"

#include <stdint.h>
#include <string.h>

extern "C" void D3DDevice_SetScissorRect(void* device, void* scissorRect);  // @ 0x82355E08 (was grc_5E08)

namespace {

// Field of a register word; `mask` is given for the field moved to bit 0.
inline uint32_t GetBits(const void* device, uint32_t offset, uint32_t shift, uint32_t mask) {
    return (FieldAt<uint32_t>(device, offset) >> shift) & mask;
}

inline void SetBits(void* device, uint32_t offset, uint32_t shift, uint32_t mask, uint32_t value) {
    uint32_t& word = FieldAt<uint32_t>(device, offset);
    word = (word & ~(mask << shift)) | ((value & mask) << shift);
}

inline void MarkDirty(void* device, uint32_t maskOffset, uint32_t bit) {
    FieldAt<uint64_t>(device, maskOffset) |= 1ULL << (bit & 63);
}

// Word `field` of a sampler's fetch constant (0x18 bytes each, from +0x480).
inline uint32_t SamplerOffset(uint32_t sampler, uint32_t field) {
    return 0x480 + sampler * 0x18 + field;
}

inline uint32_t FloatBits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

}  // namespace

/** D3DDevice_SetRenderState_CullMode @ 0x82353A30 (was D3DDevice_SetState_2D88_0) | size: 0x28 */
void D3DDevice_SetRenderState_CullMode(void* device, uint32_t value) {
    SetBits(device, 0x2D88, 0, 0x7, value);
    MarkDirty(device, 0x28, 32);
}

/** D3DDevice_GetRenderState_CullMode @ 0x82353A58 (was D3DDevice_GetState_2D88_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_CullMode(const void* device) {
    return GetBits(device, 0x2D88, 0, 0x7);
}

/** D3DDevice_SetRenderState_FillMode @ 0x82353A68 (was D3DDevice_SetState_2D88_3) | size: 0x28 */
void D3DDevice_SetRenderState_FillMode(void* device, uint32_t value) {
    SetBits(device, 0x2D88, 3, 0xFF, value);
    MarkDirty(device, 0x28, 32);
}

/** D3DDevice_GetRenderState_FillMode @ 0x82353A90 (was D3DDevice_GetState_2D88_3) | size: 0xC */
uint32_t D3DDevice_GetRenderState_FillMode(const void* device) {
    return GetBits(device, 0x2D88, 3, 0xFF);
}

/** D3DDevice_SetRenderState_AlphaTestEnable @ 0x82353AA0 (was D3DDevice_SetState_2D7C_3) | size: 0x34 */
void D3DDevice_SetRenderState_AlphaTestEnable(void* device, uint32_t value) {
    SetBits(device, 0x2D7C, 3, 0x1, value);
    MarkDirty(device, 0x28, 35);
    MarkDirty(device, 0x30, 6);
}

/** D3DDevice_GetRenderState_AlphaTestEnable @ 0x82353AD8 (was D3DDevice_GetState_2D7C_3) | size: 0xC */
uint32_t D3DDevice_GetRenderState_AlphaTestEnable(const void* device) {
    return GetBits(device, 0x2D7C, 3, 0x1);
}

/** D3DDevice_GetRenderState_AlphaBlendEnable @ 0x82353B78 (was D3DDevice_GetState_2CBC_31) | size: 0xC */
uint32_t D3DDevice_GetRenderState_AlphaBlendEnable(const void* device) {
    return GetBits(device, 0x2CBC, 31, 0x1);
}

/** D3DDevice_GetRenderState_BlendOp @ 0x82353C10 (was D3DDevice_GetState_2CB8_5) | size: 0xC */
uint32_t D3DDevice_GetRenderState_BlendOp(const void* device) {
    return GetBits(device, 0x2CB8, 5, 0x7);
}

/** D3DDevice_GetRenderState_SrcBlend @ 0x82353CA8 (was D3DDevice_GetState_2CB8_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_SrcBlend(const void* device) {
    return GetBits(device, 0x2CB8, 0, 0x1F);
}

/** D3DDevice_GetRenderState_DestBlend @ 0x82353D40 (was D3DDevice_GetState_2CB8_8) | size: 0xC */
uint32_t D3DDevice_GetRenderState_DestBlend(const void* device) {
    return GetBits(device, 0x2CB8, 8, 0x1F);
}

/** D3DDevice_GetRenderState_BlendOpAlpha @ 0x82353DB8 (was D3DDevice_GetState_2CB8_21) | size: 0xC */
uint32_t D3DDevice_GetRenderState_BlendOpAlpha(const void* device) {
    return GetBits(device, 0x2CB8, 21, 0x7);
}

/** D3DDevice_GetRenderState_SrcBlendAlpha @ 0x82353E30 (was D3DDevice_GetState_2CB8_16) | size: 0xC */
uint32_t D3DDevice_GetRenderState_SrcBlendAlpha(const void* device) {
    return GetBits(device, 0x2CB8, 16, 0x1F);
}

/** D3DDevice_GetRenderState_DestBlendAlpha @ 0x82353EA8 (was D3DDevice_GetState_2CB8_24) | size: 0xC */
uint32_t D3DDevice_GetRenderState_DestBlendAlpha(const void* device) {
    return GetBits(device, 0x2CB8, 24, 0x1F);
}

/** D3DDevice_GetRenderState_SeparateAlphaBlendEnable @ 0x82353F48 (was D3DDevice_GetState_2CBC_30) | size: 0xC */
uint32_t D3DDevice_GetRenderState_SeparateAlphaBlendEnable(const void* device) {
    return GetBits(device, 0x2CBC, 30, 0x1);
}

/** D3DDevice_SetRenderState_AlphaRef @ 0x82353F58 (was D3DDevice_SetState_2D44) | size: 0x40 */
void D3DDevice_SetRenderState_AlphaRef(void* device, uint32_t value) {
    // stored as a fraction of 255
    FieldAt<float>(device, 0x2D44) = static_cast<float>(value) * (1.0f / 255.0f);
    MarkDirty(device, 0x28, 49);
}

/** D3DDevice_GetRenderState_AlphaRef @ 0x82353F98 (was D3DDevice_GetState_2D44) | size: 0x2C */
uint32_t D3DDevice_GetRenderState_AlphaRef(const void* device) {
    // back to 0..255, rounded
    const float scaled = FieldAt<float>(device, 0x2D44) * 255.0f + 0.5f;
    return static_cast<uint32_t>(static_cast<int64_t>(scaled));
}

/** D3DDevice_SetRenderState_AlphaFunc @ 0x82353FC8 (was D3DDevice_SetState_2D7C_0) | size: 0x28 */
void D3DDevice_SetRenderState_AlphaFunc(void* device, uint32_t value) {
    SetBits(device, 0x2D7C, 0, 0x7, value);
    MarkDirty(device, 0x28, 35);
}

/** D3DDevice_GetRenderState_AlphaFunc @ 0x82353FF0 (was D3DDevice_GetState_2D7C_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_AlphaFunc(const void* device) {
    return GetBits(device, 0x2D7C, 0, 0x7);
}

/** D3DDevice_GetRenderState_ZEnable @ 0x82354168 (was D3DDevice_GetState_2EC4) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_ZEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EC4);
}

/** D3DDevice_SetRenderState_ZWriteEnable @ 0x82354170 (was D3DDevice_SetState_2D74_2) | size: 0x28 */
void D3DDevice_SetRenderState_ZWriteEnable(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 2, 0x1, value);
    MarkDirty(device, 0x28, 37);
}

/** D3DDevice_GetRenderState_ZWriteEnable @ 0x82354198 (was D3DDevice_GetState_2D74_2) | size: 0xC */
uint32_t D3DDevice_GetRenderState_ZWriteEnable(const void* device) {
    return GetBits(device, 0x2D74, 2, 0x1);
}

/** D3DDevice_SetRenderState_ZFunc @ 0x823541A8 (was D3DDevice_SetState_2D74_4) | size: 0x34 */
void D3DDevice_SetRenderState_ZFunc(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 4, 0x7, value);
    MarkDirty(device, 0x28, 37);
    MarkDirty(device, 0x30, 5);
}

/** D3DDevice_GetRenderState_ZFunc @ 0x823541E0 (was D3DDevice_GetState_2D74_4) | size: 0xC */
uint32_t D3DDevice_GetRenderState_ZFunc(const void* device) {
    return GetBits(device, 0x2D74, 4, 0x7);
}

/** D3DDevice_GetRenderState_StencilEnable @ 0x82354238 (was D3DDevice_GetState_2EC8) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_StencilEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EC8);
}

/** D3DDevice_SetRenderState_TwoSidedStencilMode @ 0x82354240 (was D3DDevice_SetState_2D74_7) | size: 0x34 */
void D3DDevice_SetRenderState_TwoSidedStencilMode(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 7, 0x1, value);
    MarkDirty(device, 0x28, 37);
    MarkDirty(device, 0x30, 5);
}

/** D3DDevice_GetRenderState_TwoSidedStencilMode @ 0x82354278 (was D3DDevice_GetState_2D74_7) | size: 0xC */
uint32_t D3DDevice_GetRenderState_TwoSidedStencilMode(const void* device) {
    return GetBits(device, 0x2D74, 7, 0x1);
}

/** D3DDevice_SetRenderState_StencilFunc @ 0x82354288 (was D3DDevice_SetState_2D74_8) | size: 0x28 */
void D3DDevice_SetRenderState_StencilFunc(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 8, 0x7, value);
    MarkDirty(device, 0x28, 37);
}

/** D3DDevice_GetRenderState_StencilFunc @ 0x823542B0 (was D3DDevice_GetState_2D74_8) | size: 0xC */
uint32_t D3DDevice_GetRenderState_StencilFunc(const void* device) {
    return GetBits(device, 0x2D74, 8, 0x7);
}

/** D3DDevice_SetRenderState_StencilFail @ 0x823542C0 (was D3DDevice_SetState_2D74_11) | size: 0x34 */
void D3DDevice_SetRenderState_StencilFail(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 11, 0x7, value);
    MarkDirty(device, 0x28, 37);
    MarkDirty(device, 0x30, 5);
}

/** D3DDevice_GetRenderState_StencilFail @ 0x823542F8 (was D3DDevice_GetState_2D74_11) | size: 0xC */
uint32_t D3DDevice_GetRenderState_StencilFail(const void* device) {
    return GetBits(device, 0x2D74, 11, 0x7);
}

/** D3DDevice_SetRenderState_StencilZFail @ 0x82354308 (was D3DDevice_SetState_2D74_17) | size: 0x34 */
void D3DDevice_SetRenderState_StencilZFail(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 17, 0x7, value);
    MarkDirty(device, 0x28, 37);
    MarkDirty(device, 0x30, 5);
}

/** D3DDevice_GetRenderState_StencilZFail @ 0x82354340 (was D3DDevice_GetState_2D74_17) | size: 0xC */
uint32_t D3DDevice_GetRenderState_StencilZFail(const void* device) {
    return GetBits(device, 0x2D74, 17, 0x7);
}

/** D3DDevice_SetRenderState_StencilPass @ 0x82354350 (was D3DDevice_SetState_2D74_14) | size: 0x28 */
void D3DDevice_SetRenderState_StencilPass(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 14, 0x7, value);
    MarkDirty(device, 0x28, 37);
}

/** D3DDevice_GetRenderState_StencilPass @ 0x82354378 (was D3DDevice_GetState_2D74_14) | size: 0xC */
uint32_t D3DDevice_GetRenderState_StencilPass(const void* device) {
    return GetBits(device, 0x2D74, 14, 0x7);
}

/** D3DDevice_SetRenderState_CCWStencilFunc @ 0x82354388 (was D3DDevice_SetState_2D74_20) | size: 0x28 */
void D3DDevice_SetRenderState_CCWStencilFunc(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 20, 0x7, value);
    MarkDirty(device, 0x28, 37);
}

/** D3DDevice_GetRenderState_CCWStencilFunc @ 0x823543B0 (was D3DDevice_GetState_2D74_20) | size: 0xC */
uint32_t D3DDevice_GetRenderState_CCWStencilFunc(const void* device) {
    return GetBits(device, 0x2D74, 20, 0x7);
}

/** D3DDevice_SetRenderState_CCWStencilFail @ 0x823543C0 (was D3DDevice_SetState_2D74_23) | size: 0x34 */
void D3DDevice_SetRenderState_CCWStencilFail(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 23, 0x7, value);
    MarkDirty(device, 0x28, 37);
    MarkDirty(device, 0x30, 5);
}

/** D3DDevice_GetRenderState_CCWStencilFail @ 0x823543F8 (was D3DDevice_GetState_2D74_23) | size: 0xC */
uint32_t D3DDevice_GetRenderState_CCWStencilFail(const void* device) {
    return GetBits(device, 0x2D74, 23, 0x7);
}

/** D3DDevice_SetRenderState_CCWStencilZFail @ 0x82354408 (was D3DDevice_SetState_2D74_29) | size: 0x34 */
void D3DDevice_SetRenderState_CCWStencilZFail(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 29, 0x7, value);
    MarkDirty(device, 0x28, 37);
    MarkDirty(device, 0x30, 5);
}

/** D3DDevice_GetRenderState_CCWStencilZFail @ 0x82354440 (was D3DDevice_GetState_2D74_29) | size: 0xC */
uint32_t D3DDevice_GetRenderState_CCWStencilZFail(const void* device) {
    return GetBits(device, 0x2D74, 29, 0x7);
}

/** D3DDevice_SetRenderState_CCWStencilPass @ 0x82354450 (was D3DDevice_SetState_2D74_26) | size: 0x28 */
void D3DDevice_SetRenderState_CCWStencilPass(void* device, uint32_t value) {
    SetBits(device, 0x2D74, 26, 0x7, value);
    MarkDirty(device, 0x28, 37);
}

/** D3DDevice_GetRenderState_CCWStencilPass @ 0x82354478 (was D3DDevice_GetState_2D74_26) | size: 0xC */
uint32_t D3DDevice_GetRenderState_CCWStencilPass(const void* device) {
    return GetBits(device, 0x2D74, 26, 0x7);
}

/** D3DDevice_SetRenderState_StencilRef @ 0x82354488 (was D3DDevice_SetState_2D43) | size: 0x20 */
void D3DDevice_SetRenderState_StencilRef(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D43) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 50);
}

/** D3DDevice_GetRenderState_StencilRef @ 0x823544A8 (was D3DDevice_GetState_2D43) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_StencilRef(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D43);
}

/** D3DDevice_SetRenderState_StencilMask @ 0x823544B0 (was D3DDevice_SetState_2D42) | size: 0x20 */
void D3DDevice_SetRenderState_StencilMask(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D42) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 50);
}

/** D3DDevice_GetRenderState_StencilMask @ 0x823544D0 (was D3DDevice_GetState_2D42) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_StencilMask(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D42);
}

/** D3DDevice_SetRenderState_StencilWriteMask @ 0x823544D8 (was D3DDevice_SetState_2D41) | size: 0x20 */
void D3DDevice_SetRenderState_StencilWriteMask(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D41) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 50);
}

/** D3DDevice_GetRenderState_StencilWriteMask @ 0x823544F8 (was D3DDevice_GetState_2D41) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_StencilWriteMask(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D41);
}

/** D3DDevice_SetRenderState_CCWStencilRef @ 0x82354500 (was D3DDevice_SetState_2D3F) | size: 0x20 */
void D3DDevice_SetRenderState_CCWStencilRef(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D3F) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 51);
}

/** D3DDevice_GetRenderState_CCWStencilRef @ 0x82354520 (was D3DDevice_GetState_2D3F) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_CCWStencilRef(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D3F);
}

/** D3DDevice_SetRenderState_CCWStencilMask @ 0x82354528 (was D3DDevice_SetState_2D3E) | size: 0x20 */
void D3DDevice_SetRenderState_CCWStencilMask(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D3E) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 51);
}

/** D3DDevice_GetRenderState_CCWStencilMask @ 0x82354548 (was D3DDevice_GetState_2D3E) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_CCWStencilMask(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D3E);
}

/** D3DDevice_SetRenderState_CCWStencilWriteMask @ 0x82354550 (was D3DDevice_SetState_2D3D) | size: 0x20 */
void D3DDevice_SetRenderState_CCWStencilWriteMask(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D3D) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 51);
}

/** D3DDevice_GetRenderState_CCWStencilWriteMask @ 0x82354570 (was D3DDevice_GetState_2D3D) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_CCWStencilWriteMask(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D3D);
}

/** D3DDevice_SetRenderState_ClipPlaneEnable @ 0x82354578 (was D3DDevice_SetState_2D84_0) | size: 0x2C */
void D3DDevice_SetRenderState_ClipPlaneEnable(void* device, uint32_t value) {
    // a value of more than 6 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D84);
    state = (state & ~0x3FU) | value;
    MarkDirty(device, 0x28, 33);
}

/** D3DDevice_GetRenderState_ClipPlaneEnable @ 0x823545A8 (was D3DDevice_GetState_2D84_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_ClipPlaneEnable(const void* device) {
    return GetBits(device, 0x2D84, 0, 0x3F);
}

/** D3DDevice_SetRenderState_ScissorTestEnable @ 0x823545B8 (was D3DDevice_SetState_2EB0) | size: 0x10 */
void D3DDevice_SetRenderState_ScissorTestEnable(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2EB0) = value;
    D3DDevice_SetScissorRect(device, static_cast<uint8_t*>(device) + 0x3220);
}

/** D3DDevice_GetRenderState_ScissorTestEnable @ 0x823545C8 (was D3DDevice_GetState_2EB0) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_ScissorTestEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EB0);
}

/** D3DDevice_GetRenderState_SlopeScaleDepthBias @ 0x82354670 (was D3DDevice_GetState_2E90) | size: 0x1C */
uint32_t D3DDevice_GetRenderState_SlopeScaleDepthBias(const void* device) {
    // the float is returned as its bit pattern
    return FloatBits(FieldAt<float>(device, 0x2E90) * 0.0625f);
}

/** D3DDevice_GetRenderState_DepthBias @ 0x82354728 (was D3DDevice_GetState_2E94) | size: 0x10 */
uint32_t D3DDevice_GetRenderState_DepthBias(const void* device) {
    return FieldAt<uint32_t>(device, 0x2E94);  // a float
}

/** D3DDevice_SetRenderState_MultiSampleAntiAlias @ 0x82354738 (was D3DDevice_SetState_2D88_15) | size: 0x28 */
void D3DDevice_SetRenderState_MultiSampleAntiAlias(void* device, uint32_t value) {
    SetBits(device, 0x2D88, 15, 0x1, value);
    MarkDirty(device, 0x28, 32);
}

/** D3DDevice_GetRenderState_MultiSampleAntiAlias @ 0x82354760 (was D3DDevice_GetState_2D88_15) | size: 0xC */
uint32_t D3DDevice_GetRenderState_MultiSampleAntiAlias(const void* device) {
    return GetBits(device, 0x2D88, 15, 0x1);
}

/** D3DDevice_SetRenderState_MultiSampleMask @ 0x82354770 (was D3DDevice_SetState_2E40) | size: 0x24 */
void D3DDevice_SetRenderState_MultiSampleMask(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2E40) = value & 0xFFFF;
    MarkDirty(device, 0x30, 45);
}

/** D3DDevice_GetRenderState_MultiSampleMask @ 0x82354798 (was D3DDevice_GetState_2E40) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_MultiSampleMask(const void* device) {
    return FieldAt<uint32_t>(device, 0x2E40);
}

/** D3DDevice_SetRenderState_ColorWriteEnable @ 0x823547A0 (was D3DDevice_SetState_2EB4) | size: 0x3C */
void D3DDevice_SetRenderState_ColorWriteEnable(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2EB4) = value;
    const bool enabled = FieldAt<uint32_t>(device, 0x30F8) != 0;
    SetBits(device, 0x2D1C, 0, 0xF, enabled ? value : 0);
    MarkDirty(device, 0x28, 59);
}

/** D3DDevice_GetRenderState_ColorWriteEnable @ 0x823547E0 (was D3DDevice_GetState_2EB4) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_ColorWriteEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EB4);
}

/** D3DDevice_SetRenderState_ColorWriteEnable1 @ 0x823547E8 (was D3DDevice_SetState_2EB8) | size: 0x3C */
void D3DDevice_SetRenderState_ColorWriteEnable1(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2EB8) = value;
    const bool enabled = FieldAt<uint32_t>(device, 0x30FC) != 0;
    SetBits(device, 0x2D1C, 4, 0xF, enabled ? value : 0);
    MarkDirty(device, 0x28, 59);
}

/** D3DDevice_GetRenderState_ColorWriteEnable1 @ 0x82354828 (was D3DDevice_GetState_2EB8) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_ColorWriteEnable1(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EB8);
}

/** D3DDevice_SetRenderState_ColorWriteEnable2 @ 0x82354830 (was D3DDevice_SetState_2EBC) | size: 0x3C */
void D3DDevice_SetRenderState_ColorWriteEnable2(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2EBC) = value;
    const bool enabled = FieldAt<uint32_t>(device, 0x3100) != 0;
    SetBits(device, 0x2D1C, 8, 0xF, enabled ? value : 0);
    MarkDirty(device, 0x28, 59);
}

/** D3DDevice_GetRenderState_ColorWriteEnable2 @ 0x82354870 (was D3DDevice_GetState_2EBC) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_ColorWriteEnable2(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EBC);
}

/** D3DDevice_SetRenderState_ColorWriteEnable3 @ 0x82354878 (was D3DDevice_SetState_2EC0) | size: 0x3C */
void D3DDevice_SetRenderState_ColorWriteEnable3(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2EC0) = value;
    const bool enabled = FieldAt<uint32_t>(device, 0x3104) != 0;
    SetBits(device, 0x2D1C, 12, 0xF, enabled ? value : 0);
    MarkDirty(device, 0x28, 59);
}

/** D3DDevice_GetRenderState_ColorWriteEnable3 @ 0x823548B8 (was D3DDevice_GetState_2EC0) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_ColorWriteEnable3(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EC0);
}

/** D3DDevice_SetRenderState_PointSpriteEnable @ 0x823548C0 (was D3DDevice_SetState_2ECC) | size: 0x8 */
void D3DDevice_SetRenderState_PointSpriteEnable(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2ECC) = value;
}

/** D3DDevice_GetRenderState_PointSpriteEnable @ 0x823548C8 (was D3DDevice_GetState_2ECC) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_PointSpriteEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2ECC);
}

/** D3DDevice_GetRenderState_PointSize @ 0x82354918 (was D3DDevice_GetState_2ED4) | size: 0x10 */
uint32_t D3DDevice_GetRenderState_PointSize(const void* device) {
    return FieldAt<uint32_t>(device, 0x2ED4);  // a float
}

/** D3DDevice_SetRenderState_PointSizeMin @ 0x82354928 (was D3DDevice_SetState_2ED8) | size: 0x40 */
void D3DDevice_SetRenderState_PointSizeMin(void* device, uint32_t value) {
    // `value` is the bit pattern of a float; a copy in 1/16 units goes to +0x2DAA
    FieldAt<uint32_t>(device, 0x2ED8) = value;
    const float scaled = FieldAt<float>(device, 0x2ED8) * 16.0f;
    FieldAt<uint16_t>(device, 0x2DAA) = static_cast<uint16_t>(static_cast<int32_t>(scaled));
    MarkDirty(device, 0x28, 24);
}

/** D3DDevice_GetRenderState_PointSizeMin @ 0x82354968 (was D3DDevice_GetState_2ED8) | size: 0x10 */
uint32_t D3DDevice_GetRenderState_PointSizeMin(const void* device) {
    return FieldAt<uint32_t>(device, 0x2ED8);  // a float
}

/** D3DDevice_SetRenderState_PointSizeMax @ 0x82354978 (was D3DDevice_SetState_2EDC) | size: 0x40 */
void D3DDevice_SetRenderState_PointSizeMax(void* device, uint32_t value) {
    // `value` is the bit pattern of a float; a copy in 1/16 units goes to +0x2DA8
    FieldAt<uint32_t>(device, 0x2EDC) = value;
    const float scaled = FieldAt<float>(device, 0x2EDC) * 16.0f;
    FieldAt<uint16_t>(device, 0x2DA8) = static_cast<uint16_t>(static_cast<int32_t>(scaled));
    MarkDirty(device, 0x28, 24);
}

/** D3DDevice_GetRenderState_PointSizeMax @ 0x823549B8 (was D3DDevice_GetState_2EDC) | size: 0x10 */
uint32_t D3DDevice_GetRenderState_PointSizeMax(const void* device) {
    return FieldAt<uint32_t>(device, 0x2EDC);  // a float
}

/** D3DDevice_SetRenderState_Wrap0 @ 0x823549C8 (was D3DDevice_SetState_2D6C_0) | size: 0x2C */
void D3DDevice_SetRenderState_Wrap0(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xFU) | value;
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap1 @ 0x823549F8 (was D3DDevice_SetState_2D6C_4) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap1(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xF0U) | (value << 4);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap2 @ 0x82354A28 (was D3DDevice_SetState_2D6C_8) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap2(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xF00U) | (value << 8);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap3 @ 0x82354A58 (was D3DDevice_SetState_2D6C_12) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap3(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xF000U) | (value << 12);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap4 @ 0x82354A88 (was D3DDevice_SetState_2D6C_16) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap4(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xF0000U) | (value << 16);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap5 @ 0x82354AB8 (was D3DDevice_SetState_2D6C_20) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap5(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xF00000U) | (value << 20);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap6 @ 0x82354AE8 (was D3DDevice_SetState_2D6C_24) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap6(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D6C);
    state = (state & ~0xF000000U) | (value << 24);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap7 @ 0x82354B18 (was D3DDevice_SetState_2D6C_28) | size: 0x28 */
void D3DDevice_SetRenderState_Wrap7(void* device, uint32_t value) {
    SetBits(device, 0x2D6C, 28, 0xF, value);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap8 @ 0x82354B40 (was D3DDevice_SetState_2D70_0) | size: 0x2C */
void D3DDevice_SetRenderState_Wrap8(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xFU) | value;
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap9 @ 0x82354B70 (was D3DDevice_SetState_2D70_4) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap9(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xF0U) | (value << 4);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap10 @ 0x82354BA0 (was D3DDevice_SetState_2D70_8) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap10(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xF00U) | (value << 8);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap11 @ 0x82354BD0 (was D3DDevice_SetState_2D70_12) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap11(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xF000U) | (value << 12);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap12 @ 0x82354C00 (was D3DDevice_SetState_2D70_16) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap12(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xF0000U) | (value << 16);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap13 @ 0x82354C30 (was D3DDevice_SetState_2D70_20) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap13(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xF00000U) | (value << 20);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap14 @ 0x82354C60 (was D3DDevice_SetState_2D70_24) | size: 0x30 */
void D3DDevice_SetRenderState_Wrap14(void* device, uint32_t value) {
    // a value of more than 4 bits also sets the bits above the field
    uint32_t& state = FieldAt<uint32_t>(device, 0x2D70);
    state = (state & ~0xF000000U) | (value << 24);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_SetRenderState_Wrap15 @ 0x82354C90 (was D3DDevice_SetState_2D70_28) | size: 0x28 */
void D3DDevice_SetRenderState_Wrap15(void* device, uint32_t value) {
    SetBits(device, 0x2D70, 28, 0xF, value);
    MarkDirty(device, 0x28, 39);
}

/** D3DDevice_GetRenderState_Wrap0 @ 0x82354CB8 (was D3DDevice_GetState_2D6C_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap0(const void* device) {
    return GetBits(device, 0x2D6C, 0, 0xF);
}

/** D3DDevice_GetRenderState_Wrap1 @ 0x82354CC8 (was D3DDevice_GetState_2D6C_4) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap1(const void* device) {
    return GetBits(device, 0x2D6C, 4, 0xF);
}

/** D3DDevice_GetRenderState_Wrap2 @ 0x82354CD8 (was D3DDevice_GetState_2D6C_8) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap2(const void* device) {
    return GetBits(device, 0x2D6C, 8, 0xF);
}

/** D3DDevice_GetRenderState_Wrap3 @ 0x82354CE8 (was D3DDevice_GetState_2D6C_12) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap3(const void* device) {
    return GetBits(device, 0x2D6C, 12, 0xF);
}

/** D3DDevice_GetRenderState_Wrap4 @ 0x82354CF8 (was D3DDevice_GetState_2D6C_16) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap4(const void* device) {
    return GetBits(device, 0x2D6C, 16, 0xF);
}

/** D3DDevice_GetRenderState_Wrap5 @ 0x82354D08 (was D3DDevice_GetState_2D6C_20) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap5(const void* device) {
    return GetBits(device, 0x2D6C, 20, 0xF);
}

/** D3DDevice_GetRenderState_Wrap6 @ 0x82354D18 (was D3DDevice_GetState_2D6C_24) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap6(const void* device) {
    return GetBits(device, 0x2D6C, 24, 0xF);
}

/** D3DDevice_GetRenderState_Wrap7 @ 0x82354D28 (was D3DDevice_GetState_2D6C_28) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap7(const void* device) {
    return GetBits(device, 0x2D6C, 28, 0xF);
}

/** D3DDevice_GetRenderState_Wrap8 @ 0x82354D38 (was D3DDevice_GetState_2D70_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap8(const void* device) {
    return GetBits(device, 0x2D70, 0, 0xF);
}

/** D3DDevice_GetRenderState_Wrap9 @ 0x82354D48 (was D3DDevice_GetState_2D70_16) | size: 0xC */
uint32_t D3DDevice_GetRenderState_Wrap9(const void* device) {
    return GetBits(device, 0x2D70, 16, 0xF);
}

/**
 * D3DDevice_SetRenderState_SRGBWriteEnable @ 0x82354D58 (was D3DDevice_SetState_2F5C) | size: 0x14
 *
 * Named after its place in the table of states (0x825C41B0), which has the order of D3DRENDERSTATETYPE: it follows
 * ColorWriteEnable3, is off by default, and is kept once for each of the four render targets. Nothing calls it.
 */
void D3DDevice_SetRenderState_SRGBWriteEnable(void* device, uint32_t value) {
    for (uint32_t offset = 0x2F5C; offset <= 0x2F68; offset += 4) {
        FieldAt<uint32_t>(device, offset) = value;
    }
}

/** D3DDevice_GetRenderState_SRGBWriteEnable @ 0x82354D70 (was D3DDevice_GetState_2F5C) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_SRGBWriteEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2F5C);
}

/** D3DDevice_GetRenderState_ViewportEnable @ 0x82354DC8 (was D3DDevice_GetState_2D8C_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_ViewportEnable(const void* device) {
    return GetBits(device, 0x2D8C, 0, 0x1);
}

/** D3DDevice_GetRenderState_HighPrecisionBlendEnable @ 0x82354E88 (was D3DDevice_GetState_2F70) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_HighPrecisionBlendEnable(const void* device) {
    return FieldAt<uint32_t>(device, 0x2F70);
}

/** D3DDevice_GetRenderState_HighPrecisionBlendEnable1 @ 0x82354F40 (was D3DDevice_GetState_2F74) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_HighPrecisionBlendEnable1(const void* device) {
    return FieldAt<uint32_t>(device, 0x2F74);
}

/** D3DDevice_GetRenderState_HighPrecisionBlendEnable2 @ 0x82354FF8 (was D3DDevice_GetState_2F78) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_HighPrecisionBlendEnable2(const void* device) {
    return FieldAt<uint32_t>(device, 0x2F78);
}

/** D3DDevice_GetRenderState_HighPrecisionBlendEnable3 @ 0x823550B0 (was D3DDevice_GetState_2F7C) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_HighPrecisionBlendEnable3(const void* device) {
    return FieldAt<uint32_t>(device, 0x2F7C);
}

/** D3DDevice_SetRenderState_MinTessellationLevel @ 0x823550B8 (was D3DDevice_SetState_2DC0) | size: 0x20 */
void D3DDevice_SetRenderState_MinTessellationLevel(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2DC0) = value;  // a float
    MarkDirty(device, 0x28, 18);
}

/** D3DDevice_GetRenderState_MinTessellationLevel @ 0x823550D8 (was D3DDevice_GetState_2DC0) | size: 0x10 */
uint32_t D3DDevice_GetRenderState_MinTessellationLevel(const void* device) {
    return FieldAt<uint32_t>(device, 0x2DC0);  // a float
}

/** D3DDevice_SetRenderState_MaxTessellationLevel @ 0x823550E8 (was D3DDevice_SetState_2DBC) | size: 0x20 */
void D3DDevice_SetRenderState_MaxTessellationLevel(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2DBC) = value;  // a float
    MarkDirty(device, 0x28, 19);
}

/** D3DDevice_GetRenderState_MaxTessellationLevel @ 0x82355108 (was D3DDevice_GetState_2DBC) | size: 0x10 */
uint32_t D3DDevice_GetRenderState_MaxTessellationLevel(const void* device) {
    return FieldAt<uint32_t>(device, 0x2DBC);  // a float
}

/** D3DDevice_SetRenderState_TessellationMode @ 0x82355118 (was D3DDevice_SetState_2DB8_0) | size: 0x20 */
void D3DDevice_SetRenderState_TessellationMode(void* device, uint32_t value) {
    SetBits(device, 0x2DB8, 0, 0x3, value);
    MarkDirty(device, 0x28, 20);
}

/** D3DDevice_GetRenderState_TessellationMode @ 0x82355138 (was D3DDevice_GetState_2DB8_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_TessellationMode(const void* device) {
    return GetBits(device, 0x2DB8, 0, 0x3);
}

/** D3DDevice_SetRenderState_HalfPixelOffset @ 0x82355148 (was D3DDevice_SetState_2E00_0) | size: 0x28 */
void D3DDevice_SetRenderState_HalfPixelOffset(void* device, uint32_t value) {
    SetBits(device, 0x2E00, 0, 0x1, value);
    MarkDirty(device, 0x30, 61);
}

/** D3DDevice_GetRenderState_HalfPixelOffset @ 0x82355170 (was D3DDevice_GetState_2E00_0) | size: 0xC */
uint32_t D3DDevice_GetRenderState_HalfPixelOffset(const void* device) {
    return GetBits(device, 0x2E00, 0, 0x1);
}

/** D3DDevice_SetRenderState_PrimitiveResetEnable @ 0x82355180 (was D3DDevice_SetState_2D88_21) | size: 0x28 */
void D3DDevice_SetRenderState_PrimitiveResetEnable(void* device, uint32_t value) {
    SetBits(device, 0x2D88, 21, 0x1, value);
    MarkDirty(device, 0x28, 32);
}

/** D3DDevice_GetRenderState_PrimitiveResetEnable @ 0x823551A8 (was D3DDevice_GetState_2D88_21) | size: 0xC */
uint32_t D3DDevice_GetRenderState_PrimitiveResetEnable(const void* device) {
    return GetBits(device, 0x2D88, 21, 0x1);
}

/** D3DDevice_SetRenderState_PrimitiveResetIndex @ 0x823551B8 (was D3DDevice_SetState_2D18) | size: 0x20 */
void D3DDevice_SetRenderState_PrimitiveResetIndex(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2D18) = value;
    MarkDirty(device, 0x28, 60);
}

/** D3DDevice_GetRenderState_PrimitiveResetIndex @ 0x823551D8 (was D3DDevice_GetState_2D18) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_PrimitiveResetIndex(const void* device) {
    return FieldAt<uint32_t>(device, 0x2D18);
}

/** D3DDevice_SetRenderState_AlphaToMaskEnable @ 0x823551E0 (was D3DDevice_SetState_2D7C_4) | size: 0x28 */
void D3DDevice_SetRenderState_AlphaToMaskEnable(void* device, uint32_t value) {
    SetBits(device, 0x2D7C, 4, 0x1, value);
    MarkDirty(device, 0x28, 35);
}

/** D3DDevice_GetRenderState_AlphaToMaskEnable @ 0x82355208 (was D3DDevice_GetState_2D7C_4) | size: 0xC */
uint32_t D3DDevice_GetRenderState_AlphaToMaskEnable(const void* device) {
    return GetBits(device, 0x2D7C, 4, 0x1);
}

/** D3DDevice_SetRenderState_AlphaToMaskOffsets @ 0x82355218 (was D3DDevice_SetState_2D7C_24) | size: 0x28 */
void D3DDevice_SetRenderState_AlphaToMaskOffsets(void* device, uint32_t value) {
    SetBits(device, 0x2D7C, 24, 0xFF, value);
    MarkDirty(device, 0x28, 35);
}

/** D3DDevice_GetRenderState_AlphaToMaskOffsets @ 0x82355240 (was D3DDevice_GetState_2D7C_24) | size: 0x14 */
uint32_t D3DDevice_GetRenderState_AlphaToMaskOffsets(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D7C);
}

/** D3DDevice_SetRenderState_GuardBand_X @ 0x82355258 (was D3DDevice_SetState_2E0C) | size: 0x28 */
void D3DDevice_SetRenderState_GuardBand_X(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2E0C) = value;  // a float
    MarkDirty(device, 0x30, 58);
}

/** D3DDevice_GetRenderState_GuardBand_X @ 0x82355280 (was D3DDevice_GetState_2E0C) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_GuardBand_X(const void* device) {
    return FieldAt<uint32_t>(device, 0x2E0C);
}

/** D3DDevice_SetRenderState_GuardBand_Y @ 0x82355288 (was D3DDevice_SetState_2E04) | size: 0x28 */
void D3DDevice_SetRenderState_GuardBand_Y(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2E04) = value;  // a float
    MarkDirty(device, 0x30, 60);
}

/** D3DDevice_GetRenderState_GuardBand_Y @ 0x823552B0 (was D3DDevice_GetState_2E04) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_GuardBand_Y(const void* device) {
    return FieldAt<uint32_t>(device, 0x2E04);
}

/** D3DDevice_SetRenderState_DiscardBand_X @ 0x823552B8 (was D3DDevice_SetState_2E10) | size: 0x28 */
void D3DDevice_SetRenderState_DiscardBand_X(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2E10) = value;  // a float
    MarkDirty(device, 0x30, 57);
}

/** D3DDevice_GetRenderState_DiscardBand_X @ 0x823552E0 (was D3DDevice_GetState_2E10) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_DiscardBand_X(const void* device) {
    return FieldAt<uint32_t>(device, 0x2E10);
}

/** D3DDevice_SetRenderState_DiscardBand_Y @ 0x823552E8 (was D3DDevice_SetState_2E08) | size: 0x28 */
void D3DDevice_SetRenderState_DiscardBand_Y(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x2E08) = value;  // a float
    MarkDirty(device, 0x30, 59);
}

/** D3DDevice_GetRenderState_DiscardBand_Y @ 0x82355310 (was D3DDevice_GetState_2E08) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_DiscardBand_Y(const void* device) {
    return FieldAt<uint32_t>(device, 0x2E08);
}

/** D3DDevice_SetRenderState_HiStencilEnable @ 0x82355318 (was D3DDevice_SetState_2D80_3) | size: 0x28 */
void D3DDevice_SetRenderState_HiStencilEnable(void* device, uint32_t value) {
    SetBits(device, 0x2D80, 3, 0x1, value);
    MarkDirty(device, 0x28, 34);
}

/** D3DDevice_GetRenderState_HiStencilEnable @ 0x82355340 (was D3DDevice_GetState_2D80_3) | size: 0xC */
uint32_t D3DDevice_GetRenderState_HiStencilEnable(const void* device) {
    return GetBits(device, 0x2D80, 3, 0x1);
}

/** D3DDevice_SetRenderState_HiStencilWriteEnable @ 0x82355350 (was D3DDevice_SetState_2D80_2) | size: 0x28 */
void D3DDevice_SetRenderState_HiStencilWriteEnable(void* device, uint32_t value) {
    SetBits(device, 0x2D80, 2, 0x1, value);
    MarkDirty(device, 0x28, 34);
}

/** D3DDevice_GetRenderState_HiStencilWriteEnable @ 0x82355378 (was D3DDevice_GetState_2D80_2) | size: 0xC */
uint32_t D3DDevice_GetRenderState_HiStencilWriteEnable(const void* device) {
    return GetBits(device, 0x2D80, 2, 0x1);
}

/** D3DDevice_SetRenderState_HiStencilFunc @ 0x82355388 (was D3DDevice_SetState_2D80_5) | size: 0x28 */
void D3DDevice_SetRenderState_HiStencilFunc(void* device, uint32_t value) {
    SetBits(device, 0x2D80, 5, 0x1, value);
    MarkDirty(device, 0x28, 34);
}

/** D3DDevice_GetRenderState_HiStencilFunc @ 0x823553B0 (was D3DDevice_GetState_2D80_5) | size: 0xC */
uint32_t D3DDevice_GetRenderState_HiStencilFunc(const void* device) {
    return GetBits(device, 0x2D80, 5, 0x1);
}

/** D3DDevice_SetRenderState_HiStencilRef @ 0x823553C0 (was D3DDevice_SetState_2D82) | size: 0x20 */
void D3DDevice_SetRenderState_HiStencilRef(void* device, uint32_t value) {
    FieldAt<uint8_t>(device, 0x2D82) = static_cast<uint8_t>(value);
    MarkDirty(device, 0x28, 34);
}

/** D3DDevice_GetRenderState_HiStencilRef @ 0x823553E0 (was D3DDevice_GetState_2D82) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_HiStencilRef(const void* device) {
    return FieldAt<uint8_t>(device, 0x2D82);
}

/** D3DDevice_SetRenderState_PresentInterval @ 0x823553E8 (was D3DDevice_SetState_35DC) | size: 0x8 */
void D3DDevice_SetRenderState_PresentInterval(void* device, uint32_t value) {
    FieldAt<uint32_t>(device, 0x35DC) = value;
}

/** D3DDevice_GetRenderState_PresentInterval @ 0x823553F0 (was D3DDevice_GetState_35DC) | size: 0x8 */
uint32_t D3DDevice_GetRenderState_PresentInterval(const void* device) {
    return FieldAt<uint32_t>(device, 0x35DC);
}

/** D3DDevice_SetRenderState_PresentImmediateThreshold @ 0x823553F8 (was D3DDevice_SetState_2CBC_23) | size: 0x10 */
void D3DDevice_SetRenderState_PresentImmediateThreshold(void* device, uint32_t value) {
    SetBits(device, 0x2CBC, 23, 0x7F, value);
}

/** D3DDevice_GetRenderState_PresentImmediateThreshold @ 0x82355408 (was D3DDevice_GetState_2CBC_23) | size: 0xC */
uint32_t D3DDevice_GetRenderState_PresentImmediateThreshold(const void* device) {
    return GetBits(device, 0x2CBC, 23, 0x7F);
}

/** D3DDevice_GetSamplerState_MinFilter @ 0x823554D8 | size: 0x34 */
uint32_t D3DDevice_GetSamplerState_MinFilter(const void* device, uint32_t sampler) {
    // with the bit at +0x10 set the filter bits do not count and 4 is returned
    if (GetBits(device, SamplerOffset(sampler, 0x10), 11, 0x1) != 0) {
        return 4;
    }
    return GetBits(device, SamplerOffset(sampler, 0xC), 21, 0x3);
}

/** D3DDevice_GetSamplerState_MinFilterZ @ 0x82355598 (was D3DDevice_GetSamplerState_2F42_1) | size: 0x10 */
uint32_t D3DDevice_GetSamplerState_MinFilterZ(const void* device, uint32_t sampler) {
    return (FieldAt<uint8_t>(device, 0x2F42 + sampler) >> 1) & 0x1;
}

/** D3DDevice_GetSamplerState_MagFilter @ 0x82355668 | size: 0x34 */
uint32_t D3DDevice_GetSamplerState_MagFilter(const void* device, uint32_t sampler) {
    // with the bit at +0x10 set the filter bits do not count and 4 is returned
    if (GetBits(device, SamplerOffset(sampler, 0x10), 10, 0x1) != 0) {
        return 4;
    }
    return GetBits(device, SamplerOffset(sampler, 0xC), 19, 0x3);
}

/** D3DDevice_GetSamplerState_MagFilterZ @ 0x82355728 (was D3DDevice_GetSamplerState_2F42_0) | size: 0x10 */
uint32_t D3DDevice_GetSamplerState_MagFilterZ(const void* device, uint32_t sampler) {
    return (FieldAt<uint8_t>(device, 0x2F42 + sampler) >> 0) & 0x1;
}

/** D3DDevice_SetSamplerState_MipFilter @ 0x82355738 | size: 0x3C */
void D3DDevice_SetSamplerState_MipFilter(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0xC), 23, 0x3, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_MipFilter @ 0x82355778 | size: 0x14 */
uint32_t D3DDevice_GetSamplerState_MipFilter(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0xC), 23, 0x3);
}

/** D3DDevice_GetSamplerState_SeparateZFilterEnable @ 0x82355818 (was D3DDevice_GetSamplerState_2F42_2) | size: 0x10 */
uint32_t D3DDevice_GetSamplerState_SeparateZFilterEnable(const void* device, uint32_t sampler) {
    return (FieldAt<uint8_t>(device, 0x2F42 + sampler) >> 2) & 0x1;
}

/** D3DDevice_GetSamplerState_MaxAnisotropy @ 0x82355890 (was D3DDevice_GetSamplerState_2EF4) | size: 0xC */
uint32_t D3DDevice_GetSamplerState_MaxAnisotropy(const void* device, uint32_t sampler) {
    return FieldAt<uint8_t>(device, 0x2EF4 + sampler);
}

/** D3DDevice_GetSamplerState_AnisotropyBias @ 0x82355900 (was D3DDevice_GetSamplerState_14_5) | size: 0x44 */
uint32_t D3DDevice_GetSamplerState_AnisotropyBias(const void* device, uint32_t sampler) {
    // signed 4-bit field at bit 5, negated; the float is returned as its bit pattern
    const int32_t field = static_cast<int32_t>(FieldAt<uint32_t>(device, SamplerOffset(sampler, 0x14)) << 23) >> 28;
    return FloatBits(-(static_cast<float>(field) * 0.125f));
}

/** D3DDevice_GetSamplerState_MipMapLodBias @ 0x823559A8 (was D3DDevice_GetSamplerState_10_12) | size: 0x40 */
uint32_t D3DDevice_GetSamplerState_MipMapLodBias(const void* device, uint32_t sampler) {
    // signed 10-bit field at bit 12; the float is returned as its bit pattern
    const int32_t field = static_cast<int32_t>(FieldAt<uint32_t>(device, SamplerOffset(sampler, 0x10)) << 10) >> 22;
    return FloatBits(static_cast<float>(field) * 0.03125f);
}

/** D3DDevice_GetSamplerState_MaxMipLevel @ 0x82355A58 (was D3DDevice_GetSamplerState_2F0E) | size: 0xC */
uint32_t D3DDevice_GetSamplerState_MaxMipLevel(const void* device, uint32_t sampler) {
    return FieldAt<uint8_t>(device, 0x2F0E + sampler);
}

/** D3DDevice_GetSamplerState_MinMipLevel @ 0x82355AD8 (was D3DDevice_GetSamplerState_2F28) | size: 0xC */
uint32_t D3DDevice_GetSamplerState_MinMipLevel(const void* device, uint32_t sampler) {
    return FieldAt<uint8_t>(device, 0x2F28 + sampler);
}

/** D3DDevice_GetSamplerState_BorderColor @ 0x82355B38 | size: 0x1C */
uint32_t D3DDevice_GetSamplerState_BorderColor(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x14), 0, 0x3) != 0 ? 0xFFFFFFFF : 0;
}

/** D3DDevice_SetSamplerState_AddressU @ 0x82355B58 | size: 0x38 */
void D3DDevice_SetSamplerState_AddressU(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x0), 10, 0x7, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_AddressU @ 0x82355B90 | size: 0x14 */
uint32_t D3DDevice_GetSamplerState_AddressU(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x0), 10, 0x7);
}

/** D3DDevice_SetSamplerState_AddressV @ 0x82355BA8 | size: 0x38 */
void D3DDevice_SetSamplerState_AddressV(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x0), 13, 0x7, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_AddressV @ 0x82355BE0 | size: 0x14 */
uint32_t D3DDevice_GetSamplerState_AddressV(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x0), 13, 0x7);
}

/** D3DDevice_SetSamplerState_AddressW @ 0x82355BF8 | size: 0x38 */
void D3DDevice_SetSamplerState_AddressW(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x0), 16, 0x7, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_AddressW @ 0x82355C30 | size: 0x14 */
uint32_t D3DDevice_GetSamplerState_AddressW(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x0), 16, 0x7);
}

/** D3DDevice_SetSamplerState_TrilinearThreshold @ 0x82355C48 | size: 0x3C */
void D3DDevice_SetSamplerState_TrilinearThreshold(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x14), 3, 0x3, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_TrilinearThreshold @ 0x82355C88 | size: 0x14 */
uint32_t D3DDevice_GetSamplerState_TrilinearThreshold(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x14), 3, 0x3);
}

/** D3DDevice_SetSamplerState_HGradientExpBias @ 0x82355CA0 | size: 0x3C */
void D3DDevice_SetSamplerState_HGradientExpBias(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x10), 22, 0x1F, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_HGradientExpBias @ 0x82355CE0 | size: 0x18 */
int32_t D3DDevice_GetSamplerState_HGradientExpBias(const void* device, uint32_t sampler) {
    return static_cast<int32_t>(FieldAt<uint32_t>(device, SamplerOffset(sampler, 0x10)) << 5) >> 27;  // signed
}

/** D3DDevice_SetSamplerState_VGradientExpBias @ 0x82355CF8 | size: 0x3C */
void D3DDevice_SetSamplerState_VGradientExpBias(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x10), 27, 0x1F, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_VGradientExpBias @ 0x82355D38 | size: 0x14 */
int32_t D3DDevice_GetSamplerState_VGradientExpBias(const void* device, uint32_t sampler) {
    return static_cast<int32_t>(FieldAt<uint32_t>(device, SamplerOffset(sampler, 0x10))) >> 27;  // signed
}

/** D3DDevice_SetSamplerState_WhiteBorderColorW @ 0x82355D50 | size: 0x3C */
void D3DDevice_SetSamplerState_WhiteBorderColorW(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x14), 2, 0x1, value);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_WhiteBorderColorW @ 0x82355D90 | size: 0x14 */
uint32_t D3DDevice_GetSamplerState_WhiteBorderColorW(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x14), 2, 0x1);
}

/** D3DDevice_SetSamplerState_PointBorderEnable @ 0x82355DA8 | size: 0x44 */
void D3DDevice_SetSamplerState_PointBorderEnable(void* device, uint32_t sampler, uint32_t value) {
    SetBits(device, SamplerOffset(sampler, 0x4), 11, 0x1, value == 0);
    MarkDirty(device, 0x20, 63 - sampler);
}

/** D3DDevice_GetSamplerState_PointBorderEnable @ 0x82355DF0 | size: 0x18 */
uint32_t D3DDevice_GetSamplerState_PointBorderEnable(const void* device, uint32_t sampler) {
    return GetBits(device, SamplerOffset(sampler, 0x4), 11, 0x1) ^ 1;
}
