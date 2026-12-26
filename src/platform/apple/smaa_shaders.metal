// smaa_shaders.metal — SMAA 1x: finds edges, measures their shape and mixes the pixels along them
//
// Copyright (C) 2013 Jorge Jimenez (jorge@iryoku.com)
// Copyright (C) 2013 Jose I. Echevarria (joseignacioechevarria@gmail.com)
// Copyright (C) 2013 Belen Masia (bmasia@unizar.es)
// Copyright (C) 2013 Fernando Navarro (fernandn@microsoft.com)
// Copyright (C) 2013 Diego Gutierrez (diegog@unizar.es)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// this software and associated documentation files (the "Software"), to deal in
// the Software without restriction, including without limitation the rights to
// use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
// of the Software, and to permit persons to whom the Software is furnished to
// do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software. As clarification, there
// is no requirement that the copyright notice and permission be included in
// binary distributions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
//
// Changed from SMAA.hlsl, which LibertyRecomp uses as well:
//     smaaEdges    compares all three colours, not the brightness, with one gather for each instead of single pixels; and an
//                  edge between a near and a far thing needs less difference in colour, so the edges of players, paddles
//                  and the net are found where they hardly differ from what is behind them
//     smaaWeights  only the one of the seven parts of the area table that SMAA 1x uses
//     smaaBlend    mixes light, as the original asks for, from 3 pixels instead of 8, and a lamp does not outshine the
//                  other pixels of its edge

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

struct Corner {
    float4 m_position [[position]];
    float2 m_place;
};

