/**
 * metal_objects.hpp — what the parts of the Metal renderer share
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. metal_renderer.mm: commands, targets and drawing; metal_textures.mm: textures and samplers;
 * metal_pipelines.mm: shaders and pipeline states. Only for files in src/platform/apple.
 */
#pragma once

#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>

#include <cstdint>
#include <memory>
#include <mutex>

#include "platform/apple/host_shader_types.h"
#include "platform/apple/soft_shadows.hpp"
#include "platform/host_display.hpp"
#include "platform/host_renderer.hpp"
#include "platform/host_scene.hpp"
#include "platform/xenon_format.hpp"

namespace metal {

/** The only device. Created at the first call; null if the system has none that fits. */
id<MTLDevice> GetDevice();
/** Where the picture is shown. Main thread. */
void SetLayer(CAMetalLayer* pLayer);

// ── Textures (metal_textures.mm) ─────────────────────────────────────────────────────────────────────────────────────

/** Lists of textures and samplers that the shaders read. The numbers are the indices of the buffers in the shaders. */
enum Heap : uint32_t { kHeap2D, kHeap2DArray, kHeap3D, kHeapCube, kHeapSampler, kHeapCount };

struct Texture {
    id<MTLTexture> m_storage;             // to write to
    id<MTLTexture> m_view;                // to read from, in the order red, green, blue, alpha
    Heap           m_heap;
    uint32_t       m_index;               // in the heap
    uint32_t       m_words[6];            // of the console's description, see host::TextureWords
    bool           m_isTarget;            // written by a resolve; the memory of the game has nothing
    int32_t        m_targetChannels[4];   // for HostCopy
    uint64_t       m_usedByEncoder;       // see UseTexture in metal_renderer.mm
    uint32_t       m_width, m_height;     // for the game; m_storage can be larger, see GetPictureSize
    std::unique_ptr<Texture> m_pReplacement;    // what the game's shaders read instead, see Replace
};

id<MTLBuffer> GetHeapBuffer(Heap heap);
/** Index 0 of the heap: nothing but zeros. */
const Texture& GetEmptyTexture(Heap heap);
/** For reading. Null if the format is not known. */
Texture* GetTexture(D3DResource* pResource);
/** As the destination of a resolve. */
Texture* GetTargetTexture(D3DResource* pResource);
/** states: 20 values, by D3DSAMPLERSTATETYPE / 4. Returns the index in the heap. */
uint32_t GetSampler(const uint32_t* states);
void     ForgetTexture(const D3DResource* pResource);
/** From the next drawing call on the shaders of the game read the replacement, until it is null. */
void     Replace(Texture& texture, id<MTLTexture> replacement);
/** A texture for the shaders of the game with this storage, whose colours are in their order. Constant parts are as in the other. */
std::unique_ptr<Texture> MakePlain(id<MTLTexture> storage, const Texture& other);
/** Destroys it when the commands so far are finished. */
void     RetireTexture(std::unique_ptr<Texture> pTexture);
/** Places in the heaps can be used again when the commands up to this fence are finished. */
void     ReleaseTextures(uint32_t finishedFence);

// ── Shaders and pipelines (metal_pipelines.mm) ───────────────────────────────────────────────────────────────────────

struct TargetFormats {
    MTLPixelFormat m_colors[4];
    MTLPixelFormat m_depthStencil;
    NSUInteger     m_sampleCount;
};

/** Buffers 0 to 4 are the heaps. */
constexpr NSUInteger kAddressesBuffer = 8;
constexpr NSUInteger kFirstStreamBuffer = 16;     // and the 15 after it; the last one is for inputs without data
constexpr NSUInteger kMissingInputsBuffer = 30;

/** Vertex inputs of 10 bits, which Metal can only read divided by 511: one bit by usage index for each usage. */
struct IntegerInputs {
    uint32_t m_texCoords, m_normals, m_binormals, m_tangents, m_blendWeights;
};

struct Pipeline {
    id<MTLRenderPipelineState> m_state;    // null if it cannot be made
    IntegerInputs              m_integerInputs;
};

uint32_t AddShader(const void* pContainer, size_t size);
/**
 * For the state of a drawing call. vertexStride: of stream 0 if it is not that of the state, or 0. pFragmentName: one of the
 * renderer's own shaders instead of that of the game; colorMask and isBlended, with the blending of the state, are for this one.
 * pVertexName: also one of the renderer's own, which reads the streams itself.
 */
const Pipeline& GetPipeline(const hostDrawState& state, const TargetFormats& formats, uint32_t vertexStride,
                            NSString* pFragmentName = nil, uint32_t colorMask = 0xF, bool isBlended = false,
                            NSString* pVertexName = nil);
/** Null: no tests, nothing is written. */
/** The depth of the velocity pass has none. */
inline bool HasStencil(MTLPixelFormat format) { return format == MTLPixelFormatDepth32Float_Stencil8; }
id<MTLDepthStencilState> GetDepthStencilState(const uint32_t* renderStates);
/**
 * For the renderer's own shaders. colorMask: only of the first colour. isBlended: by the alpha of the new colour. Each
 * fragment shader has one vertex shader.
 */
id<MTLRenderPipelineState> GetHostPipeline(NSString* pFragmentName, const TargetFormats& formats, uint32_t colorMask,
                                           bool isBlended = false, NSString* pVertexName = @"hostCover");
id<MTLComputePipelineState> GetHostKernel(NSString* pName);

// ── The picture and its scene (metal_renderer.mm) ────────────────────────────────────────────────────────────────────
// Only for callers that have the lock of the renderer.

/** Of the screen of the game. Its targets and textures of this size are as large as the picture in the window. */
constexpr uint32_t kScreenWidth = 1280;
constexpr uint32_t kScreenHeight = 720;

struct PictureSize {
    uint32_t m_width, m_height;

