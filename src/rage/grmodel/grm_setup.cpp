/**
 * grm_setup.cpp — Start and end of the frame for programs with models
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/grmodel/grm_setup.hpp"

#include "rage/grmodel/grm_model.hpp"
#include "rage/grmodel/grm_shader.hpp"
#include "rage/sys_param.hpp"

extern sysParam PARAM_nographics;    // @ 0x825CA8B8

/** grmSetup::CreateDefaultFactories @ 0x82378218 | size: 0x120 */
void grmSetup::CreateDefaultFactories() {
    grcSetup::CreateDefaultFactories();
    if (!PARAM_nographics.IsSet()) {
        g_grmLitVariant = grmRegisterVariant("default");
        g_grmUnlitVariant = grmRegisterVariant("unlit");
    }
    g_pGrmShaderFactory = new grmShaderFactoryStandard;
    grmModelFactory::s_pInstance = new grmModelFactory;
}

/** grmSetup::DestroyDefaultFactories @ 0x82378338 | size: 0x110 */
void grmSetup::DestroyDefaultFactories() {
    if (!PARAM_nographics.IsSet()) {
        g_grmLitVariant = -1;
        g_grmUnlitVariant = -1;
        for (grmShaderTemplate*& pTemplate : g_grmTemplates) {
            if (pTemplate != nullptr) {
                delete pTemplate;
                pTemplate = nullptr;
            }
        }
    }
    delete grmModelFactory::s_pInstance;
    delete g_pGrmShaderFactory;
    grcSetup::DestroyDefaultFactories();
}

/** grmSetup::BeginUpdate @ 0x82378448 | size: 0x4 */
void grmSetup::BeginUpdate() {
    grcSetup::BeginUpdate();
}
