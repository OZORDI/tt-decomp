/**
 * ph_bound_load.cpp — reading bounds from text files and from resources.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_geometry.hpp"
#include "ph_bound_load.hpp"
#include "ph_polytree.hpp"
#include "ph_world.hpp"
#include "rage/rage_string.h"
#include "rage/fiAssetManager.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "physics/ph_material_mgr.hpp"
#include "physics/ph_bound.hpp"

uint8_t g_phBoundRefCounting = 0;  // @ 0x826064E1

extern "C" const char* rage_strchr(const char* text, int character);          // @ 0x824321B0

uint8_t g_physicsDisabled = 0;  // @ 0x826064E0

/** For bound types that this library does not know: creates one from its type name, or loads one from a resource.
 *  Both are set by phDemoWorld. */
rage::phFunctor g_phBoundCreateByName;      // @ 0x8261A710
rage::phFunctor g_phBoundPlaceUnknownType;  // @ 0x8261A720

static bool IsSet(const rage::phFunctor& functor) {
    return functor.m_pFunction != 0 || functor.m_pObject != 0;
}

static bool HasDebugOutput(uint32_t flag) {
    return (g_phCollisionFlags & flag) != 0;
}

// ── g_phCollisionFlags ──────────────────────────────────────────────────────

namespace rage {

/** ph_TestCollisionFlag @ 0x8228C1A0 | size: 0x24 */
bool ph_TestCollisionFlag(uint32_t mask) {
    return (g_phCollisionFlags & mask) != 0;
}

/** ph_WarnsAboutBounds @ 0x8228C1C8 | size: 0x24. Whether loading reports faults of a bound; named by its use. */
bool ph_WarnsAboutBounds() {
    return (g_phCollisionFlags & kReportProblems) != 0;
}

/** ph_SetCollisionBits @ 0x82290F30 | size: 0x2C */
void ph_SetCollisionBits(uint32_t bits, bool enable) {
    if (enable) {
        g_phCollisionFlags |= bits;
    } else {
        g_phCollisionFlags &= ~bits;
    }
}

}  // namespace rage

// ── Loading ─────────────────────────────────────────────────────────────────

/** Leaves the folder entered by fiAssetManager_PushFolder. */
static void PopFolder() {
    --g_assetManager.m_folderDepth;
}

static void AppendName(char* out, const char* fileName, const char* suffix) {
    const size_t length = strlen(fileName);
    memcpy(out, fileName, length + 1);
    memcpy(out + length, suffix, strlen(suffix) + 1);
}

/** A new bound for the name that follows "type:". Sets `known` to false for a name not in the list. */
static phBound* CreateByTypeName(const char* typeName, bool* known) {
    *known = true;
    if (_stricmp(typeName, "SPHERE") == 0) {
        return new phBoundSphere;
    }
    if (_stricmp(typeName, "HOTDOG") == 0 || _stricmp(typeName, "CAPSULE") == 0) {
        return new phBoundCapsule;
    }
    if (_stricmp(typeName, "BOX") == 0) {
        return new phBoundBox({1.0f, 1.0f, 1.0f, 0.0f});  // w is not set in the original
    }
    if (_stricmp(typeName, "GEOMETRY") == 0) {
        return new phBoundGeometry;
    }
    if (_stricmp(typeName, "OCTREE") == 0) {
        return new phBoundOctree;
    }
    if (_stricmp(typeName, "QUADTREE") == 0) {
        return new phBoundQuadtree;
    }
    if (_stricmp(typeName, "OTGRID") == 0) {
        return new phBoundOTGrid;
    }
    if (_stricmp(typeName, "COMPOSITE") == 0) {
        return new phBoundComposite;
    }
    if (_stricmp(typeName, "RIBBON") == 0) {
        return new phBoundRibbon;
    }
    *known = false;
    return nullptr;
}

/** Reads the rest of the file into `bound` (slot 36). Deletes the bound and returns null if that fails. */
static phBound* FinishLoad(phBound* bound, void* tokenizer) {
    if (bound != nullptr && !bound->Load_v110(tokenizer)) {
        delete bound;
        return nullptr;
    }
    return bound;
}

/**
 * @ 0x8228C3C0 | size: 0x6B8
 *
 * A folder in `name` is entered first. An unknown type leaves the stream open.
 */
