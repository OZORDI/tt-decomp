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

static Guess GetGuess(float2 place, float2 movement, thread const Pictures& pictures, constant SceneTiles& c) {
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

/** What moves in the tile and around it. */
static int GetKind(float4 near) {
    return distance(near.xy, near.zw) >= 1.5 ? kSceneTileMixed
         : dot(near.xy, near.xy) < 1.0e-4    ? kSceneTileStill
                                             : kSceneTileAlike;
}

/** Tiles of one kind. grow: pixels of the motion around them. */
vertex Corner interpolateTile(uint corner [[vertex_id]], uint index [[instance_id]], constant SceneTiles& c [[buffer(0)]],
                              constant int& kind [[buffer(1)]], constant float& grow [[buffer(2)]],
                              texture2d<float> neighbors [[texture(0)]]) {
    const uint2 tile = uint2(index % neighbors.get_width(), index / neighbors.get_width());
    const float2 side = float2(corner & 1, corner >> 1);
    const float2 place = saturate(((float2(tile) + side) * float(c.m_tileSize) + (side * 2.0 - 1.0) * grow) / c.m_motionExtent);
    const bool isShown = kind == GetKind(neighbors.read(tile));
    return {isShown ? float4(place.x * 2.0 - 1.0, 1.0 - place.y * 2.0, 0.0, 1.0) : float4(-2.0, -2.0, 0.0, 1.0), place};
}

/** The movement of what comes to a place halfway, if everything near it moves alike. */
static float2 GetMovement(texture2d<float> motion, float2 place, constant SceneTiles& c) {
    const float2 own = motion.sample(interpolate_nearest, place).xy;
    return motion.sample(interpolate_nearest, place - 0.5 * own / c.m_motionExtent).xy;
}

/**
 * Which movement goes through each pixel of the motion, and the share of this picture in the colour, where things move in
 * different ways. The picture can have more pixels, and the search takes most of the time.
 */
fragment float4 interpolateSearch(Corner in [[stage_in]], texture2d<half> now [[texture(0)]], texture2d<half> last [[texture(1)]],
                                  texture2d<float> motion [[texture(2)]], texture2d<float> lastMotion [[texture(3)]],
                                  texture2d<float> neighbors [[texture(4)]], constant SceneTiles& c [[buffer(0)]]) {
    const uint2 id = uint2(in.m_position.xy);
    const float2 pixel = float2(id) + 0.5;
    const float2 place = pixel / c.m_motionExtent;
    const float4 near = neighbors.read(id / uint(c.m_tileSize));
    const Pictures pictures = {now, last, motion, lastMotion};
    constexpr int kCount = 8;
    float2 movements[kCount];
    const float2 own = motion.sample(interpolate_nearest, place).xy;
    movements[0] = motion.sample(interpolate_nearest, place - 0.5 * own / c.m_motionExtent).xy;
    if (GetKind(near) != kSceneTileMixed) {
        return float4(movements[0], 0.5, 0.0);    // at the edge of the tile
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
    return float4(best, float(share), 1.0);
}

/** In host_shaders.metal. */
float2 hostGetPlace(float4 position, float2 size, constant HostShow& show);
float4 hostShowMade(float4 position, half3 made, constant HostShow& show, texture2d<float> picture, texture2d<half> scene,
                    texture2d<float> ramp, texture2d<float> cover);

/** The colour with one movement. */
static half3 GetColor(texture2d<half> now, texture2d<half> last, float2 place, float2 movement, half share,
                      constant SceneTiles& c) {
    if (dot(movement, movement) < 1.0e-4) {
        // GetSharp gives the pixel itself, if both pictures have as many as this one.
        return mix(last.sample(interpolate_linear, place).rgb, now.sample(interpolate_linear, place).rgb, share);
    }
    const float2 way = 0.5 * movement / c.m_motionExtent;
    return share < 0.02h ? GetSharp(last, place + way) : share > 0.98h ? GetSharp(now, place - way)
         : mix(GetSharp(last, place + way), GetSharp(now, place - way), share);
}

/** With the movements that interpolateSearch has found. */
static half3 GetFound(texture2d<half> now, texture2d<half> last, texture2d<float> found, float2 place, constant SceneTiles& c) {
    // The nine pixels of the motion around it, with a quadratic spline. The one in the middle is the nearest.
    constexpr int kCount = 9;
    const float2 position = place * c.m_motionExtent;
    const float2 middle = floor(position);
    const float2 part = position - middle;
    const float2 sides[3] = {0.5 * (1.0 - part) * (1.0 - part), 0.75 - (part - 0.5) * (part - 0.5), 0.5 * part * part};
    const int2 largest = int2(c.m_motionExtent) - 1;
    const float4 main = found.read(uint2(clamp(int2(middle), int2(0), largest)));
    const half3 color = GetColor(now, last, place, main.xy, half(main.z), c);
    if (main.w == 0.0) {
        return color;
    }
    float3 movements[kCount];
    bool isAlike = true;
    for (int i = 0; i < kCount; ++i) {
        movements[i] = found.read(uint2(clamp(int2(middle) + int2(i % 3, i / 3) - 1, int2(0), largest))).xyz;
        isAlike = isAlike && distance_squared(movements[i].xy, main.xy) < 0.25;
    }
    if (isAlike) {
        return color;    // most pixels: the loop below reads the pictures for all that it does not use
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
    return sum;
}


// The three kinds of tiles, in the window at once.

fragment float4 interpolateStill(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]],
                                 texture2d<float> picture [[texture(0)]], texture2d<half> now [[texture(1)]],
                                 texture2d<half> last [[texture(2)]], texture2d<float> ramp [[texture(3)]],
                                 texture2d<float> cover [[texture(4)]]) {
    const float2 place = hostGetPlace(in.m_position, float2(now.get_width(), now.get_height()), show);
    const half3 made = 0.5h * (last.sample(interpolate_linear, place).rgb + now.sample(interpolate_linear, place).rgb);
    return hostShowMade(in.m_position, made, show, picture, now, ramp, cover);
}

fragment float4 interpolateAlike(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]], constant SceneTiles& c [[buffer(1)]],
                                 texture2d<float> picture [[texture(0)]], texture2d<half> now [[texture(1)]],
                                 texture2d<half> last [[texture(2)]], texture2d<float> ramp [[texture(3)]],
                                 texture2d<float> cover [[texture(4)]],
                                 texture2d<float> motion [[texture(5)]]) {
    const float2 place = hostGetPlace(in.m_position, float2(now.get_width(), now.get_height()), show);
    const half3 made = GetColor(now, last, place, GetMovement(motion, place, c), 0.5h, c);
    return hostShowMade(in.m_position, made, show, picture, now, ramp, cover);
}

fragment float4 interpolateMixed(Corner in [[stage_in]], constant HostShow& show [[buffer(0)]], constant SceneTiles& c [[buffer(1)]],
                                 texture2d<float> picture [[texture(0)]], texture2d<half> now [[texture(1)]],
                                 texture2d<half> last [[texture(2)]], texture2d<float> ramp [[texture(3)]],
                                 texture2d<float> cover [[texture(4)]],
                                 texture2d<float> found [[texture(6)]]) {
    const float2 place = hostGetPlace(in.m_position, float2(now.get_width(), now.get_height()), show);
    const half3 made = GetFound(now, last, found, place, c);
    return hostShowMade(in.m_position, made, show, picture, now, ramp, cover);
}
