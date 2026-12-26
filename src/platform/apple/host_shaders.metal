// host_shaders.metal — the renderer's own shaders: copies from render targets, clears, and the picture in the window
// Rockstar Presents Table Tennis
//
// Not part of the original game; there the graphics chip has fixed functions for this. Compiled by the build, see
// CMakeLists.txt; host_shader_types.h has the constants.

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

struct Corner {
    float4 m_position [[position]];
    float2 m_place;     // 0 to 1 over the viewport
};

/** One triangle that covers the whole viewport. */
vertex Corner hostCover(uint vertexId [[vertex_id]], constant float& depth [[buffer(0)]]) {
    const float2 place = float2(float(vertexId << 1 & 2), float(vertexId & 2));
    return {float4(place.x * 2.0 - 1.0, 1.0 - place.y * 2.0, depth, 1.0), place};
}

/** Puts the parts of a colour where the format of the console has them. */
static float4 Arrange(float4 color, constant HostCopy& copy) {
    float4 result;
    for (int i = 0; i < 4; ++i) {
        result[i] = copy.m_channels[i] >= 0 ? color[copy.m_channels[i]] : 0.0;
    }
    return result;
}

static uint2 GetPlace(float4 position, constant HostCopy& copy) {
    return uint2(max(position.xy * copy.m_scale + copy.m_offset, 0.0));
}

fragment float4 hostCopyColor(Corner in [[stage_in]], constant HostCopy& copy [[buffer(0)]],
                              texture2d<float> source [[texture(0)]]) {
    return Arrange(source.read(min(GetPlace(in.m_position, copy), uint2(source.get_width(), source.get_height()) - 1)), copy);
}

fragment float4 hostCopyDepth(Corner in [[stage_in]], constant HostCopy& copy [[buffer(0)]],
                              depth2d<float> source [[texture(0)]]) {
    return float4(source.read(min(GetPlace(in.m_position, copy), uint2(source.get_width(), source.get_height()) - 1)));
}

struct Depth {
    float m_depth [[depth(any)]];
};

/** From a scene of another size. */
fragment Depth hostRestoreDepth(Corner in [[stage_in]], depth2d<float> depth [[texture(0)]]) {
    constexpr sampler nearest(filter::nearest, address::clamp_to_edge);
    return {depth.sample(nearest, in.m_place)};
}

fragment float4 hostFill(constant float4& color [[buffer(0)]]) {
    return color;
}

/** Pixel by pixel if the sizes are the same. The empty edge gets the pixels next to it. */
static float4 GetShown(float4 position, texture2d<float> picture, constant HostShow& show) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    const float2 size = float2(picture.get_width(), picture.get_height());
    const float2 place = max((position.xy - show.m_origin) / show.m_size * size, show.m_margin + 0.5);
    return all(size == show.m_size) ? picture.read(uint2(place)) : picture.sample(linear, place / size);
}

/** Between two entries for the pixels of a picture with another size. */
static float3 ApplyRamp(float3 color, constant HostGammaRamp& ramp) {
    const float3 place = saturate(color) * 255.0;
    const uint3 low = uint3(place);
    const uint3 high = min(low + 1, 255u);
    return mix(float3(ramp.m_entries[low.r].r, ramp.m_entries[low.g].g, ramp.m_entries[low.b].b),
               float3(ramp.m_entries[high.r].r, ramp.m_entries[high.g].g, ramp.m_entries[high.b].b), place - float3(low));
}

fragment float4 hostShow(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]],
                         constant HostGammaRamp& ramp [[buffer(1)]],
                         texture2d<float> picture [[texture(0)]]) {
    return float4(ApplyRamp(GetShown(in.m_position, picture, show).rgb, ramp), 1.0);
}

/**
 * A generated picture with the texts and menus of the real one, which come after the scene: where the real picture differs
 * from its scene, it is shown as it is. If nothing was generated for a pixel, which then is exactly black, it shows the
 * scene: a generated picture that failed must not make the window dark.
 */
fragment float4 hostShowGenerated(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]],
                                  constant HostGammaRamp& ramp [[buffer(1)]],
                                  texture2d<float> picture [[texture(0)]], texture2d<float> scene [[texture(1)]],
                                  texture2d<float> generated [[texture(2)]]) {
    const float3 real = GetShown(in.m_position, picture, show).rgb;
    const float3 drawn = GetShown(in.m_position, scene, show).rgb;
    const float3 difference = abs(real - drawn);
    const float overlay = smoothstep(0.01, 0.06, max3(difference.r, difference.g, difference.b));
    const float3 made = GetShown(in.m_position, generated, show).rgb;
    return float4(ApplyRamp(mix(any(made > 0.0) ? made : drawn, real, overlay), ramp), 1.0);
}
