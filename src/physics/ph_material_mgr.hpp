/**
 * ph_material_mgr.hpp — the list of surface materials and the materials themselves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/at_array.hpp"
#include "rage/at_map.hpp"
#include "rage/data/dat_base.hpp"

#include <cstdint>

struct fiStream;

namespace rage {

class fiBaseTokenizer;

/** How two surfaces act on each other when they touch. The start values are those of a pongSurface. */
class phMaterial : public rage::datBase {
public:
    ~phMaterial() override = default;                       // [0]
    virtual void Load(fiBaseTokenizer& tokenizer);         // [1] @ 0x82410B68
    virtual void Save(fiBaseTokenizer& tokenizer) const;   // [2] @ 0x82410BF8

    int32_t m_type = 0;             // +0x04  see pongSurface::PONG_MATERIAL
    const char* m_pName = "default";    // +0x08  owned by the map of the manager
    float m_friction = 0.5f;        // +0x0C
    float m_elasticity = 0.1f;      // +0x10
};

/** Adds what a soft surface and its particles need. */
class phSurface : public phMaterial {
public:
    void Load(fiBaseTokenizer& tokenizer) override;        // [1] @ 0x82410CB8
    void Save(fiBaseTokenizer& tokenizer) const override;  // [2] @ 0x82410EB0

    float m_grip = 1.0f;                        // +0x14
    float m_drag = 0.0f;                        // +0x18
    float m_width = 1.0f;                       // +0x1C
    float m_height = 0.0f;                      // +0x20
    float m_depth = 0.0f;                       // +0x24
    int16_t m_ptxIndex[2] = {-1, -1};           // +0x28  -1: none
    float m_ptxThreshold[2] = {0.25f, 0.5f};    // +0x2C  the first is a variable @ 0x825C8080
};

/** The list of materials. Material 0 is the default one.  [vtable @ 0x8204EA3C] */
class phMaterialMgr : public rage::datBase {
public:
    static constexpr int32_t kInvalidId = -1;

    /** The one manager of the program, null before it is made. */
    static phMaterialMgr* GetInstance();                                // @ 0x82228C58

    ~phMaterialMgr() override;                                          // [0]  @ 0x82228BE8
    /** Loads the materials of the current folder. There will be room for some more. */
    virtual void Load(int extraCount) = 0;                              // [1]
    /** Deletes the manager. */
    virtual void Destroy() = 0;                                         // [2]
    /** With the default one. */
    virtual int GetNumMaterials() const = 0;                            // [3]
    /** The default material if there is none with this name. */
    virtual const phMaterial& FindMaterial(const char* name) const = 0; // [4]
    /** The default material for 0 and for an invalid number. */
    virtual const phMaterial& GetMaterial(int32_t id) const { return GetMaterialImpl(id); }     // [5] @ 0x82228BD8
    /** kInvalidId if there is none with this name. */
    virtual int32_t FindMaterialId(const char* name) const { return FindMaterialIdImpl(name); } // [6] @ 0x82494130
    virtual void GetMaterialName(int32_t id, char* out, int size) const;    // [7]  @ 0x82410900
    /** kInvalidId if it is not in the list. */
    virtual int32_t GetMaterialId(const phMaterial& material) const = 0;    // [8]
    virtual const phMaterial& GetDefaultMaterial() const = 0;           // [9]
    /** There must be room for it. */
    virtual phMaterial& AddMaterial(const char* name) = 0;              // [10]
    virtual const phMaterial& GetMaterialImpl(int32_t id) const = 0;    // [11]
    virtual int32_t FindMaterialIdImpl(const char* name) const = 0;     // [12]
    virtual void OnReservedAfterFindMaterialId() {}                     // [13] shared; no caller found, purpose unknown
    virtual void LoadMaterial(phMaterial& material, fiBaseTokenizer& tokenizer) const;         // [14] @ 0x824109A0
    virtual void SaveMaterial(const phMaterial& material, fiBaseTokenizer& tokenizer) const;   // [15] @ 0x82410AF0

protected:
    char* m_pFolder = nullptr;  // +0x04  where the materials came from
};

}  // namespace rage

/** Material of this game: has effects for its contact with the ball.  [vtable @ 0x8204F70C], 0x3C bytes */
class pongSurface : public rage::phSurface {
public:
    enum { PONG_MATERIAL = 2 };

    pongSurface() { m_type = PONG_MATERIAL; }                       //     @ 0x82243E20
    ~pongSurface() override = default;                              // [0] @ 0x8222A960
    void Load(rage::fiBaseTokenizer& tokenizer) override;          // [1] @ 0x82243EA8
    void Save(rage::fiBaseTokenizer& tokenizer) const override;    // [2] @ 0x82243F78

    int16_t m_effect = -1;          // +0x34  -1: none
    int16_t m_sndFx = -1;           // +0x36  -1: none
    int16_t m_reservedAfterSoundEffect = 0;  // +0x38  purpose unknown
};

namespace rage {

/** rage::phMaterialMgrImpl<pongSurface, rage::phMaterialMgr>  [vtable @ 0x8204EAEC], 0x54 bytes */
class phMaterialMgrImpl : public phMaterialMgr {
public:
    /** Makes the material manager of the game with only the default material. Expanded inline in shShell::Start. */
    static void Create();

    ~phMaterialMgrImpl() override = default;                        // [0]  @ 0x8222A7E8, body @ 0x8222A738
    void Load(int extraCount) override;                             // [1]  @ 0x8222A040
    void Destroy() override;                                        // [2]  @ 0x8222A460
    int GetNumMaterials() const override { return m_materials.GetCount() + 1; }     // [3]  @ 0x8222A4A8
    const phMaterial& FindMaterial(const char* name) const override;        // [4]  @ 0x8222A4B8
    int32_t GetMaterialId(const phMaterial& material) const override;       // [8]  @ 0x8222A550
    const phMaterial& GetDefaultMaterial() const override { return m_default; }     // [9]  @ 0x8222A5B8
    phMaterial& AddMaterial(const char* name) override;                     // [10] @ 0x8222A5C0
    const phMaterial& GetMaterialImpl(int32_t id) const override;           // [11] @ 0x8222A640
    int32_t FindMaterialIdImpl(const char* name) const override;            // [12] @ 0x8222A670

private:
    void Reserve(int count);
    void LoadFile(fiStream* pStream, const char* name);          // @ 0x8222AA18
    bool IsDefaultName(const char* name) const;

    pongSurface m_default;                          // +0x08
    atMap<const char*, pongSurface*> m_byName;      // +0x44
    atArray<pongSurface> m_materials;               // +0x4C  material i + 1 is element i; Create @ 0x8222A838
};

}  // namespace rage

extern "C" rage::phMaterialMgr* g_pMaterialMgr;     // @ 0x826066E4
