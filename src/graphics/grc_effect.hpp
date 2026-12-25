/**
 * grc_effect.hpp — Compiled shader effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An effect holds techniques, each with one or more passes, and parameters. Parameters that several
 * effects share ("global") live in a pool; the others belong to one effect. Both are named by an
 * FXLHANDLE, 0 = none.
 */
#pragma once

#include <cstdint>

#include "graphics/fxl_effect.hpp"

namespace rage {
class grcTexture;
}
using rage::grcTexture;

struct grcEffect {
    enum VarType {
        kNone = 0,
        kInt = 1,
        kFloat = 2,
        kVector2 = 3,
        kVector3 = 4,
        kVector4 = 5,
        kTexture = 6,
        kBool = 7,
        kMatrix43 = 8,
        kMatrix44 = 9,
    };

    FXLEffect* m_pEffect = nullptr;   // +0x00
    char*      m_pName = nullptr;     // +0x04  path of the file
    int64_t    m_fileTime = 0;        // +0x08
    int32_t    m_globalVarCount = 0;  // +0x10  value of s_globalVarCount when the parameters were last sent

    ~grcEffect();                                                                          // @ 0x82159F88

    /** Loads fxl_final/<name>.fxc. Null = load the same file again. */
    bool Init(const char* pName);                                                          // @ 0x82159FE8
    void Shutdown();                                                                       // @ 0x8215A2A0
    /** Becomes a copy with parameters of its own. */
    bool Clone(const grcEffect& source);                                                   // @ 0x8215A1F8

    FXLHANDLE LookupVar(const char* pName, bool isRequired) const;                         // @ 0x8215A368
    FXLHANDLE LookupTechnique(const char* pName, bool isRequired) const;                   // @ 0x8215ADD0
    /** pReserved is set to 0 if given. */
    void GetVarDesc(FXLHANDLE var, const char*& pName, uint32_t& type, uint32_t& annotationCount, bool& isGlobal,
                    int32_t* pReserved) const;                                                 // @ 0x8215A3D0

    void SetVar(FXLHANDLE var, grcTexture* pTexture);                                      // @ 0x8215A830
    void SetVar(FXLHANDLE var, bool value);                                                // @ 0x8215A928
    void SetVar(FXLHANDLE var, int32_t value);                                             // @ 0x8215A9E0
    void SetVar(FXLHANDLE var, float value);                                               // @ 0x8215AA90
    /** As many components as the parameter has; the others are not meaningful. */
    void SetVar(FXLHANDLE var, const float* pComponents);                                  // @ 0x8215AB40
    /** Array of seven vectors, of which only two components matter. */
    void SetVar(FXLHANDLE var, const float (*pPairs)[2]);                                  // @ 0x8215AC28
    void SetVar(FXLHANDLE var, const FXLConstant& vector);                                 // @ 0x8215AD28

    void SetVectors(FXLHANDLE var, const FXLConstant* pVectors, uint32_t count) {
        --m_globalVarCount;
        FXLEffect_SetVectorArray(m_pEffect, var, pVectors, count);
    }
    void SetMatrix(FXLHANDLE var, const FXLConstant* pRows) {
        --m_globalVarCount;
        FXLEffect_SetMatrix(m_pEffect, var, pRows);
    }

    static FXLHANDLE LookupGlobalVar(const char* pName, bool isRequired);                  // @ 0x8215A2F8
    static void SetGlobalVar(FXLHANDLE var, grcTexture* pTexture);                         // @ 0x8215A5C8
    /** count 0 = all elements of the array. */
    static void SetGlobalVar(FXLHANDLE var, const FXLConstant* pVectors, uint32_t count);  // @ 0x8215A670
    static void SetGlobalVar(FXLHANDLE var, const FXLConstant (&rows)[4]);                 // @ 0x8215A740
    static void SetGlobalVar(FXLHANDLE var, const float* pValues, uint32_t count) {
        ++s_globalVarCount;
        FXLEffectPool_SetFloatArray(s_pPool, var, pValues, count);
    }
    static void SetGlobalVar(FXLHANDLE var, int32_t value) {
        ++s_globalVarCount;
        s_pPool->Modify(var)->f[0] = static_cast<float>(value);
    }
    static void SetGlobalVar(FXLHANDLE var, float value) {
        ++s_globalVarCount;
        s_pPool->Modify(var)->f[0] = value;
    }
    static void SetGlobalVar(FXLHANDLE var, const FXLConstant& vector) {
        ++s_globalVarCount;
        *s_pPool->Modify(var) = vector;
    }

    /** Starts a technique and returns its number of passes. */
    int BeginDraw(FXLHANDLE technique, bool restoreStates);                                // @ 0x8215AF90

    static FXLEffectPool* s_pPool;            // @ 0x825EBC40  the global parameters
    static FXLEffect*     s_pImmediate;       // @ 0x825EBC44  effect of the technique begun by grcBindImmediateTechnique
    static FXLHANDLE      s_immediateTechnique;  // @ 0x825EBC48
    static FXLEffect*     s_pDrawing;         // @ 0x825EBC4C  effect between BeginDraw and EndDraw
    static FXLEffect*     s_pCommitted;       // @ 0x825EBC50  effect whose parameters were sent last
    static int32_t        s_globalVarCount;   // @ 0x825EBC54  number of changes of global parameters

    /** Whether global parameters changed since the last call; the setters of own parameters make it true. */
    bool AcknowledgeChanges() {
        if (m_globalVarCount == s_globalVarCount) {
            return false;
        }
        m_globalVarCount = s_globalVarCount;
        return true;
    }

private:
    FXLConstant* Modify(FXLHANDLE var) {
        --m_globalVarCount;
        return m_pEffect->Modify(var);
    }
};

extern grcEffect g_imEffect;            // @ 0x82617E60  "/rage_im", draws what has no material
extern FXLHANDLE g_imDiffuseTexture;    // @ 0x825EB980  its texture

/** Makes a technique of g_imEffect active until the next call; 0 = none. @ 0x8215AE90 */
void grcBindImmediateTechnique(const void* pUnused, FXLHANDLE technique);
/** Gives g_imEffect its texture. @ 0x8215B0E8 */
void grcBindTexture(grcTexture* pTexture);
