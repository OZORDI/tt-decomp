// liberty_shadows.metal — soft shadows with a penumbra of changing width, from LibertyRecomp
//
// Copyright (C) the authors of LibertyRecomp. This file is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License, version 3, as published by the Free Software Foundation. It comes without any
// warranty. See <https://www.gnu.org/licenses/>.
//
// UNLIKE THE REST OF THIS PROJECT, THIS FILE IS NOT UNDER CC0. It is a changed copy of the soft shadows (PCSS) in
// glue/rexglue-sdk-main/src/graphics/gta4_metal/shaders/sun_lighting.metal of LibertyRecomp, taken in December 2026. There the
// light is the sun and its map is warped; here it is a lamp with a perspective map, so the penumbra also depends on the
// distance of the lamp. soft_shadows.py puts this text into those shaders of the game that draw players.

// The constants are described in src/platform/apple/soft_shadows.hpp.
struct SoftShadowLamp {
    float m_depthScale, m_depthOffset;
    float m_mapWidth, m_mapHeight;
};

struct SoftShadowPlane {
    float3x3 m_toScreen;
    float3x3 m_toPlane;
    float4   m_lampHeights;
};

struct SoftShadowConstants {
    SoftShadowLamp  m_lamps[2];
    float           m_lampRadius;
    float           m_largestRadius;
    uint            m_planeMode;
    uint            m_planeLamp;
    SoftShadowPlane m_plane;
    float2          m_targetSize;
};
constant uint kPlaneCasters = 1, kPlaneBlur = 2;

/** Where the surface is in the map, and how its depth changes there. */
struct SoftShadowPlace {
    float3 m_place;        // of the texture, and the depth
    float2 m_gradient;     // of the depth, along both directions of the texture
};

inline SoftShadowPlace GetSoftShadowPlace(float4 coordinates) {
    SoftShadowPlace result;
    const float3 projected = coordinates.xyz / max(coordinates.w, 1.0e-5f);
    result.m_place = float3(projected.xy * float2(0.5f, -0.5f) + 0.5f, projected.z);
    const float3 dx = dfdx(result.m_place);
    const float3 dy = dfdy(result.m_place);
    const float determinant = dx.x * dy.y - dx.y * dy.x;
    result.m_gradient = abs(determinant) > 1.0e-12f
        ? float2(dx.z * dy.y - dy.z * dx.y, dy.z * dx.x - dx.z * dy.x) / determinant : float2(0.0f);
    return result;
}

inline float GetInterleavedGradientNoise(float2 pixel) {
    return fract(52.9829189f * fract(dot(pixel, float2(0.06711056f, 0.00583715f))));
}

inline float2 GetTurned(float2 direction, float2 turn) {
    return float2(direction.x * turn.x - direction.y * turn.y, direction.x * turn.y + direction.y * turn.x);
}

// Vogel spiral: radius sqrt((i + 0.5) / n), angle advancing by the golden
// angle. The direction is advanced by a fixed rotation instead of per-tap trig.
// It is taken in three rounds of every third point, each of which covers the whole
// disk: where the first round finds only light or only shadow, the others are left out.
constant uint kRounds = 3;
constant float2 kGoldenTurn = float2(-0.73736888f, 0.67549029f);
constant float2 kRoundTurn = float2(0.60843903f, 0.79360062f);    // three times the golden angle

inline float2 GetNextVogelPoint(thread float2& direction, uint i, uint n) {
    const float2 point = sqrt((float(i) + 0.5f) / float(n)) * direction;
    direction = GetTurned(direction, kRoundTurn);
    return point;
}

struct SoftShadowFrame {
    float2 m_texel;        // place of the surface in texels, 0 in the middle of the first one
    float  m_depth;        // of the surface, with the bias
    float2 m_gradient;     // of the depth, for a texel
    float  m_limit;        // largest correction along the plane of the surface
    float2 m_inverseSize;
};