namespace {

constexpr sampler kLinear(filter::linear, address::clamp_to_edge);
constexpr sampler kNearest(filter::nearest, address::clamp_to_edge);

constant int kSearchSteps = 16;            // of 2 pixels
constant int kDiagonalSteps = 8;
constant float2 kAreaSize = {160.0, 80.0};
constant float2 kSearchSize = {66.0, 33.0};
constant float2 kPackedSearchSize = {64.0, 16.0};
constant float kCornerRounding = 0.25;

/** Differences above white count less: the film curve makes them small. */
half3 Compress(half3 color) {
    return min(color, 0.75h + 0.25h * color);
}

half4 Compress(half4 color) {
    return min(color, 0.75h + 0.25h * color);
}

half GetDifference(half3 a, half3 b) {
    const half3 difference = abs(a - b);
    return max3(difference.r, difference.g, difference.b);
}

half3 Read(texture2d<half> color, int2 place, int2 last) {
    return Compress(color.read(uint2(clamp(place, 0, last))).rgb);
}

/** Of the share of a colour that is brighter than white. */
half GetLimit(half3 color) {
    return 1.0h / max(max3(color.r, color.g, color.b), 1.0h);
}

float2 DecodePair(float2 edges) {
    edges.r *= abs(5.0 * edges.r - 5.0 * 0.75);
    return round(edges);
}

float4 DecodePair(float4 edges) {
    edges.rb *= abs(5.0 * edges.rb - 5.0 * 0.75);
    return round(edges);
}

template <bool kIsPair>
float2 SearchDiagonal(texture2d<float> edges, float2 place, float2 pixel, float2 way, thread float2& end) {
    float taken = -1.0;
    float isEdge = 1.0;
    place.x += kIsPair ? 0.25 * pixel.x : 0.0;
    while (taken < float(kDiagonalSteps - 1) && isEdge > 0.9) {
        place += pixel * way;
        taken += 1.0;
        end = edges.sample(kLinear, place, level(0.0)).rg;
        if (kIsPair) {
            end = DecodePair(end);
        }
        isEdge = dot(end, float2(0.5));
    }
    return {taken, isEdge};
}

float2 GetDiagonalArea(texture2d<float> areas, float2 distances, float2 crossing) {
    float2 place = (20.0 * crossing + distances + 0.5) / kAreaSize;
    place.x += 0.5;
    return areas.sample(kLinear, place, level(0.0)).rg;
}

float2 GetDiagonalWeights(texture2d<float> edges, texture2d<float> areas, float2 place, float2 pixel, float2 edge) {
    float2 weights = 0.0;
    float4 d = 0.0;
    float2 end = 0.0;
    if (edge.r > 0.0) {
        d.xz = SearchDiagonal<false>(edges, place, pixel, float2(-1.0, 1.0), end);
        d.x += float(end.y > 0.9);
    }
    d.yw = SearchDiagonal<false>(edges, place, pixel, float2(1.0, -1.0), end);
    if (d.x + d.y > 2.0) {
        const float4 places = float4(-d.x + 0.25, d.x, d.y, -d.y - 0.25) * pixel.xyxy + place.xyxy;
        float4 c;
        c.xy = edges.sample(kLinear, places.xy, level(0.0), int2(-1, 0)).rg;
        c.zw = edges.sample(kLinear, places.zw, level(0.0), int2(1, 0)).rg;
        c.yxwz = DecodePair(c.xyzw);
        const float2 crossing = select(2.0 * c.xz + c.yw, float2(0.0), d.zw >= 0.9);
        weights += GetDiagonalArea(areas, d.xy, crossing);
    }
    d.xz = SearchDiagonal<true>(edges, place, pixel, float2(-1.0, -1.0), end);
    d.yw = 0.0;
    if (edges.sample(kLinear, place, level(0.0), int2(1, 0)).r > 0.0) {
        d.yw = SearchDiagonal<true>(edges, place, pixel, float2(1.0, 1.0), end);
        d.y += float(end.y > 0.9);
    }
    if (d.x + d.y > 2.0) {
        const float4 places = float4(-d.x, -d.x, d.y, d.y) * pixel.xyxy + place.xyxy;
        float4 c;
        c.x = edges.sample(kLinear, places.xy, level(0.0), int2(-1, 0)).g;
        c.y = edges.sample(kLinear, places.xy, level(0.0), int2(0, -1)).r;
        c.zw = edges.sample(kLinear, places.zw, level(0.0), int2(1, 0)).gr;
        const float2 crossing = select(2.0 * c.xz + c.yw, float2(0.0), d.zw >= 0.9);
        weights += GetDiagonalArea(areas, d.xy, crossing).gr;
    }
    return weights;
}

/** How far the end of the line is from the last pair of pixels. */
float GetSearchLength(texture2d<float> lengths, float2 edge, float side) {
    const float2 scale = (kSearchSize * float2(0.5, -1.0) + float2(-1.0, 1.0)) / kPackedSearchSize;
    const float2 bias = (kSearchSize * float2(side, 1.0) + float2(0.5, -0.5)) / kPackedSearchSize;
    return 3.25 - (255.0 / 127.0) * lengths.sample(kNearest, scale * edge + bias, level(0.0)).r;
}

/** Along a row (kAxis 0) or a column (1). The place lies between four edges, so that one tap sees all of them. */
template <int kAxis>
float SearchEnd(texture2d<float> edges, texture2d<float> lengths, float2 place, float pixel, float sign) {
    float2 edge = {0.0, 1.0};    // across, along
    const float end = place[kAxis] + sign * 2.0 * float(kSearchSteps) * pixel;
    while ((end - place[kAxis]) * sign > 0.0 && edge.y > 0.8281 && edge.x == 0.0) {
        const float2 found = edges.sample(kLinear, place, level(0.0)).rg;
        edge = kAxis == 0 ? found : found.gr;
        place[kAxis] += sign * 2.0 * pixel;
    }
    return place[kAxis] - sign * GetSearchLength(lengths, edge, sign < 0.0 ? 0.0 : 0.5) * pixel;
}

float2 GetArea(texture2d<float> areas, float2 distances, float first, float second) {
    const float2 place = (16.0 * round(4.0 * float2(first, second)) + sqrt(distances) + 0.5) / kAreaSize;
    return areas.sample(kLinear, place, level(0.0)).rg;
}

float2 GetRounding(float2 d) {
    const float2 nearer = step(d.xy, d.yx);
    return (1.0 - kCornerRounding) * nearer / (nearer.x + nearer.y);
}

}  // namespace