    bool operator==(const PictureSize& other) const { return m_width == other.m_width && m_height == other.m_height; }
};

/** What drawing calls write instead of their colour, see hostMovingThings. */
struct VelocityPass {
    hostMovingThings       m_things;
    id<MTLTexture>         m_velocity, m_depth;
    float                  m_factor;    // for the vector from the shader of the game
};

std::recursive_mutex& GetMutex();
id<MTLCommandBuffer> GetCommands();
/** needsDepth: false if nothing reads the depth of the pass any more. */
void                 EndEncoder(bool needsDepth = true);
/** Any thread. */
PictureSize GetPictureSize();

/** Where the screen of 1280 x 720 pixels with the menus lies in a layer: its corner, and the size of one of its pixels. */
struct ScreenPlace {
    double m_left, m_top, m_scale;
};
/** For a layer of this many pixels. Any thread. */
ScreenPlace GetScreenPlace(double width, double height);

constexpr MTLPixelFormat kShadowPlaneFormat = MTLPixelFormatRGBA16Float;
/** Targets of this size get the soft shadows on the table and the floor now; they need another format. */
bool        HasShadowPlanes(const host::Size& size);
PictureSize GetShadowPlaneSize();

/** With native HDR, targets and textures of the size of the screen keep what is brighter than white. */
constexpr MTLPixelFormat kLightFormat = MTLPixelFormatRGBA16Float;
bool        KeepsLight(uint32_t dataFormat, const host::Size& size);
/** Of native HDR: the brightest light for this picture, white is 1. 0 without native HDR. */
float       GetSceneHeadroom();

void        SetFit(hostPictureFit fit);
/** Until the graphics chip has finished the commands with this fence. Any thread. */
void     WaitUntilFinished(uint32_t fence);
uint32_t GetFinishedFence();
/** Seconds that the graphics chip has worked for the renderer since the start. Any thread. */
double   GetWorkTime();
/** Until EndScene the targets of the size of the screen have this size, and everything is moved by the jitter, in pixels. */
void BeginScene(PictureSize size, float jitterX, float jitterY);
/** From BeginScene on, for the mirrored scenes: their targets are as large as those of the scene and move with them. */
void EndMirroredScenes();
/** Moves nothing while it is steady. */
void SetSteady(bool isSteady);
/** What was copied from last. Null if nothing was copied. isEmpty: nothing was drawn, all pixels are those of the clear. */
void EndScene(id<MTLTexture> __strong& color, id<MTLTexture> __strong& depth, bool& hasSolids, bool& isEmpty);
/** The depth of a smaller scene in the size of the picture, for what is drawn on it. isEmpty: as from EndScene. */
void RestoreDepth(id<MTLTexture> depth, bool isEmpty);
/** Null: back to normal. */
void SetVelocityPass(const VelocityPass* pPass);
/** Only colours are written, neither depth nor alpha. */
void SetHairBehind(bool isBehind);
bool IsHairBehind();
/** See hostScene_SetCloth. The renderer adds the position in the target and the stride. */
void SetCloth(const void* pCloth, uint32_t vertexCount, const SceneCloth& cloth);
/** Before the first velocity pass of a picture and after the last one. */
void ClearVelocities();
void FinishVelocities();
/** The target of the last drawing call, if it has the size of the picture. */
id<MTLTexture> GetCurrentTarget();
/** All targets of the last drawing call, finished. False if one is missing. */
bool GetCurrentTargets(id<MTLTexture> __strong& color, id<MTLTexture> __strong& depth);
/** The next drawing call of the game covers all pixels of its target, so the old ones need not be loaded. */
void CoverNextPass();
/** Drawing calls of the game in this picture. */
uint32_t GetDrawCount();
/** Until it is null, what is drawn bends this picture, see sceneTrail. */
void SetTrailPicture(id<MTLTexture> picture);
/** What a screen can show, white is 1. */
struct Headroom {
    float m_now;          // changes with the brightness of the screen, and is 1 as long as nothing asks for more
    float m_largest;
    float m_reference;    // for a screen that is set up to show exact values, otherwise 0
};
/** The window follows the setting for HDR. Main thread. */
void UpdateHdr(const Headroom& screen);
/** For checks: writes the numbers of a picture as NAMEnumber.npy, if it is one of TT_PICTURES. */
void SaveValues(id<MTLTexture> picture, const char* pName);
/**
 * Draws over all of the textures, which have the same size. isPart: the shader leaves out some of the pixels. The constants
 * are optional.
 */
void DrawAll(NSString* pFragmentName, NSArray<id<MTLTexture>>* pDestinations, NSArray<id<MTLTexture>>* pSources,
             const void* pConstants, size_t constantsSize, bool isPart = false, bool isBlended = false);
/** The same for one texture. */
void Draw(NSString* pFragmentName, id<MTLTexture> destination, NSArray<id<MTLTexture>>* pSources, const void* pConstants,
          size_t constantsSize, bool isBlended = false);
/** A picture in tiles. Each kind of tile, see SceneTileKind, has a fragment shader of its own, or nil: not drawn. */
struct TilePass {
    NSString*      m_pVertexName;
    NSString*      m_fragmentNames[kSceneTileKindCount];
    id<MTLTexture> m_tiles;         // one pixel for each
    const void*    m_pConstants;    // of the vertex shader
    size_t         m_constantsSize;
    float          m_grow;          // pixels around each tile that are drawn as well
};
/** The constants are also those of the fragment shaders. */
void DrawTiles(const TilePass& tiles, id<MTLTexture> destination, NSArray<id<MTLTexture>>* pSources);
/** Copies all of it when somebody needs the destination, or before the renderer draws on the source. */
void CopyLate(id<MTLTexture> source, Texture& destination);
/** Makes the late copy to this texture, if there is one. */
void FinishCopy(Texture& texture);
/** Something else will be all over the texture, or nobody reads it any more. */
void DropCopy(const Texture& texture);
/** The texture in the order red, green, blue: without the copy if its source is the same. */
id<MTLTexture> GetReadable(Texture& texture);

// ── Pictures in pairs (metal_presenter.mm) ───────────────────────────────────────────────────────────────────────────

struct PicturePair {
    id<MTLTexture> m_generated, m_rendered;
};
/**
 * Textures as large as the window for the next two pictures. Waits while all of them are in use. isPaced: it has its share of
 * the time like those with a generated picture; the others are shown as soon as they are finished.
 */
PicturePair BeginPair(CAMetalLayer* pLayer, bool hasGenerated, bool isPaced);
/** Another thread shows them as soon as the commands with this fence are finished. */
void ShowPair(uint32_t fence, uint32_t picture);
/** Waits until all of them are shown. The textures go away, and nothing uses the layer any more. */
void FinishPairs();

}  // namespace metal
