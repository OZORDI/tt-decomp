// scene_shaders.metal — movement of what the picture shows, and the modern motion blur
// Rockstar Presents Table Tennis
//
// Not part of the original game. The movement is that of the camera, computed from the depth, and that of the players, their
// paddles and the ball, which are drawn once more for it. Anti-aliasing, frame generation and the motion blur use it.
//
// The motion blur is a reconstruction filter after McGuire et al., "A Reconstruction Filter for Plausible Motion Blur" (2012):
// the longest movement near a pixel gives the direction, and a pixel on the way counts if it covers this one while it moves.

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

// ── The velocity pass ────────────────────────────────────────────────────────────────────────────────────────────────

/** From the vertex shaders of pong_motionblur: the movement on the screen since the last picture. */
struct MovingCorner {
    float4 m_position [[position]];
    float4 m_movement [[user(TEXCOORD0)]];
};

/** Where it was, relative to where it is, in parts of the picture; the depth; 0 = not drawn over everything else. */
fragment float4 sceneVelocity(MovingCorner in [[stage_in]], constant HostVelocity& velocity [[buffer(9)]]) {
    return float4(in.m_movement.xy * velocity.m_factor, 1.0 - in.m_position.z, 0.0);
}

fragment float4 sceneBallVelocity(float4 position [[position]], constant HostVelocity& velocity [[buffer(9)]]) {
    return float4(velocity.m_constant, 1.0 - position.z, 0.0);
}

/** For transparent effects without a movement of their own: old pictures are of no use there. */
fragment float4 sceneUnsteady() {
    return float4(0.0, 0.0, 0.0, 1.0);
}

// ── Movement of each pixel ───────────────────────────────────────────────────────────────────────────────────────────

static float GetDistance(float depth, float scale, float offset) {
    return offset / max(scale - depth, 1.0e-6);
}

kernel void sceneMotion(depth2d<float> depth [[texture(0)]], texture2d<float> velocity [[texture(1)]],
                        texture2d<float, access::write> motion [[texture(2)]],
                        texture2d<float, access::write> depthCopy [[texture(3)]],
                        texture2d<float, access::write> lastDepth [[texture(4)]],
                        texture2d<float, access::write> unsteady [[texture(5)]],
                        constant SceneMotion& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (any(id >= uint2(c.m_extent))) {
        return;
    }
    const float z = depth.read(id);
    const float2 place = (float2(id) + 0.5 - c.m_jitter) / c.m_extent;
    const float2 now = (place * 2.0 - 1.0) * float2(1.0, -1.0) - c.m_halfPixel;
    const float4 before = c.m_reprojection * float4(now, z, 1.0);
    float2 movement = 0.0;
    float last = z;
    if (before.w > 1.0e-5) {
        movement = (before.xy / before.w - now) * float2(0.5, -0.5) * c.m_extent;
        last = saturate(before.z / before.w);
    }
    // The meshes of the velocity pass are longer than the objects, as the original blur needs it. What reaches over the
    // edge of the object has another depth than the picture there.
    const float4 own = velocity.read(id);
    if (own.z > 0.0) {
        const float distance = GetDistance(z, c.m_depthScale, c.m_depthOffset);
        const float ownDistance = GetDistance(1.0 - own.z, c.m_depthScale, c.m_depthOffset);
        if (abs(distance - ownDistance) < 0.05 + distance * 0.02) {
            movement = own.xy * c.m_extent;
            last = z;
        }
    }
    motion.write(float4(movement, 0.0, 0.0), id);
    depthCopy.write(float4(z), id);
    lastDepth.write(float4(last), id);
    unsteady.write(float4(own.w), id);
}

// ── Motion blur ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** Half of the way that a pixel makes while the shutter is open. */
static float2 GetSpread(float2 movement, constant SceneBlur& c) {
    const float2 spread = movement * c.m_halfShutter;
    const float size = length(spread);
    return size > float(c.m_tileSize) ? spread * (float(c.m_tileSize) / size) : spread;
}

