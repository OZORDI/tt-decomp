// interpolate_shaders.metal — a picture halfway between two others
// Rockstar Presents Table Tennis
//
// Not part of the original game. MetalFX searches for the movement in the pictures, which takes most of its time. Here the
// movement comes from the game alone (sceneMotion), so a pixel only has to find out which of a few movements goes through it:
// its own or one near it. A movement fits if both pictures have it at its ends; then the colours are compared as well. If only
// one of them has it, the other one hides that place, and is left out.

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

/** The longest movement in each tile, and the shortest one. */
kernel void interpolateTiles(texture2d<float> motion [[texture(0)]], texture2d<float, access::write> tiles [[texture(1)]],
                             constant SceneInterpolation& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (id.x >= tiles.get_width() || id.y >= tiles.get_height()) {
        return;
    }
    const uint2 start = id * uint(c.m_tileSize);
    const uint2 end = min(start + uint(c.m_tileSize), uint2(c.m_motionExtent));
    float2 longest = 0.0;
    float2 shortest = 1.0e4;
    for (uint y = start.y; y < end.y; y += 2) {
        // Every second pixel, in turn: nothing that moves is that thin.
        for (uint x = start.x + (y / 2 & 1); x < end.x; x += 2) {
            const float2 movement = motion.read(uint2(x, y)).xy;
            longest = dot(movement, movement) > dot(longest, longest) ? movement : longest;
            shortest = dot(movement, movement) < dot(shortest, shortest) ? movement : shortest;
        }
    }
    tiles.write(float4(longest, shortest), id);
}

/** The same for each tile with the eight around it. */
kernel void interpolateNeighbors(texture2d<float> tiles [[texture(0)]], texture2d<float, access::write> result [[texture(1)]],
                                 uint2 id [[thread_position_in_grid]]) {
    const int2 size = int2(result.get_width(), result.get_height());
    if (any(int2(id) >= size)) {
        return;
    }
    float4 found = float4(float2(0.0), float2(1.0e4));
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float4 tile = tiles.read(uint2(clamp(int2(id) + int2(x, y), int2(0), size - 1)));
            found.xy = dot(tile.xy, tile.xy) > dot(found.xy, found.xy) ? tile.xy : found.xy;
            found.zw = dot(tile.zw, tile.zw) < dot(found.zw, found.zw) ? tile.zw : found.zw;
        }
    }
    result.write(found, id);
}

struct Corner {
    float4 m_position [[position]];
    float2 m_place;
};

constexpr sampler interpolate_linear(filter::linear, address::clamp_to_edge);
constexpr sampler interpolate_nearest(filter::nearest, address::clamp_to_edge);

constant half kSharpness = 120.0h;    // how clearly the best movement wins
// As differences in colour: if neither picture has the movement, and if one has it
constant half kNoMatch = 0.20h, kOneMatch = 0.10h;
constant half kTrust = 0.6h;          // how much the colours count if both have it

struct Pictures {
    texture2d<half>  m_now, m_last;
    texture2d<float> m_motion, m_lastMotion;
};

/**
 * Between pixels a linear filter blurs. This is that of Catmull and Rom with five samples (Jimenez, "Filmic SMAA"), without
 * its rings.
 */
static half3 GetSharp(texture2d<half> picture, float2 place) {
    const float2 size = float2(picture.get_width(), picture.get_height());
    const float2 position = place * size;
    const float2 center = floor(position - 0.5) + 0.5;
    const float2 f = position - center;
    const float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    const float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    const float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    const float2 w3 = f * f * (-0.5 + 0.5 * f);
    const float2 w12 = w1 + w2;
    const float2 before = (center - 1.0) / size;
    const float2 middle = (center + w2 / w12) / size;
    const float2 after = (center + 2.0) / size;
    const half3 a = picture.sample(interpolate_linear, float2(middle.x, before.y)).rgb;
    const half3 b = picture.sample(interpolate_linear, float2(before.x, middle.y)).rgb;
    const half3 m = picture.sample(interpolate_linear, middle).rgb;
    const half3 d = picture.sample(interpolate_linear, float2(after.x, middle.y)).rgb;
    const half3 e = picture.sample(interpolate_linear, float2(middle.x, after.y)).rgb;
    const float4 weights = float4(w12.x * w0.y, w0.x * w12.y, w3.x * w12.y, w12.x * w3.y);
    const float weight = w12.x * w12.y;
    const half3 sum = a * half(weights.x) + b * half(weights.y) + m * half(weight) + d * half(weights.z) + e * half(weights.w);
    const half3 result = sum / half(weight + weights.x + weights.y + weights.z + weights.w);
    return clamp(result, min(m, min(min(a, b), min(d, e))), max(m, max(max(a, b), max(d, e))));
}

/** What is halfway if this movement goes through the place, and how badly it fits. */
struct Guess {
    half3 m_color;
    half  m_cost;
    half  m_share;    // of this picture in the colour
};

static half GetMismatch(float2 to, float2 from, thread const Pictures& pictures) {
    const half3 difference = abs(pictures.m_now.sample(interpolate_linear, to).rgb -
                                 pictures.m_last.sample(interpolate_linear, from).rgb);
    return max3(difference.r, difference.g, difference.b);
}

/** Whether all of the pixels around the place move like this. At an edge a pixel has colours of both sides. */
static half IsInside(texture2d<float> motion, float2 place, float2 movement, float tolerance, float2 pixel) {
    half fits = 1.0h;
    for (const float2 beside : {float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, 1.0)}) {
        fits = min(fits, half(saturate(2.0 - length(
            motion.sample(interpolate_nearest, place + beside * pixel).xy - movement) / tolerance)));
    }
    return fits;
}

