// scene_shaders.metal — movement of what the picture shows, motion blur, light in the air, and the colours at the end
// Rockstar Presents Table Tennis
//
// Not part of the original game. The movement is that of the camera, computed from the depth, and that of the players, their
// paddles and the ball, which are drawn once more for it. Anti-aliasing, frame generation and the motion blur use it.
//
// The motion blur is a reconstruction filter after McGuire et al., "A Reconstruction Filter for Plausible Motion Blur" (2012):
// the longest movement near a pixel gives the direction, and a pixel on the way counts if it covers this one while it moves.
//
// The air has a haze that is thicker near the floor (Quílez, "Better Fog"), and the beams and lamps of the level light it.
// It is computed in a grid of voxels in front of the camera, summed up from front to back (Wronski, "Volumetric Fog"), and
// read in half the size of the picture. Small glows of lamps are added for the ray itself, as they would be lost in the grid.

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

/** From hostCover, which covers the whole target. */
struct Corner {
    float4 m_position [[position]];
    float2 m_place;
};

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

/** A negative depth marks the ball for sceneCompose. The effects that are drawn over it change only the alpha. */
fragment float4 sceneBallVelocity(float4 position [[position]], constant HostVelocity& velocity [[buffer(9)]]) {
    return float4(velocity.m_constant, position.z - 1.0, 0.0);
}

struct ClothCorner {
    float4 m_position [[position]];
    float4 m_now, m_last;    // on the screen
};

/** The game computes the vertices of cloth for each picture, and its own blur knows only the movement of the camera there. */
vertex ClothCorner sceneClothVertex(uint id [[vertex_id]], constant SceneCloth& c [[buffer(9)]],
                                    device const uchar* pVertices [[buffer(16)]],
                                    device const uchar* pLastVertices [[buffer(10)]]) {
    const packed_float3 now = *reinterpret_cast<device const packed_float3*>(pVertices + id * c.m_stride);
    const packed_float3 last = *reinterpret_cast<device const packed_float3*>(pLastVertices + id * c.m_stride);
    ClothCorner out;
    out.m_now = c.m_now * float4(now, 1.0);
    out.m_last = c.m_last * float4(last, 1.0);
    out.m_position = out.m_now;
    out.m_position.xy = out.m_position.xy * c.m_scale + c.m_offset * out.m_position.w;
    return out;
}

fragment float4 sceneClothVelocity(ClothCorner in [[stage_in]]) {
    const float2 movement = in.m_last.xy / max(in.m_last.w, 1.0e-5) - in.m_now.xy / in.m_now.w;
    return float4(movement * float2(0.5, -0.5), 1.0 - in.m_position.z, 0.0);
}

/** For transparent effects without a movement of their own: old pictures are of no use there. */
fragment float4 sceneUnsteady() {
    return float4(0.0, 0.0, 0.0, 1.0);
}

// ── Movement of each pixel ───────────────────────────────────────────────────────────────────────────────────────────

static float GetDistance(float depth, float scale, float offset) {
    return offset / max(scale - depth, 1.0e-6);
}

struct Moved {
    half2 m_motion [[color(0)]];
    float m_depth [[color(1)]];
    float m_lastDepth [[color(2)]];
    half  m_unsteady [[color(3)]];
};

fragment Moved sceneMotion(Corner in [[stage_in]], depth2d<float> depth [[texture(0)]], texture2d<float> velocity [[texture(1)]],
                           constant SceneMotion& c [[buffer(0)]]) {
    const uint2 id = uint2(in.m_position.xy);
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
    if (own.z != 0.0) {
        const float distance = GetDistance(z, c.m_depthScale, c.m_depthOffset);
        const float ownDistance = GetDistance(1.0 - abs(own.z), c.m_depthScale, c.m_depthOffset);
        if (abs(distance - ownDistance) < 0.05 + distance * 0.02) {
            movement = own.xy * c.m_extent;
            last = z;
        }
    }
    return {half2(movement), z, last, half(own.w)};
}

// ── Motion blur ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** Half of the length of the way that a pixel makes while the shutter is open. */
static half GetSpreadSize(half2 movement, constant SceneBlur& c) {
    return half(min(length(float2(movement)) * c.m_halfShutter, float(c.m_tileSize)));
}

/** How far two parts next to each other are from having a movement in common. If one goes over into the other, they have. */
static float GetGap(float2 lowest, float2 highest, float2 otherLowest, float2 otherHighest) {
    const float2 gap = max(lowest - otherHighest, otherLowest - highest);
    return max(gap.x, gap.y);
}

static void Join(thread SceneMovements& all, threadgroup const SceneMovements& other) {
    all.m_longest = other.m_most > all.m_most ? other.m_longest : all.m_longest;
    all.m_shortest = other.m_least < all.m_least ? other.m_shortest : all.m_shortest;
    all.m_most = max(all.m_most, other.m_most);
    all.m_least = min(all.m_least, other.m_least);
    all.m_lowest = min(all.m_lowest, other.m_lowest);
    all.m_highest = max(all.m_highest, other.m_highest);
    all.m_break = max(all.m_break, other.m_break);
}

static float GetLowest(float4 values) {
    return min(min(values.x, values.y), min(values.z, values.w));
}

static float GetHighest(float4 values) {
    return max(max(values.x, values.y), max(values.z, values.w));
}

static float2 Pick(bool4 isIt, float4 x, float4 y) {
    return isIt.x ? float2(x.x, y.x) : isIt.y ? float2(x.y, y.y) : isIt.z ? float2(x.z, y.z) : float2(x.w, y.w);
}

/**
 * The longest and the shortest movement in each tile, and the limits of all. 64 threads share a tile, and each takes four
 * pixels at a time: with one thread for a tile most of the graphics chip had nothing to do.
 */