// Per-texel plane references for the 2x2 gather footprint whose (i0, j0)
// texel is base; Metal gather order x = (i0, j1), y = (i1, j1), z = (i1, j0), w = (i0, j0).
inline float4 GetPlaneDepths(float2 base, thread const SoftShadowFrame& f) {
    const float4 dx = float4(0.0f, 1.0f, 1.0f, 0.0f) + (base.x - f.m_texel.x);
    const float4 dy = float4(1.0f, 1.0f, 0.0f, 0.0f) + (base.y - f.m_texel.y);
    return f.m_depth + clamp(dx * f.m_gradient.x + dy * f.m_gradient.y, -f.m_limit, f.m_limit);
}

// Exact bilinear shadow at an arbitrary texel position: four separate
// plane-corrected comparisons, interpolated afterwards.
inline float GetSoftShadowTap(texture2d<float> map, float2 position, thread const SoftShadowFrame& f) {
    constexpr sampler point_sampler(coord::normalized, filter::nearest, address::clamp_to_edge);
    const float2 base = floor(position);
    const float2 w = position - base;
    const float4 plane = GetPlaneDepths(base, f);
    const float4 stored = map.gather(point_sampler, (base + 1.0f) * f.m_inverseSize);
    const float4 weight = float4((1.0f - w.x) * w.y, w.x * w.y, w.x * (1.0f - w.y), (1.0f - w.x) * (1.0f - w.y));
    return dot(select(float4(0.0f), weight, stored <= plane), float4(1.0f));
}

/** The part of the lamp that is hidden. */
inline float GetSoftShadow(texture2d<float> map, SoftShadowPlace place, float bias, SoftShadowLamp light,
                           const device SoftShadowConstants& constants, float2 pixel) {
    constexpr sampler point_sampler(coord::normalized, filter::nearest, address::clamp_to_edge);
    constexpr uint kSearch = 18, kFilter = 24;
    if (light.m_depthOffset <= 0.0f) {
        return 0.0f;
    }
    const float2 size = float2(map.get_width(), map.get_height());
    SoftShadowFrame f;
    // The middle of a texel is a whole number on the console, and the game draws the map like that.
    f.m_texel = place.m_place.xy * size;
    f.m_depth = place.m_place.z + bias;
    f.m_gradient = place.m_gradient / size;
    f.m_limit = 4.0f * abs(bias);
    f.m_inverseSize = 1.0f / size;
    const float distance = light.m_depthOffset / max(light.m_depthScale - f.m_depth, 1.0e-6f);
    const float2 texelsPerMetre = float2(light.m_mapWidth, light.m_mapHeight) * size / distance;
    const float axis_texels = max(texelsPerMetre.x, texelsPerMetre.y);
    // Bounded footprints: at most 32 texels across the major axis.
    const float radius_cap = min(constants.m_largestRadius, 32.0f / axis_texels);
    const float slack = 1.5f / min(texelsPerMetre.x, texelsPerMetre.y);
    const float contact = GetSoftShadowTap(map, f.m_texel, f);
    // Both disks are rotated per pixel by noise, so that the few taps make no bands.
    const float angle = 6.2831853f * GetInterleavedGradientNoise(floor(pixel));
    const float2 rotation = float2(cos(angle), sin(angle));

    // Blocker search. A texel blocks only if it is nearer the lamp than the receiver plane at that texel AND lies inside
    // the lamp's cone from the receiver; outside the cone it cannot hide any part of the lamp.
    float gap_sum = 0.0f;
    float blockers = 0.0f;
    float2 start = rotation;
    for (uint round = 0; round < kRounds; ++round) {
        bool hasNearer = false;
        float2 direction = start;
        start = GetTurned(start, kGoldenTurn);
        for (uint i = round; i < kSearch; i += kRounds) {
            const float2 o = GetNextVogelPoint(direction, i, kSearch) * radius_cap;
            const float2 base = floor(f.m_texel + o * texelsPerMetre);
            const float4 plane = GetPlaneDepths(base, f);
            const float4 stored = map.gather(point_sampler, (base + 1.0f) * f.m_inverseSize);
            const float4 blocker = light.m_depthOffset / max(light.m_depthScale - stored, 1.0e-6f);
            const float4 radius = constants.m_lampRadius * max(distance - blocker, 0.0f) / max(blocker, 0.01f);
            const float4 hit = select(float4(0.0f), float4(1.0f), (stored <= plane) & (length(o) <= radius + slack));
            gap_sum += dot(radius, hit);
            blockers += dot(hit, float4(1.0f));
            hasNearer = hasNearer || any(stored <= plane);
        }
        if (round == 0 && !hasNearer && contact == 0.0f) {
            return 0.0f;
        }
    }
    // A sampled miss is not proof of full light, so keep the contact filter.
    if (blockers == 0.0f) {
        return contact;
    }

    // Penumbra from the mean blocker.
    const float radius_metres = min(gap_sum / blockers, radius_cap);
    const float t = smoothstep(1.0f, 2.0f, radius_metres * axis_texels);
    if (t <= 0.0f) {
        return contact;
    }
    // Uniform disk weights approximate a lamp that is equally bright all over. Phase distinct from the search: the
    // rotation turned by 45 degrees.
    start = float2(rotation.x - rotation.y, rotation.x + rotation.y) * 0.70710678f;
    float shadow = 0.0f;
    uint count = 0;
    for (uint round = 0; round < kRounds; ++round) {
        float2 direction = start;
        start = GetTurned(start, kGoldenTurn);
        for (uint i = round; i < kFilter; i += kRounds) {
            const float2 o = GetNextVogelPoint(direction, i, kFilter) * radius_metres;
            shadow += GetSoftShadowTap(map, f.m_texel + o * texelsPerMetre, f);
        }
        count += kFilter / kRounds;
        if (shadow <= 0.0f || shadow >= float(count)) {
            break;
        }
    }
    return mix(contact, shadow / float(count), t);
}

