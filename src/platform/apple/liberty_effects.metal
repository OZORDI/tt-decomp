// liberty_effects.metal — temporal anti-aliasing, depth of field, bloom, ambient occlusion, reflections and Auto HDR from
// LibertyRecomp
//
// Copyright (C) the authors of LibertyRecomp. This file is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License, version 3, as published by the Free Software Foundation. It comes without any
// warranty. See <https://www.gnu.org/licenses/>.
//
// UNLIKE THE REST OF THIS PROJECT, THIS FILE IS NOT UNDER CC0. It is a changed copy of parts of these files of LibertyRecomp
// (glue/rexglue-sdk-main/src/graphics), taken in December 2026:
//
//     gta4_metal/shaders/temporal.metal            liberty_temporal_aa: without the inputs for exposure and for estimated
//                                                  movement, which this game does not have
//     gta4_native/split_postfx_ps.glsl             the depth of field with a blur size for each pixel, from GLSL. Only the
//                                                  look: the distances come from this game. Its kernels are those of
//                                                  FusionFix / FusionShaders
//     gta4_metal/shaders/photoreal_bloom.metal     as it is, with the constants of this project
//     gta4_metal/shaders/sun_lighting.metal        liberty_sun_gtao: computed for a quarter of the pixels, with fewer
//                                                  directions that change from picture to picture
//     gta4_native/hdr_present_ps.glsl              apply_auto_hdr, from GLSL. White stays as bright as that of the system.
//                                                  The curve is PumboAutoHDR by Filoppi, under the MIT license
//     (LibertyRecomp/gpu/shader/hlsl)
//     ssr_raytrace_ps.hlsl                         the search in the picture, from HLSL: for the floor and the table, whose
//                                                  places are known, and in the last picture. What it does not find
//                                                  comes from the mirrored scene of the game
//
// Nothing else in the project depends on it: without this file these effects are missing, and the original ones stay.

#include <metal_stdlib>
#include "host_shader_types.h"

using namespace metal;

struct Corner {
    float4 m_position [[position]];
    float2 m_place;
};

// ── Temporal anti-aliasing ───────────────────────────────────────────────────────────────────────────────────────────