kernel void sceneTiles(texture2d<float> motion [[texture(0)]], texture2d<float, access::write> tiles [[texture(1)]],
                       texture2d<float, access::write> limits [[texture(2)]],
                       texture2d<float, access::write> breaks [[texture(3)]], constant SceneTiles& c [[buffer(0)]],
                       threadgroup SceneMovements* parts [[threadgroup(0)]], uint2 tile [[threadgroup_position_in_grid]],
                       uint2 part [[thread_position_in_threadgroup]]) {
    constexpr sampler pixels(coord::pixel, filter::nearest, address::clamp_to_edge);
    const int size = (c.m_tileSize + 15) / 16 * 2;    // even, for the squares of four pixels
    const int2 start = int2(tile) * c.m_tileSize + int2(part) * size;
    const int2 end = min(min(start + size, (int2(tile) + 1) * c.m_tileSize), int2(c.m_motionExtent));
    SceneMovements found = {0.0, 0.0, 1.0e4, -1.0e4, -1.0, 1.0e9, 0.0};
    for (int y = start.y; y < end.y; y += 2) {
        for (int x = start.x; x < end.x; x += 2) {
            const float2 middle = float2(x, y) + 1.0;
            const float4 xs = motion.gather(pixels, middle, int2(0), component::x);
            const float4 ys = motion.gather(pixels, middle, int2(0), component::y);
            const float4 squares = xs * xs + ys * ys;
            const float most = GetHighest(squares);
            const float least = GetLowest(squares);
            if (most > found.m_most) {
                found.m_most = most;
                found.m_longest = Pick(squares == most, xs, ys);
            }
            if (least < found.m_least) {
                found.m_least = least;
                found.m_shortest = Pick(squares == least, xs, ys);
            }
            found.m_lowest = min(found.m_lowest, float2(GetLowest(xs), GetLowest(ys)));
            found.m_highest = max(found.m_highest, float2(GetHighest(xs), GetHighest(ys)));
        }
    }
    // The parts are so small that a movement which changes evenly, as that of the camera, is almost the same in all of one.
    found.m_break = found.m_most < 0.0 ? 0.0 : max(found.m_highest.x - found.m_lowest.x, found.m_highest.y - found.m_lowest.y);
    const uint row = part.y * 8;
    parts[row + part.x] = found;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    float gap = 0.0;
    for (const uint2 beside : {uint2(1, 0), uint2(0, 1)}) {
        const uint2 other = part + beside;
        if (all(other < 8)) {
            const threadgroup SceneMovements& next = parts[other.y * 8 + other.x];
            if (next.m_most >= 0.0) {
                gap = max(gap, GetGap(found.m_lowest, found.m_highest, next.m_lowest, next.m_highest));
            }
        }
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    found.m_break = max(found.m_break, gap);
    parts[row + part.x].m_break = found.m_break;
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (part.x == 0) {
        for (uint i = 1; i < 8; ++i) {
            Join(found, parts[row + i]);
        }
        parts[row] = found;
    }
    threadgroup_barrier(mem_flags::mem_threadgroup);
    if (all(part == 0)) {
        for (uint i = 1; i < 8; ++i) {
            Join(found, parts[i * 8]);
        }
        tiles.write(float4(found.m_longest, found.m_shortest), tile);
        limits.write(float4(found.m_lowest, found.m_highest), tile);
        breaks.write(float4(found.m_break), tile);
    }
}

/**
 * The same for each tile with the eight around it. blurs: half of the way while the shutter is open, and how much the others
 * differ from it at most. spans: the longest and the shortest movement; twice the same one if none crosses another, even if the
 * camera moves the near more than the far.
 */
kernel void sceneTileNeighbors(texture2d<float> tiles [[texture(0)]], texture2d<float> limits [[texture(1)]],
                               texture2d<float> breaks [[texture(2)]], texture2d<float, access::write> blurs [[texture(3)]],
                               texture2d<float, access::write> spans [[texture(4)]], constant SceneTiles& c [[buffer(0)]],
                               uint2 id [[thread_position_in_grid]]) {
    const int2 size = int2(spans.get_width(), spans.get_height());
    if (any(int2(id) >= size)) {
        return;
    }
    float4 found = float4(float2(0.0), float2(1.0e4));
    float2 lowest = 1.0e4;
    float2 highest = -1.0e4;
    float largestBreak = 0.0;
    const float4 own = limits.read(id);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const uint2 place = uint2(clamp(int2(id) + int2(x, y), int2(0), size - 1));
            const float4 tile = tiles.read(place);
            const float4 limit = limits.read(place);
            found.xy = dot(tile.xy, tile.xy) > dot(found.xy, found.xy) ? tile.xy : found.xy;
            found.zw = dot(tile.zw, tile.zw) < dot(found.zw, found.zw) ? tile.zw : found.zw;
            lowest = min(lowest, limit.xy);
            highest = max(highest, limit.zw);
            largestBreak = max(largestBreak, max(breaks.read(place).r, GetGap(own.xy, own.zw, limit.xy, limit.zw)));
        }
    }
    const float difference = length(max(highest - found.xy, found.xy - lowest)) * c.m_halfShutter;
    const float2 spread = found.xy * c.m_halfShutter;
    const float square = dot(spread, spread);
    const float most = float(c.m_tileSize);
    blurs.write(float4(square > most * most ? spread * (most * rsqrt(square)) : spread, difference, 0.0), id);
    // What comes from further away than the tiles around this one was not looked at.
    const bool isEven = largestBreak < 1.0 && dot(found.xy, found.xy) < most * most;
    spans.write(isEven ? found.xyxy : found, id);
}

/** 1 if a is nearer than b, 0 if it is clearly behind it; the same for b. */
static half2 GetFront(float a, float b) {
    const float part = (a - b) / (0.02 * min(a, b) + 0.01);
    return half2(saturate(float2(1.0 - part, 1.0 + part)));
}

static half GetCone(half distance, half size) {
    return saturate(1.0h - distance / size);
}

static half GetCylinder(half distance, half size) {
    return 1.0h - smoothstep(0.95h * size, 1.05h * size + 0.001h, distance);
}

/** What the pictures say about a pixel, for the motion blur. */
struct Blurred {
    texture2d<half>  m_color;
    texture2d<float> m_depth;
    texture2d<half>  m_motion;
    half4            m_center;
    float2           m_place, m_pixel, m_longest;
    float            m_noise;
};

