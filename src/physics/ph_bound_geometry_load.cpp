/**
 * ph_bound_geometry_load.cpp — reading a polygon mesh from a text file.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_geometry.hpp"
#include "ph_bound_load.hpp"

extern "C" int _stricmp(const char* a, const char* b);                // @ 0x82433A40
uint32_t phAlignUp4(uint32_t value);                                  // @ 0x820F9598
void phVec4Zero(void* vectorPtr);                                     // @ 0x820C3AB0
float phVec3MagSquared(const float* vector);                          // @ 0x820C3AC0
int  phPolygon_VertexCount(const void* polygon);                      // @ 0x8221FD58
void phSetByteFlag15(void* polygon, uint8_t materialIndex);           // @ 0x8221FD70
void phBound_SetCGOffset(void* thisPtr, const phVec4* offset);        // @ 0x8228D1B8

namespace rage {
void ph_SetBoundIndices4(void* polygon, uint16_t v0, uint16_t v1, uint16_t v2, uint16_t v3,
                         const void* vertices);                                                    // @ 0x8221FDF0
void ph_SetBoundIndices3(void* polygon, uint16_t v0, uint16_t v1, uint16_t v2, const void* vertices);  // @ 0x8221FDD0
void ph_CopyBoundData(void* dest, const void* source);  // copies a polygon                           @ 0x8221FE10
bool ph_TestCollisionFlag(uint32_t mask);                                                          // @ 0x8228C1A0
bool ph_TestCollisionBit9();                                                                       // @ 0x8228C1C8
void ph_SetCollisionBits(uint32_t bits, bool enable);                                              // @ 0x82290F30
}
using namespace rage;

/** Bits of g_phCollisionFlags. */
const uint32_t kReportEmptyBounds = 1;
const uint32_t kAlwaysCheckPolygons = 2;
const uint32_t kRemoveBadPolygons = 8;
const uint32_t kTrustPolygons = 0x10;

/** The first part of a version 1.10 mesh file, kept between the two loading steps. */
int32_t g_loadVertexCount;       // @ 0x82606588
int32_t g_loadEdgeCount;         // @ 0x8260658C
int32_t g_loadMaterialCount;     // @ 0x82606590
int32_t g_loadPolygonCount;      // @ 0x82606594
uint8_t g_loadHeaderWasRead;     // @ 0x82606598
uint8_t g_loadHasCG;             // @ 0x8260656F
phVec4  g_loadCentreOfGravity;   // @ 0x82606770

// ── Parts of the file ───────────────────────────────────────────────────────

static inline phPolygonLayout* PolygonAt(const phBoundGeometryLayout* bound, int index) {
    return phGuestPtr<phPolygonLayout>(bound->m_pPolygons) + index;
}

static inline int ReadCount(void* tokenizer, const char* name) {
    fiAsciiTokenizer_ExpectToken(tokenizer, name);
    return phTokenizer_GetInt(tokenizer);
}

/** Clears the vertices that fill the array up to a multiple of four. */
static inline void ClearSpareVertices(phBoundGeometryLayout* bound) {
    for (int i = static_cast<int>(bound->m_vertexCount); i < static_cast<int>(phAlignUp4(bound->m_vertexCount)); i++) {
        phVec4Zero(phGuestPtr<phVec4>(bound->m_pVertices) + i);
    }
}

static inline void ReadVertices(phBoundGeometryLayout* bound, void* tokenizer) {
    for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
        fiAsciiTokenizer_ExpectToken(tokenizer, "v");
        phGuestPtr<phVec4>(bound->m_pVertices)[i].x = phTokenizer_GetFloat(tokenizer);
        phGuestPtr<phVec4>(bound->m_pVertices)[i].y = phTokenizer_GetFloat(tokenizer);
        phGuestPtr<phVec4>(bound->m_pVertices)[i].z = phTokenizer_GetFloat(tokenizer);
    }
    ClearSpareVertices(bound);
}