/** Red: there is an edge to the pixel on the left; green: to the one above. */
fragment half4 smaaEdges(Corner in [[stage_in]], constant SceneEdges& c [[buffer(0)]], texture2d<half> color [[texture(0)]],
                         texture2d<float> depth [[texture(1)]]) {
    constexpr half kLeast = 0.1h;
    constexpr half kLeastOfShape = 0.05h;
    constexpr float kLeastDistance = 0.02;    // of the distance
    // left, this one, above, both
    const float2 between = (in.m_position.xy - 0.5) * c.m_pixel;
    const half4 r = Compress(color.gather(kLinear, between, int2(0), component::x));
    const half4 g = Compress(color.gather(kLinear, between, int2(0), component::y));
    const half4 b = Compress(color.gather(kLinear, between, int2(0), component::z));
    const half2 difference = max3(abs(r.y - r.xz), abs(g.y - g.xz), abs(b.y - b.xz));
    if (max(difference.x, difference.y) < kLeastOfShape) {
        return 0.0h;
    }
    const float4 distance = 1.0 / max(c.m_depthScale - depth.gather(kLinear, between), 1.0e-6);
    const bool2 isShape = abs(distance.y - distance.xz) > kLeastDistance * min(distance.yy, distance.xz);
    const bool2 isEdge = difference >= select(half2(kLeast), half2(kLeastOfShape), isShape);
    if (!any(isEdge)) {
        return 0.0h;
    }
    // A much stronger edge beside it hides this one.
    const int2 id = int2(in.m_position.xy);
    const int2 last = int2(c.m_extent) - 1;
    const half3 middle = {r.y, g.y, b.y};
    const half strongest = max(max3(difference.x, difference.y, GetDifference(middle, Read(color, id + int2(1, 0), last))),
                               max3(GetDifference(middle, Read(color, id + int2(0, 1), last)),
                                    GetDifference(half3(r.x, g.x, b.x), Read(color, id - int2(2, 0), last)),
                                    GetDifference(half3(r.z, g.z, b.z), Read(color, id - int2(0, 2), last))));
    const half2 result = half2(isEdge && strongest <= 2.0h * difference);
    return half4(result, 0.0h, 0.0h);
}