/**
 * The colour of a pixel from a number of samples on the way that the longest movement gives. Where everything moves alike, as
 * most of the picture does when the camera turns, nothing covers anything else, and the colours alone are enough (Jimenez,
 * "Next Generation Post Processing in Call of Duty: Advanced Warfare").
 */
template <int kSamples, bool kIsAlike>
static half4 GetBlur(Blurred b, constant SceneBlur& c) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    constexpr sampler nearest(filter::nearest, address::clamp_to_edge);
    const half size = half(length(b.m_longest));
    const float2 start = b.m_pixel / c.m_motionExtent;
    const float2 way = b.m_longest / c.m_motionExtent;
    if (kIsAlike) {
        half sum = 1.0h / size;
        half3 total = b.m_center.rgb * sum;
        for (int i = 0; i < kSamples; ++i) {
            const float part = mix(-1.0, 1.0, (float(i) + b.m_noise + 1.0) / float(kSamples + 1));
            const half weight = 4.0h - 2.0h * half(abs(part));    // the one below for the same distance and movement
            sum += weight;
            total += b.m_color.sample(linear, start + way * part).rgb * weight;
        }
        return half4(total / sum, b.m_center.a);
    }
    const float ownDistance = GetDistance(b.m_depth.sample(nearest, b.m_place).r, c.m_depthScale, c.m_depthOffset);
    const half ownSize = max(GetSpreadSize(b.m_motion.sample(nearest, b.m_place).xy, c), 0.5h);
    half sum = 1.0h / ownSize;
    half3 total = b.m_center.rgb * sum;
    for (int i = 0; i < kSamples; ++i) {
        const float part = mix(-1.0, 1.0, (float(i) + b.m_noise + 1.0) / float(kSamples + 1));
        const float2 other = start + way * part;
        const half distance = half(abs(part)) * size;
        const float otherDistance = GetDistance(b.m_depth.sample(nearest, other).r, c.m_depthScale, c.m_depthOffset);
        const half otherSize = max(GetSpreadSize(b.m_motion.sample(nearest, other).xy, c), 0.5h);
        const half2 front = GetFront(otherDistance, ownDistance);
        const half weight = front.x * GetCone(distance, otherSize) + front.y * GetCone(distance, ownSize) +
                            GetCylinder(distance, otherSize) * GetCylinder(distance, ownSize) * 2.0h;
        sum += weight;
        total += b.m_color.sample(linear, other).rgb * weight;
    }
    return half4(total / sum, b.m_center.a);
}

static bool IsStill(float3 neighbor) {
    return dot(neighbor.xy, neighbor.xy) < 0.25;
}

static bool IsAlike(float3 neighbor) {
    return neighbor.z < max(0.5, 0.15 * length(neighbor.xy));
}

/**
 * The picture tile by tile: those where nothing moves, everything moves alike, or neither. Each kind has a shader of its own,
 * because the largest one decides how many pixels the graphics chip can have in work at the same time. The noise can lead a
 * pixel to the tiles around its own.
 */
vertex Corner sceneBlurTile(uint corner [[vertex_id]], uint index [[instance_id]], constant SceneBlur& c [[buffer(0)]],
                            constant int& kind [[buffer(1)]], texture2d<float> neighbors [[texture(0)]]) {
    const int2 size = int2(neighbors.get_width(), neighbors.get_height());
    const int2 tile = int2(int(index) % size.x, int(index) / size.x);
    bool isStill = true;
    bool isAlike = true;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float3 neighbor = neighbors.read(uint2(clamp(tile + int2(x, y), int2(0), size - 1))).xyz;
            isStill = isStill && IsStill(neighbor);
            isAlike = isAlike && (IsStill(neighbor) || IsAlike(neighbor));
        }
    }
    const float2 place = min(float2(tile + int2(corner & 1, corner >> 1)) * float(c.m_tileSize) / c.m_motionExtent, 1.0);
    const bool isShown = kind == (isStill ? kSceneTileStill : isAlike ? kSceneTileAlike : kSceneTileMixed);
    return {isShown ? float4(place.x * 2.0 - 1.0, 1.0 - place.y * 2.0, 0.0, 1.0) : float4(-2.0, -2.0, 0.0, 1.0), place};
}

fragment half4 sceneBlurStill(Corner in [[stage_in]], texture2d<half> color [[texture(0)]]) {
    return color.read(uint2(in.m_position.xy));
}

template <bool kIsAlike>
static half4 BlurPixel(float2 position, texture2d<half> color, texture2d<float> depth, texture2d<half> motion,
                       texture2d<float> neighbors, constant SceneBlur& c) {
    const uint2 id = uint2(position);
    const half4 center = color.read(id);
    const float2 place = (float2(id) + 0.5) / c.m_extent;
    const float2 pixel = place * c.m_motionExtent;
    const float noise = fract(52.9829189 * fract(dot(float2(id), float2(0.06711056, 0.00583715)))) - 0.5;
    // The noise also hides the edges of the tiles.
    const float2 tile = (pixel + noise * 0.5 * float(c.m_tileSize)) / float(c.m_tileSize);
    const float3 neighbor = neighbors.read(uint2(clamp(tile, 0.0, float2(neighbors.get_width(), neighbors.get_height()) - 1.0))).xyz;
    if (IsStill(neighbor)) {
        return center;
    }
    // A short way needs fewer samples: they are about a pixel apart.
    const Blurred blurred = {color, depth, motion, center, place, pixel, neighbor.xy, noise};
    const float size = length(neighbor.xy);
    if (kIsAlike || IsAlike(neighbor)) {
        return size <= 4.0 ? GetBlur<7, true>(blurred, c) : GetBlur<15, true>(blurred, c);
    }
    return size <= 2.0 ? GetBlur<5, false>(blurred, c) : size <= 4.0 ? GetBlur<9, false>(blurred, c) : GetBlur<15, false>(blurred, c);
}

fragment half4 sceneBlurAlike(Corner in [[stage_in]], texture2d<half> color [[texture(0)]], texture2d<float> depth [[texture(1)]],
                              texture2d<half> motion [[texture(2)]], texture2d<float> neighbors [[texture(3)]],
                              constant SceneBlur& c [[buffer(0)]]) {
    return BlurPixel<true>(in.m_position.xy, color, depth, motion, neighbors, c);
}