static Guess GetGuess(float2 place, float2 movement, thread const Pictures& pictures, constant SceneInterpolation& c) {
    const float2 way = 0.5 * movement / c.m_motionExtent;
    const float2 from = place + way;    // in the last picture
    const float2 to = place - way;
    const float size = length(movement);
    const half fitsNow = half(saturate(2.0 - length(pictures.m_motion.sample(interpolate_nearest, to).xy - movement) /
                                                 (0.75 + 0.1 * size)));
    // The speed changes from picture to picture.
    const half fitsLast = half(saturate(2.0 - length(pictures.m_lastMotion.sample(interpolate_nearest, from).xy - movement) /
                                                  (1.0 + 0.2 * size)));
    const half3 now = pictures.m_now.sample(interpolate_linear, to).rgb;
    const half3 last = pictures.m_last.sample(interpolate_linear, from).rgb;
    const half3 difference = abs(now - last);
    // A few pixels around it as well: a single one often has the right colour by chance.
    const float2 step = 2.5 / c.m_motionExtent;
    half mismatch = 0.0h;
    for (const float2 beside : {float2(-1.0, -0.4), float2(1.0, 0.4), float2(0.4, -1.0), float2(-0.4, 1.0)}) {
        mismatch += GetMismatch(to + step * beside, from + step * beside, pictures);
    }
    mismatch = 0.4h * max3(difference.r, difference.g, difference.b) + 0.15h * mismatch;
    // A difference counts for more in the dark.
    const half brightness = 0.5h * max3(now.r + last.r, now.g + last.g, now.b + last.b);
    mismatch *= 0.35h / (0.15h + brightness);
    const half both = min(fitsNow, fitsLast);
    const half one = max(fitsNow, fitsLast);
    // With one of them, the other picture says nothing. With none, only the colours speak for this movement.
    Guess result;
    result.m_cost = mix(mix(mismatch + kNoMatch, kOneMatch, one), mismatch * kTrust, both);
    const float2 pixel = 1.0 / c.m_motionExtent;
    const half shareNow = fitsNow * (0.05h + IsInside(pictures.m_motion, to, movement, 0.75 + 0.1 * size, pixel));
    const half shareLast = fitsLast * (0.05h + IsInside(pictures.m_lastMotion, from, movement, 1.0 + 0.2 * size, pixel));
    const half share = (shareNow + 1.0e-3h) / (shareNow + shareLast + 2.0e-3h);
    result.m_color = mix(last, now, share);
    result.m_share = share;
    return result;
}

fragment float4 interpolatePicture(Corner in [[stage_in]], constant SceneInterpolation& c [[buffer(0)]],
                                   texture2d<half> now [[texture(0)]], texture2d<half> last [[texture(1)]],
                                   texture2d<float> motion [[texture(2)]], texture2d<float> lastMotion [[texture(3)]],
                                   texture2d<float> neighbors [[texture(4)]]) {
    const float2 place = in.m_place;
    const float2 pixel = place * c.m_motionExtent;
    const float4 near = neighbors.read(uint2(pixel / float(c.m_tileSize)));
    if (distance(near.xy, near.zw) < 0.2) {
        // Everything here moves alike.
        const float2 way = 0.5 * near.xy / c.m_motionExtent;
        return float4(float3(GetSharp(now, place - way) + GetSharp(last, place + way)) * 0.5, 1.0);
    }
    const Pictures pictures = {now, last, motion, lastMotion};
    constexpr int kCount = 8;
    float2 movements[kCount];
    const float2 own = motion.sample(interpolate_nearest, place).xy;
    movements[0] = motion.sample(interpolate_nearest, place - 0.5 * own / c.m_motionExtent).xy;
    const float2 ownLast = lastMotion.sample(interpolate_nearest, place).xy;
    movements[1] = lastMotion.sample(interpolate_nearest, place + 0.5 * ownLast / c.m_motionExtent).xy;
    movements[2] = near.xy;
    movements[3] = near.zw;
    const float reach = max(6.0, 0.35 * length(near.xy));
    for (int i = 0; i < 4; ++i) {
        const float2 beside = float2(i & 1 ? reach : -reach, i & 2 ? reach : -reach) / c.m_motionExtent;
        movements[4 + i] = motion.sample(interpolate_nearest, place + beside).xy;
    }
    half3 sum = 0.0h;
    half weights = 0.0h;
    Guess best = {0.0h, HALF_MAX, 0.5h};
    float2 bestMovement = 0.0;
    for (int i = 0; i < kCount; ++i) {
        bool isNew = true;
        for (int j = 0; j < i; ++j) {
            isNew = isNew && distance_squared(movements[i], movements[j]) > 0.04;
        }
        if (isNew) {
            const Guess guess = GetGuess(place, movements[i], pictures, c);
            const half weight = exp(-guess.m_cost * kSharpness) + 1.0e-4h;
            sum += guess.m_color * weight;
            weights += weight;
            if (guess.m_cost < best.m_cost) {
                best = guess;
                bestMovement = movements[i];
            }
        }
    }
    const float2 way = 0.5 * bestMovement / c.m_motionExtent;
    const half3 sharp = mix(GetSharp(last, place + way), GetSharp(now, place - way), best.m_share);
    return float4(float3(max(sum / weights + sharp - best.m_color, 0.0h)), 1.0);
}