/** How much of the neighbours each pixel gets: red and green across the edge above, blue and alpha across that on the left. */
fragment float4 smaaWeights(Corner in [[stage_in]], constant SceneEdges& c [[buffer(0)]], texture2d<float> edges [[texture(0)]],
                            texture2d<float> areas [[texture(1)]], texture2d<float> lengths [[texture(2)]]) {
    float2 edge = edges.read(uint2(in.m_position.xy)).rg;
    float4 weights = 0.0;
    if (edge.r + edge.g == 0.0) {
        return weights;
    }
    const float2 pixel = c.m_pixel;
    const float2 middle = in.m_position.xy;
    const float2 place = middle * pixel;
    if (edge.g > 0.0) {
        weights.rg = GetDiagonalWeights(edges, areas, place, pixel, edge);
        if (weights.r == -weights.g) {
            const float left = SearchEnd<0>(edges, lengths, place + float2(-0.25, -0.125) * pixel, pixel.x, -1.0);
            const float right = SearchEnd<0>(edges, lengths, place + float2(1.25, -0.125) * pixel, pixel.x, 1.0);
            const float above = place.y - 0.25 * pixel.y;
            const float2 d = abs(round(float2(left, right) * c.m_extent.x - middle.x));
            const float first = edges.sample(kLinear, float2(left, above), level(0.0)).r;
            const float second = edges.sample(kLinear, float2(right, above), level(0.0), int2(1, 0)).r;
            weights.rg = GetArea(areas, d, first, second);
            const float2 rounding = GetRounding(d);
            const float2 a = {left, place.y};
            const float2 b = {right, place.y};
            const float2 factor = {1.0 - rounding.x * edges.sample(kLinear, a, level(0.0), int2(0, 1)).r -
                                       rounding.y * edges.sample(kLinear, b, level(0.0), int2(1, 1)).r,
                                   1.0 - rounding.x * edges.sample(kLinear, a, level(0.0), int2(0, -2)).r -
                                       rounding.y * edges.sample(kLinear, b, level(0.0), int2(1, -2)).r};
            weights.rg *= saturate(factor);
        } else {
            edge.r = 0.0;    // the diagonal is enough
        }
    }
    if (edge.r > 0.0) {
        const float top = SearchEnd<1>(edges, lengths, place + float2(-0.125, -0.25) * pixel, pixel.y, -1.0);
        const float bottom = SearchEnd<1>(edges, lengths, place + float2(-0.125, 1.25) * pixel, pixel.y, 1.0);
        const float beside = place.x - 0.25 * pixel.x;
        const float2 d = abs(round(float2(top, bottom) * c.m_extent.y - middle.y));
        const float first = edges.sample(kLinear, float2(beside, top), level(0.0)).g;
        const float second = edges.sample(kLinear, float2(beside, bottom), level(0.0), int2(0, 1)).g;
        weights.ba = GetArea(areas, d, first, second);
        const float2 rounding = GetRounding(d);
        const float2 a = {place.x, top};
        const float2 b = {place.x, bottom};
        const float2 factor = {1.0 - rounding.x * edges.sample(kLinear, a, level(0.0), int2(1, 0)).g -
                                   rounding.y * edges.sample(kLinear, b, level(0.0), int2(1, 1)).g,
                               1.0 - rounding.x * edges.sample(kLinear, a, level(0.0), int2(-2, 0)).g -
                                   rounding.y * edges.sample(kLinear, b, level(0.0), int2(-2, 1)).g};
        weights.ba *= saturate(factor);
    }
    return weights;
}

fragment half4 smaaBlend(Corner in [[stage_in]], constant SceneEdges& c [[buffer(0)]], texture2d<half> color [[texture(0)]],
                         texture2d<half> weights [[texture(1)]]) {
    const int2 id = int2(in.m_position.xy);
    const int2 last = int2(c.m_extent) - 1;
    const half4 own = weights.read(uint2(id));
    const half right = id.x < last.x ? weights.read(uint2(id + int2(1, 0))).a : 0.0h;
    const half below = id.y < last.y ? weights.read(uint2(id + int2(0, 1))).g : 0.0h;
    const half4 middle = color.read(uint2(id));
    if (right + below + own.r + own.b < 1.0e-5h) {
        return middle;
    }
    const bool isAcross = max(right, own.b) > max(below, own.r);
    const half2 parts = isAcross ? half2(right, own.b) : half2(below, own.r);
    const int2 way = isAcross ? int2(1, 0) : int2(0, 1);
    const half4 after = color.read(uint2(min(id + way, last)));
    const half4 before = color.read(uint2(max(id - way, 0)));
    half3 shares;
    shares.yz = parts * parts / (parts.x + parts.y);
    shares.x = 1.0h - shares.y - shares.z;
    const half alpha = dot(shares, half3(middle.a, after.a, before.a));
    shares *= half3(GetLimit(middle.rgb), GetLimit(after.rgb), GetLimit(before.rgb));
    shares /= shares.x + shares.y + shares.z;
    // Nearly the light of a colour, and much cheaper.
    const half3 light = middle.rgb * middle.rgb * shares.x + after.rgb * after.rgb * shares.y + before.rgb * before.rgb * shares.z;
    return half4(sqrt(light), alpha);
}