phBound* phBound::LoadFile(const char* name) {
    char path[256];
    char folder[256];
    phNormalizePath(path, name, static_cast<int>(sizeof path));
    const char* fileName = path;
    bool inFolder = false;
    if (strchr(path, '/') != nullptr) {
        fiAssetManager_RemoveFileName(folder, static_cast<int>(sizeof folder), path);
        fiAssetManager_PushFolder(&g_assetManager, folder);
        inFolder = true;
        fileName = fiAssetManager_GetFileName(path);
    }

    fiStream* stream = fiStream_OpenAll(&g_assetManager, fileName, "bnd", 1, 1);
    if (stream == nullptr) {
        char nested[256];
        AppendName(nested, fileName, "/bound");
        stream = fiStream_OpenAll(&g_assetManager, nested, "bnd", 1, 1);
    }
    if (stream == nullptr) {
        stream = fiStream_OpenAll(&g_assetManager, fileName, "bnd", 1, 1);
    }
    if (stream == nullptr) {
        char nested[256];
        AppendName(nested, fileName, "/bound/bound");
        stream = fiStream_OpenAll(&g_assetManager, nested, "bnd", 1, 1);
    }

    phBound* bound = nullptr;
    if (stream != nullptr) {
        rage::fiAsciiTokenizer tokenizer;
        tokenizer.Start(fileName, stream);
        char skipped[64];
        char token[32];
        skipped[0] = '\0';
        phTokenizer_GetToken(&tokenizer, skipped, static_cast<int>(sizeof skipped));  // "version:"
        phTokenizer_GetToken(&tokenizer, token, 30);

        if (_stricmp(token, "1.01") == 0) {
            fiStream_Close(stream);
            if (inFolder) {
                PopFolder();
                inFolder = false;
            }
            phBoundGeometry* mesh = new phBoundGeometry;
            if (!mesh->LoadFile(name, nullptr)) {
                delete mesh;
                return nullptr;
            }
            bound = mesh;
        } else if (_stricmp(token, "1.1") == 0 || _stricmp(token, "1.10") == 0) {
            skipped[0] = '\0';
            phTokenizer_GetToken(&tokenizer, skipped, static_cast<int>(sizeof skipped));  // "type:"
            phTokenizer_GetToken(&tokenizer, token, 30);
            bool known;
            bound = CreateByTypeName(token, &known);
            if (!known) {
                if (IsSet(g_phBoundCreateByName)) {
                    typedef phBound* (*Invoker)(const rage::phFunctor*, const char*);
                    void* const invoker = HostPointer(g_phBoundCreateByName.m_pInvoke);
                    bound = reinterpret_cast<Invoker>(invoker)(&g_phBoundCreateByName, token);
                }
                if (bound == nullptr) {
                    if (inFolder) {
                        PopFolder();
                    }
                    return nullptr;
                }
            }
            bound = FinishLoad(bound, &tokenizer);
            fiStream_Close(stream);
        } else {
            if (HasDebugOutput(0x200)) {
                rage_DebugLog("phBound:Load - unknown version");
            }
            if (inFolder) {
                PopFolder();
            }
            return nullptr;
        }
    } else if (fiStream_OpenAll(&g_assetManager, fileName, "bbnd", 1, 1) == nullptr) {
        // A binary bound is looked for but not read.
        if (HasDebugOutput(0x40)) {
            rage_DebugLog("phBound:Load - couldn't open filename '%s'", fileName);
        }
    }
    if (inFolder) {
        PopFolder();
    }
    return bound;
}

/**
 * @ 0x8228CA78 | size: 0x3A0
 *
 * Mesh files of version 1.01 and types from g_phBoundCreateByName are not supported here.
 */
phBound* phBound::LoadFromTokenizer(void* tokenizer) {
    char skipped[64];
    char token[32];
    skipped[0] = '\0';
    phTokenizer_GetToken(tokenizer, skipped, static_cast<int>(sizeof skipped));
    phTokenizer_GetToken(tokenizer, token, 30);
    if (_stricmp(token, "1.01") == 0) {
        if (HasDebugOutput(0x200)) {
            rage_DebugLog("phBound:Load - unknown file version");
        }
        return nullptr;
    }
    if (_stricmp(token, "1.1") != 0 && _stricmp(token, "1.10") != 0) {
        if (HasDebugOutput(0x200)) {
            rage_DebugLog("phBound:Load - unknown version");
        }
        return nullptr;
    }

    skipped[0] = '\0';
    phTokenizer_GetToken(tokenizer, skipped, static_cast<int>(sizeof skipped));
    phTokenizer_GetToken(tokenizer, token, 30);
    bool known;
    return FinishLoad(CreateByTypeName(token, &known), tokenizer);
}

