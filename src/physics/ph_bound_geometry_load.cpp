/**
 * ph_bound_geometry_load.cpp — reading a polygon mesh from a text file.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_geometry.hpp"
#include "ph_bound_load.hpp"
#include "rage/rage_string.h"

uint32_t phAlignUp4(uint32_t value);                                  // @ 0x820F9598
void phVec4Zero(void* vectorPtr);                                     // @ 0x820C3AB0
float phVec3MagSquared(const float* vector);                          // @ 0x820C3AC0
int  phPolygon_VertexCount(const void* polygon);                      // @ 0x8221FD58
void phPolygon_StoreMaterialIndex(void* polygon, uint8_t materialIndex);  // @ 0x8221FD70

namespace rage {
void ph_SetBoundIndices4(void* polygon, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3,
                         const void* vertices);                                                    // @ 0x8221FDF0
void ph_SetBoundIndices3(void* polygon, uint16_t v0, uint16_t v1, uint16_t v2, const void* vertices);  // @ 0x8221FDD0
void ph_CopyBoundData(void* dest, const void* source);  // copies a polygon                           @ 0x8221FE10
bool ph_TestCollisionFlag(uint32_t mask);                                                          // @ 0x8228C1A0
bool ph_WarnsAboutBounds();                                                                        // @ 0x8228C1C8
void ph_SetCollisionBits(uint32_t bits, bool enable);                                              // @ 0x82290F30
}
using namespace rage;

/** The first part of a version 1.10 mesh file, kept between the two loading steps. */
int32_t g_loadVertexCount;       // @ 0x82606588
int32_t g_loadEdgeCount;         // @ 0x8260658C
int32_t g_loadMaterialCount;     // @ 0x82606590
int32_t g_loadPolygonCount;      // @ 0x82606594
uint8_t g_loadHeaderWasRead;     // @ 0x82606598
uint8_t g_loadHasCG;             // @ 0x8260656F
phVec4  g_loadCenterOfGravity;   // @ 0x82606770

// ── Parts of the file ───────────────────────────────────────────────────────

static inline phPolygonLayout* PolygonAt(const phBoundGeometry* bound, int index) {
    return phGuestPtr<phPolygonLayout>(bound->m_pPolygons) + index;
}

static inline int ReadCount(void* tokenizer, const char* name) {
    fiAsciiTokenizer_ExpectToken(tokenizer, name);
    return phTokenizer_GetInt(tokenizer);
}

/** Clears the vertices that fill the array up to a multiple of four. */
static inline void ClearSpareVertices(phBoundGeometry* bound) {
    for (int i = static_cast<int>(bound->m_vertexCount); i < static_cast<int>(phAlignUp4(bound->m_vertexCount)); i++) {
        phVec4Zero(phGuestPtr<phVec4>(bound->m_pVertices) + i);
    }
}

static inline void ReadVertices(phBoundGeometry* bound, void* tokenizer) {
    for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
        fiAsciiTokenizer_ExpectToken(tokenizer, "v");
        phGuestPtr<phVec4>(bound->m_pVertices)[i].x = phTokenizer_GetFloat(tokenizer);
        phGuestPtr<phVec4>(bound->m_pVertices)[i].y = phTokenizer_GetFloat(tokenizer);
        phGuestPtr<phVec4>(bound->m_pVertices)[i].z = phTokenizer_GetFloat(tokenizer);
    }
    ClearSpareVertices(bound);
}

static inline void ReadMaterials(phBoundGeometry* bound, void* tokenizer, int count) {
    for (int i = 0; i < count; i++) {
        const uint32_t material = phBound_LoadMaterial(tokenizer);
        phGuestPtr<uint32_t>(bound->m_pMaterials)[i] = material;
    }
}

/** The edges are not used. */
static inline void SkipEdges(void* tokenizer, int count, bool withNormals) {
    for (int i = 0; i < count; i++) {
        fiAsciiTokenizer_ExpectToken(tokenizer, "edge");
        phTokenizer_GetInt(tokenizer);
        phTokenizer_GetInt(tokenizer);
        if (withNormals) {
            phVec4 normal;
            phTokenizer_GetVector3(tokenizer, &normal.x);
        }
    }
}

