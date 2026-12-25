/**
 * rm_ptx_birth.cpp — how particles start and how they change
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rm_ptx.hpp"

#include <cstring>

#include "rage/data/dat_parser.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/grmodel/grm_shader_group.hpp"
#include "rm_ptx_keys.hpp"

extern "C" void rage_DebugLog(const char* format, ...);    // @ 0x8240E6D0, empty in the shipped game

// ── Keys ─────────────────────────────────────────────────────────────────────────────────────────

/** rmPtxKey::ComputeRates @ 0x824291C0 | size: 0x278 (was fiAsciiTokenizer_91C0_wrh) */
void rmPtxKey::ComputeRates(const rmPtxKey& next) {
    const float scale = 1.0f / (next.m_sprite.m_time - m_sprite.m_time);
    for (int i = 0; i < 3; ++i) {
        m_accelerationRate[i] = (next.m_acceleration[i] - m_acceleration[i]) * scale;
        m_dragRate[i] = (next.m_drag[i] - m_drag[i]) * scale;
    }
    m_accelerationRate[3] = 1.0f;
    m_dragRate[3] = 1.0f;
    m_sprite.m_halfWidthRate = (next.m_sprite.m_halfWidth - m_sprite.m_halfWidth) * scale;
    m_sprite.m_halfHeightRate = (next.m_sprite.m_halfHeight - m_sprite.m_halfHeight) * scale;
    m_sprite.m_angleRate = (next.m_sprite.m_angle - m_sprite.m_angle) * scale;
    m_sprite.m_reservedAfterAngleRate = 1.0f;
    for (int i = 0; i < 4; ++i) {
        m_sprite.m_colorRate[i] = (next.m_sprite.m_color[i] - m_sprite.m_color[i]) * scale;
    }
}

/** rmPtxKeyframe::Add @ 0x82429E88 | size: 0x1B0 (was fiAsciiTokenizer_9E88_w) */
void rmPtxKeyframe::Add(float time, const rage::cmVec4& size, const rage::cmVec4& color,
                        const rage::cmVec4& acceleration, const rage::cmVec4& drag) {
    rmPtxKey& key = rmPtxFindOrInsertKey(m_keys, time);
    key.m_sprite.m_time = time;
    std::memcpy(&key.m_sprite.m_halfWidth, &size, sizeof(size));    // with the unused fourth value
    std::memcpy(key.m_sprite.m_color, &color, sizeof(color));
    std::memcpy(key.m_acceleration, &acceleration, sizeof(acceleration));
    std::memcpy(key.m_drag, &drag, sizeof(drag));
    ComputeRates();
}

/** rmPtxKeyframe::ComputeRates @ 0x8242A038 | size: 0x5C (was fiAsciiTokenizer_A038_wrh) */
void rmPtxKeyframe::ComputeRates() {
    for (int i = 0; i < m_keys.GetCount() - 1; ++i) {
        m_keys[i].ComputeRates(m_keys[i + 1]);
    }
}

/** rmPtxRates::Add @ 0x82428DC8 | size: 0x12C */
void rmPtxRates::Add(float time, float rate) {
    rmPtxRateKey& key = rmPtxFindOrInsertKey(m_keys, time);
    key.m_time = time;
    key.m_rate = rate;
    ComputeSlopes();
}

/** rmPtxRates::ComputeSlopes @ 0x82428EF8 | size: 0x6C */
void rmPtxRates::ComputeSlopes() {
    for (int i = 0; i < m_keys.GetCount() - 1; ++i) {
        rmPtxRateKey& key = m_keys[i];
        const rmPtxRateKey& next = m_keys[i + 1];
        key.m_slope = 1.0f / (next.m_time - key.m_time) * (next.m_rate - key.m_rate);
    }
}

// ── rmPtxBirth ───────────────────────────────────────────────────────────────────────────────────

/** rmPtxBirth::~rmPtxBirth @ 0x824294F8 | size: 0x108 (was rage_94F8) */
rmPtxBirth::~rmPtxBirth() {
    ::operator delete[](m_pFrames);
    delete m_pShader;
    // Only a birth that was not read from a file would own its group.
    if (std::strcmp(m_name, "Untitled Birth") == 0) {
        delete[] m_pShaderGroup;
    }
    m_pShaderGroup = nullptr;
}

/** rmPtxBirth::Create @ 0x824297C0 | size: 0x11C (was rmPtxBirth_ctor_97C0) */
rmPtxBirth* rmPtxBirth::Create(const char* pName, grmShaderGroup* pShaderGroup) {
    if (pShaderGroup == nullptr) {
        rage_DebugLog("[rmPtxBirth] NULL shader group passed, birth cannot be loaded");
        return nullptr;
    }
    auto* pBirth = new rmPtxBirth;
    pBirth->m_pShaderGroup = pShaderGroup;
    bool isLoaded = false;
    if (pBirth->Read(pName)) {
        if (pBirth->m_pShaderGroup == nullptr) {
            rage_DebugLog("[rmPtxBirth] m_ShaderGroup is NULL, birth cannot be loaded from file");
        } else {
            pBirth->LoadShader(pName);
            isLoaded = true;
        }
    }
    if (!isLoaded) {
        delete pBirth;
        pBirth = nullptr;
    }
    return pBirth;
}