fragment half4 sceneBlurMixed(Corner in [[stage_in]], texture2d<half> color [[texture(0)]], texture2d<float> depth [[texture(1)]],
                              texture2d<half> motion [[texture(2)]], texture2d<float> neighbors [[texture(3)]],
                              constant SceneBlur& c [[buffer(0)]]) {
    return BlurPixel<false>(in.m_position.xy, color, depth, motion, neighbors, c);
}

// ── Light in the air ─────────────────────────────────────────────────────────────────────────────────────────────────

/** Colours are stored as the screen takes them; light adds up in linear values. */
static float3 ToLight(float3 color) {
    return pow(max(color, 0.0), 2.2);
}

static float3 ToColor(float3 light) {
    return pow(max(light, 0.0), 1.0 / 2.2);
}

static half3 ToLight(half3 color) {
    return pow(max(color, 0.0h), 2.2h);
}

static half3 ToColor(half3 light) {
    return pow(max(light, 0.0h), 1.0h / 2.2h);
}

/**
 * With native HDR the court has floating point numbers. The console cuts each colour to 0 to 1 before it blends; what the
 * shaders of the game write without that is put right here, before it spreads: no number, less than black, far too much. A
 * colour of 8 bits stays as it is.
 */
float4 libertyLimitLight(float4 color) {
    constexpr float kBrightest = 4.0;    // as the game stores it; 21 times white
    const bool4 isNumber = (as_type<uint4>(color) & 0x7FFFFFFFu) <= 0x7F800000u;    // isnan is lost in fast math
    color = select(float4(0.0), color, isNumber);
    return float4(clamp(color.rgb, 0.0, kBrightest), saturate(color.a));
}

static float GetNoise(float2 pixel, float phase) {
    return fract(52.9829189 * fract(dot(pixel + 5.588238 * phase, float2(0.06711056, 0.00583715))));
}

static float GetHash(float3 cell) {
    cell = fract(cell * 0.1031);
    cell += dot(cell, cell.zyx + 31.32);
    return fract((cell.x + cell.y) * cell.z);
}

/** Dust that drifts slowly, 0 to 1. */
static float GetDust(float3 place, float time) {
    place = place * 2.3 + float3(0.11, -0.07, 0.05) * time;
    const float3 cell = floor(place);
    const float3 part = smoothstep(0.0, 1.0, place - cell);
    float sides[2];
    for (int i = 0; i < 2; ++i) {
        const float3 corner = cell + float3(0.0, 0.0, float(i));
        sides[i] = mix(mix(GetHash(corner), GetHash(corner + float3(1.0, 0.0, 0.0)), part.x),
                       mix(GetHash(corner + float3(0.0, 1.0, 0.0)), GetHash(corner + float3(1.0, 1.0, 0.0)), part.x), part.y);
    }
    return mix(sides[0], sides[1], part.z);
}

/** Leaves the part of the ray where value + t * change is below zero. */
static float2 Clip(float2 range, float value, float change) {
    if (abs(change) < 1.0e-6) {
        return value > 0.0 ? float2(0.0, -1.0) : range;
    }
    const float t = -value / change;
    return change > 0.0 ? float2(range.x, min(range.y, t)) : float2(max(range.x, t), range.y);
}

/** The light that the part of the ray in this range gets from a beam. */
static float GetShaft(constant SceneShaft& shaft, float3 camera, float3 ray, float2 range, float dust) {
    const float3 start = camera - shaft.m_position.xyz;
    const float3 from = {dot(start, shaft.m_right.xyz), dot(start, shaft.m_up.xyz), dot(start, shaft.m_axis.xyz)};
    const float3 way = {dot(ray, shaft.m_right.xyz), dot(ray, shaft.m_up.xyz), dot(ray, shaft.m_axis.xyz)};
    const float size = shaft.m_position.w;
    const float2 slope = (shaft.m_sizes.zw - shaft.m_sizes.xy) / size;
    range = Clip(range, -from.z, -way.z);
    range = Clip(range, from.z - size, way.z);
    for (int i = -1; i <= 1; i += 2) {
        const float side = float(i);
        range = Clip(range, side * from.x - shaft.m_sizes.x - slope.x * from.z, side * way.x - slope.x * way.z);
        range = Clip(range, side * from.y - shaft.m_sizes.y - slope.y * from.z, side * way.y - slope.y * way.z);
    }
    if (range.y <= range.x) {
        return 0.0;
    }
    const float3 place = from + way * (range.x + range.y) * 0.5;
    const float2 side = abs(place.xy) / max(shaft.m_sizes.xy + slope * place.z, 1.0e-3);
    const float2 edges = 1.0 - smoothstep(0.55, 1.0, side);
    const float mask = mix(1.0 - smoothstep(0.35, 1.0, length(side)), edges.x * edges.y, shaft.m_color.w);
    const float light = mask * pow(saturate(1.0 - place.z / size), shaft.m_axis.w);
    return light * (1.0 + shaft.m_dust.x * 2.0 * (dust - 0.5)) * (range.y - range.x);
}

/** The light around a lamp in front of what the pixel shows. gain: for the middle, which is the lamp itself. */
static float GetGlow(constant SceneGlow& glow, float3 camera, float3 ray, float distance, float gain) {
    // The place on the tube that is nearest to the ray.
    const float3 tube = glow.m_b.xyz - glow.m_a.xyz;
    const float3 start = camera - glow.m_a.xyz;
    const float along = dot(tube, ray);
    const float square = dot(tube, tube);
    const float divisor = square - along * along;
    const float part = divisor > 1.0e-5 ? saturate((dot(tube, start) - along * dot(start, ray)) / divisor) : 0.0;
    const float3 lamp = glow.m_a.xyz + tube * part - camera;
    const float t = dot(lamp, ray);
    const float size = glow.m_a.w;
    const float away = length_squared(lamp - ray * t) / (size * size);
    if (away >= 1.0 || t < -size) {
        return 0.0;
    }
    const float window = (1.0 - away) * (1.0 - away);
    const float core = size * sqrt(away + 0.01);
    const float seen = (atan((distance - t) / core) + atan(t / core)) / M_PI_F;
    return window * window * saturate(seen) / (1.0 + away * 12.0) * (1.0 + gain * exp(-away * 24.0));
}