/** Vertex 0 may not come last, because a last index of 0 marks a triangle. */
static inline void SetQuad(phBoundGeometry* bound, int index, int v0, int v1, int v2, int v3) {
    void* vertices = phGuestPtr<void>(bound->m_pVertices);
    if (v3 != 0) {
        ph_SetBoundIndices4(PolygonAt(bound, index), static_cast<uint16_t>(v0), static_cast<uint16_t>(v1),
                            static_cast<uint16_t>(v2), static_cast<uint16_t>(v3), vertices);
    } else {
        ph_SetBoundIndices4(PolygonAt(bound, index), static_cast<uint16_t>(v1), static_cast<uint16_t>(v2),
                            static_cast<uint16_t>(v3), static_cast<uint16_t>(v0), vertices);
    }
}

/** A "quad" or "tri" line: the vertices, the material and the edges. Returns false for any other word. */
static inline bool ReadPolygon(phBoundGeometry* bound, void* tokenizer, int index, int (&corners)[4]) {
    char type[256];
    phTokenizer_GetToken(tokenizer, type, static_cast<int>(sizeof type));
    const bool isQuad = strcmp(type, "quad") == 0;
    if (!isQuad && strcmp(type, "tri") != 0) {
        rage_DebugLog("phBoundGeom:Load() - Expecting 'tri' or 'quad'; found '%s'", type);
        return false;
    }
    const int v0 = phTokenizer_GetInt(tokenizer);
    const int v1 = phTokenizer_GetInt(tokenizer);
    const int v2 = phTokenizer_GetInt(tokenizer);
    const int v3 = isQuad ? phTokenizer_GetInt(tokenizer) : 0;
    corners[0] = v0;
    corners[1] = v1;
    corners[2] = v2;
    corners[3] = v3;
    const int material = phTokenizer_GetInt(tokenizer);
    phTokenizer_GetInt(tokenizer);
    phTokenizer_GetInt(tokenizer);
    phTokenizer_GetInt(tokenizer);
    if (isQuad) {
        phTokenizer_GetInt(tokenizer);
        SetQuad(bound, index, v0, v1, v2, v3);
    } else {
        ph_SetBoundIndices3(PolygonAt(bound, index), static_cast<uint16_t>(v0), static_cast<uint16_t>(v1),
                            static_cast<uint16_t>(v2), phGuestPtr<void>(bound->m_pVertices));
    }
    if (bound->m_materialCount != 0) {
        phPolygon_StoreMaterialIndex(PolygonAt(bound, index), static_cast<uint8_t>(material));
    }
    return true;
}

/** The vertices of a polygon by number and by position. */
static inline void LogCorners(const phBoundGeometry* bound, int index, const int (&corners)[4]) {
    const phVec4* const vertices = phGuestPtr<phVec4>(bound->m_pVertices);
    const phVec4& p0 = vertices[corners[0]];
    const phVec4& p1 = vertices[corners[1]];
    const phVec4& p2 = vertices[corners[2]];
    if (phPolygon_VertexCount(PolygonAt(bound, index)) == 4) {
        const phVec4& p3 = vertices[corners[3]];
        rage_DebugLog(" verts (%d,%d,%d,%d)", corners[0], corners[1], corners[2], corners[3]);
        rage_DebugLog(" 0(%.1f,%.1f,%.1f) 1(%.1f,%.1f,%.1f) 2(%.1f,%.1f,%.1f) 3(%.1f,%.1f,%.1f)", p0.x, p0.y, p0.z,
                      p1.x, p1.y, p1.z, p2.x, p2.y, p2.z, p3.x, p3.y, p3.z);
    } else {
        rage_DebugLog(" verts (%d,%d,%d)", corners[0], corners[1], corners[2]);
        rage_DebugLog(" 0(%.1f,%.1f,%.1f) 1(%.1f,%.1f,%.1f) 2(%.1f,%.1f,%.1f)", p0.x, p0.y, p0.z, p1.x, p1.y, p1.z,
                      p2.x, p2.y, p2.z);
    }
}

/** Whether the polygon is flat enough for a normal. `message` is for one that is not. */
static inline bool HasUnitNormal(const phBoundGeometry* bound, int index, const int (&corners)[4],
                                 const char* message) {
    if (!(phVec3MagSquared(PolygonAt(bound, index)->m_normal) < 0.9f)) {
        return true;
    }
    if (ph_WarnsAboutBounds()) {
        rage_DebugLog(message, index);
        LogCorners(bound, index, corners);
    }
    return false;
}

// ── Loading ─────────────────────────────────────────────────────────────────

/**
 * @ 0x82291380 | size: 0x178
 *
 * Removes the polygons whose squared normal length is below the limit, which
 * are those without an area. Only counts them unless removing is switched on.
 */