/**
 * phBound_LoadMaterial @ 0x8228D308 | size: 0x130
 *
 * Reads "[type: T] mtl NAME [{ ... }]" and returns the id of the named
 * material, or 0 if the material list does not have it. The block is skipped.
 */
uint32_t phBound_LoadMaterial(void* tokenizer) {
    char type[16];
    char name[0x800];
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "type:", 1)) {
        // One byte is too few for a type name; the value is not used.
        phTokenizer_GetToken(tokenizer, type, 1);
    }
    fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "mtl", 1);
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    const int32_t materialId = g_pMaterialMgr->FindMaterialId(name);
    if (fiAsciiTokenizer_CheckToken(tokenizer, "{", true)) {
        fiAsciiTokenizer_SkipBlock(tokenizer);
    }
    if (materialId == rage::phMaterialMgr::kInvalidId) {
        if (HasDebugOutput(0x200)) {
            rage_DebugLog("Bound %s uses material %s that was not in the materials list",
                          phTokenizer_GetFileName(tokenizer), name);
        }
        return 0;
    }
    return static_cast<uint32_t>(materialId);
}

/** phBound slot 36 @ 0x8228DB60 | size: 0x5C. Every shape that can be loaded overrides this. */
bool phBound::Load_v110(void* /*tokenizer*/) {
    if (HasDebugOutput(0x200)) {
        rage_DebugLog("phBound::Load_v110 - not defined for this bound type (%d)",
                      static_cast<unsigned>(m_type));
    }
    return false;
}

/** @ 0x8228DBC0 | size: 0x1C4 */
void phBound::Place(const rage::ResourceMap& map, phBound* bound) {
    g_physicsDisabled = 1;
    switch (bound->m_type) {
        case PH_BOUND_SPHERE:    new (bound) phBoundSphere(map); break;
        case PH_BOUND_CAPSULE:   new (bound) phBoundCapsule(map); break;
        case PH_BOUND_BOX:       new (bound) phBoundBox(map); break;
        case PH_BOUND_GEOMETRY:  new (bound) phBoundGeometry(map); break;
        case PH_BOUND_OCTREE:    new (bound) phBoundOctree(map); break;
        case PH_BOUND_QUADTREE:  new (bound) phBoundQuadtree(map); break;
        case PH_BOUND_OTGRID:    new (bound) phBoundOTGrid(map); break;
        case PH_BOUND_RIBBON:    new (bound) phBoundRibbon(map); break;
        case PH_BOUND_SURFACE:   new (bound) phBoundSurface; break;  // not relocated: it starts empty
        case PH_BOUND_COMPOSITE: new (bound) phBoundComposite(map); break;
        default: {
            typedef uint8_t (*Invoker)(const rage::phFunctor*, void*, const void*);
            void* const invoker = HostPointer(g_phBoundPlaceUnknownType.m_pInvoke);
            if (!IsSet(g_phBoundPlaceUnknownType) ||
                !reinterpret_cast<Invoker>(invoker)(&g_phBoundPlaceUnknownType, bound, &map)) {
                rage_DebugLog("Unknown bound type %d\n", static_cast<unsigned>(bound->m_type));
            }
            break;
        }
    }
    g_physicsDisabled = 0;
}

/** @ 0x823D8108 | size: 0x120 */
void phBoundRef::Init() {
    if (!phResource_IsLoading(&m_address)) {
        m_address = 0;
        return;
    }
    rage::Relocate(m_address, *rage::ResourceMap::GetCurrent());
    phBound::Place(*rage::ResourceMap::GetCurrent(), phGuestPtr<phBound>(m_address));
}

#if !TT_PLATFORM_XBOX360
void phBoundRef::PlaceHostPointer(rage::phBound*& pointer) {
    if (!rage::ResourceMap::IsLoading(pointer)) {
        pointer = nullptr;
        return;
    }
    rage::Relocate(pointer, *rage::ResourceMap::GetCurrent());
    phBound::Place(*rage::ResourceMap::GetCurrent(), pointer);
}
#endif