/** 1 for a place that is a part of a lamp, 0 for one that is not near. */
static float GetLampPart(constant SceneGlow& glow, float3 place) {
    const float3 tube = glow.m_b.xyz - glow.m_a.xyz;
    const float part = saturate(dot(place - glow.m_a.xyz, tube) / max(dot(tube, tube), 1.0e-5));
    return exp(-8.0 * length_squared(place - glow.m_a.xyz - tube * part) / (glow.m_a.w * glow.m_a.w));
}

// The air in front of the camera is a grid of voxels that get longer with the distance (Wronski 2014, "Volumetric Fog").
constexpr constant float kAirEnd = 60.0;        // meters
constexpr constant float kAirGrowth = 4.0;

/** Where the slice begins. part: 0 at the camera, 1 at the end. */
static float ToAirDistance(float part) {
    return kAirEnd * (exp(kAirGrowth * part) - 1.0) / (exp(kAirGrowth) - 1.0);
}

static float ToAirPart(float distance) {
    return log(1.0 + distance / kAirEnd * (exp(kAirGrowth) - 1.0)) / kAirGrowth;
}

static float3 GetWay(constant SceneAir& c, float2 place, float z) {
    const float4 world = c.m_toWorld * float4((place * 2.0 - 1.0) * float2(1.0, -1.0) - c.m_halfPixel, z, 1.0);
    return world.xyz / world.w - c.m_camera.xyz;
}

/** The part of the ray that is in a beam, as GetShaft has it. */
static float2 GetShaftRange(constant SceneShaft& shaft, float3 from, float3 way) {
    const float size = shaft.m_position.w;
    const float2 slope = (shaft.m_sizes.zw - shaft.m_sizes.xy) / size;
    float2 range = Clip(float2(0.0, 1.0e4), -from.z, -way.z);
    range = Clip(range, from.z - size, way.z);
    for (int i = -1; i <= 1; i += 2) {
        const float side = float(i);
        range = Clip(range, side * from.x - shaft.m_sizes.x - slope.x * from.z, side * way.x - slope.x * way.z);
        range = Clip(range, side * from.y - shaft.m_sizes.y - slope.y * from.z, side * way.y - slope.y * way.z);
    }
    return range;
}

/**
 * For each voxel: the light that comes from it and from those in front of it, and how much of the light behind it is left.
 * A column of voxels at once, because a beam is where it is for all of them.
 */
kernel void sceneAirSum(texture3d<float, access::write> sums [[texture(0)]], constant SceneAir& c [[buffer(0)]],
                        uint2 id [[thread_position_in_grid]]) {
    const float3 size = {float(sums.get_width()), float(sums.get_height()), float(sums.get_depth())};
    if (any(float2(id) >= size.xy)) {
        return;
    }
    const float3 ray = normalize(GetWay(c, (float2(id) + 0.5) / size.xy, 0.5));
    float2 inside[kMaxShafts];
    for (int i = 0; i < c.m_shaftCount; ++i) {
        constant SceneShaft& shaft = c.m_shafts[i];
        const float3 start = c.m_camera.xyz - shaft.m_position.xyz;
        inside[i] = GetShaftRange(shaft, {dot(start, shaft.m_right.xyz), dot(start, shaft.m_up.xyz), dot(start, shaft.m_axis.xyz)},
                                  {dot(ray, shaft.m_right.xyz), dot(ray, shaft.m_up.xyz), dot(ray, shaft.m_axis.xyz)});
    }
    float4 sum = {0.0, 0.0, 0.0, 1.0};
    float begin = 0.0;
    for (uint slice = 0; slice < sums.get_depth(); ++slice) {
        const float2 range = {begin, ToAirDistance(float(slice + 1) / size.z)};
        begin = range.y;
        const float3 place = c.m_camera.xyz + ray * (range.x + range.y) * 0.5;
        const float dust = GetDust(place, c.m_time);
        const float drift = GetDust(place * 0.25, c.m_time * 0.6);
        const float density = c.m_fog.w * exp(-max(place.y, 0.0) / c.m_fogHeight) * (0.5 + drift) *
            smoothstep(0.0, 1.0, (range.y - c.m_fogStart) / max(range.y - range.x, 1.0));
        const float left = exp(-density * (range.y - range.x));
        float3 light = 0.0;
        if (left < 1.0) {
            light = c.m_fog.rgb;
            for (int i = 0; i < c.m_glowCount; ++i) {
                constant SceneGlow& glow = c.m_glows[i];
                const float3 tube = glow.m_b.xyz - glow.m_a.xyz;
                const float part = saturate(dot(place - glow.m_a.xyz, tube) / max(dot(tube, tube), 1.0e-5));
                const float away = length_squared(place - glow.m_a.xyz - tube * part) / (glow.m_a.w * glow.m_a.w);
                light += glow.m_color.rgb / (1.0 + away * 4.0);
            }
            light *= 1.0 - left;
        }
        for (int i = 0; i < c.m_shaftCount; ++i) {
            if (min(range.y, inside[i].y) > max(range.x, inside[i].x)) {
                light += c.m_shafts[i].m_color.rgb * GetShaft(c.m_shafts[i], c.m_camera.xyz, ray, range, dust);
            }
        }
        sum = float4(sum.rgb + light * sum.a, sum.a * left);
        sums.write(sum, uint3(id, slice));
    }
}