static inline void ReadMaterials(phBoundGeometryLayout* bound, void* tokenizer, int count) {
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
static inline void SetQuad(phBoundGeometryLayout* bound, int index, int v0, int v1, int v2, int v3) {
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
static inline bool ReadPolygon(phBoundGeometryLayout* bound, void* tokenizer, int index) {
    char type[256];
    phTokenizer_GetToken(tokenizer, type, static_cast<int>(sizeof type));
    const bool isQuad = strcmp(type, "quad") == 0;
    if (!isQuad && strcmp(type, "tri") != 0) {
        nop_8240E6D0("phBoundGeom:Load() - Expecting 'tri' or 'quad'; found '%s'", type);
        return false;
    }
    const int v0 = phTokenizer_GetInt(tokenizer);
    const int v1 = phTokenizer_GetInt(tokenizer);
    const int v2 = phTokenizer_GetInt(tokenizer);
    const int v3 = isQuad ? phTokenizer_GetInt(tokenizer) : 0;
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
        phSetByteFlag15(PolygonAt(bound, index), static_cast<uint8_t>(material));
    }
    return true;
}

/** Whether the polygon is flat enough for a normal; the original prints the corners of one that is not. */
static inline bool HasUnitNormal(const phBoundGeometryLayout* bound, int index) {
    if (!(phVec3MagSquared(PolygonAt(bound, index)->m_normal) < 0.9f)) {
        return true;
    }
    if (ph_TestCollisionBit9()) {
        nop_8240E6D0("phBoundGeom:Load(ASCII token) - Polygon %i has a non-unit normal", index);
        phPolygon_VertexCount(PolygonAt(bound, index));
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
static void RemoveBadPolygons(void* self, float minNormalSq) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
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
 * phBoundGeometry_LoadHeader @ 0x822914F8 | size: 0x240
 *
 * Reads the counts at the start of a version 1.10 mesh. phBoundGeometry_Load
 * does it itself if this was not called before.
 */
void phBoundGeometry_LoadHeader(void* tokenizer) {
    g_loadVertexCount = ReadCount(tokenizer, "verts:");
    if (g_loadVertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            nop_8240E6D0("phBoundGeom:Load(token,version) found zero vertices in bound");
        }
    } else {
        if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
            phVec4 centroid;
            phTokenizer_GetVector3(tokenizer, &centroid.x);
            if (ph_TestCollisionBit9()) {
                nop_8240E6D0("phBoundGeometry::Load_v110(%s) -- 'centroid:' not supported",
                             phTokenizer_GetFileName(tokenizer));
            }
        }
        g_loadHasCG = 0;
        if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
            phTokenizer_GetVector3(tokenizer, &g_loadCentreOfGravity.x);
            g_loadHasCG = 1;
        }
        g_loadMaterialCount = ReadCount(tokenizer, "materials:");
        g_loadEdgeCount = ReadCount(tokenizer, "edges:");
        g_loadPolygonCount = ReadCount(tokenizer, "polys:");
    }
    g_loadHeaderWasRead = 1;
}