// Thin-feature locks (after FSR 2): a 1-pixel luminance ridge on a static,
// exactly tracked pixel protects its history from neighborhood clipping, so a
// sub-pixel detail missed by this frame's jitter keeps its accumulated
// coverage instead of collapsing to the background. Locks decay each frame
// and clear on motion, disocclusion, camera-only estimates and reactivity.
constant float kLockDecay=0.9f;
constant float kLockRidge=0.03f;
bool temporal_ridge(float center,float a,float b){
 return (center-a)*(center-b)>0&&min(abs(center-a),abs(center-b))>kLockRidge;
}
float3 temporal_ycocg(float3 c){return float3(dot(c,float3(0.25,0.5,0.25)),0.5*(c.r-c.b),dot(c,float3(-0.25,0.5,-0.25)));}
float3 temporal_rgb(float3 c){return float3(c.x+c.y-c.z,c.x+c.z,c.x-c.y-c.z);}
float temporal_view_depth(float z,float near_plane,float far_plane){return near_plane*far_plane/max(far_plane-z*(far_plane-near_plane),1.0e-8f);}
bool temporal_valid_depth(float z){return isfinite(z) && z>=0 && z<=1;}
// History is invalid only where it shows a surface IN FRONT of where this
// pixel's surface was expected to be: that is an occluder which has moved
// away (disocclusion). History BEHIND the expected surface is coverage
// variation of sub-pixel detail (a distant pole or wire hit by one jitter
// phase and missed by the previous one). Rejecting it would reset the pixel to
// the raw aliased sample on alternate frames, which is temporal flicker.
bool temporal_history_visible(float history_z,float expected,float near_plane,float far_plane){
 if(!temporal_valid_depth(history_z) || !temporal_valid_depth(expected))return false;
 const float history_view=temporal_view_depth(history_z,near_plane,far_plane);
 const float expected_view=temporal_view_depth(expected,near_plane,far_plane);
 return history_view>=expected_view-max(0.005f,0.02f*expected_view);
}
float4 temporal_finite(float4 c){return select(clamp(c,0.0f,65504.0f),float4(0),!isfinite(c));}
float temporal_luma(float3 c){return max(dot(c,float3(0.2126f,0.7152f,0.0722f)),0.0f);}
// Reversible HDR compression with the title's own adaptation gain. Filtering,
// clipping and blending in this domain weights each sample by its displayed
// contribution, so isolated HDR highlights cannot flicker through history.
float3 temporal_compress(float3 c,float gain){return c/(1+gain*temporal_luma(c));}
// A YCoCg box corner can exceed every real sample's luma. Bounding the
// denominator by the brightest neighborhood sample keeps expansion from
// turning such a corner into an HDR firefly.
float3 temporal_expand(float3 c,float gain,float brightest){
 return max(c,0.0f)/max(1-gain*temporal_luma(c),1/(1+gain*brightest));
}
uint2 temporal_tap(int2 p,uint2 extent){return uint2(clamp(p,int2(0),int2(extent)-1));}
// Five bilinear taps evaluating a 4x4 Catmull-Rom kernel. Bilinear history
// resampling low-passes the image every frame; this preserves converged detail.
float3 temporal_history(texture2d<float> history,sampler s,float2 uv,float2 size){
 const float2 position=uv*size,center=floor(position-0.5f)+0.5f,f=position-center,f2=f*f,f3=f2*f;
 const float2 w0=-0.5f*f3+f2-0.5f*f,w1=1.5f*f3-2.5f*f2+1.0f,w2=-1.5f*f3+2.0f*f2+0.5f*f,w3=0.5f*f3-0.5f*f2;
 const float2 w12=w1+w2,t0=(center-1)/size,t3=(center+2)/size,t12=(center+w2/w12)/size;
 const float a=w12.x*w0.y,b=w0.x*w12.y,m=w12.x*w12.y,d=w3.x*w12.y,e=w12.x*w3.y;
 const float3 sum=temporal_finite(history.sample(s,float2(t12.x,t0.y))).rgb*a+
     temporal_finite(history.sample(s,float2(t0.x,t12.y))).rgb*b+
     temporal_finite(history.sample(s,t12)).rgb*m+
     temporal_finite(history.sample(s,float2(t3.x,t12.y))).rgb*d+
     temporal_finite(history.sample(s,float2(t12.x,t3.y))).rgb*e;
 return max(sum/max(a+b+m+d+e,1.0e-6f),0.0f);
}
kernel void libertyTemporal(texture2d<float> color [[texture(0)]],texture2d<float> depth [[texture(1)]],
 texture2d<float> motion [[texture(2)]],texture2d<float> reactive [[texture(3)]],
 texture2d<float> history [[texture(4)]],texture2d<float> history_depth [[texture(5)]],
 texture2d<float,access::write> result [[texture(6)]],texture2d<float,access::write> result_depth [[texture(7)]],
 texture2d<float> expected_previous_depth [[texture(8)]],texture2d<float> history_lock [[texture(9)]],
 texture2d<float,access::write> result_lock [[texture(10)]],
 constant LibertyTemporal& c [[buffer(0)]],uint2 id [[thread_position_in_grid]]) {
 if(any(id>=c.m_extent))return;
 constexpr sampler linear_sampler(coord::normalized,address::clamp_to_edge,filter::linear);
 const float gain=1.0f;
 // Reconstruct the unjittered pixel from its raw samples. Sample o holds
 // unjittered position o-jitter relative to this pixel center. A tent kernel
 // is exact at zero jitter (no added blur) and equals bilinear unjittering,
 // but runs in the compressed HDR domain and reports its exact footprint.
 const int2 p=int2(id);
 float3 filtered=0,mean=0,second=0,lower=INFINITY,upper=-INFINITY;
 float total=0,alpha=0,reactive_value=0,brightest=0;
 const float z=depth.read(id).r,own_prior=expected_previous_depth.read(id).r;
 // Dilate motion to the nearest surface in the neighborhood so silhouette
 // pixels follow the foreground that dominates their reconstruction. The
 // center wins ties, so coplanar neighbors never displace its own motion.
 const bool center_usable=temporal_valid_depth(z)&&temporal_valid_depth(own_prior);
 float closest=center_usable?-z:-INFINITY;
 int2 nearest=p;
 float ridge_luma[3][3];
 for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
  const uint2 tap=temporal_tap(p+int2(x,y),c.m_extent);
  const float4 raw=temporal_finite(color.read(tap));
  brightest=max(brightest,temporal_luma(raw.rgb));
  const float3 value=temporal_ycocg(temporal_compress(raw.rgb,gain));
  const float2 offset=abs(float2(x,y)-c.m_jitter);
  const float weight=max(1-offset.x,0.0f)*max(1-offset.y,0.0f);
  if(weight>0){
   // The reconstructed sample is as reactive as its weighted contributors:
   // a translucent neighbor's share passes through without discarding the
   // history of a stable silhouette (e.g. geometry against the sky).
   const float tap_reactive=reactive.read(tap).r;
   reactive_value+=weight*(isfinite(tap_reactive)?clamp(tap_reactive,0.0f,1.0f):1.0f);
  }
  filtered+=value*weight;alpha+=raw.a*weight;total+=weight;
  mean+=value;second+=value*value;lower=min(lower,value);upper=max(upper,value);
  ridge_luma[y+1][x+1]=value.x;
  if(x==0&&y==0)continue;
  const float tap_z=depth.read(tap).r,tap_prior=expected_previous_depth.read(tap).r;
  const bool usable=temporal_valid_depth(tap_z)&&temporal_valid_depth(tap_prior);
  const float closeness=-tap_z;
  if(usable&&closeness>closest){closest=closeness;nearest=int2(tap);}
 }
 filtered/=max(total,1.0e-6f);alpha/=max(total,1.0e-6f);reactive_value/=max(total,1.0e-6f);
 const float4 current=temporal_finite(float4(temporal_expand(temporal_rgb(filtered),gain,brightest),alpha));
 result_depth.write(float4(temporal_valid_depth(z)?z:-1.0f),id);
 // A raw center sample brighter or darker than both horizontal, or both
 // vertical, neighbors by a clear margin is a 1-pixel ridge (thin feature).
 const bool thin=temporal_ridge(ridge_luma[1][1],ridge_luma[1][0],ridge_luma[1][2])||
     temporal_ridge(ridge_luma[1][1],ridge_luma[0][1],ridge_luma[2][1]);
 if(c.m_isReset || !temporal_valid_depth(z) || closest==-INFINITY){
  result_lock.write(float4(0),id);
  result.write(current,id);return;
 }
 const float2 velocity=motion.read(uint2(nearest)).xy;
 const float2 uv=(float2(id)+0.5f)/float2(c.m_extent),previous_uv=uv+velocity/float2(c.m_extent);
 if(!all(isfinite(velocity)) || any(previous_uv<0) || any(previous_uv>1)){
  result_lock.write(float4(0),id);
  result.write(current,id);return;
 }
 // Disocclusion, per history texel: a texel is valid history for this pixel
 // unless it held a surface in front of where this pixel's own surface, or the
 // dilated foreground surface, was expected to be in that frame. A fully valid
 // footprint uses the sharp Catmull-Rom history; a partial one resamples only
 // valid texels, so a vanished occluder's color never bleeds in.
 const float dilated_prior=expected_previous_depth.read(uint2(nearest)).r;
 const float stillness=1-clamp(length(velocity),0.0f,1.0f);
 // A static, exactly tracked pixel that recently held a thin feature keeps
 // its history even where that history is in front of the surface this
 // jitter phase sampled: the feature is still there, merely missed.
 const bool lock_eligible=stillness>0.75f&&reactive_value<0.1f;
 constexpr sampler nearest_sampler(coord::normalized,address::clamp_to_edge,filter::nearest);
 const float prior_lock=lock_eligible?clamp(history_lock.sample(nearest_sampler,previous_uv).r,0.0f,1.0f):0.0f;
 const bool locked=prior_lock>0.5f;
 const float2 history_pixel=previous_uv*float2(c.m_extent)-0.5f;
 const int2 history_base=int2(floor(history_pixel));
 const float2 history_part=history_pixel-float2(history_base);
 float3 masked=0;float masked_weight=0;bool complete=true;
 for(int y=0;y<2;++y)for(int x=0;x<2;++x){
  const uint2 tap=temporal_tap(history_base+int2(x,y),c.m_extent);
  const float history_z=history_depth.read(tap).r;
  const bool valid=(locked&&temporal_valid_depth(history_z))||
      temporal_history_visible(history_z,dilated_prior,c.m_near,c.m_far)||
      temporal_history_visible(history_z,own_prior,c.m_near,c.m_far);
  const float weight=(x?history_part.x:1-history_part.x)*(y?history_part.y:1-history_part.y);
  if(weight<=0)continue;
  complete=complete&&valid;
  if(valid){masked+=temporal_finite(history.read(tap)).rgb*weight;masked_weight+=weight;}
 }
 if(masked_weight<=1.0e-4f){
  result_lock.write(float4(0),id);
  result.write(current,id);return;
 }
 const float3 history_color=complete?temporal_history(history,linear_sampler,previous_uv,float2(c.m_extent)):
     masked/masked_weight;
 // A stationary exactly-tracked pixel gets a wider box: jitter changes its
 // 3x3 neighborhood every frame, and re-clipping converged history to that
 // moving box is itself a source of flicker on fine static detail.
 const float gamma=mix(1.25f,2.0f,stillness);
 mean/=9;const float3 deviation=sqrt(max(second/9-mean*mean,0.0f));
 lower=max(lower,mean-gamma*deviation);upper=min(upper,mean+gamma*deviation);
 const float3 unclipped=temporal_ycocg(temporal_compress(history_color,gain));
 const float3 center=(lower+upper)*0.5f,extent=max((upper-lower)*0.5f,float3(1.0e-6f)),delta=unclipped-center;
 const float largest=max(max(abs(delta.x)/extent.x,abs(delta.y)/extent.y),abs(delta.z)/extent.z);
 float3 previous=center+delta/max(1.0f,largest);
 // Locks only ever protect static, exactly tracked, opaque history whose
 // whole footprint is valid (directly, or through an existing lock).
 const bool trusted=lock_eligible&&complete;
 const float lock=trusted?max(prior_lock*kLockDecay,thin?1.0f:0.0f):0.0f;
 result_lock.write(float4(lock),id);
 // A live lock fully protects history from clipping; its value is only the
 // remaining lifetime (decaying per frame unless the ridge is seen again).
 if(lock>0.5f){
  previous=unclipped;
  // Protected history is a real value, not a box corner: let it bound the
  // HDR expansion too, or a missed feature would be darkened on this frame.
  brightest=max(brightest,temporal_luma(history_color));
 }
 float weight=c.m_historyWeight*(1-clamp(reactive_value,0.0f,1.0f));
 weight*=mix(1.0f,0.8f,clamp(length(velocity)/8,0.0f,1.0f));
 result.write(temporal_finite(float4(temporal_expand(temporal_rgb(mix(filtered,previous,weight)),gain,brightest),current.a)),id);
}

