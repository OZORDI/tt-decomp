/**
 * ph_bound_load.cpp — reading bounds from text files and from resources.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_archetype_internal.hpp"
#include "ph_bound_geometry.hpp"
#include "ph_bound_load.hpp"
#include "ph_polytree.hpp"

extern "C" int _stricmp(const char* a, const char* b);  // @ 0x82433A40
extern "C" const char* rage_StringFindChar(const char* text, char character);          // @ 0x824321B0
void phNormalizePath(char* out, const char* text, int size);                // @ 0x820F0908
void fiAssetManager_PushFolder(fiAssetManager* manager, const char* folder);  // @ 0x822E2E60
void fiPath_GetFolder(char* out, int size, const char* path);               // @ 0x822E31E0
const char* fiPath_GetFileName(const char* path);                           // @ 0x822E3170
void fiAsciiTokenizer_SkipBlock(void* tokenizer);                           // @ 0x822E5CC8

void ph_ctor_FFD8(void* bound, void* resource);                             // @ 0x822AFFD8
void phCollisionPairArrayInit(void* polygon);                               // @ 0x8221FD78
void* phBoundGeometryIntermediate_Constructor(void* bound, void* resource);  // @ 0x82291310
void phBoundOctree_ResourceConstructor(void* bound, void* resource);        // @ 0x82298F50
void phBoundQuadtree_ResourceConstructor(void* bound, void* resource);      // @ 0x822AD610
void phBoundOTGrid_ResourceConstructor(void* bound, void* resource);        // @ 0x8229D5D0
void phBoundRibbon_ResourceConstructor(void* bound, void* resource);        // @ 0x822A2668
void phBoundComposite_ResourceConstructor(void* bound, void* resource);     // @ 0x82290E50

extern uint8_t g_physicsDisabled;  // @ 0x826064E0

/** A callback for bound types that this library does not know; `m_invoker` is called with its address first. */
struct phBoundCallback {
    uint32_t m_function;  // +0x00
    uint32_t m_unk04;     // +0x04
    uint32_t m_object;    // +0x08
    uint32_t m_invoker;   // +0x0C

    bool IsSet() const { return m_function != 0 || m_object != 0; }
};

/** Creates a bound from its type name, or loads one from a resource. Both are set by phDemoWorld. */
phBoundCallback g_phBoundCreateByName;      // @ 0x8261A710
phBoundCallback g_phBoundPlaceUnknownType;  // @ 0x8261A720

static bool HasDebugOutput(uint32_t flag) {
    return (g_phCollisionFlags & flag) != 0;
}

/** Leaves the folder entered by fiAssetManager_PushFolder; the depth is at +0x600 of the manager. */
static void PopFolder() {
    reinterpret_cast<int32_t*>(&g_assetManager)[0x600 / 4]--;
}

static void AppendName(char* out, const char* fileName, const char* suffix) {
    const size_t length = strlen(fileName);
    memcpy(out, fileName, length + 1);
    memcpy(out + length, suffix, strlen(suffix) + 1);
}

/** A new bound for the name that follows "type:". Sets `known` to false for a name not in the list. */
static void* CreateByTypeName(const char* typeName, bool* known) {
    static const phVec4 kUnitSize = {1.0f, 1.0f, 1.0f, 0.0f};  // w is not set in the original
    *known = true;
    void* bound;
    if (_stricmp(typeName, "SPHERE") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundSphereLayout))) != nullptr) {
            phBoundSphere_Constructor(bound);
        }
    } else if (_stricmp(typeName, "HOTDOG") == 0 || _stricmp(typeName, "CAPSULE") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundCapsuleLayout))) != nullptr) {
            phBoundCapsule_Constructor(bound);
        }
    } else if (_stricmp(typeName, "BOX") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundBoxLayout))) != nullptr) {
            phBoundBox_Constructor(bound, &kUnitSize.x);
        }
    } else if (_stricmp(typeName, "GEOMETRY") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundGeometryLayout))) != nullptr) {
            phBoundGeometry_Constructor(bound);
        }
    } else if (_stricmp(typeName, "OCTREE") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundTreeLayout))) != nullptr) {
            phBoundOctree_Constructor(bound);
        }
    } else if (_stricmp(typeName, "QUADTREE") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundTreeLayout))) != nullptr) {
            phBoundQuadtree_Constructor(bound);
        }
    } else if (_stricmp(typeName, "OTGRID") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundOTGridLayout))) != nullptr) {
            phBoundOTGrid_Constructor(bound);
        }
    } else if (_stricmp(typeName, "COMPOSITE") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundCompositeLayout))) != nullptr) {
            phBoundComposite_Constructor(bound);
        }
    } else if (_stricmp(typeName, "RIBBON") == 0) {
        if ((bound = rage_Alloc(sizeof(phBoundRibbonLayout))) != nullptr) {
            phBoundRibbon_Constructor(bound);
        }
    } else {
        *known = false;
        bound = nullptr;
    }
    return bound;
}

