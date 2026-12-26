/**
 * grm_shader.hpp — Shaders: an effect together with the values of its parameters
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A template is an effect file, loaded once. A shader is an instance of it, with own values. A preset
 * (*.sps) names a template and gives values that several shaders share.
 */
#pragma once

#include <cstdint>

#include "graphics/grc_device.hpp"
#include "graphics/grc_effect.hpp"
#include "graphics/grc_texture.hpp"
#include "rage/at_array.hpp"
#include "rage/const_string.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/fiAsciiTokenizer.hpp"
#include "rage/rage_allocator.h"
#include "rage/rage_string.h"

struct grmMatrixSet;
namespace rage {
class grmModel;
class grmShader;
class grmShaderGroup;
class grmShaderPreset;
}
using rage::grmModel;
using rage::grmShader;
using rage::grmShaderGroup;
using rage::grmShaderPreset;

/** What a parameter of a template looks like in an editor. 56 bytes. */
struct grmShaderVarDesc {
    const char* m_pName = nullptr;            // +0x00
    uint32_t    m_reservedAfterName = 0;      // +0x04  always 0, purpose unknown
    uint32_t    m_type = grcEffect::kInt;     // +0x08  grcEffect::VarType
    const char* m_pTypeName = "int";          // +0x0C
    const char* m_pUiName = nullptr;          // +0x10
    const char* m_pUiWidget = nullptr;        // +0x14
    const char* m_pUiHelp = nullptr;          // +0x18
    const char* m_pUiHint = nullptr;          // +0x1C
    uint32_t    m_reservedAfterHint = 0;      // +0x20  always 0, purpose unknown
    float       m_uiMin = 0.0f;               // +0x24
    float       m_uiMax = 1.0f;               // +0x28
    float       m_uiStep = 0.001f;            // +0x2C
    int32_t     m_reservedAfterStep = 1;      // +0x30  always 1, purpose unknown
    uint32_t    m_flags = 0;                  // +0x34  1 = has a name for the editor

    ~grmShaderVarDesc() {}
};

struct grmShaderVar;
/** Constructor of a pointer to a list, which stays only if it is part of a resource being loaded. @ 0x820F0970 */
void grmPlaceVars(grmShaderVar*& pVar);

/** Value of a parameter, in a list. */
struct grmShaderVar {
    grmShaderVar() {
        grmPlaceVars(m_pNext);
        m_type = grcEffect::kNone;
        m_pName = nullptr;
        m_bFromPreset = false;
    }
    /** For an object that a resource file already filled in, with everything behind it. @ 0x820F6210 */
    explicit grmShaderVar(const grcResourceMap& map);
    /** Deletes the rest of the list too. @ 0x820EF008 */
    ~grmShaderVar();

    /** Drops the value. @ 0x820F6348 */
    void Clear();
    void SetName(const char* pName) {
        rage_free(m_pName);
        m_pName = rage_strDuplicate(pName);
    }
    /** Copies a value of a preset. Pointers are copied too, without a reference. @ 0x820F6408 */
    void CopyFromPreset(const grmShaderVar& source);
    /** Reads the type and the value. Textures are replaced by null if skipsTextures. @ 0x820F68D0 */
    void Load(rage::fiBaseTokenizer& tokenizer, bool skipsTextures);
    /** Takes type and value from the parameter of the same name. @ 0x820F6618 */
    void ReadFrom(const grcEffect& effect);
    /** Gives the value to the parameter of the same name. @ 0x820F6488 */
    void ApplyTo(grcEffect& effect) const;

    union {
        int32_t      m_int;
        float        m_floats[4];
        grcTexture*  m_pTexture;
        FXLConstant* m_pRows;                 // four rows of a matrix
    };                                        // +0x00
    char*         m_pName;                    // +0x10
    uint32_t      m_type;                     // +0x14  grcEffect::VarType
    grmShaderVar* m_pNext;                    // +0x18
    bool          m_bFromPreset;              // +0x1C  follows the preset when that is loaded again
};

/** An effect file and the parameters that an editor shows. */
struct grmShaderTemplate {
    ConstString  m_name;                      // +0x00
    grcEffect m_effect;                       // +0x08
    atArray<grmShaderVarDesc> m_varDescs;     // +0x20

