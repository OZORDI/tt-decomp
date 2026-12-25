/**
 * fx_special_fx.hpp — the particle effects of the levels
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>

#include "rage/at_array.hpp"
#include "rage/misc/rage_cm_name_table.hpp"
#include "rage/rmptx/rm_ptx.hpp"
#include "game/pong_draw_bucket.hpp"
#include "scene/sg_node.hpp"

class grcTexture;

/** All emitters that were made from one file. 136 bytes. The name is ours. */
struct fxEffect {
    struct Instance {
        bool          m_isTaken = false;      // +0x00  set together with the next one, but never cleared
        bool          m_isUsed = false;       // +0x01
        rmPtxEmitter* m_pEmitter = nullptr;   // +0x04
    };

    ~fxEffect();                              // @ 0x82427338

    char               m_name[128];           // +0x00
    atArray<Instance*> m_instances;           // +0x80
};

/** The effects by name. The name is ours. */
struct fxEffectTable {
    fxEffectTable() : m_effects(true) {}
    ~fxEffectTable();                         // @ 0x82427238

    /** Null if there is none. @ 0x82426E78 */
    fxEffect* Find(const char* pName) const;

    atArray<void*>               m_reservedAtStart;  // +0x00  always empty
    rage::cmNameTable<fxEffect*> m_effects;   // +0x08  its Insert is 0x82427C40, its comparison of keys 0x82427E28
};

struct fxSpecialFx;
extern fxSpecialFx* g_pSpecialFx;    // @ 0x826066F8  nothing reads it

/**
 * fxSpecialFx — a node of the scene graph [vtables @ 0x820797BC, 0x82079840 (+0x10)], 244 bytes
 *
 * Reads the files *.levelfx, one for each level, which say where the emitters of the level are. They are drawn as
 * part of a bucket.
 */
struct fxSpecialFx : sgNode, pongRenderable {
    static constexpr int kMaxLevels = 22;

    fxEffectTable          m_table;                      // +0x20
    atArray<rmPtxEmitter*> m_levelEmitters[kMaxLevels];  // +0x34  of each level; destructor of the array: 0x82427DB0
    int32_t                m_levelCount = 0;             // +0xE4
    int32_t                m_level;                      // +0xE8  that is being played
    bool                   m_isLocked = false;           // +0xEC  no more effects can be loaded; nothing sets it
    grcTexture*            m_pTexture;                   // +0xF0  for all particles

    /** Also becomes g_pSpecialFx. */
    fxSpecialFx() { g_pSpecialFx = this; }
    ~fxSpecialFx() override;                             // [0]  @ 0x82427050 (body 0x824270A0)
    bool IsType(uint32_t typeId) const override;         // [20] @ 0x82426F08
    void RegisterFields() override {}                    // [21]
    const char* GetTypeName() const override;            // [22] @ 0x82426F40
    void Initialize() override;                          // [23] @ 0x82427408
    void Reset() override;                               // [25] @ 0x824274E8
    void Restart() override;                             // [26] @ 0x824274D0
    void Update() override;                              // [27] @ 0x82427A78
    /** Adds the effects to a bucket. */
    void Draw() override;                                // [29] @ 0x82427B08
    void Render(int bucket) override;                      // [0] of the renderable  @ 0x82427B28

    /** Reads the effects of a level. @ 0x82427600 */
    void LoadLevel(const char* pName, int32_t level);
    /** Reads an emitter, which is not used yet. Null if there is no such file. @ 0x82427868 */
    rmPtxEmitter* AddEmitter(const char* pName);
    /** Takes an emitter that is not used. Null if there is none. The other arguments are not read. @ 0x824279C8 */
    rmPtxEmitter* TakeEmitter(const char* pName, int32_t unused1, int32_t unused2, bool unused3, float unused4);
};
static_assert(sizeof(void*) != 4 || sizeof(fxEffect) == 0x88, "fxEffect");
static_assert(sizeof(void*) != 4 || offsetof(fxSpecialFx, m_levelCount) == 0xE4, "fxSpecialFx");
static_assert(sizeof(void*) != 4 || sizeof(fxSpecialFx) == 0xF4, "fxSpecialFx");