// ── FXAA ─────────────────────────────────────────────────────────────────────────────────────────────────────────────

// Without blue, which adds little to the brightness: one gather less for four pixels, and the result is the same.
static half libertyFxaaLuma(half3 color) {
  color = min(color, 0.75h + 0.25h * color);  // what is brighter than white counts less: the film curve makes it small
  return 0.23h * color.r + 0.77h * color.g;
}

static half4 libertyFxaaLumas(half4 r, half4 g) {
  return 0.23h * min(r, 0.75h + 0.25h * r) + 0.77h * min(g, 0.75h + 0.25h * g);
}

fragment half4 libertyFxaa(Corner in [[stage_in]], constant SceneEdges& c [[buffer(0)]], texture2d<half> color [[texture(0)]]) {
  constexpr sampler linear(filter::linear, address::clamp_to_edge);
  const float2 pixel = c.m_pixel;
  const float2 position = in.m_position.xy;
  const half4 center = color.read(uint2(position));
  // west, center, north, north-west; then south, south-east, east, center
  const float2 above = (position - 0.5f) * pixel, below = (position + 0.5f) * pixel;
  const half4 a = libertyFxaaLumas(color.gather(linear, above, int2(0), component::x),
                                   color.gather(linear, above, int2(0), component::y));
  const half4 b = libertyFxaaLumas(color.gather(linear, below, int2(0), component::x),
                                   color.gather(linear, below, int2(0), component::y));
  const half m = a.y, w = a.x, n = a.z, s = b.x, e = b.z;
  const half most = max(m, max(max(n, s), max(w, e))), least = min(m, min(min(n, s), min(w, e)));
  const half range = most - least;
  if (range < max(0.0312h, most * 0.125h)) return center;

  const float2 uv = position * pixel;
  const half nw = a.w, se = b.y;
  const half ne = libertyFxaaLuma(color.sample(linear, uv + float2(pixel.x, -pixel.y)).rgb);
  const half sw = libertyFxaaLuma(color.sample(linear, uv + float2(-pixel.x, pixel.y)).rgb);
  const half horizontal = abs(nw + sw - 2.0h * w) + 2.0h * abs(n + s - 2.0h * m) + abs(ne + se - 2.0h * e);
  const half vertical = abs(sw + se - 2.0h * s) + 2.0h * abs(w + e - 2.0h * m) + abs(nw + ne - 2.0h * n);
  const bool is_row = horizontal >= vertical;
  const half before = is_row ? n : w, after = is_row ? s : e;
  const bool is_before = abs(before - m) >= abs(after - m);
  const half gradient = max(abs(before - m), abs(after - m)) * 0.25h;
  const half edge = ((is_before ? before : after) + m) * 0.5h;
  const float2 across = (is_row ? float2(0.0f, 1.0f) : float2(1.0f, 0.0f)) * (is_before ? -1.0f : 1.0f);
  const float2 along = is_row ? float2(1.0f, 0.0f) : float2(0.0f, 1.0f);

  // Between two rows or columns, to both sides until the edge ends.
  constexpr int kSteps = 8;
  constexpr float kStep[kSteps] = {1.5f, 2.0f, 2.0f, 2.0f, 2.0f, 4.0f, 8.0f, 0.0f};
  const float2 start = (position + across * 0.5f) * pixel;
  float2 way = 1.0f;
  half2 end = 0.0h;
  bool2 is_done = false;
  for (int i = 0; i < kSteps; ++i) {
    if (!is_done.x) end.x = libertyFxaaLuma(color.sample(linear, start - along * way.x * pixel).rgb) - edge;
    if (!is_done.y) end.y = libertyFxaaLuma(color.sample(linear, start + along * way.y * pixel).rgb) - edge;
    is_done = abs(end) >= gradient;
    if (all(is_done)) break;
    way += select(float2(kStep[i]), float2(0.0f), is_done);
  }
  const bool is_first = way.x < way.y;
  const bool is_right = ((is_first ? end.x : end.y) < 0.0h) != (m < edge);
  const half shift = is_right ? half(0.5f - min(way.x, way.y) / (way.x + way.y)) : 0.0h;
  const half mean = ((n + s + w + e) * 2.0h + nw + sw + ne + se) * (1.0h / 12.0h);
  half fine = saturate(abs(mean - m) / range);
  fine = (3.0h - 2.0h * fine) * fine * fine;
  const half share = max(shift, fine * fine * 0.25h);
  // The two pixels are mixed as light, and a lamp does not outshine the other one.
  const float2 other = clamp(position + across, float2(0.5f), c.m_extent - 0.5f);
  const half3 one = center.rgb, two = color.read(uint2(other)).rgb;
  half2 shares = half2(1.0h - share, share) / half2(max(max3(one.r, one.g, one.b), 1.0h), max(max3(two.r, two.g, two.b), 1.0h));
  shares /= shares.x + shares.y;
  return half4(sqrt(one * one * shares.x + two * two * shares.y), center.a);
}

// ── Depth of field ───────────────────────────────────────────────────────────────────────────────────────────────────

constant float2 kDiskKernel[16] = {
    {0.0, 0.0}, {0.16855472, 0.5187581}, {-0.44128203, 0.3206101}, {-0.44128197, -0.3206102},
    {0.1685548, -0.5187581}, {1.0, 0.0}, {0.809017, 0.58778524}, {0.30901697, 0.95105654},
    {-0.30901703, 0.9510565}, {-0.80901706, 0.5877852}, {-1.0, 0.0}, {-0.80901694, -0.58778536},
    {-0.30901664, -0.9510566}, {0.30901712, -0.9510565}, {0.80901694, -0.5877853}, {0.54545456, 0.0}};
constant float kLargestRadius = 0.0027777;    // in heights of the picture

constexpr sampler dof_linear(coord::normalized, address::clamp_to_edge, filter::linear);
constexpr sampler dof_nearest(coord::normalized, address::clamp_to_edge, filter::nearest);

// How much of the largest blur the surface at uv takes. The amount decides which taps count, and a depth filtered across a
// silhouette is neither surface: read the nearest texel. This is the only part that is not from LibertyRecomp but from
// this game: the blur begins behind the focus and grows with the distance.
static float blur_amount(texture2d<float> depth, float2 uv, constant LibertyDepthOfField& c) {
    const float distance = c.m_depthOffset / max(c.m_depthScale - depth.sample(dof_nearest, uv).r, 1.0e-6);
    return clamp((distance - c.m_focus) * c.m_inverseRange, 0.0, c.m_largest);
}

