// liberty_effects.metal — temporal anti-aliasing, depth of field and bloom from LibertyRecomp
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
//
// Nothing else in the project depends on it: without this file these three effects are missing, and the original ones stay.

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