// The game compares 8 taps of a map with the depth of the surface and takes the mean. With soft shadows each tap is this
// number plus the part of the lamp that is hidden, and the comparison gives that part.
constant float kSoftShadowMark = 4096.0f;

inline float GetShadowTap(float tap, float softShadow) {
    return softShadow >= 0.0f ? kSoftShadowMark + softShadow : tap;
}

template <typename T>
inline T CompareShadowTaps(T depth, T taps) {
    return select(select(T(0.0f), T(1.0f), depth >= taps), taps - kSoftShadowMark, taps >= kSoftShadowMark);
}

// ── Shadows on the table and the floor ───────────────────────────────────────────────────────────────────────────────
//
// The game draws what casts the shadow flat on the plane, as the camera sees it, with one colour channel for each of three
// lamps. With soft shadows the channel also says how high above the plane the caster is: 2 - height / kHighestCaster. The
// largest number stays, so the lowest caster. Up to 1 it is a shadow without a height.

constant float kHighestCaster = 4.0f;

inline float2 GetPlanePlace(float2 place, float3x3 toPlane) {
    const float3 result = toPlane * float3(place.x * 2.0f - 1.0f, 1.0f - place.y * 2.0f, 1.0f);
    return result.xy / result.z;
}

inline float2 GetScreenPlace(float2 place, float3x3 toScreen) {
    const float3 result = toScreen * float3(place, 1.0f);
    return float2(result.x, -result.y) / result.z * 0.5f + 0.5f;
}

/** position: of the pixel. w is one part from the camera and one from the projection from the lamp. */
inline float3 GetCasterColor(float3 color, float4 position, float2 size, const device SoftShadowConstants& constants) {
    if (constants.m_planeMode != kPlaneCasters || color.x < 0.999f) {
        return color;
    }
    const float3x3 toScreen = constants.m_plane.m_toScreen;
    const float2 place = GetPlanePlace(position.xy / size, constants.m_plane.m_toPlane);
    const float distance = (toScreen * float3(place, 1.0f)).z;
    const float height = constants.m_plane.m_lampHeights[constants.m_planeLamp] - 1.0f / (position.w * distance);
    return float3(2.0f - clamp(height / kHighestCaster, 0.0f, 0.99f));
}