// The bokeh kernel with its radius scaled by this pixel's amount.
fragment float4 libertyDepthOfFieldGather(Corner in [[stage_in]], texture2d<float> color [[texture(0)]],
                                          texture2d<float> depth [[texture(1)]],
                                          constant LibertyDepthOfField& c [[buffer(0)]]) {
    const float2 uv = in.m_place;
    const float max_radius = c.m_extent.y * kLargestRadius;  // full-resolution pixels
    const float center_amount = saturate(blur_amount(depth, uv, c));
    if (center_amount * max_radius < 0.25) {
        return float4(color.sample(dof_linear, uv).rgb, 1.0);    // libertyDepthOfFieldCombine takes the sharp picture here
    }
    const float2 radius_uv = max_radius * center_amount / c.m_extent;
    float3 samples[16];
    float weights[16];
    float3 sum = 0.0;
    float weight_sum = 0.0;
    for (int index = 0; index < 16; ++index) {
        const float2 tap_uv = uv + kDiskKernel[index] * radius_uv;
        samples[index] = color.sample(dof_linear, tap_uv).rgb;
        float weight = 1.0;
        if (index != 0) {
            // A tap spreads onto this pixel only when its own disc reaches it, so a
            // sharp surface does not bleed into the blur behind it.
            const float tap_radius = saturate(blur_amount(depth, tap_uv, c)) * max_radius;
            const float tap_distance = length(kDiskKernel[index]) * center_amount * max_radius;
            weight = saturate(tap_radius - tap_distance + 1.0);
        }
        weights[index] = weight;
        sum += samples[index] * weight;
        weight_sum += weight;
    }
    const float3 average = sum / weight_sum;
    float3 positive_detail = 0.0;
    for (int index = 0; index < 16; ++index) {
        positive_detail += max(samples[index] - average, 0.0) * weights[index];
    }
    return float4(average + positive_detail * 0.0625, 1.0);
}

fragment float4 libertyDepthOfFieldTent(Corner in [[stage_in]], texture2d<float> color [[texture(0)]],
                                        constant LibertyDepthOfField& c [[buffer(0)]]) {
    const float2 uv = in.m_place;
    const float2 radius = saturate((c.m_extent.y * 0.000694444 - 0.5) / c.m_extent);
    const float3 taps[4] = {color.sample(dof_linear, uv + radius).rgb,
                            color.sample(dof_linear, uv + radius * float2(-1.0, 1.0)).rgb,
                            color.sample(dof_linear, uv + radius * float2(1.0, -1.0)).rgb,
                            color.sample(dof_linear, uv - radius).rgb};
    const float3 average = (taps[0] + taps[1] + taps[2] + taps[3]) * 0.25;
    const float3 positive_detail = max(taps[0] - average, 0.0) + max(taps[1] - average, 0.0) +
                                   max(taps[2] - average, 0.0) + max(taps[3] - average, 0.0);
    return float4(average + positive_detail * 0.25, 1.0);
}

fragment float4 libertyDepthOfFieldCombine(Corner in [[stage_in]], texture2d<float> color [[texture(0)]],
                                           texture2d<float> depth [[texture(1)]], texture2d<float> blur [[texture(2)]],
                                           constant LibertyDepthOfField& c [[buffer(0)]]) {
    const float4 sharp = color.sample(dof_nearest, in.m_place);
    const float3 blurred = blur.sample(dof_linear, in.m_place).rgb;
    // The blurred image is half resolution and already as wide as this pixel's
    // disc: hand over to it as the disc outgrows the sharp image's pixels.
    const float radius = saturate(blur_amount(depth, in.m_place, c)) * c.m_extent.y * kLargestRadius;
    return float4(mix(sharp.rgb, blurred, smoothstep(0.5, 2.0, radius)), sharp.a);
}

// ── Bloom ────────────────────────────────────────────────────────────────────────────────────────────────────────────

// Photoreal bloom (photoreal_bloom.mm): a normalized multi-scale pyramid that
// approximates one optical point-spread function, K = (1 - s) delta + s H.
//
// GTA IV's own glow (rage_postfx PS5-PS7 into "Blur Screen 0/2", composited by
// PS10+) is a quarter-resolution 2x2 max, a 7-tap positive-difference spread
// per axis and an exposure-relative threshold added after the scene. It makes
// energy, steps at quarter-resolution texels and switches off below a
// timecycle intensity of 0.01. This chain replaces it:
//
//   D0 = down13(scene)            half resolution, 13 overlapping bilinear taps
//   Di = down13(Di-1)             each level half the previous one
//   Li = (1 - a) Di + a tent9(Li+1), from the coarsest level back to L0
//   out = (1 - s) scene + s tent9(L0)
//
// Every filter's weights sum to one and a, s are in [0, 1], so a uniform frame
// is unchanged and no light is created. There is no threshold, knee or tint:
// all light scatters, and a source only shows a halo because it is brighter.
// The input and output are the title's linear HDR scene in its stored scale,
// before the composite's exposure, colour correction and tone curve.
constexpr sampler liberty_bloom_sampler(coord::normalized, address::clamp_to_edge, filter::linear,
                                        mip_filter::none);

// One NaN texel would otherwise spread through every level into the whole
// frame. NaN and negative -> 0, +Inf -> the largest finite half.
inline float3 liberty_bloom_finite(float3 color) {
  const uint3 magnitude = as_type<uint3>(color) & uint3(0x7fffffffu);
  color = select(color, float3(0.0f), magnitude > uint3(0x7f800000u));
  return clamp(color, float3(0.0f), float3(65504.0f));
}

struct LibertyBloomSceneTap {
  static float3 fetch(texture2d<float> image, float2 uv) {
    return liberty_bloom_finite(image.sample(liberty_bloom_sampler, uv).rgb);
  }
};
struct LibertyBloomLevelTap {
  static float3 fetch(texture2d<float> image, float2 uv) {
    return image.sample(liberty_bloom_sampler, uv).rgb;
  }
};

// Jimenez's 13-fetch downsample: five overlapping 2x2 boxes of bilinear taps.
// Offsets are in source texels; the destination is ceil(source / 2), so each
// tap sits on a shared corner of four source texels for even extents.
//   centre 1/8, axis (+-2, 0) (0, +-2) 1/16, corners (+-2, +-2) 1/32,
//   inner diagonals (+-1, +-1) 1/8: total 1.
template <typename Tap>
inline float3 liberty_bloom_down13(texture2d<float> source, float2 uv) {
  const float2 d = 1.0f / float2(source.get_width(), source.get_height());
  float3 color = Tap::fetch(source, uv) * 0.125f;
  color += (Tap::fetch(source, uv + float2( 2.0f,  0.0f) * d) +
            Tap::fetch(source, uv + float2(-2.0f,  0.0f) * d) +
            Tap::fetch(source, uv + float2( 0.0f,  2.0f) * d) +
            Tap::fetch(source, uv + float2( 0.0f, -2.0f) * d)) * 0.0625f;
  color += (Tap::fetch(source, uv + float2( 2.0f,  2.0f) * d) +
            Tap::fetch(source, uv + float2(-2.0f,  2.0f) * d) +
            Tap::fetch(source, uv + float2( 2.0f, -2.0f) * d) +
            Tap::fetch(source, uv + float2(-2.0f, -2.0f) * d)) * 0.03125f;
  color += (Tap::fetch(source, uv + float2( 1.0f,  1.0f) * d) +
            Tap::fetch(source, uv + float2(-1.0f,  1.0f) * d) +
            Tap::fetch(source, uv + float2( 1.0f, -1.0f) * d) +
            Tap::fetch(source, uv + float2(-1.0f, -1.0f) * d)) * 0.125f;
  return color;
}