/** The longest movement in each tile. */
kernel void sceneBlurTiles(texture2d<float> motion [[texture(0)]], texture2d<float, access::write> tiles [[texture(1)]],
                           constant SceneBlur& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (id.x >= tiles.get_width() || id.y >= tiles.get_height()) {
        return;
    }
    const uint2 start = id * uint(c.m_tileSize);
    const uint2 end = min(start + uint(c.m_tileSize), uint2(c.m_motionExtent));
    float2 longest = 0.0;
    for (uint y = start.y; y < end.y; ++y) {
        for (uint x = start.x; x < end.x; ++x) {
            const float2 spread = GetSpread(motion.read(uint2(x, y)).xy, c);
            longest = dot(spread, spread) > dot(longest, longest) ? spread : longest;
        }
    }
    tiles.write(float4(longest, 0.0, 0.0), id);
}

/** And in the tiles around it. */
kernel void sceneBlurNeighbors(texture2d<float> tiles [[texture(0)]], texture2d<float, access::write> result [[texture(1)]],
                               uint2 id [[thread_position_in_grid]]) {
    const int2 size = int2(result.get_width(), result.get_height());
    if (any(int2(id) >= size)) {
        return;
    }
    float2 longest = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float2 spread = tiles.read(uint2(clamp(int2(id) + int2(x, y), int2(0), size - 1))).xy;
            longest = dot(spread, spread) > dot(longest, longest) ? spread : longest;
        }
    }
    result.write(float4(longest, 0.0, 0.0), id);
}

/** 1 if a is nearer than b, 0 if it is clearly behind it. */
static float IsInFront(float a, float b) {
    return saturate(1.0 - (a - b) / (0.02 * min(a, b) + 0.01));
}

static float GetCone(float distance, float size) {
    return saturate(1.0 - distance / max(size, 0.001));
}

static float GetCylinder(float distance, float size) {
    return 1.0 - smoothstep(0.95 * size, 1.05 * size + 0.001, distance);
}

kernel void sceneBlur(texture2d<float> color [[texture(0)]], texture2d<float> depth [[texture(1)]],
                      texture2d<float> motion [[texture(2)]], texture2d<float> neighbors [[texture(3)]],
                      texture2d<float, access::write> result [[texture(4)]],
                      constant SceneBlur& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (any(id >= uint2(c.m_extent))) {
        return;
    }
    constexpr int kSamples = 15;
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    constexpr sampler nearest(filter::nearest, address::clamp_to_edge);
    const float4 center = color.read(id);
    const float2 place = (float2(id) + 0.5) / c.m_extent;
    const float2 pixel = place * c.m_motionExtent;
    const float noise = fract(52.9829189 * fract(dot(float2(id), float2(0.06711056, 0.00583715)))) - 0.5;
    // The noise also hides the edges of the tiles.
    const float2 tile = (pixel + noise * 0.5 * float(c.m_tileSize)) / float(c.m_tileSize);
    const float2 longest = neighbors.read(uint2(clamp(tile, 0.0, float2(neighbors.get_width(), neighbors.get_height()) - 1.0))).xy;
    if (length(longest) < 0.5) {
        result.write(center, id);
        return;
    }
    const float ownDistance = GetDistance(depth.sample(nearest, place).r, c.m_depthScale, c.m_depthOffset);
    const float ownSize = max(length(GetSpread(motion.sample(nearest, place).xy, c)), 0.5);
    float sum = 1.0 / ownSize;
    float3 total = center.rgb * sum;
    for (int i = 0; i < kSamples; ++i) {
        const float part = mix(-1.0, 1.0, (float(i) + noise + 1.0) / float(kSamples + 1));
        const float2 other = (pixel + longest * part) / c.m_motionExtent;
        const float distance = abs(part) * length(longest);
        const float otherDistance = GetDistance(depth.sample(nearest, other).r, c.m_depthScale, c.m_depthOffset);
        const float otherSize = max(length(GetSpread(motion.sample(nearest, other).xy, c)), 0.5);
        const float weight = IsInFront(otherDistance, ownDistance) * GetCone(distance, otherSize) +
                             IsInFront(ownDistance, otherDistance) * GetCone(distance, ownSize) +
                             GetCylinder(distance, otherSize) * GetCylinder(distance, ownSize) * 2.0;
        sum += weight;
        total += color.sample(linear, other).rgb * weight;
    }
    result.write(float4(total / sum, center.a), id);
}