/** How much light comes from the air, and how much of what is behind it is left. */
kernel void sceneAir(texture2d<float> depth [[texture(0)]], texture3d<float> sums [[texture(1)]],
                     texture2d<float, access::write> result [[texture(2)]], texture2d<float> color [[texture(3)]],
                     constant SceneAir& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (id.x >= result.get_width() || id.y >= result.get_height()) {
        return;
    }
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    const uint2 pixel = min(id * 2, uint2(c.m_extent) - 1);
    const float2 place = (float2(pixel) + 0.5) / c.m_extent;
    const float3 way = GetWay(c, place, min(depth.read(pixel).r, 0.99999));
    const float distance = min(length(way), kAirEnd);

    // A sum belongs to the end of its voxel.
    const float slices = float(sums.get_depth());
    const float part = ToAirPart(distance);
    float4 air = sums.sample(linear, float3(place, part - 0.5 / slices));
    air = mix(float4(0.0, 0.0, 0.0, 1.0), air, saturate(part * slices));
    // The lamps are smaller than the voxels. Most rays go past nearly all of them, which the ball around a lamp shows.
    const float3 ray = normalize(way);
    for (int i = 0; i < c.m_glowCount; ++i) {
        constant SceneGlow& glow = c.m_glows[i];
        const float3 middle = (glow.m_a.xyz + glow.m_b.xyz) * 0.5 - c.m_camera.xyz;
        const float along = dot(middle, ray);
        if (length_squared(middle - ray * along) < glow.m_b.w) {
            air.rgb += glow.m_color.rgb * GetGlow(glow, c.m_camera.xyz, ray, distance, c.m_lampGain);
        }
    }
    if (c.m_lampGain > 0.0) {
        // What is painted white there is the lamp; the textures of the game end at white.
        const float3 surface = ToLight(libertyLimitLight(color.read(pixel)).rgb);
        const float brightness = max3(surface.r, surface.g, surface.b);
        if (brightness > 0.3) {
            float lamp = 0.0;
            for (int i = 0; i < c.m_glowCount; ++i) {
                lamp = max(lamp, GetLampPart(c.m_glows[i], c.m_camera.xyz + way));
            }
            air.rgb += surface * lamp * c.m_lampGain * smoothstep(0.3, 0.9, brightness);
        }
    }
    result.write(air, id);
}

/** Puts the occlusion and the light of the air, which have half the size, on the scene. */
fragment half4 sceneCompose(Corner in [[stage_in]], texture2d<float> color [[texture(0)]], texture2d<float> depth [[texture(1)]],
                            texture2d<half> occlusion [[texture(2)]], texture2d<half> air [[texture(3)]],
                            texture2d<float> velocity [[texture(4)]],
                            constant SceneCompose& c [[buffer(0)]]) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    const uint2 id = uint2(in.m_position.xy);
    const uint2 size = uint2(depth.get_width(), depth.get_height());
    const float distance = GetDistance(depth.read(id).r, c.m_depthScale, c.m_depthOffset);
    const uint2 halfSize = (size + 1) / 2;
    const uint2 base = id / 2;
    // Four neighbours have the four directions of the occlusion's noise, so all of them count nearly the same.
    float4 others;
    for (uint i = 0; i < 4; ++i) {
        const uint2 other = min(base + uint2(i & 1, i >> 1), halfSize - 1);
        others[i] = depth.read(min(other * 2, size - 1)).r;
    }
    const float4 distances = c.m_depthOffset / max(c.m_depthScale - others, 1.0e-6);
    const half4 part = half4(exp(-abs(distances - distance) / (0.02 * distance + 0.005)));
    const half2 near = 1.0h - 0.25h * half2(id & 1);
    const half2 far = 1.0h - 0.25h * abs(2.0h - half2(id & 1));
    half open;
    half4 light;
    if (min3(min(part.x, part.y), part.z, part.w) > 0.9h) {
        // One surface: the sampler takes the same mean of the four.
        const float2 place = (float2(base) + 0.5 + float2(far / (near + far))) / float2(halfSize);
        open = occlusion.sample(linear, place).r;
        light = air.sample(linear, place);
    } else {
        const half4 weights = part * half4(near.x * near.y, far.x * near.y, near.x * far.y, far.x * far.y) + 1.0e-3h;
        open = 0.0h;
        light = 0.0h;
        for (uint i = 0; i < 4; ++i) {
            const uint2 other = min(base + uint2(i & 1, i >> 1), halfSize - 1);
            open += occlusion.read(other).r * weights[i];
            light += air.read(other) * weights[i];
        }
        const half sum = dot(weights, 1.0h);
        open /= sum;
        light /= sum;
    }
    const half4 source = half4(libertyLimitLight(color.read(id)));
    half3 surface = ToLight(source.rgb);
    if (c.m_ballLimit > 0.0) {
        // The game lights it up to 5 times white, which the console cuts. It must not shine like a lamp.
        const float moving = velocity.read(id).z;
        const float ownDistance = GetDistance(1.0 + moving, c.m_depthScale, c.m_depthOffset);
        if (moving < 0.0 && abs(ownDistance - distance) < 0.05 + distance * 0.02) {
            surface *= min(half(c.m_ballLimit) / max(max3(surface.r, surface.g, surface.b), 1.0e-4h), 1.0h);
        }
    }
    if (c.m_hasOcclusion != 0) {
        // Light that bounces between bright surfaces (Jimenez et al. 2016).
        const half seen = saturate(open);
        const half3 bright = min(surface, 1.0h);
        const half3 a = 2.0404h * bright - 0.3324h;
        const half3 b = -4.7951h * bright + 0.6417h;
        const half3 d = 2.7552h * bright + 0.6903h;
        surface *= max(half3(seen), ((seen * a + b) * seen + d) * seen);
    }
    if (c.m_hasAir != 0) {
        surface = surface * light.a + light.rgb;
    }
    return half4(ToColor(surface), source.a);
}

// ── Reflections ──────────────────────────────────────────────────────────────────────────────────────────────────────

/** One side of the surroundings: the colours and how far away they are. */
kernel void sceneKeepFace(texture2d<float> color [[texture(0)]], depth2d<float> depth [[texture(1)]],
                          texture2d_array<float, access::write> faces [[texture(2)]],
                          constant SceneKeepFace& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (id.x >= faces.get_width() || id.y >= faces.get_height()) {
        return;
    }
    const float2 place = (float2(id) + 0.5) / float2(faces.get_width(), faces.get_height());
    const uint2 pixel = min(uint2(place * c.m_extent), uint2(c.m_extent) - 1);
    const float distance = GetDistance(depth.read(pixel), c.m_depthScale, c.m_depthOffset);
    const float2 side = place * 2.0 - 1.0;    // the angle of view is a right one
    faces.write(float4(color.read(pixel).rgb, distance * length(float3(side, 1.0))), id, uint(c.m_face));
}

