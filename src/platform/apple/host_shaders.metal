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

/** In liberty_effects.metal. */
float3 libertyAutoHdr(float3 encoded, float headroom);

/** Pixel by pixel if the sizes are the same. The empty edge gets the pixels next to it. */
static float4 GetShown(float4 position, texture2d<float> picture, constant HostShow& show) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    const float2 size = float2(picture.get_width(), picture.get_height());
    const float2 place = max((position.xy - show.m_origin) / show.m_size * size, show.m_margin + 0.5);
    return all(size == show.m_size) ? picture.read(uint2(place)) : picture.sample(linear, place / size);
}

static float3 FromSrgb(float3 color) {
    return select(pow((color + 0.055) / 1.055, 2.4), color / 12.92, color <= 0.04045);
}

/**
 * Native HDR. shown: after the brightness curves, which end at white. What is brighter goes on from there with the inverse of
 * ToColor in scene_shaders.metal. The layer has linear light and the primaries of Display P3.
 */
static float3 FinishLight(float3 color, float3 shown, float brightest) {
    const float3x3 toP3 = {{0.822462, 0.033194, 0.017083}, {0.177538, 0.966806, 0.072397}, {0.0, 0.0, 0.910520}};
    const float3 light = toP3 * select(FromSrgb(shown), pow(max(color, 1.0), 2.2), color > 1.0);
    const float most = max3(light.r, light.g, light.b);
    return light * min(brightest / max(most, 1.0e-5), 1.0);    // all parts together, so the hue stays
}

/** The brightness curves of the console's screen: 256 values for each colour. After them the screen can get brighter. */
static float4 Finish(float3 color, texture2d<float> ramp, constant HostShow& show) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    const float3 place = (saturate(color) * 255.0 + 0.5) / 256.0;
    const float3 shown = {ramp.sample(linear, float2(place.r, 0.5)).r, ramp.sample(linear, float2(place.g, 0.5)).g,
                          ramp.sample(linear, float2(place.b, 0.5)).b};
    if (show.m_brightest > 0.0) {
        return float4(FinishLight(color, shown, show.m_brightest), 1.0);
    }
    return float4(show.m_headroom > 0.0 ? libertyAutoHdr(shown, show.m_headroom) : shown, 1.0);
}

fragment float4 hostShow(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]],
                         texture2d<float> picture [[texture(0)]], texture2d<float> ramp [[texture(3)]]) {
    return Finish(GetShown(in.m_position, picture, show).rgb, ramp, show);
}

/**
 * A generated picture with the texts and menus of the real one, which come after the scene: where the real picture differs
 * from its scene, it is shown as it is. If nothing was generated for a pixel, which then is exactly black, it shows the
 * scene: a generated picture that failed must not make the window dark. While the screen fades, the cover lies over both.
 */
fragment float4 hostShowGenerated(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]],
                                  texture2d<float> picture [[texture(0)]], texture2d<float> scene [[texture(1)]],
                                  texture2d<float> generated [[texture(2)]], texture2d<float> ramp [[texture(3)]],
                                  texture2d<float> cover [[texture(4)]]) {
    const float3 real = GetShown(in.m_position, picture, show).rgb;
    float3 drawn = GetShown(in.m_position, scene, show).rgb;
    float3 made = GetShown(in.m_position, generated, show).rgb;
    made = any(made > 0.0) ? made : drawn;
    if (show.m_fade.a > 0.0) {
        const float3 color = is_null_texture(cover) ? float3(1.0) : GetShown(in.m_position, cover, show).rgb;
        drawn = mix(drawn, color * show.m_fade.rgb, show.m_fade.a);
        made = mix(made, color * show.m_fadeMade.rgb, show.m_fadeMade.a);
    }
    const float3 difference = abs(real - drawn);
    const float overlay = smoothstep(0.01, 0.06, max3(difference.r, difference.g, difference.b));
    return Finish(mix(made, real, overlay), ramp, show);
}