static void RemoveBadPolygons(phBoundGeometry* bound, float minNormalSq) {
    if (!ph_TestCollisionFlag(kRemoveBadPolygons) && ph_TestCollisionFlag(kTrustPolygons) &&
        !ph_TestCollisionFlag(kAlwaysCheckPolygons)) {
        return;
    }
    phPolygonLayout* polygons = phGuestPtr<phPolygonLayout>(bound->m_pPolygons);
    int kept = 0;
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        phPolygonLayout* polygon = &polygons[i];
        const bool isBad = phVec3MagSquared(polygon->m_normal) < minNormalSq;
        if (isBad && ph_TestCollisionFlag(kRemoveBadPolygons)) {
            continue;
        }
        if (kept != i) {
            ph_CopyBoundData(&polygons[kept], polygon);
        }
        kept++;
    }
    bound->m_polygonCount = static_cast<uint32_t>(kept);
}

/**
 * @ 0x822914F8 | size: 0x240
 */
void phBoundGeometry::LoadHeader(void* tokenizer) {
    g_loadVertexCount = ReadCount(tokenizer, "verts:");
    if (g_loadVertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            rage_DebugLog("phBoundGeom:Load(token,version) found zero vertices in bound");
        }
    } else {
        if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
            phVec4 centroid;
            phTokenizer_GetVector3(tokenizer, &centroid.x);
            if (ph_WarnsAboutBounds()) {
                rage_DebugLog("phBoundGeometry::Load_v110(%s) -- 'centroid:' not supported",
                              phTokenizer_GetFileName(tokenizer));
            }
        }
        g_loadHasCG = 0;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
            phTokenizer_GetVector3(tokenizer, &g_loadCenterOfGravity.x);
            g_loadHasCG = 1;
        }
        g_loadMaterialCount = ReadCount(tokenizer, "materials:");
        g_loadEdgeCount = ReadCount(tokenizer, "edges:");
        g_loadPolygonCount = ReadCount(tokenizer, "polys:");
    }
    g_loadHeaderWasRead = 1;
}

/** Slot 36, Load_v110 @ 0x82291738 | size: 0x998 */
bool phBoundGeometry::Load_v110(void* tokenizer) {
    if (g_loadHeaderWasRead == 0) {
        LoadHeader(tokenizer);
    }
    g_loadHeaderWasRead = 0;
    const bool hasCG = g_loadHasCG != 0;
    m_vertexCount = static_cast<uint32_t>(g_loadVertexCount);
    m_polygonCount = static_cast<uint32_t>(g_loadPolygonCount);
    if (m_vertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            rage_DebugLog("phBoundGeom:Load() - found zero vertices in bound file");
        }
        CalculateExtents();
        m_pVertices = 0;
        m_polygonCount = 0;
        m_pPolygons = 0;
        return true;
    }
    if (g_loadHasCG != 0) {
        SetCGOffset(&g_loadCenterOfGravity);
    }
    if (m_polygonCount == 0) {
        if (ph_WarnsAboutBounds()) {
            rage_DebugLog("phBoundGeom:Load() - found zero polygons in bound file");
        }
        return false;
    }

    const bool edgesHaveNormals = fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "readedgenormals:", 1) &&
                                  phTokenizer_GetInt(tokenizer) == 1;
    if (g_loadMaterialCount == 0) {
        Allocate(m_vertexCount, 1, m_polygonCount);
    } else {
        Allocate(m_vertexCount, static_cast<uint8_t>(g_loadMaterialCount), m_polygonCount);
    }
    if (g_loadMaterialCount == 0) {
        *phGuestPtr<uint32_t>(m_pMaterials) = 0;
    }
    ReadVertices(this, tokenizer);
    ReadMaterials(this, tokenizer, g_loadMaterialCount);
    if (fiAsciiTokenizer_CheckToken(tokenizer, "vertexmaterial:", true) ||
        fiAsciiTokenizer_CheckToken(tokenizer, "vertedgematerial:", true)) {
        m_currentMaterial = static_cast<uint32_t>(phTokenizer_GetInt(tokenizer));
    }
    SkipEdges(tokenizer, g_loadEdgeCount, edgesHaveNormals);
    for (int i = 0; i < static_cast<int>(m_polygonCount); i++) {
        int corners[4];     // only LoadVersion looks at them
        if (!ReadPolygon(this, tokenizer, i, corners)) {
            return false;
        }
    }

    // Polygons without an area are only looked for here, never removed.
    const bool trusted = ph_TestCollisionFlag(kTrustPolygons);
    const bool removed = ph_TestCollisionFlag(kRemoveBadPolygons);
    ph_SetCollisionBits(kTrustPolygons, false);
    ph_SetCollisionBits(kRemoveBadPolygons, false);
    RemoveBadPolygons(this, 0.6f);
    ph_SetCollisionBits(kTrustPolygons, trusted);
    ph_SetCollisionBits(kRemoveBadPolygons, removed);

    FindNeighbors(phTokenizer_GetFileName(tokenizer));
    CalculateExtents();
    if (!hasCG && m_hasCentroidOffset) {
        SetCGOffset(&m_centroidOffset);
    }
    return true;
}

