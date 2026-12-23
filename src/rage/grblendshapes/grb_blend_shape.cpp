/**
 * grb_blend_shape.cpp — Other shapes of parts of a model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/grblendshapes/grb_blend_shape.hpp"

#include <cstring>
#include <initializer_list>
#include <new>

#include "graphics/grc_texture.hpp"
#include "rage/grmodel/grm_internal.hpp"

static constexpr int kGrowBy = 16;

// ── One shape ────────────────────────────────────────────────────────────────────────────────────

/** grbTarget::grbTarget @ 0x8241F980 | size: 0x4D4 */
grbTarget::grbTarget(const char* pName) : m_unk45() {
    strncpy(m_name, pName, sizeof(m_name));
    fiStreamBuf* const pStream = fiStreamBuf_OpenAll(&g_assetManager, pName, "bsd", false, true);
    if (pStream == nullptr) {
        return;    // the original does not initialise m_bHasPositions to m_bHasColors either
    }
    uint32_t vertexCount = 0;
    uint32_t unused = 0;
    fiStreamBuf_ReadInts(pStream, &unused, 1);
    fiStreamBuf_ReadInts(pStream, &unused, 1);
    for (bool* const pHas : {&m_bHasPositions, &m_bHasNormals, &m_bHasUnk58, &m_bHasUnk60, &m_bHasColors}) {
        fiStreamBuf_Read(pStream, pHas, 1);
    }
    fiStreamBuf_ReadInts(pStream, &vertexCount, 1);

    for (atArray<grcVector4>* const pVectors : {&m_positions, &m_normals, &m_unk58, &m_unk60, &m_colors}) {
        pVectors->Create(static_cast<uint16_t>(vertexCount));
    }
    const auto readVectors = [&](atArray<grcVector4>& vectors, bool isInFile, int componentCount) {
        for (uint32_t i = 0; i < vertexCount; ++i) {
            // With three components in the file the original does not set the last one.
            grcVector4 vector = {0.0f, 0.0f, 0.0f, 0.0f};
            if (isInFile) {
                fiStreamBuf_ReadInts(pStream, reinterpret_cast<uint32_t*>(&vector), componentCount);
            }
            vectors.Append() = vector;
        }
    };
    readVectors(m_positions, m_bHasPositions, 3);
    readVectors(m_normals, m_bHasNormals, 3);
    readVectors(m_unk58, m_bHasUnk58, 3);
    readVectors(m_unk60, m_bHasUnk60, 3);
    readVectors(m_colors, m_bHasColors, 4);
    fiStreamBuf_Close(pStream);
}

/** grbTarget::grbTarget @ 0x8241FE58 | size: 0x108 */
grbTarget::grbTarget(const grcResourceMap& map)
    : m_positions(map), m_normals(map), m_unk58(map), m_unk60(map), m_colors(map) {
}

int grbTarget::GetVertexCount() const {
    if (m_bHasPositions) {
        return m_positions.GetCount();
    }
    if (m_bHasNormals) {
        return m_normals.GetCount();
    }
    if (m_bHasUnk58) {
        return m_unk58.GetCount();
    }
    if (m_bHasUnk60) {
        return m_unk60.GetCount();
    }
    return m_bHasColors ? m_colors.GetCount() : 0;
}

// ── The shapes of a part ─────────────────────────────────────────────────────────────────────────

/** grbMorphable::grbMorphable @ 0x8241ED40 | size: 0x17C (growing the array of targets: 0x8241F320) */
grbMorphable::grbMorphable(grbBlendShape& owner, rage::fiAsciiTokenizer& tokenizer)
    : m_pOwner(&owner), m_pBuffers(), m_pFormat(nullptr) {
    tokenizer.GetToken(m_name, sizeof(m_name));
    m_geometry = tokenizer.GetInt();
    const int count = fiAsciiTokenizer_CheckToken(&tokenizer, "TargetCount", true) ? tokenizer.GetInt() : 0;
    for (int i = 0; i < count; ++i) {
        char name[256];
        tokenizer.GetToken(name, sizeof(name));
        grbTarget* const pTarget = new grbTarget(name);
        m_targets.Append(kGrowBy) = pTarget;
    }
}

grbMorphable::grbMorphable(const grcResourceMap& map) : m_targets(map) {
    for (int i = 0; i < m_targets.GetCount(); ++i) {
        grcResourceMap::PlaceObject(m_targets[i]);    // the constructor of the pointer is at 0x8241F448
    }
    grcResourceMap::PlacePointer(m_pOwner);
    for (grcVertexBuffer*& pBuffer : m_pBuffers) {
        grcResourceMap::PlaceObject(pBuffer);
    }
    grcResourceMap::PlaceObject(m_pFormat);
}

/** grbMorphable::~grbMorphable @ 0x8241EEC0 | size: 0x174 */
grbMorphable::~grbMorphable() {
    for (int i = 0; i < m_targets.GetCount(); ++i) {
        delete m_targets[i];
    }
    for (grcVertexBuffer* const pBuffer : m_pBuffers) {
        delete pBuffer;
    }
    delete m_pFormat;
}

/** grbMorphable::GetVertexCount @ 0x8241F038 | size: 0x88 */
int grbMorphable::GetVertexCount() const {
    return m_targets.GetCount() != 0 ? m_targets[0]->GetVertexCount() : 0;
}

/** grbMorphable::CreateBuffers @ 0x8241F0C0 | size: 0x260 */
void grbMorphable::CreateBuffers(const grcFvf& format) {
    delete m_pFormat;
    m_pFormat = new grcFvf;
    m_pFormat->SetPosition(format.Has(grcFvf::kPosition));
    m_pFormat->SetChannel(grcFvf::kNormal, format.Has(grcFvf::kNormal), 2);
    m_pFormat->SetChannel(grcFvf::kDiffuse, format.Has(grcFvf::kDiffuse), 4);
    m_pFormat->SetChannel(grcFvf::kTangent0, format.Has(grcFvf::kTangent0), 3);
    for (grcVertexBuffer*& pBuffer : m_pBuffers) {
        if (pBuffer == nullptr) {
            const int count = GetVertexCount();
            pBuffer = new grcVertexBuffer(count, 0, *m_pFormat, false);
        }
    }
}

// ── The shapes of a model ────────────────────────────────────────────────────────────────────────

/** grbBlendShape::grbBlendShape @ 0x8241F578 | size: 0x134 (growing the array: 0x8241F6B0) */
grbBlendShape::grbBlendShape(rage::fiAsciiTokenizer& tokenizer) {
    tokenizer.GetToken(m_name, sizeof(m_name));
    m_lod = tokenizer.GetInt();
    m_model = tokenizer.GetInt();
    const int count = fiAsciiTokenizer_CheckToken(&tokenizer, "BaseCount", true) ? tokenizer.GetInt() : 0;
    for (int i = 0; i < count; ++i) {
        grbMorphable* const pMorphable = new grbMorphable(*this, tokenizer);
        m_morphables.Append(kGrowBy) = pMorphable;
    }
}

grbBlendShape::grbBlendShape(const grcResourceMap& map) : m_morphables(map) {
    for (int i = 0; i < m_morphables.GetCount(); ++i) {
        grcResourceMap::PlaceObject(m_morphables[i]);    // the constructor of the pointer is at 0x8241F7D8
    }
}

grbBlendShape::~grbBlendShape() {
    for (int i = 0; i < m_morphables.GetCount(); ++i) {
        delete m_morphables[i];
    }
}