/** rmPtxBirth::LoadShader @ 0x824298E0 | size: 0x84 */
bool rmPtxBirth::LoadShader(const char* pName) {
    m_pShader = g_pGrmShaderFactory->Create("rmptx.shadert", 0, nullptr);
    m_pShader->Load(pName, 0, nullptr, nullptr);
    return true;
}

/** rmPtxBirth::CreateFrames @ 0x82429600 | size: 0x1BC (was cmOperatorCtor_9600_w) */
void rmPtxBirth::CreateFrames() {
    ::operator delete[](m_pFrames);
    m_pFrames = new grcSpriteFrame[m_rowCount * m_columnCount];
    const float width = 1.0f / static_cast<float>(m_columnCount);
    const float height = 1.0f / static_cast<float>(m_rowCount);
    for (int row = 0; row < m_rowCount; ++row) {
        for (int column = 0; column < m_columnCount; ++column) {
            grcSpriteFrame& frame = m_pFrames[row * m_columnCount + column];
            frame.m_left = static_cast<float>(column) * width;
            frame.m_top = static_cast<float>(row) * height;
            frame.m_right = static_cast<float>(column + 1) * width;
            frame.m_bottom = static_cast<float>(row + 1) * height;
        }
    }
}

/** rmPtxBirth::AddValues @ 0x82429968 | size: 0x1F4 (was pongHairData_9968_fw) */
void rmPtxBirth::AddValues(rage::datParser& parser) {
    using Record = rage::datParserRecord;
    parser.AddValue(Record::kInt, "NumPoints", &m_maxParticles);
    parser.AddValue(Record::kFloat, "Life", &m_life);
    parser.AddValue(Record::kFloat, "LifeVar", &m_lifeVariance);
    parser.AddValue(Record::kVector3, "PositionVar", &m_positionVariance);
    parser.AddValue(Record::kVector3, "Velocity", &m_velocity);
    parser.AddValue(Record::kVector3, "VelocityVar", &m_velocityVariance);
    parser.AddValue(Record::kFloat, "Rate", &m_rate);
    parser.AddValue(Record::kBool, "Recycle", &m_recycles);
    parser.AddValue(Record::kBool, "UseShadowBox", &m_usesShadowBox);
    parser.AddValue(Record::kFloat, "MinShadowMod", &m_minShadow);
    parser.AddValue(Record::kInt, "NumTextureTilesX", &m_columnCount);
    parser.AddValue(Record::kInt, "NumTextureTilesY", &m_rowCount);
    parser.AddValue(Record::kInt, "StartTextureTile", &m_startFrame);
    parser.AddValue(Record::kInt, "EndTextureTile", &m_endFrame);
}

/**
 * rmPtxBirth::Read @ 0x82429B60 | size: 0x324 (was rage_9B60)
 * Behind the values are two or more keys. The labels of the numbers are skipped, and are not in the image.
 */
bool rmPtxBirth::Read(const char* pName) {
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "rmptx", 0, true);
    if (pStream == nullptr) {
        rage_DebugLog("[rmPtxBirth] Could not open %s", pName);
        return false;
    }
    std::strncpy(m_name, pName, sizeof(m_name) - 1);
    rage::fiTokenizer tokenizer;
    tokenizer.Start(pName, pStream);
    rage::datParser parser("rmptx");
    AddValues(parser);
    if (!parser.Read(tokenizer)) {
        return false;    // leaves the file open, as in the original
    }
    const int keyCount = tokenizer.MatchIntField("");
    if (keyCount < 2) {
        fiStreamBuf_Close(pStream);
        return false;
    }
    m_hasAngles = false;
    for (int i = 0; i < keyCount; ++i) {
        rage::cmVec4 size, color, acceleration, drag;
        const float time = tokenizer.MatchFloatField("");
        tokenizer.MatchVector2Field("", &size.x);
        tokenizer.MatchVector4Field("", &color.x);
        tokenizer.MatchVector3Field("", &acceleration.x);
        tokenizer.MatchVector3Field("", &drag.x);
        size.z = tokenizer.MatchFloatField("");
        size.w = 1.0f;
        if (size.z != 0.0f) {
            m_hasAngles = true;
        }
        m_keyframe.Add(time, size, color, acceleration, drag);
    }
    fiStreamBuf_Close(pStream);
    CreateFrames();
    const int lastFrame = m_rowCount * m_columnCount - 1;
    if (lastFrame > 255) {
        rage_DebugLog("[rmPtx] Too many frames for one texture");
    }
    if (m_startFrame > lastFrame) {
        m_startFrame = lastFrame;
    }
    if (m_endFrame > lastFrame) {
        m_endFrame = lastFrame;
    }
    return true;
}
