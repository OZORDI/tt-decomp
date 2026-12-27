/**
 * metal_pipelines.mm — shaders and pipeline states of the Metal renderer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. No shader is compiled here: the installer makes a library of each shader of the game
 * (device_shaders.mm), or a developer one of all (tools/assets/shader_library.py), and the build one of host_shaders.metal.
 * A pipeline state combines two shaders with the vertex format, the formats of the targets and the blending; it is made at
 * its first use.
 */
#include "platform/apple/app_files.hpp"
#include "platform/host_files.h"
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/apple/device_shaders.hpp"
#include "platform/apple/metal_objects.hpp"

#include <CommonCrypto/CommonDigest.h>
#include <TargetConditionals.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include <unistd.h>

// The library of host_shaders.metal; the build makes this list of its bytes, see CMakeLists.txt.
alignas(16) static const unsigned char kHostShaderLibrary[] = {
#include "host_shaders.inc"
};

namespace metal {

namespace {

// Function constant 0 of the game's shaders
constexpr uint32_t kAlphaTest = 1 << 1;
constexpr uint32_t kAlphaFunctionShift = 8;

struct Shader {
    std::string                                   m_name;
    id<MTLLibrary>                                m_library;      // null until it is needed
    std::unordered_map<uint32_t, id<MTLFunction>> m_functions;    // by function constant 0
};

struct PipelineKey {
    uint32_t m_vertexShader, m_pixelShader;
    uint32_t m_alphaTest;                     // function constant 0
    uint32_t m_isBlending, m_sourceColor, m_destinationColor, m_colorOperation;
    uint32_t m_sourceAlpha, m_destinationAlpha, m_alphaOperation;
    uint32_t m_colorMasks[4];
    uint32_t m_formats[5];
    uint32_t m_sampleCount;
    uint32_t m_strides[16];
};

struct State {
    id<MTLLibrary>                                        m_gameLibrary;    // of a developer; null if each shader has its own
    std::string                                           m_shaderFolder;
    id<MTLLibrary>                                        m_hostLibrary;
    bool                                                  m_isLoaded;
    std::vector<Shader>                                   m_shaders;    // number - 1
    std::unordered_map<std::string, uint32_t>             m_shaderNumbers;
    std::unordered_map<std::string, Pipeline>             m_pipelines;
    std::unordered_map<uint64_t, id<MTLDepthStencilState>> m_depthStencilStates;
    std::unordered_map<std::string, id<MTLRenderPipelineState>> m_hostPipelines;
    std::unordered_map<std::string, id<MTLComputePipelineState>> m_hostKernels;
};

// Never destroyed: at the end of the program other threads can still draw while the static objects go away.
State& s_state = *new State();

std::string GetLibraryPath() {
#if TARGET_OS_IOS
    const char* const pPlatform = "ios";
#else
    const char* const pPlatform = "macos";
#endif
    return std::string(appFiles_GetConvertedFolder()) + "/../shaders/shaders-" + pPlatform + ".metallib";
}

void Load() {
    if (s_state.m_isLoaded) {
        return;
    }
    s_state.m_isLoaded = true;
    id<MTLDevice> const device = GetDevice();
    NSError* error = nil;
    dispatch_data_t const data = dispatch_data_create(
        kHostShaderLibrary, sizeof(kHostShaderLibrary), nullptr, ^{});    // the memory is a part of the program
    s_state.m_hostLibrary = [device newLibraryWithData:data error:&error];
    if (s_state.m_hostLibrary == nil) {
        std::fprintf(stderr, "[metal] the renderer's own shaders: %s\n", error.localizedDescription.UTF8String);
    }

    s_state.m_shaderFolder = deviceShaders_GetFolder();
    const std::string path = GetLibraryPath();
    if (access(path.c_str(), F_OK) == 0) {
        error = nil;
        id<MTLLibrary> const library = [device newLibraryWithURL:[NSURL fileURLWithPath:@(path.c_str())] error:&error];
        NSString* const version = [NSString stringWithFormat:@"shader_library_version_%d", kShaderVersion];
        if (library == nil) {
            std::fprintf(stderr, "[host] %s cannot be used: %s\n", path.c_str(), error.localizedDescription.UTF8String);
        } else if (![library.functionNames containsObject:version]) {
            std::fprintf(stderr, "[host] %s cannot be used: another version of the converter has written it\n", path.c_str());
        } else {
            s_state.m_gameLibrary = library;
        }
    }
    if (s_state.m_gameLibrary != nil || deviceShaders_IsComplete(s_state.m_shaderFolder)) {
        return;
    }
    std::fprintf(stderr, "[host] Nothing will be drawn. Run in the folder of the project: "
                         "python3 -m tools.assets.shader_library\n");
    if (hostFiles_HasArchives()) {
        std::_Exit(2);    // the stand-in files have no shaders of the game
    }
}

/** The library with a shader. That of all shaders does not have those of a mod. */
id<MTLLibrary> GetLibrary(Shader& shader) {
    if (shader.m_library == nil) {
        NSString* const name = @(shader.m_name.c_str());
        shader.m_library = [s_state.m_gameLibrary.functionNames containsObject:name]
            ? s_state.m_gameLibrary : deviceShaders_Load(shader.m_name, s_state.m_shaderFolder);
    }
    return shader.m_library;
}

id<MTLFunction> GetFunction(uint32_t number, uint32_t constant) {
    if (number == 0 || number > s_state.m_shaders.size()) {
        return nil;
    }
    Shader& shader = s_state.m_shaders[number - 1];
    const auto found = shader.m_functions.find(constant);
    if (found != shader.m_functions.end()) {
        return found->second;
    }
    MTLFunctionConstantValues* const constants = [MTLFunctionConstantValues new];
    [constants setConstantValue:&constant type:MTLDataTypeUInt atIndex:0];
    NSError* error = nil;
    id<MTLFunction> const function = [GetLibrary(shader) newFunctionWithName:@(shader.m_name.c_str())
                                                                 constantValues:constants error:&error];
    if (function == nil) {
        std::fprintf(stderr, "[metal] shader %s: %s\n", shader.m_name.c_str(),
                     error != nil ? error.localizedDescription.UTF8String : "not in the library");
    }
    shader.m_functions[constant] = function;
    return function;
}

/** Number of a vertex input in the shaders, see USAGE_LOCATIONS in XenosRecomp. */
int GetInputNumber(uint32_t usage, uint32_t usageIndex) {
    struct Range {
        uint8_t m_usage, m_firstIndex, m_count, m_number;
    };
    static const Range kRanges[] = {
        {0, 0, 4, 0},     // position
        {3, 0, 4, 4},     // normal
        {6, 0, 4, 8},     // tangent
        {7, 0, 1, 12},    // binormal
        {5, 0, 4, 13},    // texture coordinates
        {10, 0, 1, 17},   // colour
        {2, 0, 1, 18},    // numbers of the bones
        {1, 0, 1, 19},    // weights of the bones
        {5, 4, 11, 20},
    };
    for (const Range& range : kRanges) {
        if (usage == range.m_usage && usageIndex >= range.m_firstIndex &&
            usageIndex < static_cast<uint32_t>(range.m_firstIndex + range.m_count)) {
            return static_cast<int>(range.m_number + usageIndex - range.m_firstIndex);
        }
    }
    return -1;
}

constexpr uint32_t kPackedIntegers = 0x1A2387;    // 10, 10, 10 and 2 bits, signed, not divided by anything

MTLVertexFormat GetVertexFormat(uint32_t type) {
    switch (type) {
    case 0x2C83A4:        return MTLVertexFormatFloat;
    case 0x2C23A5:        return MTLVertexFormatFloat2;
    case 0x2A23B9:        return MTLVertexFormatFloat3;
    case 0x1A23A6:        return MTLVertexFormatFloat4;
    case 0x182886:        return MTLVertexFormatUChar4Normalized_BGRA;
    case kPackedIntegers: return MTLVertexFormatInt1010102Normalized;
    case 0x2C235F:        return MTLVertexFormatHalf2;
    case 0x1A2360:        return MTLVertexFormatHalf4;
    default:              return MTLVertexFormatInvalid;
    }
}

void MarkInteger(IntegerInputs& inputs, uint32_t usage, uint32_t usageIndex) {
    const uint32_t bit = 1u << usageIndex;
    switch (usage) {
    case 1: inputs.m_blendWeights |= bit; break;
    case 3: inputs.m_normals |= bit; break;
    case 5: inputs.m_texCoords |= bit; break;
    case 6: inputs.m_tangents |= bit; break;
    case 7: inputs.m_binormals |= bit; break;
    default: break;
    }
}

MTLVertexDescriptor* GetVertexDescriptor(const hostDrawState& state, const uint32_t (&strides)[16],
                                         id<MTLFunction> function, IntegerInputs& integerInputs) {
    MTLVertexDescriptor* const descriptor = [MTLVertexDescriptor vertexDescriptor];
    uint32_t given = 0;
    for (uint32_t i = 0; i < state.m_vertexElementCount; ++i) {
        const D3DVERTEXELEMENT9& element = state.m_pVertexElements[i];
        const int number = GetInputNumber(element.m_usage, element.m_usageIndex);
        const MTLVertexFormat format = GetVertexFormat(element.m_type);
        if (number < 0 || number > 30 || element.m_stream > 13 || strides[element.m_stream] == 0) {
            continue;
        }
        if (format == MTLVertexFormatInvalid) {
            std::fprintf(stderr, "[metal] vertex inputs of the type 0x%X are not known\n", element.m_type);
            continue;
        }
        if (element.m_type == kPackedIntegers) {
            MarkInteger(integerInputs, element.m_usage, element.m_usageIndex);
        }
        const NSUInteger buffer = kFirstStreamBuffer + element.m_stream;
        descriptor.attributes[number].format = format;
        descriptor.attributes[number].offset = element.m_offset;
        descriptor.attributes[number].bufferIndex = buffer;
        descriptor.layouts[buffer].stride = strides[element.m_stream];
        given |= 1u << number;
    }
    for (MTLVertexAttribute* attribute in function.vertexAttributes) {
        const NSUInteger number = attribute.attributeIndex;
        if (!attribute.active || number > 30 || (given >> number & 1) != 0) {
            continue;
        }
        // The console reads 0, 0, 0, 1 where the declaration has nothing.
        descriptor.attributes[number].format = MTLVertexFormatFloat4;
        descriptor.attributes[number].offset = 0;
        descriptor.attributes[number].bufferIndex = kMissingInputsBuffer;
        descriptor.layouts[kMissingInputsBuffer].stride = 16;
        descriptor.layouts[kMissingInputsBuffer].stepFunction = MTLVertexStepFunctionConstant;
        descriptor.layouts[kMissingInputsBuffer].stepRate = 0;
    }
    return descriptor;
}

MTLBlendFactor GetBlendFactor(uint32_t blend) {
    switch (blend) {
    case 0:  return MTLBlendFactorZero;
    case 4:  return MTLBlendFactorSourceColor;
    case 5:  return MTLBlendFactorOneMinusSourceColor;
    case 6:  return MTLBlendFactorSourceAlpha;
    case 7:  return MTLBlendFactorOneMinusSourceAlpha;
    case 8:  return MTLBlendFactorDestinationColor;
    case 9:  return MTLBlendFactorOneMinusDestinationColor;
    case 10: return MTLBlendFactorDestinationAlpha;
    case 11: return MTLBlendFactorOneMinusDestinationAlpha;
    case 12: return MTLBlendFactorBlendColor;
    case 13: return MTLBlendFactorOneMinusBlendColor;
    case 14: return MTLBlendFactorBlendAlpha;
    case 15: return MTLBlendFactorOneMinusBlendAlpha;
    case 16: return MTLBlendFactorSourceAlphaSaturated;
    default: return MTLBlendFactorOne;
    }
}

MTLBlendOperation GetBlendOperation(uint32_t operation) {
    switch (operation) {
    case 1:  return MTLBlendOperationSubtract;
    case 2:  return MTLBlendOperationMin;
    case 3:  return MTLBlendOperationMax;
    case 4:  return MTLBlendOperationReverseSubtract;
    default: return MTLBlendOperationAdd;
    }
}

/** The console counts red, green, blue, alpha from the lowest bit. */
MTLColorWriteMask GetColorMask(uint32_t mask) {
    return ((mask & 1) != 0 ? MTLColorWriteMaskRed : 0) | ((mask & 2) != 0 ? MTLColorWriteMaskGreen : 0) |
           ((mask & 4) != 0 ? MTLColorWriteMaskBlue : 0) | ((mask & 8) != 0 ? MTLColorWriteMaskAlpha : 0);
}

void SetFormats(MTLRenderPipelineDescriptor* descriptor, const TargetFormats& formats) {
    for (int i = 0; i < 4; ++i) {
        descriptor.colorAttachments[i].pixelFormat = formats.m_colors[i];
    }
    descriptor.depthAttachmentPixelFormat = formats.m_depthStencil;
    descriptor.stencilAttachmentPixelFormat =
        HasStencil(formats.m_depthStencil) ? formats.m_depthStencil : MTLPixelFormatInvalid;
    descriptor.rasterSampleCount = formats.m_sampleCount;
}

std::string ToKey(const void* pData, size_t size) {
    return std::string(static_cast<const char*>(pData), size);
}

}  // namespace

uint32_t AddShader(const void* pContainer, size_t size) {
    const bool isVertexShader = (static_cast<const uint8_t*>(pContainer)[3] & 1) != 0;
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256(pContainer, static_cast<CC_LONG>(size), digest);
    char name[20] = {isVertexShader ? 'v' : 'p', 's', '_'};
    for (int i = 0; i < 8; ++i) {
        std::snprintf(name + 3 + i * 2, 3, "%02x", digest[i]);
    }
    const auto found = s_state.m_shaderNumbers.find(name);
    if (found != s_state.m_shaderNumbers.end()) {
        return found->second;
    }
    s_state.m_shaders.push_back({name, nil, {}});
    const uint32_t number = static_cast<uint32_t>(s_state.m_shaders.size());
    s_state.m_shaderNumbers[name] = number;
    return number;
}

const Pipeline& GetPipeline(const hostDrawState& state, const TargetFormats& formats, uint32_t vertexStride,
                            NSString* pFragmentName, uint32_t colorMask, bool isBlended, NSString* pVertexName) {
    Load();
    const auto get = [&state](uint32_t renderState) { return state.m_pRenderStates[renderState / 4]; };
    PipelineKey key{};
    key.m_vertexShader = state.m_vertexShader;
    key.m_pixelShader = state.m_pixelShader;
    if (pFragmentName == nil && get(D3DRS_ALPHATESTENABLE) != 0) {
        key.m_alphaTest = kAlphaTest | (get(D3DRS_ALPHAFUNC) & 7) << kAlphaFunctionShift;
    }
    if (pFragmentName == nil && get(D3DRS_ALPHATOMASKENABLE) != 0) {
        constexpr uint32_t kGreaterOrEqual = 6;
        key.m_alphaTest = kAlphaTest | kGreaterOrEqual << kAlphaFunctionShift;    // see GetAlphaThreshold
    }
    const uint32_t kSeparateAlpha = 0x40;
    const uint32_t kSourceAlpha = 0x54;
    const uint32_t kDestinationAlpha = 0x58;
    const uint32_t kAlphaOperation = 0x5C;
    if ((pFragmentName == nil || isBlended) && get(D3DRS_ALPHABLENDENABLE) != 0) {
        const bool isSeparate = get(kSeparateAlpha) != 0;
        key.m_isBlending = 1;
        key.m_sourceColor = get(D3DRS_SRCBLEND);
        key.m_destinationColor = get(D3DRS_DESTBLEND);
        key.m_colorOperation = get(D3DRS_BLENDOP);
        key.m_sourceAlpha = get(isSeparate ? kSourceAlpha : D3DRS_SRCBLEND);
        key.m_destinationAlpha = get(isSeparate ? kDestinationAlpha : D3DRS_DESTBLEND);
        key.m_alphaOperation = get(isSeparate ? kAlphaOperation : D3DRS_BLENDOP);
    }
    if (GetSoftShadows().m_planeMode == kPlaneCasters) {
        const uint32_t kMax = 3;    // the lowest caster, see liberty_shadows.metal
        key.m_isBlending = 1;
        key.m_colorOperation = key.m_alphaOperation = kMax;
    }
    for (uint32_t i = 0; i < 4; ++i) {
        const bool isUsed = formats.m_colors[i] != MTLPixelFormatInvalid;
        key.m_colorMasks[i] = isUsed ? get(D3DRS_COLORWRITEENABLE + i * 4) & (IsHairBehind() ? 0x7 : 0xF) : 0;
        key.m_formats[i] = static_cast<uint32_t>(formats.m_colors[i]);
    }
    key.m_formats[4] = static_cast<uint32_t>(formats.m_depthStencil);
    key.m_sampleCount = formats.m_sampleCount;
    for (int i = 0; i < 16; ++i) {
        key.m_strides[i] = state.m_streams[i].m_address != 0 ? state.m_streams[i].m_stride : 0;
    }
    if (vertexStride != 0) {
        key.m_strides[0] = vertexStride;
    }
    // The elements are compared part by part: the structure has a byte that nobody sets.
    std::string text = ToKey(&key, sizeof(key));
    for (uint32_t i = 0; i < state.m_vertexElementCount; ++i) {
        const D3DVERTEXELEMENT9& element = state.m_pVertexElements[i];
        const uint32_t parts[4] = {element.m_stream, element.m_offset, element.m_type,
                                   static_cast<uint32_t>(element.m_usage << 8 | element.m_usageIndex)};
        text += ToKey(parts, sizeof(parts));
    }
    if (pFragmentName != nil) {
        text += pFragmentName.UTF8String + std::to_string(colorMask);
    }
    if (pVertexName != nil) {
        text += pVertexName.UTF8String;
    }
    const auto found = s_state.m_pipelines.find(text);
    if (found != s_state.m_pipelines.end()) {
        return found->second;
    }

    Pipeline& pipeline = s_state.m_pipelines[text];
    pipeline = {};
    id<MTLFunction> const vertexFunction = pVertexName != nil
        ? [s_state.m_hostLibrary newFunctionWithName:pVertexName] : GetFunction(state.m_vertexShader, 0);
    id<MTLFunction> const pixelFunction = pFragmentName != nil
        ? [s_state.m_hostLibrary newFunctionWithName:pFragmentName] : GetFunction(state.m_pixelShader, key.m_alphaTest);
    if (vertexFunction == nil || ((state.m_pixelShader != 0 || pFragmentName != nil) && pixelFunction == nil)) {
        return pipeline;
    }
    MTLRenderPipelineDescriptor* const descriptor = [MTLRenderPipelineDescriptor new];
    descriptor.label = [NSString stringWithFormat:@"%@ %@", vertexFunction.name,
                                                  pixelFunction != nil ? pixelFunction.name : @"-"];
    descriptor.vertexFunction = vertexFunction;
    descriptor.fragmentFunction = pixelFunction;
    if (pVertexName == nil) {
        descriptor.vertexDescriptor =
            GetVertexDescriptor(state, key.m_strides, vertexFunction, pipeline.m_integerInputs);
    }
    SetFormats(descriptor, formats);
    for (int i = 0; i < 4; ++i) {
        MTLRenderPipelineColorAttachmentDescriptor* const color = descriptor.colorAttachments[i];
        color.writeMask = GetColorMask(pFragmentName != nil ? colorMask : key.m_colorMasks[i]);
        color.blendingEnabled = key.m_isBlending != 0 && formats.m_colors[i] != MTLPixelFormatInvalid;
        color.sourceRGBBlendFactor = GetBlendFactor(key.m_sourceColor);
        color.destinationRGBBlendFactor = GetBlendFactor(key.m_destinationColor);
        color.rgbBlendOperation = GetBlendOperation(key.m_colorOperation);
        color.sourceAlphaBlendFactor = GetBlendFactor(key.m_sourceAlpha);
        color.destinationAlphaBlendFactor = GetBlendFactor(key.m_destinationAlpha);
        color.alphaBlendOperation = GetBlendOperation(key.m_alphaOperation);
    }
    NSError* error = nil;
    pipeline.m_state = [GetDevice() newRenderPipelineStateWithDescriptor:descriptor error:&error];
    if (pipeline.m_state == nil) {
        std::fprintf(stderr, "[metal] pipeline %s: %s\n", descriptor.label.UTF8String,
                     error.localizedDescription.UTF8String);
    }
    return pipeline;
}

id<MTLDepthStencilState> GetDepthStencilState(const uint32_t* renderStates) {
    const auto get = [renderStates](uint32_t renderState) { return renderStates[renderState / 4]; };
    const uint32_t kStencilFail = 0x74;
    const uint32_t kStencilDepthFail = 0x78;
    const uint32_t kStencilMask = 0x88;
    const uint32_t kStencilWriteMask = 0x8C;
    const bool testsDepth = renderStates != nullptr && get(D3DRS_ZENABLE) != 0;
    const bool usesStencil = renderStates != nullptr && get(D3DRS_STENCILENABLE) != 0;
    // Light that is added hides nothing. The game lets the flash of a hit write depth, and the fog behind it is missing in a
    // whole square then.
    const uint32_t kOne = 1;
    const bool addsLight = testsDepth && get(D3DRS_ALPHABLENDENABLE) != 0 && get(D3DRS_DESTBLEND) == kOne;
    const bool writesDepth = testsDepth && get(D3DRS_ZWRITEENABLE) != 0 && !addsLight && !IsHairBehind();
    // The numbers of the comparisons and of the stencil operations are the same in Metal.
    uint64_t key = testsDepth ? 1 | (get(D3DRS_ZFUNC) & 7) << 1 | (writesDepth ? 1 << 4 : 0) : 0;
    if (usesStencil) {
        key |= 1 << 5 | (get(D3DRS_STENCILFUNC) & 7) << 6 | (get(kStencilFail) & 7) << 9 |
               (get(kStencilDepthFail) & 7) << 12 | (get(D3DRS_STENCILPASS) & 7) << 15 |
               static_cast<uint64_t>(get(kStencilMask) & 0xFF) << 24 |
               static_cast<uint64_t>(get(kStencilWriteMask) & 0xFF) << 32;
    }
    const auto found = s_state.m_depthStencilStates.find(key);
    if (found != s_state.m_depthStencilStates.end()) {
        return found->second;
    }
    MTLDepthStencilDescriptor* const descriptor = [MTLDepthStencilDescriptor new];
    descriptor.depthCompareFunction =
        testsDepth ? static_cast<MTLCompareFunction>(get(D3DRS_ZFUNC) & 7) : MTLCompareFunctionAlways;
    descriptor.depthWriteEnabled = writesDepth;
    if (usesStencil) {
        MTLStencilDescriptor* const stencil = [MTLStencilDescriptor new];
        stencil.stencilCompareFunction = static_cast<MTLCompareFunction>(get(D3DRS_STENCILFUNC) & 7);
        stencil.stencilFailureOperation = static_cast<MTLStencilOperation>(get(kStencilFail) & 7);
        stencil.depthFailureOperation = static_cast<MTLStencilOperation>(get(kStencilDepthFail) & 7);
        stencil.depthStencilPassOperation = static_cast<MTLStencilOperation>(get(D3DRS_STENCILPASS) & 7);
        stencil.readMask = get(kStencilMask) & 0xFF;
        stencil.writeMask = get(kStencilWriteMask) & 0xFF;
        descriptor.frontFaceStencil = stencil;
        descriptor.backFaceStencil = stencil;
    }
    id<MTLDepthStencilState> const depthStencilState = [GetDevice() newDepthStencilStateWithDescriptor:descriptor];
    s_state.m_depthStencilStates[key] = depthStencilState;
    return depthStencilState;
}

id<MTLRenderPipelineState> GetHostPipeline(NSString* pFragmentName, const TargetFormats& formats, uint32_t colorMask,
                                           bool isBlended, NSString* pVertexName) {
    Load();
    const std::string key = std::string(pFragmentName != nil ? pFragmentName.UTF8String : "-") + '/' +
                            std::to_string(colorMask) + (isBlended ? "b" : "") + ToKey(&formats, sizeof(formats));
    const auto found = s_state.m_hostPipelines.find(key);
    if (found != s_state.m_hostPipelines.end()) {
        return found->second;
    }
    MTLRenderPipelineDescriptor* const descriptor = [MTLRenderPipelineDescriptor new];
    descriptor.label = pFragmentName != nil ? pFragmentName : @"depth only";    // Metal ends the program for nil
    descriptor.vertexFunction = [s_state.m_hostLibrary newFunctionWithName:pVertexName];
    descriptor.fragmentFunction = pFragmentName != nil ? [s_state.m_hostLibrary newFunctionWithName:pFragmentName] : nil;
    SetFormats(descriptor, formats);
    for (int i = 0; i < 4; ++i) {
        descriptor.colorAttachments[i].writeMask = GetColorMask(colorMask >> (i * 4) & 0xF);
    }
    if (isBlended) {
        MTLRenderPipelineColorAttachmentDescriptor* const color = descriptor.colorAttachments[0];
        color.blendingEnabled = YES;
        color.sourceRGBBlendFactor = MTLBlendFactorSourceAlpha;
        color.destinationRGBBlendFactor = MTLBlendFactorOneMinusSourceAlpha;
        color.sourceAlphaBlendFactor = MTLBlendFactorZero;
        color.destinationAlphaBlendFactor = MTLBlendFactorOne;
    }
    NSError* error = nil;
    id<MTLRenderPipelineState> const pipeline = [GetDevice() newRenderPipelineStateWithDescriptor:descriptor error:&error];
    if (pipeline == nil) {
        std::fprintf(stderr, "[metal] %s: %s\n", key.c_str(), error.localizedDescription.UTF8String);
    }
    s_state.m_hostPipelines[key] = pipeline;
    return pipeline;
}

id<MTLComputePipelineState> GetHostKernel(NSString* pName) {
    Load();
    const std::string key = pName.UTF8String;
    const auto found = s_state.m_hostKernels.find(key);
    if (found != s_state.m_hostKernels.end()) {
        return found->second;
    }
    NSError* error = nil;
    id<MTLFunction> const function = [s_state.m_hostLibrary newFunctionWithName:pName];
    id<MTLComputePipelineState> const pipeline =
        function != nil ? [GetDevice() newComputePipelineStateWithFunction:function error:&error] : nil;
    if (pipeline == nil) {
        std::fprintf(stderr, "[metal] %s: %s\n", key.c_str(),
                     error != nil ? error.localizedDescription.UTF8String : "not in the library");
    }
    s_state.m_hostKernels[key] = pipeline;
    return pipeline;
}

}  // namespace metal

#endif  // TT_PLATFORM_APPLE