/**
 * @ 0x82292EA8 | size: 0xD40
 *
 * The same format as Load_v110. Polygons without an area are left out.
 */
bool phBoundGeometry::LoadVersion(void* tokenizer, int version) {
    if (version != 110) {
        return false;
    }
    m_vertexCount = static_cast<uint32_t>(ReadCount(tokenizer, "verts:"));
    if (m_vertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            rage_DebugLog("phBoundGeom:Load(token,version) found zero vertices in bound");
        }
        return false;
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        if (ph_WarnsAboutBounds()) {
            rage_DebugLog("phBoundGeometry::Load_v110(%s) -- 'centroid:' not supported",
                          phTokenizer_GetFileName(tokenizer));
        }
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
        phVec4 centerOfGravity;
        phTokenizer_GetVector3(tokenizer, &centerOfGravity.x);
        SetCGOffset(&centerOfGravity);
    } else if (m_hasCentroidOffset) {
        SetCGOffset(&m_centroidOffset);
    }
    const int materialCount = ReadCount(tokenizer, "materials:");
    const int edgeCount = ReadCount(tokenizer, "edges:");
    m_polygonCount = static_cast<uint32_t>(ReadCount(tokenizer, "polys:"));
    if (m_polygonCount == 0) {
        if (ph_WarnsAboutBounds()) {
            rage_DebugLog("phBoundGeom:Load() - found zero polygons in bound file");
        }
        return false;
    }

    const bool edgesHaveNormals = fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "readedgenormals:", 1) &&
                                  phTokenizer_GetInt(tokenizer) == 1;
    Allocate(m_vertexCount, static_cast<uint8_t>(materialCount == 0 ? 1 : materialCount),
             m_polygonCount);
    if (materialCount == 0) {
        *phGuestPtr<uint32_t>(m_pMaterials) = 0;
        m_materialCount = 1;
    }
    ReadVertices(this, tokenizer);
    ReadMaterials(this, tokenizer, materialCount);
    SkipEdges(tokenizer, edgeCount, edgesHaveNormals);
    for (int i = 0; i < static_cast<int>(m_polygonCount); i++) {
        int corners[4];
        if (!ReadPolygon(this, tokenizer, i, corners)) {
            return false;
        }
        if (!HasUnitNormal(this, i, corners, "phBoundGeom:Load(ASCII token) - Polygon %i has a non-unit normal")) {
            m_polygonCount--;
            i--;
        }
    }

    FindNeighbors(phTokenizer_GetFileName(tokenizer));
    CalculateExtents();
    if (m_hasCentroidOffset) {
        SetCGOffset(&m_centroidOffset);
    }
    return true;
}

/**
 * @ 0x82292110 | size: 0xD98
 *
 * Version 1.01 is handled here: its lines have no edge
 * numbers, and the vertices are multiplied by `scale` unless that is null.
 */