/** Slot 36, Load_v110 @ 0x82291738 | size: 0x998 */
bool phBoundGeometry_Load(void* self, void* tokenizer) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    if (g_loadHeaderWasRead == 0) {
        phBoundGeometry_LoadHeader(tokenizer);
    }
    g_loadHeaderWasRead = 0;
    const bool hasCG = g_loadHasCG != 0;
    bound->m_vertexCount = static_cast<uint32_t>(g_loadVertexCount);
    bound->m_polygonCount = static_cast<uint32_t>(g_loadPolygonCount);
    if (bound->m_vertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            nop_8240E6D0("phBoundGeom:Load() - found zero vertices in bound file");
        }
        phGuestVCall<37>(self);
        bound->m_pVertices = 0;
        bound->m_polygonCount = 0;
        bound->m_pPolygons = 0;
        return true;
    }
    if (g_loadHasCG != 0) {
        phBound_SetCGOffset(self, &g_loadCentreOfGravity);
    }
    if (bound->m_polygonCount == 0) {
        if (ph_TestCollisionBit9()) {
            nop_8240E6D0("phBoundGeom:Load() - found zero polygons in bound file");
        }
        return false;
    }

    const bool edgesHaveNormals = fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "readedgenormals:", 1) &&
                                  phTokenizer_GetInt(tokenizer) == 1;
    if (g_loadMaterialCount == 0) {
        phBoundGeometry_Allocate(self, bound->m_vertexCount, 1, bound->m_polygonCount);
    } else {
        phBoundGeometry_Allocate(self, bound->m_vertexCount, static_cast<uint8_t>(g_loadMaterialCount),
                                 bound->m_polygonCount);
    }
    if (g_loadMaterialCount == 0) {
        *phGuestPtr<uint32_t>(bound->m_pMaterials) = 0;
    }
    ReadVertices(bound, tokenizer);
    ReadMaterials(bound, tokenizer, g_loadMaterialCount);
    if (fiAsciiTokenizer_CheckToken(tokenizer, "vertexmaterial:", true) ||
        fiAsciiTokenizer_CheckToken(tokenizer, "vertedgematerial:", true)) {
        bound->m_currentMaterial = static_cast<uint32_t>(phTokenizer_GetInt(tokenizer));
    }
    SkipEdges(tokenizer, g_loadEdgeCount, edgesHaveNormals);
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        if (!ReadPolygon(bound, tokenizer, i)) {
            return false;
        }
    }

    // Polygons without an area are only looked for here, never removed.
    const bool trusted = ph_TestCollisionFlag(kTrustPolygons);
    const bool removed = ph_TestCollisionFlag(kRemoveBadPolygons);
    ph_SetCollisionBits(kTrustPolygons, false);
    ph_SetCollisionBits(kRemoveBadPolygons, false);
    RemoveBadPolygons(self, 0.6f);
    ph_SetCollisionBits(kTrustPolygons, trusted);
    ph_SetCollisionBits(kRemoveBadPolygons, removed);

    phBoundGeometry_FindNeighbours(self, phTokenizer_GetFileName(tokenizer));
    phGuestVCall<37>(self);
    if (!hasCG && bound->m_hasCentroidOffset) {
        phBound_SetCGOffset(self, &bound->m_centroidOffset);
    }
    return true;
}

/**
 * phBoundGeometry_LoadVersion @ 0x82292EA8 | size: 0xD40
 *
 * The same format read in one step. Only version 110 is known. Polygons
 * without an area are left out.
 */
bool phBoundGeometry_LoadVersion(void* self, void* tokenizer, int version) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    if (version != 110) {
        return false;
    }
    bound->m_vertexCount = static_cast<uint32_t>(ReadCount(tokenizer, "verts:"));
    if (bound->m_vertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            nop_8240E6D0("phBoundGeom:Load(token,version) found zero vertices in bound");
        }
        return false;
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "centroid:", true)) {
        phVec4 centroid;
        phTokenizer_GetVector3(tokenizer, &centroid.x);
        if (ph_TestCollisionBit9()) {
            nop_8240E6D0("phBoundGeometry::Load_v110(%s) -- 'centroid:' not supported",
                         phTokenizer_GetFileName(tokenizer));
        }
    }
    if (fiAsciiTokenizer_CheckToken(tokenizer, "cg:", true)) {
        phVec4 centreOfGravity;
        phTokenizer_GetVector3(tokenizer, &centreOfGravity.x);
        phBound_SetCGOffset(self, &centreOfGravity);
    } else if (bound->m_hasCentroidOffset) {
        phBound_SetCGOffset(self, &bound->m_centroidOffset);
    }
    const int materialCount = ReadCount(tokenizer, "materials:");
    const int edgeCount = ReadCount(tokenizer, "edges:");
    bound->m_polygonCount = static_cast<uint32_t>(ReadCount(tokenizer, "polys:"));
    if (bound->m_polygonCount == 0) {
        if (ph_TestCollisionBit9()) {
            nop_8240E6D0("phBoundGeom:Load() - found zero polygons in bound file");
        }
        return false;
    }

    const bool edgesHaveNormals = fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "readedgenormals:", 1) &&
                                  phTokenizer_GetInt(tokenizer) == 1;
    phBoundGeometry_Allocate(self, bound->m_vertexCount,
                             static_cast<uint8_t>(materialCount == 0 ? 1 : materialCount), bound->m_polygonCount);
    if (materialCount == 0) {
        *phGuestPtr<uint32_t>(bound->m_pMaterials) = 0;
        bound->m_materialCount = 1;
    }
    ReadVertices(bound, tokenizer);
    ReadMaterials(bound, tokenizer, materialCount);
    SkipEdges(tokenizer, edgeCount, edgesHaveNormals);
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        if (!ReadPolygon(bound, tokenizer, i)) {
            return false;
        }
        if (!HasUnitNormal(bound, i)) {
            bound->m_polygonCount--;
            i--;
        }
    }

    phBoundGeometry_FindNeighbours(self, phTokenizer_GetFileName(tokenizer));
    phGuestVCall<37>(self);
    if (bound->m_hasCentroidOffset) {
        phBound_SetCGOffset(self, &bound->m_centroidOffset);
    }
    return true;
}