    /** Finds the parameters with a name for the editor. @ 0x820F00D0 */
    void InitVarDescs();
};

static const int kGrmTemplateCount = 128;
extern grmShaderTemplate* g_grmTemplates[kGrmTemplateCount];    // @ 0x825EAF88

/** Slot of a template, which is loaded if necessary; -1 = no free slot. @ 0x820F0468 */
int32_t grmFindOrLoadTemplate(const char* pName);
/** @ 0x820EFFE8 */
void grmLoadTemplate(int32_t slot, const char* pName);

/** What is drawn. A shader has a technique for each. */
enum grmDrawType {
    grmdtDraw = 0,
    grmdtDrawSkinned = 1,
    grmdtBlit = 2,
    grmdtMemExport = 3,
    grmdtCount = 4,
};

// Techniques come in variants, whose names start with "<variant>_". "default" has no prefix.
static const int kGrmMaxVariants = 64;
static const int kGrmVariantNameSize = 0x20;
extern char    g_grmVariantNames[kGrmMaxVariants][kGrmVariantNameSize];    // @ 0x82607250
extern int32_t g_grmVariantCount;                                          // @ 0x82607A50
extern int32_t g_grmForcedVariant;     // @ 0x825C9A5C  -1 = one of the next two, depending on the lighting
extern int32_t g_grmLitVariant;        // @ 0x825C9A60
extern int32_t g_grmUnlitVariant;      // @ 0x825C9A64
/** Index of a variant, which is added if necessary. Shaders created before do not have it. @ 0x820EFF10 */
int32_t grmRegisterVariant(const char* pName);

// @ 0x82606350  grmShader* that draws everything instead of a model's own
extern rage::grmShader* g_pGrmOverrideShader;
extern grmShader* g_pActiveShader;    // @ 0x825EBA68  between BeginDraw and EndDraw

namespace rage {

/** Common interface of shaders. [vtable @ 0x8202F5C4] */
class grmShader : public rage::datBase {
public:
    enum Type { kBasic = 0, kEffect = 2 };

    explicit grmShader(Type type) : m_template(0), m_sorterIndex(0), m_lastUsedFrame(0) {
        // The original does not initialise kHidden.
        m_flags = static_cast<uint16_t>((m_flags & kHidden) | type << kTypeShift);
        m_pNext = s_pFirst;
        s_pFirst = this;
    }
    explicit grmShader(const grcResourceMap&) {
        m_pNext = s_pFirst;
        s_pFirst = this;
    }
    ~grmShader() override;                                                                        // [0] @ 0x820F5260

    /** Rectangle in pixels. technique 0 = the one for this. */
    virtual void Blit(int x1, int y1, int x2, int y2, float z, float u1, float v1, float u2, float v2,
                      uint32_t color, FXLHANDLE technique);                                     // [1] @ 0x820F5360
    /** ppArguments: file with values (*.sva) or bucket. argumentCount -1 = the first is a tokenizer. */
    virtual bool Load(const char* pTemplateName, int argumentCount, char** ppArguments,
                      const grmShaderPreset* pPreset) = 0;                                        // [2]
    virtual void Draw(const grmModel& model, int geometry, int unused, bool restoreStates) = 0;   // [3]
    virtual void DrawSkinned(const grmModel& model, int geometry, const grmMatrixSet* pMatrices, int matrixCount,
                             int unused, bool restoreStates) = 0;                                 // [4]
    /** Transforms the vertices into a buffer (pass 0) or draws from it (pass 1). */
    virtual void DrawMemExport(int pass, const grmModel& model, int geometry, const grmMatrixSet* pMatrices,
                               int matrixCount, int unused, bool restoreStates) = 0;             // [5]
    /** Returns the number of passes. */
    virtual int BeginDraw(int drawType, bool restoreStates, FXLHANDLE technique);                 // [6] @ 0x820F5330
    virtual void EndDraw();                                                                       // [7] @ 0x820F5350
    virtual void Bind(int pass) = 0;                                                              // [8]
    virtual void UnBind() {}                                                                      // [9]
    virtual const char* GetTemplateName() const = 0;                                              // [10]
    virtual int GetPassCount(int drawType) const = 0;                                             // [11]
    virtual int GetVarCount() const = 0;                                                          // [12]
    virtual void GetVarDesc(int index, grmShaderVarDesc& desc) const = 0;                         // [13]
    /** Looks up the textures that the effect file names. */
    virtual void BindNamedTextures() {}                                                           // [14]
    virtual void UpdatePresetVars() {}                                                            // [15]
    virtual grmShaderVar* GetVars() const = 0;                                                    // [16]
    virtual void ReloadTemplate() {}                                                              // [17]

