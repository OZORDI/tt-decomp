// interpolate_shaders.metal — a picture halfway between two others
// Rockstar Presents Table Tennis
//
// Not part of the original game. MetalFX searches for the movement in the pictures, which takes most of its time. Here the
// movement comes from the game alone (sceneMotion), so a pixel only has to find out which of a few movements goes through it:
// its own or one near it. That is searched for in the size of the motion, and the picture then takes its colours in full size.
// A movement fits if both pictures have it at its ends; then the colours are compared as well. If only
// one of them has it, the other one hides that place, and is left out.

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

/** The longest movement in each tile, and the shortest one. */
kernel void interpolateTiles(texture2d<half> motion [[texture(0)]], texture2d<float, access::write> tiles [[texture(1)]],
                             constant SceneInterpolation& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (id.x >= tiles.get_width() || id.y >= tiles.get_height()) {
        return;
    }
    const uint2 start = id * uint(c.m_tileSize);
    const uint2 end = min(start + uint(c.m_tileSize), uint2(c.m_motionExtent));
    float2 longest = 0.0;
    float2 shortest = 1.0e4;
    float most = 0.0, least = 2.0e8;
    for (uint y = start.y; y < end.y; y += 2) {
        // Every second pixel, in turn: nothing that moves is that thin.
        for (uint x = start.x + (y / 2 & 1); x < end.x; x += 2) {
            const float2 movement = float2(motion.read(uint2(x, y)).xy);
            const float square = dot(movement, movement);
            longest = square > most ? movement : longest;
            shortest = square < least ? movement : shortest;
            most = max(most, square);
            least = min(least, square);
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

// As differences in colour: if neither picture has the movement, and if one has it
constant half kNoMatch = 0.20h, kOneMatch = 0.10h;
constant half kGoodMatch = 0.012h;    // no other movement can be clearly better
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

/** How badly it fits if this movement goes through the place. */
struct Guess {
    half m_cost;
    half m_share;    // of this picture in the colour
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
    result.m_share = share;
    return result;
}

/**
 * Which movement goes through each pixel of the motion, the share of this picture in the colour, and 1 if things move in
 * different ways here. The picture has more pixels, and the search takes most of the time.
 */
kernel void interpolateSearch(texture2d<half> now [[texture(0)]], texture2d<half> last [[texture(1)]],
                              texture2d<float> motion [[texture(2)]], texture2d<float> lastMotion [[texture(3)]],
                              texture2d<float> neighbors [[texture(4)]], texture2d<float, access::write> result [[texture(5)]],
                              constant SceneInterpolation& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (any(id >= uint2(c.m_motionExtent))) {
        return;
    }
    const float2 pixel = float2(id) + 0.5;
    const float2 place = pixel / c.m_motionExtent;
    const float4 near = neighbors.read(id / uint(c.m_tileSize));
    const Pictures pictures = {now, last, motion, lastMotion};
    constexpr int kCount = 8;
    float2 movements[kCount];
    const float2 own = motion.sample(interpolate_nearest, place).xy;
    movements[0] = motion.sample(interpolate_nearest, place - 0.5 * own / c.m_motionExtent).xy;
    if (distance(near.xy, near.zw) < 1.5) {
        result.write(float4(movements[0], 0.5, 0.0), id);    // everything here moves alike
        return;
    }
    const float2 ownLast = lastMotion.sample(interpolate_nearest, place).xy;
    movements[1] = near.xy;
    movements[2] = lastMotion.sample(interpolate_nearest, place + 0.5 * ownLast / c.m_motionExtent).xy;
    movements[3] = near.zw;
    const float reach = max(6.0, 0.35 * length(near.xy));
    for (int i = 0; i < 4; ++i) {
        const float2 beside = float2(i & 1 ? reach : -reach, i & 2 ? reach : -reach) / c.m_motionExtent;
        movements[4 + i] = motion.sample(interpolate_nearest, place + beside).xy;
    }
    // While the camera moves, neighbors differ by less than anybody sees: half of this is the largest error.
    const float same = 0.4 + 0.02 * length(own);
    half lowest = HALF_MAX;
    half share = 0.5h;
    float2 best = 0.0;
    for (int i = 0; i < kCount; ++i) {
        // Its own movement fits, and what moves the most near it does not go through here: the others need no look.
        if (i == 2 && lowest < kGoodMatch) {
            break;
        }
        bool isNew = true;
        for (int j = 0; j < i; ++j) {
            isNew = isNew && distance_squared(movements[i], movements[j]) > same * same;
        }
        if (isNew) {
            const Guess guess = GetGuess(place, movements[i], pictures, c);
            if (guess.m_cost < lowest) {
                lowest = guess.m_cost;
                share = guess.m_share;
                best = movements[i];
            }
        }
    }
    result.write(float4(best, float(share), 1.0), id);
}

/** With the movements that interpolateSearch has found. */
fragment float4 interpolateFound(Corner in [[stage_in]], constant SceneInterpolation& c [[buffer(0)]],
                                 texture2d<half> now [[texture(0)]], texture2d<half> last [[texture(1)]],
                                 texture2d<float> found [[texture(2)]]) {
    // The nine pixels of the motion around it, with a quadratic spline. The one in the middle is the nearest.
    constexpr int kCount = 9;
    const float2 place = in.m_place;
    const float2 position = place * c.m_motionExtent;
    const float2 middle = floor(position);
    const float2 part = position - middle;
    const float2 sides[3] = {0.5 * (1.0 - part) * (1.0 - part), 0.75 - (part - 0.5) * (part - 0.5), 0.5 * part * part};
    const int2 largest = int2(c.m_motionExtent) - 1;
    const float4 main = found.read(uint2(clamp(int2(middle), int2(0), largest)));
    const float2 way = 0.5 * main.xy / c.m_motionExtent;
    const half share = half(main.z);
    half3 color;
    if (dot(main.xy, main.xy) < 1.0e-4) {
        // GetSharp gives the pixel itself, if both pictures have as many as this one.
        color = mix(last.sample(interpolate_linear, place).rgb, now.sample(interpolate_linear, place).rgb, share);
    } else if (share < 0.02h) {
        color = GetSharp(last, place + way);
    } else if (share > 0.98h) {
        color = GetSharp(now, place - way);
    } else {
        color = mix(GetSharp(last, place + way), GetSharp(now, place - way), share);
    }
    if (main.w == 0.0) {
        return float4(float3(color), 1.0);
    }
    float3 movements[kCount];
    bool isAlike = true;
    for (int i = 0; i < kCount; ++i) {
        movements[i] = found.read(uint2(clamp(int2(middle) + int2(i % 3, i / 3) - 1, int2(0), largest))).xyz;
        isAlike = isAlike && distance_squared(movements[i].xy, main.xy) < 0.25;
    }
    if (isAlike) {
        return float4(float3(color), 1.0);    // most pixels: the loop below reads the pictures for all that it does not use
    }
    // Between two things that move in different ways the picture has a soft edge.
    half3 sum = 0.0h;
    for (int i = 0; i < kCount; ++i) {
        const float2 movement = movements[i].xy;
        half3 beside = color;
        if (distance_squared(movement, main.xy) >= 0.25) {
            const float2 other = 0.5 * movement / c.m_motionExtent;
            beside = mix(last.sample(interpolate_linear, place + other).rgb, now.sample(interpolate_linear, place - other).rgb,
                         half(movements[i].z));
        }
        sum += beside * half(sides[i % 3].x * sides[i / 3].y);
    }
    return float4(float3(sum), 1.0);
}