/** Reads the rest of the file into `bound` (slot 36). Deletes the bound and returns null if that fails. */
static void* FinishLoad(void* bound, void* tokenizer) {
    if (bound != nullptr && !phGuestVCall<36, uint8_t>(bound, tokenizer)) {
        phGuestVCall<0>(bound, 1);
        return nullptr;
    }
    return bound;
}

/**
 * phBound_LoadFile @ 0x8228C3C0 | size: 0x6B8 (was ph_C3C0)
 *
 * Loads NAME.bnd, NAME/bound.bnd or NAME/bound/bound.bnd. A folder in `name`
 * is entered first. Returns null without a file or for a file that cannot be
 * read; an unknown type leaves the stream open.
 */
void* phBound_LoadFile(const char* name) {
    char path[256];
    char folder[256];
    phNormalizePath(path, name, static_cast<int>(sizeof path));
    const char* fileName = path;
    bool inFolder = false;
    if (rage_StringFindChar(path, '/') != nullptr) {
        fiPath_GetFolder(folder, static_cast<int>(sizeof folder), path);
        fiAssetManager_PushFolder(&g_assetManager, folder);
        inFolder = true;
        fileName = fiPath_GetFileName(path);
    }

    void* stream = fiStreamBuf_OpenAll(&g_assetManager, fileName, "bnd", 1, 1);
    if (stream == nullptr) {
        char nested[256];
        AppendName(nested, fileName, "/bound");
        stream = fiStreamBuf_OpenAll(&g_assetManager, nested, "bnd", 1, 1);
    }
    if (stream == nullptr) {
        stream = fiStreamBuf_OpenAll(&g_assetManager, fileName, "bnd", 1, 1);
    }
    if (stream == nullptr) {
        char nested[256];
        AppendName(nested, fileName, "/bound/bound");
        stream = fiStreamBuf_OpenAll(&g_assetManager, nested, "bnd", 1, 1);
    }

    void* bound = nullptr;
    if (stream != nullptr) {
        phTokenizerStorage tokenizer;
        tokenizer.Init(fileName, stream);
        char skipped[64];
        char token[32];
        skipped[0] = '\0';
        phTokenizer_GetToken(&tokenizer, skipped, static_cast<int>(sizeof skipped));  // "version:"
        phTokenizer_GetToken(&tokenizer, token, 30);

        if (_stricmp(token, "1.01") == 0) {
            fiStreamBuf_Close(static_cast<fiStreamBuf*>(stream));
            if (inFolder) {
                PopFolder();
                inFolder = false;
            }
            bound = rage_Alloc(sizeof(phBoundGeometryLayout));
            if (bound != nullptr) {
                phBoundGeometry_Constructor(bound);
            }
            if (!phBoundGeometry_LoadFile(bound, name, nullptr)) {
                if (bound != nullptr) {
                    phGuestVCall<0>(bound, 1);
                }
                return nullptr;
            }
        } else if (_stricmp(token, "1.1") == 0 || _stricmp(token, "1.10") == 0) {
            skipped[0] = '\0';
            phTokenizer_GetToken(&tokenizer, skipped, static_cast<int>(sizeof skipped));  // "type:"
            phTokenizer_GetToken(&tokenizer, token, 30);
            bool known;
            bound = CreateByTypeName(token, &known);
            if (!known) {
                if (g_phBoundCreateByName.IsSet()) {
                    typedef void* (*Invoker)(phBoundCallback*, const char*);
                    const uintptr_t invoker = g_phBoundCreateByName.m_invoker;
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
            fiStreamBuf_Close(static_cast<fiStreamBuf*>(stream));
        } else {
            if (HasDebugOutput(0x200)) {
                nop_8240E6D0("phBound:Load - unknown version");
            }
            if (inFolder) {
                PopFolder();
            }
            return nullptr;
        }
    } else if (fiStreamBuf_OpenAll(&g_assetManager, fileName, "bbnd", 1, 1) == nullptr) {
        // A binary bound is looked for but not read.
        if (HasDebugOutput(0x40)) {
            nop_8240E6D0("phBound:Load - couldn't open filename '%s'", fileName);
        }
    }
    if (inFolder) {
        PopFolder();
    }
    return bound;
}

/**
 * phBound_LoadFromTokenizer @ 0x8228CA78 | size: 0x3A0 (was ph_CA78)
 *
 * Reads a bound that is part of a larger file. Mesh files of version 1.01 and
 * types from g_phBoundCreateByName are not supported here.
 */
void* phBound_LoadFromTokenizer(void* tokenizer) {
    char skipped[64];
    char token[32];
    skipped[0] = '\0';
    phTokenizer_GetToken(tokenizer, skipped, static_cast<int>(sizeof skipped));
    phTokenizer_GetToken(tokenizer, token, 30);
    if (_stricmp(token, "1.01") == 0) {
        if (HasDebugOutput(0x200)) {
            nop_8240E6D0("phBound:Load - unknown file version");
        }
        return nullptr;
    }
    if (_stricmp(token, "1.1") != 0 && _stricmp(token, "1.10") != 0) {
        if (HasDebugOutput(0x200)) {
            nop_8240E6D0("phBound:Load - unknown version");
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
    if (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "type:", 1) & 0xFF) {
        // One byte is too few for a type name; the value is not used.
        phTokenizer_GetToken(tokenizer, type, 1);
    }
    fiAsciiTokenizer_CheckTokenNoCase(tokenizer, "mtl", 1);
    phTokenizer_GetToken(tokenizer, name, static_cast<int>(sizeof name));
    const int32_t materialId = phGuestVCall<6, int32_t>(g_display_obj_ptr, static_cast<const char*>(name));
    if (fiAsciiTokenizer_CheckToken(tokenizer, "{", true)) {
        fiAsciiTokenizer_SkipBlock(tokenizer);
    }
    if (materialId == -1) {
        if (HasDebugOutput(0x200)) {
            nop_8240E6D0("Bound %s uses material %s that was not in the materials list",
                         phTokenizer_GetFileName(tokenizer), name);
        }
        return 0;
    }
    return static_cast<uint32_t>(materialId);
}

/** phBound slot 36 @ 0x8228DB60 | size: 0x5C. Every shape that can be loaded overrides this. */
bool phBound_Load(const void* self, void* /*tokenizer*/) {
    if (HasDebugOutput(0x200)) {
        nop_8240E6D0("phBound::Load_v110 - not defined for this bound type (%d)",
                     static_cast<unsigned>(phLayout<phBoundLayout>(self)->m_type));
    }
    return false;
}

/**
 * phBound_Place @ 0x8228DBC0 | size: 0x1C4
 *
 * Turns a bound that came with a resource into a live object: sets its vtable
 * and relocates its pointers.
 */
void phBound_Place(void* resource, void* bound) {
    g_physicsDisabled = 1;
    phBoundLayout* layout = phLayout<phBoundLayout>(bound);
    switch (layout->m_type) {
        case PH_BOUND_SPHERE:
            layout->m_pVtable = 0x82058584;
            break;
        case PH_BOUND_CAPSULE:
            layout->m_pVtable = 0x82058AAC;
            break;
        case PH_BOUND_BOX:
            ph_ctor_FFD8(bound, resource);
            layout->m_pVtable = 0x82058B8C;
            for (phPolygonLayout& polygon : phLayout<phBoundBoxLayout>(bound)->m_polygons) {
                phCollisionPairArrayInit(&polygon);
            }
            break;
        case PH_BOUND_GEOMETRY:  phBoundGeometryIntermediate_Constructor(bound, resource); break;
        case PH_BOUND_OCTREE:    phBoundOctree_ResourceConstructor(bound, resource); break;
        case PH_BOUND_QUADTREE:  phBoundQuadtree_ResourceConstructor(bound, resource); break;
        case PH_BOUND_OTGRID:    phBoundOTGrid_ResourceConstructor(bound, resource); break;
        case PH_BOUND_RIBBON:    phBoundRibbon_ResourceConstructor(bound, resource); break;
        case PH_BOUND_SURFACE:
            // Not relocated: the surface starts empty.
            phBound_Constructor(bound);
            layout->m_pVtable = 0x82058CE4;
            break;
        case PH_BOUND_COMPOSITE: phBoundComposite_ResourceConstructor(bound, resource); break;
        default: {
            typedef uint8_t (*Invoker)(phBoundCallback*, void*, void*);
            const uintptr_t invoker = g_phBoundPlaceUnknownType.m_invoker;
            if (!g_phBoundPlaceUnknownType.IsSet() ||
                !reinterpret_cast<Invoker>(invoker)(&g_phBoundPlaceUnknownType, bound, resource)) {
                nop_8240E6D0("Unknown bound type %d\n", static_cast<unsigned>(layout->m_type));
            }
            break;
        }
    }
    g_physicsDisabled = 0;
}

/**
 * phBoundRef_Construct (SinglesNetworkClient_8108) @ 0x823D8108 | size: 0x120
 *
 * Constructor of a pointer to a bound. In a resource that is being loaded it is
 * relocated, and the bound is made a live object; everywhere else it becomes null.
 */
void phBoundRef_Construct(void* reference) {
    uint32_t* pointer = static_cast<uint32_t*>(reference);
    if (!phResource_IsLoading(pointer)) {
        *pointer = 0;
        return;
    }
    phResource_Fixup(pointer, grcResourceMap::GetCurrent());
    phBound_Place(const_cast<grcResourceMap*>(grcResourceMap::GetCurrent()), phGuestPtr(*pointer));
}