/** The tokenizer constructor @ 0x820C2DF0 | size: 0x18 */
void phTokenizer_Construct(phTokenizerStorage* tokenizer) {
    tokenizer->m_indentDepth = 0;
    tokenizer->m_pVtable = 0x8202777C;
}

/** phTokenizer_Init @ 0x822E5278 | size: 0x34. Starts at line 1 of `stream`. */
void phTokenizer_Init(phTokenizerStorage* tokenizer, const char* fileName, void* stream) {
    tokenizer->m_pFileName = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fileName));
    tokenizer->m_lineNumber = 1;
    tokenizer->m_pStream = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stream));
    tokenizer->m_currentChar = ' ';
    tokenizer->m_lineState = 2;
    tokenizer->m_pushbackCount = 0;
    tokenizer->m_pushback[0] = '\0';
    tokenizer->m_pDelimiters = 0;
}

/**
 * phBoundGeometry_LoadAscii @ 0x82292110 | size: 0xD98
 *
 * Reads NAME.bnd. Version 1.01 is handled here: its lines have no edge
 * numbers, and the vertices are multiplied by `scale` unless that is null.
 */
bool phBoundGeometry_LoadAscii(void* self, const char* name, const float* scale) {
    phBoundGeometryLayout* bound = phLayout<phBoundGeometryLayout>(self);
    phTokenizerStorage tokenizer;
    phTokenizer_Construct(&tokenizer);
    fiStreamBuf* stream = static_cast<fiStreamBuf*>(fiStreamBuf_OpenAll(&g_assetManager, name, "bnd", 0, 1));
    if (stream == nullptr) {
        return false;
    }
    phTokenizer_Init(&tokenizer, name, stream);
    char version[32];
    phTokenizer_SkipToken(&tokenizer, "version:");
    phTokenizer_GetToken(&tokenizer, version, 30);
    if (strcmp(version, "1.10") == 0 || strcmp(version, "1.1") == 0) {
        char type[32];
        phTokenizer_SkipToken(&tokenizer, "type:");
        phTokenizer_GetToken(&tokenizer, type, 30);
        const bool loaded = _stricmp(type, "GEOMETRY") == 0 && phBoundGeometry_LoadVersion(self, &tokenizer, 110);
        fiStreamBuf_Close(stream);
        return loaded;
    }
    if (strcmp(version, "1.01") != 0) {
        nop_8240E6D0("phBoundGeometry:LoadAscii - Bad file version number: %s", version);
        fiStreamBuf_Close(stream);
        return false;
    }

    phTokenizer_SkipToken(&tokenizer, "verts:");
    bound->m_vertexCount = static_cast<uint32_t>(phTokenizer_GetInt(&tokenizer));
    if (bound->m_vertexCount == 0) {
        if (ph_TestCollisionFlag(kReportEmptyBounds)) {
            nop_8240E6D0("phBoundGeometry:LoadAscii - found zero vertices in %s.bnd.", name);
        }
        fiStreamBuf_Close(stream);
        return false;
    }
    phTokenizer_SkipToken(&tokenizer, "materials:");
    bound->m_materialCount = static_cast<uint8_t>(phTokenizer_GetInt(&tokenizer));
    phTokenizer_SkipToken(&tokenizer, "edges:");
    const int edgeCount = phTokenizer_GetInt(&tokenizer);
    phTokenizer_SkipToken(&tokenizer, "polys:");
    bound->m_polygonCount = static_cast<uint32_t>(phTokenizer_GetInt(&tokenizer));
    if (bound->m_polygonCount == 0) {
        if (ph_TestCollisionBit9()) {
            nop_8240E6D0("phBoundGeometry:LoadAscii - found zero polygons in %s.bnd.", name);
        }
        fiStreamBuf_Close(stream);
        return false;
    }

    phBoundGeometry_Allocate(self, bound->m_vertexCount, bound->m_materialCount, bound->m_polygonCount);
    for (int i = 0; i < static_cast<int>(bound->m_vertexCount); i++) {
        phTokenizer_SkipToken(&tokenizer, "v");
        phVec4* vertex = phGuestPtr<phVec4>(bound->m_pVertices) + i;
        vertex->x = phTokenizer_GetFloat(&tokenizer);
        vertex->y = phTokenizer_GetFloat(&tokenizer);
        vertex->z = phTokenizer_GetFloat(&tokenizer);
        if (scale != nullptr) {
            vertex->x *= scale[0];
            vertex->y *= scale[1];
            vertex->z *= scale[2];
        }
    }
    ClearSpareVertices(bound);
    ReadMaterials(bound, &tokenizer, bound->m_materialCount);
    for (int i = 0; i < edgeCount; i++) {
        phTokenizer_SkipToken(&tokenizer, "edge");
        phTokenizer_GetInt(&tokenizer);
        phTokenizer_GetInt(&tokenizer);
    }
    for (int i = 0; i < static_cast<int>(bound->m_polygonCount); i++) {
        char type[256];
        phTokenizer_GetToken(&tokenizer, type, static_cast<int>(sizeof type));
        const bool isQuad = strcmp(type, "quad") == 0;
        if (!isQuad && strcmp(type, "tri") != 0) {
            fiStreamBuf_Close(stream);
            nop_8240E6D0("phBoundGeom:Load()- Expecting 'tri' or 'quad'; found '%s'", type);
            return false;
        }
        const int v0 = phTokenizer_GetInt(&tokenizer);
        const int v1 = phTokenizer_GetInt(&tokenizer);
        const int v2 = phTokenizer_GetInt(&tokenizer);
        const int v3 = isQuad ? phTokenizer_GetInt(&tokenizer) : 0;
        const int material = phTokenizer_GetInt(&tokenizer);
        if (isQuad) {
            SetQuad(bound, i, v0, v1, v2, v3);
        } else {
            ph_SetBoundIndices3(PolygonAt(bound, i), static_cast<uint16_t>(v0), static_cast<uint16_t>(v1),
                                static_cast<uint16_t>(v2), phGuestPtr<void>(bound->m_pVertices));
        }
        phSetByteFlag15(PolygonAt(bound, i), static_cast<uint8_t>(material));
        if (!HasUnitNormal(bound, i)) {
            bound->m_polygonCount--;
            i--;
        }
    }
    fiStreamBuf_Close(stream);

    phBoundGeometry_FindNeighbours(self, name);
    phGuestVCall<40>(self);
    if (bound->m_hasCentroidOffset) {
        phBound_SetCGOffset(self, &bound->m_centroidOffset);
    }
    return true;
}

/** phBoundGeometry_LoadFile @ 0x822920D0 | size: 0x40 */
bool phBoundGeometry_LoadFile(void* self, const char* name, const float* scale) {
    return phBoundGeometry_LoadAscii(self, name, scale);
}