/** What is far from the floor or the table is less sharp in it. */
kernel void sceneReflectionBlur(texture2d<float> source [[texture(0)]], texture2d<float> sizes [[texture(1)]],
                                texture2d<float, access::write> result [[texture(2)]],
                                constant SceneReflectionBlur& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (id.x >= result.get_width() || id.y >= result.get_height()) {
        return;
    }
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    constexpr int kTaps = 12;
    const float2 place = (float2(id) + 0.5) / c.m_extent;
    const float size = sizes.read(id).r;
    float4 total = source.read(id);
    if (size > 0.5) {
        const float angle = GetNoise(float2(id), c.m_phase) * 2.0 * M_PI_F;
        for (int i = 0; i < kTaps; ++i) {
            const float turn = angle + float(i) * 2.3999632;
            const float2 offset = float2(cos(turn), sin(turn)) * sqrt((float(i) + 0.5) / float(kTaps)) * size;
            total += source.sample(linear, place + offset / c.m_extent);
        }
        total /= float(kTaps + 1);
    }
    result.write(total, id);
}

// ── The end ──────────────────────────────────────────────────────────────────────────────────────────────────────────

static float GetLuminance(float3 light) {
    return dot(light, float3(0.2126, 0.7152, 0.0722));
}

/** How bright the picture is made: 1 for one of a usual brightness. The eye follows a change slowly. */
kernel void sceneExposure(texture2d<float> color [[texture(0)]], texture2d<float, access::read> last [[texture(1)]],
                          texture2d<float, access::write> next [[texture(2)]],
                          constant SceneExposure& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
    if (any(id != 0)) {
        return;
    }
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    constexpr int2 kSamples = {40, 24};
    constexpr float kUsual = 0.055;
    float sum = 0.0;
    float weights = 0.0;
    for (int y = 0; y < kSamples.y; ++y) {
        for (int x = 0; x < kSamples.x; ++x) {
            const float2 place = (float2(x, y) + 0.5) / float2(kSamples);
            const float2 side = place * 2.0 - 1.0;
            const float weight = 1.0 - 0.35 * dot(side, side);    // the middle counts more
            sum += log2(GetLuminance(ToLight(color.sample(linear, place).rgb)) + 0.002) * weight;
            weights += weight;
        }
    }
    // The square root: a dark court gets brighter, but stays darker than the others.
    const float wanted = clamp(sqrt(kUsual / exp2(sum / weights)), 0.6, 3.0);
    next.write(float4(c.m_isReset != 0 ? wanted : mix(last.read(uint2(0)).r, wanted, c.m_speed)), uint2(0));
}

/** The light stays as it is up to the middle tones; very bright light gets nearer and nearer to white. */
static half3 ToFilm(half3 light) {
    constexpr half kStart = 0.6h;
    constexpr half kRoom = 1.0h - kStart;
    constexpr half kWhite = 0.55h;    // the smaller, the brighter
    const half3 over = max(light - kStart, 0.0h);
    return min(light, kStart) + kRoom * over / (over + kRoom * kWhite);
}

/** ToFilm for a screen with more than white: the same up to the middle tones, but it ends at the headroom. */
static half4 GetShoulder(half4 light, half headroom) {
    constexpr half kStart = 0.6h;
    const half room = headroom - kStart;
    const half white = 0.4h - 0.141935h / headroom;    // what 1 becomes, above kStart
    const half width = 0.4h / white - 0.4h / room;     // as kWhite of ToFilm for a headroom of 1
    const half4 over = max(light - kStart, 0.0h);
    return min(light, kStart) + room * over / (over + room * width);
}

/** Partly each colour for itself, as film does it, and partly all together, which keeps the hue. */
static half3 ToHeadroom(half3 light, half headroom) {
    const half most = max3(light.r, light.g, light.b);
    const half4 single = GetShoulder(half4(light, most), headroom);
    const half3 kept = light * (single.w / max(most, 1.0e-4h));
    return mix(single.rgb, kept, 0.6h * saturate(headroom - 1.0h));
}

/**
 * Chromatic aberration: a lens makes the picture of each colour a little larger or smaller, red the largest and blue the
 * smallest. Here the way from red to blue. It grows with the third power of the distance from the middle, so the game
 * itself stays sharp, and it is the same in the corners of every shape of the picture.
 */
static float2 GetFringe(float2 place, float2 extent, float strength) {
    const float2 side = place - 0.5;
    const float2 way = side * extent;
    return side * strength * 4.0 * dot(way, way) / dot(extent, extent);
}

/**
 * The colours between red and blue along the fringe, so an edge gets a soft spectrum and not three copies. Green is in the
 * middle: what the eye takes for the place of a thing does not move. The three weights of a tap add up to 1.
 */
static half3 SampleFringe(texture2d<half> picture, sampler linear, float2 place, float2 fringe, float pixels) {
    const int taps = clamp(int(ceil(pixels * 0.5)), 3, 12);
    half3 sum = 0.0h;
    half3 weights = 0.0h;
    for (int i = 0; i < taps; ++i) {
        const float t = (float(i) + 0.5) / float(taps);
        const half middle = half(2.0 * t - 1.0);
        const half3 weight = {saturate(-middle), 1.0h - abs(middle), saturate(middle)};
        const half3 color = picture.sample(linear, place + fringe * (t - 0.5)).rgb;
        sum += color * color * weight;    // nearly ToLight, and much cheaper
        weights += weight;
    }
    return sqrt(sum / weights);
}