// 3x3 tent, (1, 2, 1) / 4 per axis, at the source's own texel spacing.
inline float3 liberty_bloom_tent9(texture2d<float> source, float2 uv) {
  const float2 d = 1.0f / float2(source.get_width(), source.get_height());
  float3 color = source.sample(liberty_bloom_sampler, uv).rgb * 4.0f;
  color += (source.sample(liberty_bloom_sampler, uv + float2( d.x, 0.0f)).rgb +
            source.sample(liberty_bloom_sampler, uv + float2(-d.x, 0.0f)).rgb +
            source.sample(liberty_bloom_sampler, uv + float2(0.0f,  d.y)).rgb +
            source.sample(liberty_bloom_sampler, uv + float2(0.0f, -d.y)).rgb) * 2.0f;
  color += source.sample(liberty_bloom_sampler, uv + float2( d.x,  d.y)).rgb +
           source.sample(liberty_bloom_sampler, uv + float2(-d.x,  d.y)).rgb +
           source.sample(liberty_bloom_sampler, uv + float2( d.x, -d.y)).rgb +
           source.sample(liberty_bloom_sampler, uv + float2(-d.x, -d.y)).rgb;
  return color * (1.0f / 16.0f);
}

// D0 from the HDR scene. The only pass that sees title data, so the only one
// that has to make it finite and non-negative.
fragment float4 libertyBloomDownScene(float4 position [[position]],
    texture2d<float> source [[texture(0)]], constant LibertyBloom& c [[buffer(0)]]) {
  return float4(liberty_bloom_down13<LibertyBloomSceneTap>(source, position.xy * c.m_inverseTarget), 1.0f);
}

fragment float4 libertyBloomDown(float4 position [[position]],
    texture2d<float> source [[texture(0)]], constant LibertyBloom& c [[buffer(0)]]) {
  return float4(liberty_bloom_down13<LibertyBloomLevelTap>(source, position.xy * c.m_inverseTarget), 1.0f);
}

// Li = (1 - a) Di + a tent9(Li+1). The attachment already holds Di; the
// pipeline blends source-alpha over it, so alpha carries a and the level is
// reconstructed in place without a second pyramid.
fragment float4 libertyBloomUp(float4 position [[position]],
    texture2d<float> coarse [[texture(0)]], constant LibertyBloom& c [[buffer(0)]]) {
  return float4(liberty_bloom_tent9(coarse, position.xy * c.m_inverseTarget), saturate(c.m_mix));
}

// out = (1 - s) scene + s tent9(L0), still linear HDR for the title's
// exposure and tone tail. Scene alpha passes through.
fragment float4 libertyBloomComposite(float4 position [[position]],
    texture2d<float> scene [[texture(0)]], texture2d<float> bloom [[texture(1)]],
    constant LibertyBloom& c [[buffer(0)]]) {
  const float4 color = scene.read(uint2(position.xy));
  const float3 wing = liberty_bloom_tent9(bloom, position.xy * c.m_inverseTarget);
  return float4(mix(color.rgb, wing, saturate(c.m_mix)), color.a);
}

// ── Ambient occlusion ────────────────────────────────────────────────────────────────────────────────────────────────

// GTAO (Jimenez et al. 2016, XeGTAO structure). View space here has z in front of the camera.
//
// The search goes far, and far samples are never beside each other in the memory. So it reads a copy of the depth in half the
// size, already as distances, and the smaller levels of it for what is further away (McGuire et al., "Scalable Ambient
// Obscurance"). A level takes one of four pixels, a different one each time, and never a mean: that would be a surface that is
// not there.
constant int kOcclusionLevels = 4;

// Which of the four pixels below it a pixel of the next level is.
static int2 libertyFinerPixel(int2 pixel) {
  return pixel * 2 + ((pixel.yx & 1) ^ 1);
}

kernel void libertyOcclusionDepth(texture2d<float> depth [[texture(0)]],
                                  array<texture2d<float, access::write>, kOcclusionLevels> levels [[texture(1)]],
                                  constant LibertyOcclusion& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
  if (id.x >= levels[0].get_width() || id.y >= levels[0].get_height()) return;
  const float raw = depth.read(min(id * 2, uint2(c.m_extent) - 1)).x;
  const float4 distance = c.m_depthOffset / max(c.m_depthScale - raw, 1.0e-6f);
  levels[0].write(distance, id);
  int2 pixel = int2(id);
  for (int level = 1; level < kOcclusionLevels; ++level) {
    const int2 coarser = pixel >> 1;
    if (any(libertyFinerPixel(coarser) != pixel)) return;
    pixel = coarser;
    levels[level].write(distance, uint2(pixel));
  }
}

// The place of a pixel of the half size.
static float3 libertyViewPosition(int2 pixel, float distance, constant LibertyOcclusion& c) {
  const float2 uv = (float2(pixel) * 2.0f + 0.5f) / c.m_extent;
  return float3((uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f)) * c.m_tangents * distance, distance);
}

static float3 libertyViewAt(texture2d<float> distances, int2 pixel, constant LibertyOcclusion& c) {
  return libertyViewPosition(pixel, distances.read(uint2(pixel)).x, c);
}

// View-space normal from depth, choosing the smaller neighbour difference on
// each axis so silhouettes do not smear.
static float3 libertyViewNormal(texture2d<float> distances, int2 pixel, int2 last, float3 center,
                                constant LibertyOcclusion& c) {
  const float3 r = libertyViewAt(distances, min(pixel + int2(1, 0), last), c) - center;
  const float3 l = center - libertyViewAt(distances, max(pixel - int2(1, 0), 0), c);
  const float3 d = libertyViewAt(distances, min(pixel + int2(0, 1), last), c) - center;
  const float3 u = center - libertyViewAt(distances, max(pixel - int2(0, 1), 0), c);
  const float3 dx = pixel.x == 0 || (pixel.x < last.x && abs(r.z) < abs(l.z)) ? r : l;
  const float3 dy = pixel.y == 0 || (pixel.y < last.y && abs(d.z) < abs(u.z)) ? d : u;
  const float3 n = normalize(cross(dy, dx));
  return dot(n, center) > 0.0f ? -n : n;  // face the camera
}

// Lagarde, "Inverse trigonometric functions GPU optimization for AMD GCN architecture": wrong by 0.02 at most.
static half libertyAcos(half x) {
  const half a = abs(x);
  const half angle = (M_PI_2_H - 0.156583h * a) * sqrt(1.0h - a);
  return x >= 0.0h ? angle : M_PI_H - angle;
}

