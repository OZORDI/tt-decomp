/**
 * gl_textures.cpp — textures and samplers of the OpenGL renderer
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A texture of the game is a description with the bit fields of the console and memory that
 * the converter (src/installer) has put in rows and in the byte order of the host. The first use copies it to a texture of
 * OpenGL, which stays until the game writes to the memory or gives it to another resource.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/opengl/gl_objects.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

#include "platform/host_address.h"
#include "platform/xenon_format.hpp"

namespace opengl {

namespace {

/** A format of the console. Its components are counted from the lowest bit; m_channels: where OpenGL has each of them. */
struct Format {
    uint8_t m_dataFormat;
    GLenum  m_internalFormat;
    GLenum  m_format, m_type;    // of the memory; 0: compressed
    int8_t  m_channels[4];
};
const Format kFormats[] = {
    {0x02, GL_R8, GL_RED, GL_UNSIGNED_BYTE, {0, 1, 2, 3}},
    {0x04, GL_RGB565, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, {2, 1, 0, 3}},
    {0x06, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, {0, 1, 2, 3}},
    {0x07, GL_RGB10_A2, GL_RGBA, GL_UNSIGNED_INT_2_10_10_10_REV, {0, 1, 2, 3}},
    {0x0A, GL_RG8, GL_RG, GL_UNSIGNED_BYTE, {0, 1, 2, 3}},
    {0x12, GL_COMPRESSED_RGBA_S3TC_DXT1_EXT, 0, 0, {0, 1, 2, 3}},
    {0x13, GL_COMPRESSED_RGBA_S3TC_DXT3_EXT, 0, 0, {0, 1, 2, 3}},
    {0x14, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, 0, 0, {0, 1, 2, 3}},
    {0x16, GL_R32F, GL_RED, GL_FLOAT, {0, 1, 2, 3}},        // depth, only as the destination of a resolve
    {0x17, GL_R32F, GL_RED, GL_FLOAT, {0, 1, 2, 3}},        // the same with floating point
    {0x18, GL_R16, GL_RED, GL_UNSIGNED_SHORT, {0, 1, 2, 3}},
    {0x19, GL_RG16, GL_RG, GL_UNSIGNED_SHORT, {0, 1, 2, 3}},
    {0x1A, GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, {0, 1, 2, 3}},
    {0x1D, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, {0, 1, 2, 3}},
    {0x1E, GL_R16F, GL_RED, GL_HALF_FLOAT, {0, 1, 2, 3}},
    {0x1F, GL_RG16F, GL_RG, GL_HALF_FLOAT, {0, 1, 2, 3}},
    {0x20, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, {0, 1, 2, 3}},
    {0x24, GL_R32F, GL_RED, GL_FLOAT, {0, 1, 2, 3}},
    {0x25, GL_RG32F, GL_RG, GL_FLOAT, {0, 1, 2, 3}},
    {0x26, GL_RGBA32F, GL_RGBA, GL_FLOAT, {0, 1, 2, 3}},
    {0x31, GL_COMPRESSED_RG_RGTC2, 0, 0, {0, 1, 2, 3}},
    {0x3B, GL_COMPRESSED_RED_RGTC1, 0, 0, {0, 1, 2, 3}},
};

struct State {
    std::unordered_map<const D3DResource*, Texture> m_textures;
    std::unordered_map<uint64_t, GLuint>            m_samplers;
    GLuint                                          m_empty[3];
    std::vector<uint8_t>                            m_rows;
    std::mutex                                      m_mutex;        // only for m_forgotten
    std::vector<const D3DResource*>                 m_forgotten;
};

// Never destroyed: at the end of the program other threads can still draw while the static objects go away.
State& s_state = *new State();

const Format* FindFormat(uint32_t dataFormat) {
    for (const Format& format : kFormats) {
        if (format.m_dataFormat == dataFormat) {
            return &format;
        }
    }
    static uint64_t s_reported = 0;
    if ((s_reported >> dataFormat & 1) == 0) {
        s_reported |= 1ull << dataFormat;
        std::fprintf(stderr, "[opengl] textures of the format 0x%02X are not known\n", dataFormat);
    }
    return nullptr;
}

/** The swizzle of the console: 3 bits for each part of the colour; 0-3 a component, 4 zero, 5 one. */
uint32_t GetSwizzle(D3DResource& resource, int part) {
    return host::Field(resource.m_swizzle, 1 + part * 3, 3);
}

GLint GetChannel(const Format& format, uint32_t component) {
    if (component >= 4) {
        return component == 5 ? GL_ONE : GL_ZERO;
    }
    return GL_RED + format.m_channels[component];
}

void CopyWords(D3DResource& resource, uint32_t (&words)[6]) {
    const host::TextureWords source(resource);
    const uint32_t values[6] = {source.m_word0, source.m_word1, source.m_word2, source.m_word3, source.m_word4,
                                source.m_word5};
    std::memcpy(words, values, sizeof(words));
}

GLenum GetTarget(SamplerKind kind) {
    return kind == SamplerKind::kCube ? GL_TEXTURE_CUBE_MAP : kind == SamplerKind::k3D ? GL_TEXTURE_3D : GL_TEXTURE_2D;
}