/** Everything that the lens and the film do to the finished court. */
fragment half4 sceneFinish(Corner in [[stage_in]], constant SceneFinish& c [[buffer(0)]],
                           texture2d<half> picture [[texture(0)]], texture2d<half> bloom [[texture(1)]],
                           texture2d<float> exposure [[texture(2)]], texture2d<half> coarseBloom [[texture(3)]]) {
    constexpr sampler linear(filter::linear, address::clamp_to_edge);
    const float2 place = in.m_place;
    half3 color;
    const float noise = GetNoise(in.m_position.xy, c.m_noise);
    const float2 extent = float2(picture.get_width(), picture.get_height());
    const float2 fringe = GetFringe(place, extent, c.m_fringe);
    const float fringePixels = length(fringe * extent);
    constexpr float kLeastPixels = 0.25;    // less cannot be seen, and a tap between pixels would only blur
    if (c.m_radialBlur > 0.0) {
        constexpr int kTaps = 12;
        const float2 side = place - 0.5;
        const float2 way = side * c.m_radialBlur * smoothstep(0.02, 0.5, dot(side, side) * 2.0);
        half3 sum = 0.0h;
        for (int i = 0; i < kTaps; ++i) {
            const float2 tap = place - way * (float(i) + noise) / float(kTaps);
            half3 one = picture.sample(linear, tap).rgb;
            if (fringePixels > kLeastPixels) {
                // The blur makes the colours in between; these are the middles of red and blue in SampleFringe.
                one.r = picture.sample(linear, tap - fringe / 3.0).r;
                one.b = picture.sample(linear, tap + fringe / 3.0).b;
            }
            sum += one;
        }
        color = sum / half(kTaps);
    } else if (fringePixels > kLeastPixels) {
        color = SampleFringe(picture, linear, place, fringe, fringePixels);
    } else {
        color = picture.read(uint2(in.m_position.xy)).rgb;
    }
    if (c.m_bloom > 0.0) {
        const float2 step = 0.5 / float2(coarseBloom.get_width(), coarseBloom.get_height());
        const half3 coarse = (coarseBloom.sample(linear, place + step).rgb + coarseBloom.sample(linear, place - step).rgb +
                              coarseBloom.sample(linear, place + float2(step.x, -step.y)).rgb +
                              coarseBloom.sample(linear, place + float2(-step.x, step.y)).rgb) * 0.25h;
        const half3 wing = 0.5h * (bloom.sample(linear, place).rgb + coarse);    // kCoarseMix of DrawBloom
        color = mix(color, wing, half(c.m_bloom));
    }

    half3 light = ToLight(color * half3(c.m_colorCorrect.rgb) + half3(c.m_constAdd.rgb)) * half(exposure.read(uint2(0)).r);
    // Contrast around a middle grey, as film has it: in stops, so the hue stays.
    constexpr half kGray = 0.18h;
    constexpr half3 kLuminance = {0.2126h, 0.7152h, 0.0722h};
    const half brightness = max(dot(light, kLuminance), 1.0e-5h);
    const half headroom = half(c.m_headroom);
    const bool isHdr = headroom > 0.0h;
    // It would make light that is brighter than white far too bright.
    const half contrast = half(c.m_colorCorrect.w - 1.0) * (isHdr ? 1.0h - smoothstep(1.0h, 4.0h, brightness) : 1.0h);
    light *= pow(brightness / kGray, contrast);
    light = isHdr ? ToHeadroom(light, headroom) : ToFilm(light);
    const half gray = dot(light, kLuminance);
    light = max(mix(half3(gray), light, half(c.m_constAdd.w)), 0.0h);
    if (c.m_sepia > 0.0) {
        const half3 tone = half3(1.6h, 0.88h, 0.33h);
        light = mix(light, mix(gray * tone, half3(gray), gray * gray), half(c.m_sepia));
    }
    const half3 shown = isHdr ? max(ToColor(min(light, headroom)) + half((noise - 0.5) / 1023.0), 0.0h)
                              : saturate(ToColor(light)) + half((noise - 0.5) / 255.0);
    half4 result;
    for (int i = 0; i < 4; ++i) {
        result[i] = c.m_channels[i] < 0 ? 0.0h : c.m_channels[i] == 3 ? 1.0h : shown[c.m_channels[i]];
    }
    return result;
}

// ── The trail of a strong shot ───────────────────────────────────────────────────────────────────────────────────────

/** From the vertex shader of pong_trail. */
struct TrailCorner {
    float4 m_position [[position]];
    float4 m_normal [[user(TEXCOORD2)]];
    float4 m_place [[user(TEXCOORD5)]];
    float4 m_color [[user(COLOR0)]];
};

/** Bends the picture behind it, each colour a bit more than the last one, and is added to it. */
fragment float4 sceneTrail(TrailCorner in [[stage_in]], constant SceneTrail& c [[buffer(9)]],
                           texture2d<float> picture [[texture(0)]]) {
    constexpr sampler linear(filter::linear, address::mirrored_repeat);
    constexpr int kTaps = 9;
    const float2 place = in.m_position.xy / c.m_extent;
    const float2 normal = in.m_normal.xy / max(length(in.m_normal.xyz), 1.0e-4);
    const float side = saturate(1.0 - abs(in.m_place.x * 2.0 - 1.0));    // weaker at both edges
    const float strength = c.m_strength * in.m_color.a * smoothstep(0.0, 0.6, side);
    const float2 way = normal * float2(c.m_extent.y / c.m_extent.x, -1.0) * strength;
    const float noise = GetNoise(in.m_position.xy, 0.0);
    float3 sum = 0.0;
    float3 weights = 0.0;
    for (int i = 0; i < kTaps; ++i) {
        const float part = (float(i) + noise) / float(kTaps);
        const float3 weight = saturate(1.0 - abs(part - float3(0.15, 0.5, 0.85)) * 2.8);
        sum += picture.sample(linear, place + way * (0.75 + 0.5 * part)).rgb * weight;
        weights += weight;
    }
    float3 light = sum / weights * in.m_color.rgb * 2.0;
    if (c.m_headroom > 0.0) {
        // Together with what is behind it not more than the screen can show; a target of 8 bits ends by itself.
        light = min(light, max(ToColor(float3(c.m_headroom)) - picture.sample(linear, place).rgb, 0.0));
    }
    return float4(light, in.m_color.a);
}