template <int kSlices, int kSteps>
static float libertyOcclusionAt(texture2d<float> distances, uint2 id, constant LibertyOcclusion& c) {
  const int2 pixel = int2(id);
  const int2 last = int2(distances.get_width(), distances.get_height()) - 1;
  const float3 v = libertyViewAt(distances, pixel, c);
  if (!(v.z > 0.05f) || v.z > c.m_farthest) return 1.0f;
  const float3 n = libertyViewNormal(distances, pixel, last, v, c);
  const half3 normal = half3(n);
  const half3 view_dir = half3(normalize(-v));
  const float radius_px = clamp(0.25f * c.m_radius * c.m_extent.y / (c.m_tangents.y * v.z), 2.0f, 0.075f * c.m_extent.y);
  const float inverse_radius = 1.0f / c.m_radius;
  half visibility = 0.0h, open_visibility = 0.0h;
  // Jimenez et al.: sixteen pixels have sixteen directions, and four places along each of them. libertyOcclusionBlur then
  // takes the mean of sixteen pixels.
  const float turn = float(((pixel.x + pixel.y) & 3) * 4 + (pixel.x & 3)) * (1.0f / 16.0f) + c.m_phase;
  const float shift = float((pixel.y - pixel.x) & 3) * 0.25f + c.m_phase;
  for (int slice = 0; slice < kSlices; ++slice) {
    const float phi = (float(slice) + fract(turn)) * M_PI_F / float(kSlices);
    float cos_phi;
    const float sin_phi = sincos(phi, cos_phi);
    const float2 dir2 = float2(cos_phi, sin_phi);
    // View-space direction of +dir2 on screen at this depth; pixels are squares.
    const half3 dir3 = half3(half(cos_phi), half(-sin_phi), 0.0h);
    const half3 ortho = dir3 - dot(dir3, view_dir) * view_dir;
    const half3 axis = normalize(cross(ortho, view_dir));
    const half3 projected = normal - axis * dot(normal, axis);
    const half projected_length = max(length(projected), 1.0e-3h);
    const half cos_n = clamp(dot(projected, view_dir) / projected_length, -1.0h, 1.0h);
    const half sign_n = dot(ortho, projected) < 0.0h ? -1.0h : 1.0h;
    const half angle_n = sign_n * libertyAcos(cos_n);
    const half sin_n = sign_n * sqrt(1.0h - cos_n * cos_n);
    const float start = fract(shift + float(slice) * 0.61803399f);
    half horizon[2];
    for (int side = 0; side < 2; ++side) {
      // XeGTAO: fall off toward the hemisphere horizon, not toward -1.
      const half low = side == 0 ? -sin_n : sin_n;
      half best = low;
      for (int step = 0; step < kSteps; ++step) {
        const float t = (float(step) + start) / float(kSteps);
        const float way = max(radius_px * t * t, float(step) + 1.0f);
        const int level = clamp(int(log2(way)) - 3, 0, kOcclusionLevels - 1);
        const int2 place = clamp(pixel + int2(round((side == 0 ? way : -way) * dir2)), int2(0), last);
        // Pixels beside each other must not all get the same one of a small level: that would show its pixels.
        const int size = 1 << level;
        const int2 spread = (pixel.yx & (size - 1)) - size / 2;
        int2 sample_pixel = min(max(place + spread, 0) >> level, max((last >> level) - 1, 0));
        const float distance = distances.read(uint2(sample_pixel), uint(level)).x;
        for (int i = 0; i < level; ++i) sample_pixel = libertyFinerPixel(sample_pixel);
        const float3 delta = libertyViewPosition(sample_pixel, distance, c) - v;
        const float dist = length(delta);
        // Suppress self-occlusion from rounded offsets and quantized depth on flat receivers.
        const half clearance = half(smoothstep(0.001f, 0.009f, dot(delta, n)));
        // XeGTAO falloff: full weight to 0.385 R, then linear to zero at R.
        const half falloff = clearance * half(saturate((1.0f - dist * inverse_radius) * (1.0f / 0.615f)));
        best = max(best, mix(low, dot(half3(delta / max(dist, 1.0e-4f)), view_dir), falloff));
      }
      horizon[side] = libertyAcos(clamp(best, -1.0h, 1.0h));
    }
    const half h0 = max(-horizon[1], angle_n - M_PI_2_H);
    const half h1 = min(horizon[0], angle_n + M_PI_2_H);
    const half arc = 0.25h * (2.0h * cos_n - cos(2.0h * h0 - angle_n) - cos(2.0h * h1 - angle_n) +
                              2.0h * (h0 + h1) * sin_n);
    visibility += projected_length * arc;
    // Integrate the unobstructed slice with the same directions. This keeps
    // a tilted, open plane at unit visibility even with finite angular sampling.
    open_visibility += projected_length * (cos_n + angle_n * sin_n);
  }
  const float open = pow(float(saturate(visibility / max(open_visibility, 1.0e-3h))), c.m_strength);
  return mix(open, 1.0f, smoothstep(0.7f, 1.0f, v.z / c.m_farthest));
}

kernel void libertyOcclusion(texture2d<float> distances [[texture(0)]], texture2d<float, access::write> result [[texture(1)]],
                             constant LibertyOcclusion& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
  if (id.x >= result.get_width() || id.y >= result.get_height()) return;
  result.write(float4(libertyOcclusionAt<2, 4>(distances, id, c)), id);
}

// The mean of the sixteen pixels with all directions, without those of another surface.
kernel void libertyOcclusionBlur(texture2d<float> occlusion [[texture(0)]], texture2d<float> distances [[texture(1)]],
                                 texture2d<float, access::write> result [[texture(2)]],
                                 uint2 id [[thread_position_in_grid]]) {
  if (id.x >= result.get_width() || id.y >= result.get_height()) return;
  constexpr sampler nearest(coord::normalized, filter::nearest, address::clamp_to_edge);
  const float2 size = float2(result.get_width(), result.get_height());
  const uint2 last = uint2(size) - 1;
  const float own = distances.read(id).x;
  const float right = distances.read(uint2(min(id.x + 1, last.x), id.y)).x - own;
  const float left = own - distances.read(uint2(id.x - min(id.x, 1u), id.y)).x;
  const float below = distances.read(uint2(id.x, min(id.y + 1, last.y))).x - own;
  const float above = own - distances.read(uint2(id.x, id.y - min(id.y, 1u))).x;
  // How the surface goes on: a floor gets further away from one pixel to the next as well.
  const float2 slope = float2(abs(right) < abs(left) ? right : left, abs(below) < abs(above) ? below : above);
  const float scale = 1.0f / (0.01f * own + 0.005f);
  float sum = 0.0f, total = 0.0f;
  for (int i = 0; i < 4; ++i) {
    // The first of four pixels; sceneCompose looks at pixels to the right and below, so this goes the other way.
    const float2 first = float2(float(i & 1), float(i >> 1)) * 2.0f - 2.0f;
    const float2 corner = (float2(id) + first + 1.0f) / size;
    const float4 open = occlusion.gather(nearest, corner, int2(0), component::x);
    const float4 distance = distances.gather(nearest, corner, int2(0), component::x);
    const float4 expected = own + slope.x * (first.x + float4(0.0f, 1.0f, 1.0f, 0.0f)) +
                            slope.y * (first.y + float4(1.0f, 1.0f, 0.0f, 0.0f));
    const float4 weights = saturate(1.5f - abs(distance - expected) * scale) + 1.0e-3f;
    sum += dot(open, weights);
    total += dot(weights, 1.0f);
  }
  result.write(float4(sum / total), id);
}