    bool IsHidden() const { return (m_flags & kHidden) != 0; }
    /** Position in the drawing order; hidden shaders are in the first bucket. */
    uint32_t GetBucket() const { return IsHidden() ? 0 : m_flags >> kBucketShift & kBucketMask; }
    void SetBucket(uint32_t bucket) {
        m_flags = static_cast<uint16_t>((m_flags & ~(kBucketMask << kBucketShift)) |
                                        (bucket & kBucketMask) << kBucketShift);
    }
    uint32_t GetType() const { return m_flags >> kTypeShift; }

    static constexpr uint32_t kHidden = 1;        // the template asks for a negative bucket
    static constexpr uint32_t kHasPreset = 0x10;
    static constexpr uint32_t kBucketShift = 5;
    static constexpr uint32_t kBucketMask = 0x1F;
    static constexpr uint32_t kTypeShift = 10;

    uint16_t   m_flags;              // +0x04
    uint16_t   m_template;           // +0x06  index in g_grmTemplates
    uint32_t   m_sorterIndex;        // +0x08  position in the current grmShaderSorter; 0 = not in it
    grcEffect  m_effect;             // +0x10
    grmShader* m_pNext;              // +0x28
    int32_t    m_lastUsedFrame;      // +0x2C

    static grmShader* s_pFirst;      // @ 0x825EB258  all shaders
    static uint32_t   s_defaultBucket;  // @ 0x82606358
};

/** Shader without an effect of its own: one texture and the immediate technique. [vtable @ 0x8202F8FC] */
class grmShaderBasic : public grmShader {
public:
    explicit grmShaderBasic(int32_t bucket);                                    // @ 0x820F7758  -1 = default bucket
    explicit grmShaderBasic(const grcResourceMap& map) : grmShader(map) { grmPlaceVars(m_pTextureVar); }
    ~grmShaderBasic() override;                                                 // [0]  @ 0x820F7118

    bool Load(const char* pTemplateName, int argumentCount, char** ppArguments,
              const grmShaderPreset* pPreset) override;                         // [2]  @ 0x820F7A08
    void Draw(const grmModel& model, int geometry, int unused, bool restoreStates) override;  // [3] @ 0x820F7D08
    void DrawSkinned(const grmModel& model, int geometry, const grmMatrixSet* pMatrices, int matrixCount, int unused,
                     bool restoreStates) override;                              // [4]  @ 0x820F7D78
    void DrawMemExport(int, const grmModel&, int, const grmMatrixSet*, int, int, bool) override {}  // [5]
    void Bind(int pass) override;                                               // [8]  @ 0x820F7E50
    const char* GetTemplateName() const override { return "rage_default.shadert"; }  // [10] @ 0x820F7CF8
    int GetPassCount(int) const override { return 1; }                          // [11]
    int GetVarCount() const override { return 1; }                              // [12]
    void GetVarDesc(int index, grmShaderVarDesc& desc) const override;          // [13] @ 0x820F7F00
    grmShaderVar* GetVars() const override { return m_pTextureVar; }            // [16] @ 0x82491788

    grmShaderVar* m_pTextureVar;     // +0x30

private:
    bool LoadVars(rage::fiBaseTokenizer& tokenizer, grmShaderVar** ppVar);   // @ 0x820F7818
};

/** The texture is not repeated. [vtable @ 0x8202F85C] */
class grmShaderBasicClamped : public grmShaderBasic {
public:
    grmShaderBasicClamped() : grmShaderBasic(-1) {}
    bool Load(const char* pTemplateName, int argumentCount, char** ppArguments,
              const grmShaderPreset* pPreset) override;                         // [2]  @ 0x820F7CA0
};

/** Shader with an effect. [vtable @ 0x8202F2DC] */
class grmShaderFx : public grmShader {
public:
    grmShaderFx();
    explicit grmShaderFx(const grcResourceMap& map);                            // @ 0x820F05F8
    ~grmShaderFx() override;                                                    // [0]  @ 0x820EEF70