/** Without contents. */
bool CreateTexture(D3DResource& resource, bool isTarget, Texture& texture) {
    const host::TextureWords words(resource);
    const Format* const pFormat = FindFormat(host::Field(words.m_word1, 0, 6));
    if (pFormat == nullptr) {
        return false;
    }
    const host::Size size = host::GetSize(resource);
    const host::ResourceType type = host::GetType(resource);
    texture.m_kind = type == host::kTypeCube ? SamplerKind::kCube
                     : type == host::kTypeVolume ? SamplerKind::k3D : SamplerKind::k2D;
    texture.m_width = size.m_width;
    texture.m_height = size.m_height;
    // OpenGL does not accept more levels than there are down to 1 x 1.
    uint32_t mostLevels = 1;
    while ((std::max({size.m_width, size.m_height, size.m_depth}) >> mostLevels) != 0) {
        ++mostLevels;
    }
    texture.m_levelCount = std::min(host::Field(words.m_word4, 6, 4) + 1, mostLevels);
    texture.m_isTarget = isTarget;
    const GLsizei levels = static_cast<GLsizei>(texture.m_levelCount);
    const GLsizei width = static_cast<GLsizei>(size.m_width);
    const GLsizei height = static_cast<GLsizei>(size.m_height);
    glCreateTextures(GetTarget(texture.m_kind), 1, &texture.m_name);
    if (texture.m_kind == SamplerKind::k3D) {
        glTextureStorage3D(texture.m_name, levels, pFormat->m_internalFormat, width, height, static_cast<GLsizei>(size.m_depth));
    } else {
        glTextureStorage2D(texture.m_name, levels, pFormat->m_internalFormat, width, height);
    }
    GLint swizzle[4];
    std::fill_n(texture.m_targetChannels, 4, -1);
    for (int part = 3; part >= 0; --part) {
        const uint32_t component = GetSwizzle(resource, part);
        swizzle[part] = GetChannel(*pFormat, component);
        if (component < 4) {
            texture.m_targetChannels[pFormat->m_channels[component]] = part;
        }
    }
    glTextureParameteriv(texture.m_name, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
    CopyWords(resource, texture.m_words);
    return true;
}

/** From the memory of the game. */
void Fill(const Texture& texture, D3DResource& resource) {
    const Format& format = *FindFormat(host::Field(host::TextureWords(resource).m_word1, 0, 6));
    const bool isCompressed = format.m_format == 0;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (uint32_t level = 0; level < texture.m_levelCount; ++level) {
        const uint32_t start = level == 0 ? resource.GetAddress() : resource.GetMipAddress();
        if (start == 0) {
            return;
        }
        const host::LevelLayout layout = host::GetLevelLayout(resource, level);
        const uint8_t* const pLevel = HostPointerTo<const uint8_t>(start) + layout.m_offset;
        const host::Size& size = layout.m_size;
        const uint32_t edge = isCompressed ? 4 : 1;
        const size_t rowSize = static_cast<size_t>((size.m_width + edge - 1) / edge) * layout.m_blockBytes;
        const uint32_t rowCount = (size.m_height + edge - 1) / edge;
        const uint32_t sliceCount = texture.m_kind == SamplerKind::kCube ? 6 : size.m_depth;
        s_state.m_rows.resize(rowSize * rowCount);
        for (uint32_t slice = 0; slice < sliceCount; ++slice) {
            for (uint32_t row = 0; row < rowCount; ++row) {
                std::memcpy(s_state.m_rows.data() + row * rowSize,
                            pLevel + static_cast<size_t>(slice) * layout.m_slicePitch + static_cast<size_t>(row) * layout.m_rowPitch,
                            rowSize);
            }
            const GLint glLevel = static_cast<GLint>(level);
            const GLint glSlice = static_cast<GLint>(slice);
            const GLsizei width = static_cast<GLsizei>(size.m_width);
            const GLsizei height = static_cast<GLsizei>(size.m_height);
            const GLsizei byteCount = static_cast<GLsizei>(s_state.m_rows.size());
            const void* const pRows = s_state.m_rows.data();
            if (texture.m_kind == SamplerKind::k2D) {
                if (isCompressed) {
                    glCompressedTextureSubImage2D(texture.m_name, glLevel, 0, 0, width, height, format.m_internalFormat,
                                                  byteCount, pRows);
                } else {
                    glTextureSubImage2D(texture.m_name, glLevel, 0, 0, width, height, format.m_format, format.m_type, pRows);
                }
            } else if (isCompressed) {
                glCompressedTextureSubImage3D(texture.m_name, glLevel, 0, 0, glSlice, width, height, 1,
                                              format.m_internalFormat, byteCount, pRows);
            } else {
                glTextureSubImage3D(texture.m_name, glLevel, 0, 0, glSlice, width, height, 1, format.m_format,
                                    format.m_type, pRows);
            }
        }
    }
}

void Remove(const D3DResource* pResource) {
    const auto found = s_state.m_textures.find(pResource);
    if (found != s_state.m_textures.end()) {
        glDeleteTextures(1, &found->second.m_name);    // drawing calls that are not finished keep it alive
        s_state.m_textures.erase(found);
    }
}

const Texture* Find(D3DResource* pResource) {
    std::vector<const D3DResource*> forgotten;
    {
        std::lock_guard<std::mutex> lock(s_state.m_mutex);
        forgotten.swap(s_state.m_forgotten);
    }
    for (const D3DResource* const pForgotten : forgotten) {
        Remove(pForgotten);
    }
    const auto found = s_state.m_textures.find(pResource);
    if (found == s_state.m_textures.end()) {
        return nullptr;
    }
    uint32_t words[6];
    CopyWords(*pResource, words);
    if (std::memcmp(words, found->second.m_words, sizeof(words)) != 0) {
        Remove(pResource);
        return nullptr;
    }
    return &found->second;
}

GLint GetAddressMode(uint32_t mode) {
    switch (mode) {
    case 0:  return GL_REPEAT;
    case 1:  return GL_MIRRORED_REPEAT;
    case 3:
    case 5:
    case 7:  return GL_MIRROR_CLAMP_TO_EDGE;
    case 6:  return GL_CLAMP_TO_BORDER;
    default: return GL_CLAMP_TO_EDGE;
    }
}

}  // namespace