/** The parts of the three lamps that are hidden. */
inline float3 GetPlaneShadows(texture2d<float> map, float2 pixel, const device SoftShadowConstants& constants) {
    constexpr sampler point_sampler(coord::normalized, filter::nearest, address::clamp_to_edge);
    constexpr sampler linear_sampler(coord::normalized, filter::linear, address::clamp_to_edge);
    constexpr uint kSearch = 18, kFilter = 24;
    const float2 size = float2(map.get_width(), map.get_height());
    const float3x3 toScreen = constants.m_plane.m_toScreen;
    const float2 center = pixel / size;
    const float2 place = GetPlanePlace(center, constants.m_plane.m_toPlane);
    const float3 lampHeights = constants.m_plane.m_lampHeights.xyz;
    // The place of the surface for a step to the next texel, for the smallest penumbra that can be seen.
    const float slack = 1.5f * max(length(GetPlanePlace(center + float2(1.0f / size.x, 0.0f), constants.m_plane.m_toPlane) - place),
                                   length(GetPlanePlace(center + float2(0.0f, 1.0f / size.y), constants.m_plane.m_toPlane) - place));
    float3 contact = 0.0f;
    for (uint i = 0; i < 4; ++i) {
        const float2 o = float2(i & 1, i >> 1) - 0.5f;
        contact += min(map.sample(linear_sampler, center + o / size, level(0)).xyz, 1.0f) * 0.25f;
    }
    const float angle = 6.2831853f * GetInterleavedGradientNoise(floor(pixel));
    const float2 rotation = float2(cos(angle), sin(angle));
    float3 radius_sum = 0.0f;
    float3 blockers = 0.0f;
    float2 start = rotation;
    for (uint round = 0; round < kRounds; ++round) {
        float3 casters = 0.0f;
        float2 direction = start;
        start = GetTurned(start, kGoldenTurn);
        for (uint i = round; i < kSearch; i += kRounds) {
            const float2 o = GetNextVogelPoint(direction, i, kSearch) * constants.m_largestRadius;
            const float3 stored = map.sample(point_sampler, GetScreenPlace(place + o, toScreen), level(0)).xyz;
            const float3 height = (2.0f - stored) * kHighestCaster;
            const float3 radius = constants.m_lampRadius * height / max(lampHeights - height, 0.1f);
            const float3 hit = select(float3(0.0f), float3(1.0f), (stored > 1.0f) & (length(o) <= radius + slack));
            radius_sum += radius * hit;
            blockers += hit;
            casters = max(casters, stored);
        }
        if (round == 0 && all(max(casters, contact) <= 0.0f)) {
            return contact;
        }
    }
    float3 result = contact;
    for (uint lamp = 0; lamp < 3; ++lamp) {
        if (blockers[lamp] == 0.0f) {
            continue;
        }
        const float radius = min(radius_sum[lamp] / blockers[lamp], constants.m_largestRadius);
        const float t = smoothstep(0.5f, 1.5f, radius / slack);
        if (t <= 0.0f) {
            continue;
        }
        start = float2(rotation.x - rotation.y, rotation.x + rotation.y) * 0.70710678f;
        float shadow = 0.0f;
        uint count = 0;
        for (uint round = 0; round < kRounds; ++round) {
            float2 direction = start;
            start = GetTurned(start, kGoldenTurn);
            for (uint i = round; i < kFilter; i += kRounds) {
                const float2 o = GetNextVogelPoint(direction, i, kFilter) * radius;
                shadow += min(map.sample(linear_sampler, GetScreenPlace(place + o, toScreen), level(0))[lamp], 1.0f);
            }
            count += kFilter / kRounds;
            if (shadow <= 0.0f || shadow >= float(count)) {
                break;
            }
        }
        result[lamp] = mix(contact[lamp], shadow / float(count), t);
    }
    return result;
}