    void Blit(int x1, int y1, int x2, int y2, float z, float u1, float v1, float u2, float v2, uint32_t color,
              FXLHANDLE technique) override;                                    // [1]  @ 0x820EFEE0
    bool Load(const char* pTemplateName, int argumentCount, char** ppArguments,
              const grmShaderPreset* pPreset) override;                         // [2]  @ 0x820EF0C8
    void Draw(const grmModel& model, int geometry, int unused, bool restoreStates) override;  // [3] @ 0x820EFB30
    void DrawSkinned(const grmModel& model, int geometry, const grmMatrixSet* pMatrices, int matrixCount, int unused,
                     bool restoreStates) override;                              // [4]  @ 0x820EFBE0
    void DrawMemExport(int pass, const grmModel& model, int geometry, const grmMatrixSet* pMatrices, int matrixCount,
                       int unused, bool restoreStates) override;                // [5]  @ 0x820EFD28
    int BeginDraw(int drawType, bool restoreStates, FXLHANDLE technique) override;  // [6] @ 0x820EFA08
    void EndDraw() override;                                                    // [7]  @ 0x820EFAE8
    void Bind(int pass) override;                                               // [8]  @ 0x820EF928
    void UnBind() override;                                                     // [9]  @ 0x820EF9C8
    const char* GetTemplateName() const override;                               // [10] @ 0x820EF9E8
    int GetPassCount(int drawType) const override;                              // [11] @ 0x820EF060
    int GetVarCount() const override;                                           // [12] @ 0x820F0710
    void GetVarDesc(int index, grmShaderVarDesc& desc) const override;          // [13] @ 0x820F0738
    void BindNamedTextures() override;                                          // [14] @ 0x820EF7A0
    void UpdatePresetVars() override;                                           // [15] @ 0x820EF880
    grmShaderVar* GetVars() const override { return m_pVars; }                  // [16] @ 0x820F0730
    void ReloadTemplate() override;                                             // [17] @ 0x820F0578
    // Only this class has the last two. Nothing is known about their purpose, the names say no more than that.
    virtual int  GetReserved() const { return 0; }                              // [18] @ 0x8210CAF8
    virtual void Reserved() {}                                                  // [19] @ 0x8240E6D0

    char*         m_pVarFileName;    // +0x30  *.sva
    char*         m_pPresetName;     // +0x34
    uint16_t      m_preset;          // +0x38  index of the preset, 0 = none
    grmShaderVar* m_pVars;           // +0x3C

    struct TechniqueSet {
        FXLHANDLE m_techniques[grmdtCount];
    };
    atArray<TechniqueSet> m_techniqueSets;  // +0x40  one for each variant

private:
    /** Adds the values of the preset, looks up techniques and textures and sets the parameters. @ 0x820EF340 */
    void InitVars();
    bool LoadVars(rage::fiBaseTokenizer& tokenizer, grmShaderVar** ppNext);  // @ 0x820F54F0
    static int32_t GetVariant();
};

/** [vtable @ 0x8202F668] */
class grmShaderPreset : public rage::datBase {
public:
    virtual ~grmShaderPreset();                      // [0] @ 0x820F5CE8, body @ 0x820F5710

    /** Creates presets without content. @ 0x820F5BB0 */
    static void Allocate(uint32_t count);
    /** Deletes the presets. Inlined in shShell::Stop. */
    static void Release();
    /** Loads all presets of a folder and of those in it. The names start behind prefixLength. @ 0x820F5D88 */
    static void LoadFolder(const char* pPath, int prefixLength);
    /** Index of a preset, or -1. @ 0x820F5FC0 */
    static int32_t Find(const char* pName);
    static grmShaderPreset* Get(int32_t index);    // inlined everywhere

    /** pName null = load the same file again. @ 0x820F5798 */
    bool Load(const char* pName);