// ── Reflections ──────────────────────────────────────────────────────────────────────────────────────────────────────

struct LibertyHit {
  float3 color;
  float  confidence;
  float  distance;
};

static float libertyScreenEdgeFade(float2 uv) {
  const float2 fade = saturate(uv / 0.08f) * saturate((1.0f - uv) / 0.08f);
  return fade.x * fade.y;
}

// How far a ray from the floor gets until it meets the table from below, or 0. No picture shows that side of the table.
static float libertyWayToTable(float3 origin, float3 direction, constant LibertyReflection& c) {
  const float way = (c.m_table.x - origin.y) / max(direction.y, 1.0e-4f);
  const float3 place = origin + direction * way;
  return origin.y < c.m_table.x - 0.01f && all(abs(place.xz) < c.m_table.yz) ? way : 0.0f;
}

// The ray march, with the ray in the clip space of the last picture: straight on the screen, and 1 / distance is linear there.
static LibertyHit libertyRayMarch(texture2d<float> image, texture2d<float> depth, float3 origin, float3 direction,
                                  float way_to_table, float noise, constant LibertyReflection& c) {
  constexpr sampler linear(filter::linear, address::clamp_to_edge);
  constexpr sampler nearest(filter::nearest, address::clamp_to_edge);
  const float kMaxDistance = way_to_table > 0.0f ? way_to_table : 14.0f;
  const int kSteps = 36;
  LibertyHit result = {float3(0.0f), 0.0f, 0.0f};
  const float4 start = c.m_lastViewProjection * float4(origin, 1.0f);
  float4 end = c.m_lastViewProjection * float4(origin + direction * kMaxDistance, 1.0f);
  if (start.w < 0.1f) return result;
  float ray_length = kMaxDistance;
  if (end.w < 0.1f) {  // behind the camera
    const float part = (start.w - 0.1f) / (start.w - end.w);
    end = mix(start, end, part);
    ray_length *= part;
  }
  const float2 start_uv = (start.xy / start.w + c.m_halfPixel) * float2(0.5f, -0.5f) + 0.5f;
  const float2 end_uv = (end.xy / end.w + c.m_halfPixel) * float2(0.5f, -0.5f) + 0.5f;
  const float start_inverse = 1.0f / start.w, end_inverse = 1.0f / end.w;
  float before = 0.0f;
  float before_distance = start.w;
  for (int i = 0; i < kSteps; ++i) {
    // Short steps near the surface, where contacts are seen.
    const float t = (float(i) + noise + 0.15f) / float(kSteps);
    const float place = t * t;
    const float2 uv = mix(start_uv, end_uv, place);
    if (any(uv < 0.0f) || any(uv > 1.0f)) break;
    const float ray_distance = 1.0f / mix(start_inverse, end_inverse, place);
    const float scene_distance = c.m_imageDepthOffset / max(c.m_imageDepthScale - depth.sample(nearest, uv).r, 1.0e-6f);
    const float difference = ray_distance - scene_distance;
    const float thickness = 0.12f + abs(ray_distance - before_distance) * 1.5f;
    // A ray from the floor gets near the upper side of the table, which the picture shows, but it cannot reach that.
    const float part_here = place * end_inverse / mix(start_inverse, end_inverse, place);
    const float3 seen = mix(c.m_camera.xyz, origin + direction * (part_here * ray_length), scene_distance / ray_distance);
    const bool is_hidden = origin.y < c.m_table.x - 0.01f && seen.y > c.m_table.x - 0.03f &&
                           (way_to_table > 0.0f || (seen.y < c.m_table.x + 0.03f &&
                                                    all(abs(seen.xz) < c.m_table.yz + 0.02f)));
    if (!is_hidden && difference > 0.005f * ray_distance && difference < thickness) {
      // Binary search refinement
      float low = before, high = place, gap = difference;
      for (int j = 0; j < 5; ++j) {
        const float middle = 0.5f * (low + high);
        const float2 middle_uv = mix(start_uv, end_uv, middle);
        const float behind = 1.0f / mix(start_inverse, end_inverse, middle) -
                             c.m_imageDepthOffset / max(c.m_imageDepthScale - depth.sample(nearest, middle_uv).r, 1.0e-6f);
        if (behind > 0.0f) { high = middle; gap = behind; } else low = middle;
      }
      if (gap > 0.1f + 0.01f * ray_distance) {  // a long step has gone past the back of it
        before = place;
        before_distance = ray_distance;
        continue;
      }
      const float2 hit_uv = mix(start_uv, end_uv, high);
      const float hit_part = high * end_inverse / mix(start_inverse, end_inverse, high);
      result.color = image.sample(linear, hit_uv).rgb;
      result.distance = hit_part * ray_length;
      result.confidence = libertyScreenEdgeFade(hit_uv) *
                          (way_to_table > 0.0f ? 1.0f : 1.0f - smoothstep(0.75f, 1.0f, hit_part));
      return result;
    }
    before = place;
    before_distance = ray_distance;
  }
  return result;
}

static float4 libertyFace(texture2d_array<float> faces, float3 direction, constant LibertyReflection& c) {
  constexpr sampler linear(filter::linear, address::clamp_to_edge);
  int face = 0;
  float most = -1.0f;
  for (int i = 0; i < kFaceCount; ++i) {
    const float part = dot(direction, c.m_faces[i].m_forward.xyz);
    if (part > most) {
      most = part;
      face = i;
    }
  }
  const float2 side = float2(dot(direction, c.m_faces[face].m_right.xyz), dot(direction, c.m_faces[face].m_up.xyz)) / most;
  return faces.sample(linear, side * float2(0.5f, -0.5f) + 0.5f, uint(face));
}

// Where the ray meets the surroundings, with the distances that are stored with them.
static LibertyHit libertySurroundings(texture2d_array<float> faces, float3 origin, float3 direction,
                                      constant LibertyReflection& c) {
  const float3 start = origin - c.m_probe.xyz;
  const float b = dot(start, direction);
  float t = 8.0f;
  float4 found = 0.0f;
  for (int i = 0; i < 5; ++i) {
    found = libertyFace(faces, normalize(start + direction * t), c);
    const float far = min(found.a, 60.0f);
    t = max(-b + sqrt(max(b * b - dot(start, start) + far * far, 0.0f)), 0.05f);
  }
  return {found.rgb, 1.0f, t};
}

// Where the camera looks through a pixel at the table or, if that is not there, at the floor.
struct LibertyMirrorPlace {
  float3 view;
  float3 place;
  float  to_plane;
  float  height;
  bool   is_table;
  bool   is_used;
};

static LibertyMirrorPlace libertyMirrorPlace(uint2 id, constant LibertyReflection& c) {
  const float2 uv = (float2(id) + 0.5f - c.m_jitter) / c.m_extent;
  const float4 far = c.m_toWorld * float4((uv * 2.0f - 1.0f) * float2(1.0f, -1.0f) - c.m_halfPixel, 0.9f, 1.0f);
  LibertyMirrorPlace result;
  result.view = normalize(far.xyz / far.w - c.m_camera.xyz);
  result.is_table = false;
  result.is_used = false;
  if (result.view.y > -1.0e-4f) return result;
  for (int i = 1; i >= 0 && !result.is_used; --i) {
    result.height = i == 1 ? c.m_table.x : 0.0f;
    result.to_plane = (result.height - c.m_camera.y) / result.view.y;
    result.place = c.m_camera.xyz + result.view * result.to_plane;
    result.is_table = i == 1;
    result.is_used = result.to_plane > 0.0f && (i == 1 ? all(abs(result.place.xz) < c.m_table.yz + 0.02f) : result.to_plane < 60.0f);
  }
  return result;
}

