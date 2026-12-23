/**
 * msh_mesh.cpp — Meshes before they are packed for the GPU
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/mesh/msh_mesh.hpp"

extern "C" void rage_free(void* pointer);    // @ 0x820C00C0

mshUnk10::~mshUnk10() {
    rage_free(m_pUnk04);
    rage_free(m_pUnk00);
}

mshChannel::~mshChannel() {
    rage_free(m_pData);
}

/** mshMaterial::~mshMaterial @ 0x820EEA70 | size: 0xA4 - only what the members do */
mshMaterial::~mshMaterial() {
}

/** mshMesh::mshMesh @ 0x8212B968 | size: 0x9C */
mshMesh::mshMesh() : m_bSkinned(false) {
    m_sphere = {0.0f, 0.0f, 0.0f, 0.0f};
    m_boxMatrix[0].x = 1.0f;
    m_boxMatrix[0].y = 0.0f;
    m_boxMatrix[0].z = 0.0f;
    m_boxMatrix[1].x = 0.0f;
    m_boxMatrix[1].y = 1.0f;
    m_boxMatrix[1].z = 0.0f;
    m_boxMatrix[2].x = 0.0f;
    m_boxMatrix[2].y = 0.0f;
    m_boxMatrix[2].z = 1.0f;
    m_boxMatrix[3] = {0.0f, 0.0f, 0.0f, 0.0f};
    m_boxSize = {0.0f, 0.0f, 0.0f, 0.0f};
    m_unk84[0] = 0;
    m_unk84[1] = 0;
    m_unk84[2] = 0;
    m_unk84[3] = 0;
}

/** mshMesh::~mshMesh @ 0x820F12E0 | size: 0x68 - only what the members do; the original also frees the mesh */
mshMesh::~mshMesh() {
}