bool phBoundGeometry::LoadAscii(const char* name, const float* scale) {
    rage::fiAsciiTokenizer tokenizer;    // constructor @ 0x820C2DF0, inlined elsewhere
    fiStreamBuf* stream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, name, "bnd", 0, 1));
    if (stream == nullptr) {
        return false;
    }
    tokenizer.Start(name, stream);
    char version[32];
    phTokenizer_SkipToken(&tokenizer, "version:");
    phTokenizer_GetToken(&tokenizer, version, 30);
    if (strcmp(version, "1.10") == 0 || strcmp(version, "1.1") == 0) {
        char type[32];
        phTokenizer_SkipToken(&tokenizer, "type:");
        phTokenizer_GetToken(&tokenizer, type, 30);
        const bool loaded = _stricmp(type, "GEOMETRY") == 0 && LoadVersion(&tokenizer, 110);
        fiStreamBuf_Close(stream);
        return loaded;
    }
    if (strcmp(version, "1.01") != 0) {
        rage_DebugLog("phBoundGeometry:LoadAscii - Bad file version number: %s", version);
        fiStreamBuf_Close(stream);
        return false;
    }

    phTokenizer_SkipToken(&tokenizer, "verts:");
    m_vertexCount = static_cast<uint32_t>(phTokenizer_GetInt(&tokenizer));
    if (m_vertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            rage_DebugLog("phBoundGeometry:LoadAscii - found zero vertices in %s.bnd.", name);
        }
        fiStreamBuf_Close(stream);
        return false;
    }
    phTokenizer_SkipToken(&tokenizer, "materials:");
    m_materialCount = static_cast<uint8_t>(phTokenizer_GetInt(&tokenizer));
    phTokenizer_SkipToken(&tokenizer, "edges:");
    const int edgeCount = phTokenizer_GetInt(&tokenizer);
    phTokenizer_SkipToken(&tokenizer, "polys:");
    m_polygonCount = static_cast<uint32_t>(phTokenizer_GetInt(&tokenizer));
    if (m_polygonCount == 0) {
        if (ph_WarnsAboutBounds()) {
            rage_DebugLog("phBoundGeometry:LoadAscii - found zero polygons in %s.bnd.", name);
        }
        fiStreamBuf_Close(stream);
        return false;
    }

    Allocate(m_vertexCount, m_materialCount, m_polygonCount);
    for (int i = 0; i < static_cast<int>(m_vertexCount); i++) {
        phTokenizer_SkipToken(&tokenizer, "v");
        phVec4* vertex = phGuestPtr<phVec4>(m_pVertices) + i;
        vertex->x = phTokenizer_GetFloat(&tokenizer);
        vertex->y = phTokenizer_GetFloat(&tokenizer);
        vertex->z = phTokenizer_GetFloat(&tokenizer);
        if (scale != nullptr) {
            vertex->x *= scale[0];
            vertex->y *= scale[1];
            vertex->z *= scale[2];
        }
    }
    ClearSpareVertices(this);
    ReadMaterials(this, &tokenizer, m_materialCount);
    for (int i = 0; i < edgeCount; i++) {
        phTokenizer_SkipToken(&tokenizer, "edge");
        phTokenizer_GetInt(&tokenizer);
        phTokenizer_GetInt(&tokenizer);
    }
    for (int i = 0; i < static_cast<int>(m_polygonCount); i++) {
        char type[256];
        phTokenizer_GetToken(&tokenizer, type, static_cast<int>(sizeof type));
        const bool isQuad = strcmp(type, "quad") == 0;
        if (!isQuad && strcmp(type, "tri") != 0) {
            fiStreamBuf_Close(stream);
            rage_DebugLog("phBoundGeom:Load()- Expecting 'tri' or 'quad'; found '%s'", type);
            return false;
        }
        const int v0 = phTokenizer_GetInt(&tokenizer);
        const int v1 = phTokenizer_GetInt(&tokenizer);
        const int v2 = phTokenizer_GetInt(&tokenizer);
        const int v3 = isQuad ? phTokenizer_GetInt(&tokenizer) : 0;
        const int material = phTokenizer_GetInt(&tokenizer);
        if (isQuad) {
            SetQuad(this, i, v0, v1, v2, v3);
        } else {
            ph_SetBoundIndices3(PolygonAt(this, i), static_cast<uint16_t>(v0), static_cast<uint16_t>(v1),
                                static_cast<uint16_t>(v2), phGuestPtr<void>(m_pVertices));
        }
        phPolygon_StoreMaterialIndex(PolygonAt(this, i), static_cast<uint8_t>(material));
        const int corners[] = {v0, v1, v2, v3};
        if (!HasUnitNormal(this, i, corners, "phBoundGeom:LoadAscii - Polygon %i has a non-unit normal")) {
            m_polygonCount--;
            i--;
        }
    }
    fiStreamBuf_Close(stream);

    FindNeighbors(name);
    RecalculateExtents();
    if (m_hasCentroidOffset) {
        SetCGOffset(&m_centroidOffset);
    }
    return true;
}

/** @ 0x822920D0 | size: 0x40 */
bool phBoundGeometry::LoadFile(const char* name, const float* scale) {
    return LoadAscii(name, scale);
}