// In scene_shaders.metal.
float4 libertyLimitLight(float4 color);

// One picture with the mirrored scenes of both.
struct LibertyMirrored {
  float4 color [[color(0)]];
  float  depth [[color(1)]];
};

fragment LibertyMirrored libertyKeepMirrored(Corner in [[stage_in]], texture2d<float> color [[texture(0)]],
                                             depth2d<float> depth [[texture(1)]],
                                             constant LibertyReflection& c [[buffer(0)]]) {
  const uint2 id = uint2(in.m_position.xy);
  if (c.m_isFloor == 0 && !libertyMirrorPlace(id, c).is_table) discard_fragment();
  return {libertyLimitLight(color.read(id)), depth.read(id)};
}

// What the floor and the table show, how far each pixel has to be blurred, and what the anti-aliasing needs: the mirrored
// world moves on the screen like a real one behind the mirror.
kernel void libertyReflection(texture2d<float> mirrored [[texture(0)]], texture2d<float> mirrored_depth [[texture(1)]],
                              texture2d<float> image [[texture(2)]], texture2d<float> image_depth [[texture(3)]],
                              texture2d_array<float> faces [[texture(4)]],
                              texture2d<float, access::write> result [[texture(5)]],
                              texture2d<float, access::write> blur [[texture(6)]],
                              texture2d<float, access::write> depth [[texture(7)]],
                              texture2d<float, access::write> last_depth [[texture(8)]],
                              texture2d<float, access::write> motion [[texture(9)]],
                              texture2d<float, access::write> unsteady [[texture(10)]],
                              constant LibertyReflection& c [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
  if (id.x >= result.get_width() || id.y >= result.get_height()) return;
  constexpr sampler linear(filter::linear, address::clamp_to_edge);
  constexpr sampler nearest(filter::nearest, address::clamp_to_edge);
  // The mirrored scene can have more pixels, and is moved by a part of one of its own.
  const float2 uv = (float2(id) + 0.5f - c.m_jitter) / c.m_extent +
                    c.m_jitter / float2(mirrored.get_width(), mirrored.get_height());
  const LibertyMirrorPlace mirror = libertyMirrorPlace(id, c);
  const float brightness = mirror.is_table ? c.m_brightness.y : c.m_brightness.x;
  if (!mirror.is_used || brightness <= 0.0f) {
    result.write(float4(0.0f), id);
    blur.write(float4(0.0f), id);
    depth.write(float4(1.0f), id);
    last_depth.write(float4(1.0f), id);
    motion.write(float4(0.0f), id);
    unsteady.write(float4(1.0f), id);
    return;
  }
  const float4 original = mirrored.sample(linear, uv);
  const float original_depth = mirrored_depth.sample(nearest, uv).r;
  const float original_distance = c.m_depthOffset / max(c.m_depthScale - original_depth, 1.0e-6f) /
                                  max(abs(dot(mirror.view, c.m_direction.xyz)), 0.05f);
  float far = clamp(original_distance - mirror.to_plane, 0.0f, 60.0f);    // behind the mirror
  float4 color = float4(original.rgb * brightness, original.a);
  float moving = original.a < 0.5f ? 0.0f : 0.5f;    // a player, whose own movement is not known here
  const float3 mirrored_view = mirror.view * float3(1.0f, -1.0f, 1.0f);
  const float way_to_table = c.m_source == kReflectionMirrored ? 0.0f : libertyWayToTable(mirror.place, mirrored_view, c);
  if (way_to_table > 0.0f && far > way_to_table) {
    color = float4(0.0f);    // the lower side of the table is dark
    far = way_to_table;
    moving = 0.0f;
  } else if (c.m_source == kReflectionFaces) {
    // The surroundings are drawn as they are below the floor; the table is higher, so its mirrored world is too.
    const LibertyHit hit = libertySurroundings(faces, mirror.place - float3(0.0f, 2.0f * mirror.height, 0.0f), mirror.view, c);
    color.rgb += hit.color * brightness * (1.0f - original.a);
    if (original.a < 0.5f) far = hit.distance;
  }
  if (c.m_source == kReflectionImage) {
    const float noise = fract(52.9829189f * fract(dot(float2(id) + 5.588238f * c.m_phase, float2(0.06711056f, 0.00583715f))));
    const LibertyHit hit = libertyRayMarch(image, image_depth, mirror.place, mirrored_view, way_to_table, noise, c);
    color.rgb = mix(color.rgb, hit.color * brightness, hit.confidence);
    if (hit.confidence > 0.5f) far = hit.distance;
  }
  result.write(color, id);
  // A rough surface scatters more the further the light has come.
  const float spread = 0.035f * far / (far + mirror.to_plane) * c.m_extent.y;
  blur.write(float4(clamp(spread, 0.0f, 24.0f * c.m_extent.y / 1080.0f)), id);

  const float4 behind = float4(mirror.place + mirror.view * far, 1.0f);
  const float4 now = c.m_viewProjection * behind, last = c.m_lastViewProjection * behind;
  const float2 movement = last.w > 1.0e-4f ? (last.xy / last.w - now.xy / now.w) * float2(0.5f, -0.5f) * c.m_extent : float2(0.0f);
  motion.write(float4(movement, 0.0f, 0.0f), id);
  depth.write(float4(saturate(now.z / now.w)), id);
  last_depth.write(float4(last.w > 1.0e-4f ? saturate(last.z / last.w) : 1.0f), id);
  unsteady.write(float4(moving), id);
}

// ── Auto HDR ─────────────────────────────────────────────────────────────────────────────────────────────────────────

// Auto HDR curve based on Filoppi/PumboAutoHDR (MIT). Dolphin applies the
// same hue-preserving luminance expansion as an HDR post-process.
float3 libertyAutoHdr(float3 encoded, float headroom) {
  const float kPaperWhite = 203.0f, kPeak = 400.0f, kShoulderStart = 0.0f, kShoulderPower = 2.5f;
  float3 color = select(pow((encoded + 0.055f) / 1.055f, float3(2.4f)), encoded / 12.92f, encoded <= 0.04045f);
  const float sdr_ratio = dot(color, float3(0.2126f, 0.7152f, 0.0722f));
  const float auto_hdr_max_white = clamp(kPeak / kPaperWhite, 1.0f, max(headroom, 1.0f));
  if (sdr_ratio > kShoulderStart && sdr_ratio > 0.000001f) {
    const float shoulder_ratio = 1.0f - max(1.0f - sdr_ratio, 0.0f) / (1.0f - kShoulderStart);
    const float extra_ratio = pow(saturate(shoulder_ratio), kShoulderPower) * (auto_hdr_max_white - 1.0f);
    color *= (sdr_ratio + extra_ratio) / sdr_ratio;
  }
  const float most = max3(color.r, color.g, color.b);
  return most > max(headroom, 1.0f) ? color * (max(headroom, 1.0f) / most) : color;
}