const Texture* GetTexture(D3DResource* pResource) {
    if (const Texture* const pTexture = Find(pResource)) {
        return pTexture;
    }
    Texture texture{};
    if (!CreateTexture(*pResource, false, texture)) {
        return nullptr;
    }
    Fill(texture, *pResource);
    return &(s_state.m_textures[pResource] = texture);
}

const Texture* GetTargetTexture(D3DResource* pResource) {
    if (const Texture* const pTexture = Find(pResource)) {
        if (pTexture->m_isTarget) {
            return pTexture;
        }
        Remove(pResource);
    }
    Texture texture{};
    if (!CreateTexture(*pResource, true, texture)) {
        return nullptr;
    }
    return &(s_state.m_textures[pResource] = texture);
}

GLuint GetEmptyTexture(SamplerKind kind) {
    GLuint& name = s_state.m_empty[static_cast<int>(kind)];
    if (name == 0) {
        glCreateTextures(GetTarget(kind), 1, &name);
        if (kind == SamplerKind::k3D) {
            glTextureStorage3D(name, 1, GL_RGBA8, 1, 1, 1);
        } else {
            glTextureStorage2D(name, 1, GL_RGBA8, 1, 1);
        }
        glClearTexImage(name, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    return name;
}

GLuint GetSampler(const uint32_t* states) {
    const auto get = [states](uint32_t state) { return states[state / 4]; };
    const uint32_t kPoint = 0;
    const uint32_t kNoMips = 2;
    const uint32_t kAnisotropic = 4;
    const uint32_t kBorderColor = 0x0C;
    const uint32_t minFilter = get(D3DSAMP_MINFILTER);
    const uint32_t magFilter = get(D3DSAMP_MAGFILTER);
    const uint32_t mipFilter = get(D3DSAMP_MIPFILTER);
    const uint32_t anisotropy =
        minFilter == kAnisotropic ? std::min(std::max(get(D3DSAMP_MAXANISOTROPY), 1u), 16u) : 1;
    const bool hasWhiteBorder = get(kBorderColor) != 0;
    const uint64_t key = (get(D3DSAMP_ADDRESSU) & 7) | (get(D3DSAMP_ADDRESSV) & 7) << 3 |
                         (get(D3DSAMP_ADDRESSW) & 7) << 6 | (minFilter & 7) << 9 | (magFilter & 7) << 12 |
                         (mipFilter & 3) << 15 | anisotropy << 17 | (hasWhiteBorder ? 1u << 22 : 0);
    GLuint& sampler = s_state.m_samplers[key];
    if (sampler != 0) {
        return sampler;
    }
    glCreateSamplers(1, &sampler);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, GetAddressMode(get(D3DSAMP_ADDRESSU)));
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, GetAddressMode(get(D3DSAMP_ADDRESSV)));
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_R, GetAddressMode(get(D3DSAMP_ADDRESSW)));
    const bool isPoint = minFilter == kPoint;
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER,
                        mipFilter == kNoMips  ? isPoint ? GL_NEAREST : GL_LINEAR
                        : mipFilter == kPoint ? isPoint ? GL_NEAREST_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_NEAREST
                                              : isPoint ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, magFilter == kPoint ? GL_NEAREST : GL_LINEAR);
    glSamplerParameterf(sampler, GL_TEXTURE_MAX_ANISOTROPY_EXT, static_cast<float>(anisotropy));
    const float border = hasWhiteBorder ? 1.0f : 0.0f;
    const float borderColor[4] = {border, border, border, border};
    glSamplerParameterfv(sampler, GL_TEXTURE_BORDER_COLOR, borderColor);
    return sampler;
}

void ForgetTexture(const D3DResource* pResource) {
    std::lock_guard<std::mutex> lock(s_state.m_mutex);
    s_state.m_forgotten.push_back(pResource);
}

}  // namespace opengl

#endif  // TT_PLATFORM_DESKTOP
