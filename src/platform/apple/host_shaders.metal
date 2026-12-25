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
    return uint2(int2(position.xy) + int2(copy.m_offsetX, copy.m_offsetY));
}

fragment float4 hostCopyColor(Corner in [[stage_in]], constant HostCopy& copy [[buffer(0)]],
                              texture2d<float> source [[texture(0)]]) {
    return Arrange(source.read(GetPlace(in.m_position, copy)), copy);
}

fragment float4 hostCopyColorSamples(Corner in [[stage_in]], constant HostCopy& copy [[buffer(0)]],
                                     texture2d_ms<float> source [[texture(0)]]) {
    const uint2 place = GetPlace(in.m_position, copy);
    float4 sum = 0.0;
    for (uint i = 0; i < source.get_num_samples(); ++i) {
        sum += source.read(place, i);
    }
    return Arrange(sum / float(source.get_num_samples()), copy);
}

fragment float4 hostCopyDepth(Corner in [[stage_in]], constant HostCopy& copy [[buffer(0)]],
                              depth2d<float> source [[texture(0)]]) {
    return float4(source.read(GetPlace(in.m_position, copy)));
}

/** The game asks for the first sample. */
fragment float4 hostCopyDepthSamples(Corner in [[stage_in]], constant HostCopy& copy [[buffer(0)]],
                                     depth2d_ms<float> source [[texture(0)]]) {
    return float4(source.read(GetPlace(in.m_position, copy), 0));
}

fragment float4 hostFill(constant float4& color [[buffer(0)]]) {
    return color;
}

fragment float4 hostShow(Corner in [[stage_in]], texture2d<float> picture [[texture(0)]]) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    return float4(picture.sample(linear, in.m_place).rgb, 1.0);
}