    grmShaderVar* m_pVars = nullptr;                 // +0x04
    char*         m_pName = nullptr;                 // +0x08
    grmShader*    m_pShader = nullptr;               // +0x0C  of the template
    int32_t       m_index;                           // +0x10
    char*         m_pComment = nullptr;              // +0x14
    bool          m_reservedFlags[2] = {};           // +0x18  only cleared, purpose unknown

private:
    grmShaderVar** FindVar(const char* pName);
    /** Adds the parameters that the file does not have, with the values in the template. @ 0x820F6040 */
    void AddMissingVars();
};

}  // namespace rage

using rage::grmShader;
using rage::grmShaderBasic;
using rage::grmShaderBasicClamped;
using rage::grmShaderFx;
using rage::grmShaderPreset;

extern grmShaderPreset* g_shaderPresetArray;    // @ 0x82606364
extern int32_t          g_shaderPresetCount;    // @ 0x8260635C  loaded so far
extern uint32_t         g_shaderPresetCapacity; // @ 0x82606360  only written
extern int32_t          g_shaderPresetReserved;  // @ 0x8260636C  only cleared by Allocate, purpose unknown
extern int32_t          g_shaderPresetReservedLast;  // @ 0x82606370  the same
inline grmShaderPreset* grmShaderPreset::Get(int32_t index) {
    return &g_shaderPresetArray[index];
}
extern const char*      g_shaderPresetFolder;   // @ 0x82606368  null = names have the path

namespace rage {

/** [vtable @ 0x8202F808] */
class grmShaderFactory {
public:
    virtual ~grmShaderFactory();                                                                  // [0] @ 0x820F6E60
    virtual grmShader* Create(const char* pTemplateName, int argumentCount, char** ppArguments) = 0;  // [1]
    virtual grmShaderGroup* CreateGroup() = 0;                                                    // [2]
    // Overloads stand in the reverse order of their slots: the original compiler laid them out that way.
    virtual grmShaderGroup* LoadGroup(rage::fiBaseTokenizer& tokenizer) = 0;                     // [4]
    virtual grmShaderGroup* LoadGroup(const char* pFileName) = 0;                                 // [3]
    virtual void PlaceShaders(const grcResourceMap& map, grmShader** ppShaders, int count) = 0;   // [5]
    virtual void PlaceShaderGroup(const grcResourceMap& map, grmShaderGroup*& pGroup) = 0;        // [6]
    virtual void PreloadShaders(const char* pFolder, bool startsAtSecondSlot) = 0;                 // [7]
};

/** [vtable @ 0x8202F830] */
class grmShaderFactoryStandard : public grmShaderFactory {
public:
    grmShader* Create(const char* pTemplateName, int argumentCount, char** ppArguments) override;  // [1] @ 0x820F6EC8
    grmShaderGroup* CreateGroup() override;                                                       // [2] @ 0x820F7490
    grmShaderGroup* LoadGroup(const char* pFileName) override;                                    // [3] @ 0x820F7640
    grmShaderGroup* LoadGroup(rage::fiBaseTokenizer& tokenizer) override;                        // [4] @ 0x820F74F8
    void PlaceShaders(const grcResourceMap& map, grmShader** ppShaders, int count) override;      // [5] @ 0x820F7190
    void PlaceShaderGroup(const grcResourceMap& map, grmShaderGroup*& pGroup) override;           // [6] @ 0x820F7290
    void PreloadShaders(const char* pFolder, bool startsAtSecondSlot) override;                    // [7] @ 0x820F72D8
};

}  // namespace rage

using rage::grmShaderFactory;
using rage::grmShaderFactoryStandard;

extern grmShaderFactory* g_pGrmShaderFactory;            // @ 0x82606374
static const int kGrmBucketNameCount = 32;
extern const char* g_grmBucketNames[kGrmBucketNameCount];  // @ 0x825EB1D8

// The bones that are in the constants of the vertex shader, so that they are not sent again.
static const int kGrmMatrixCacheSize = 512;
extern bool     g_grmMatrixCacheActive;                  // @ 0x8260633E
extern bool     g_grmMatrixCacheEnabled;                 // @ 0x8260633F
extern int32_t  g_grmMatrixCacheCount;                   // @ 0x825C9A70
extern uint16_t g_grmMatrixCache[kGrmMatrixCacheSize];   // @ 0x825EAB88  0xFFFF = none
