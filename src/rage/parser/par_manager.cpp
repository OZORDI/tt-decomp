/**
 * par_manager.cpp — the file types and the structures that the parser knows
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/par_manager.hpp"

#include <cstring>

#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"
#include "rage/par_stream.hpp"

rage::parManager* g_parManager = nullptr;  // @ 0x8271A374

namespace rage {

namespace {

/* The stream of the file stays open in all of these. */

/** @ 0x8234C560 | size: 0xD0 */
parStreamIn* CreateXmlInput(fiStream* stream) {
    return new parStreamInXml(stream);
}

/** @ 0x8234C630 | size: 0x78 */
parTree* LoadXml(fiStream* stream, uint32_t magic) {
    parStreamIn* const input = CreateXmlInput(stream);
    input->ReadHeader(magic);
    parTree* const tree = parTree::LoadTree(input);
    delete input;
    return tree;
}

/** @ 0x8234C6A8 | size: 0xA0 */
parStreamOut* CreateXmlOutput(fiStream* stream) {
    return new parStreamOutXml(stream);
}

/** @ 0x8234C748 | size: 0x68 */
bool SaveXml(fiStream* stream, const parTree* tree) {
    parStreamOut* const output = CreateXmlOutput(stream);
    const bool isSaved = parTree::SaveTree(output, tree);
    delete output;
    return isSaved;
}

/** @ 0x8234C7B0 | size: 0x3C */
bool IsRbf(uint32_t magic) {
    return memcmp(&magic, "RBF0", sizeof(magic)) == 0;
}

/** @ 0x8234C7F0 | size: 0xC8 */
parStreamIn* CreateRbfInput(fiStream* stream) {
    return new parStreamInRbf(stream);
}

/** @ 0x8234C8B8 | size: 0x78 */
parTree* LoadRbf(fiStream* stream, uint32_t magic) {
    parStreamIn* const input = CreateRbfInput(stream);
    input->ReadHeader(magic);
    parTree* const tree = parTree::LoadTree(input);
    delete input;
    return tree;
}

/** @ 0x8234C930 | size: 0xA0 */
parStreamOut* CreateRbfOutput(fiStream* stream) {
    return new parStreamOutRbf(stream);
}

/** @ 0x8234C9D0 | size: 0x68 */
bool SaveRbf(fiStream* stream, const parTree* tree) {
    parStreamOut* const output = CreateRbfOutput(stream);
    const bool isSaved = parTree::SaveTree(output, tree);
    delete output;
    return isSaved;
}

} // namespace

/** rage::parManager::RegisterFileTypes @ 0x8234B618 | size: 0x350 */
void parManager::RegisterFileTypes() {
    m_inputs.Insert(TYPE_XML, {{}, CreateXmlInput, LoadXml, "xml"});
    m_outputs.Insert(TYPE_XML, {CreateXmlOutput, SaveXml, "xml"});
    m_inputs.Insert(TYPE_RBF, {IsRbf, CreateRbfInput, LoadRbf, "rbf"});
    m_outputs.Insert(TYPE_RBF, {CreateRbfOutput, SaveRbf, "rbf"});
}

/** rage::parManager::~parManager @ 0x8234B510 | size: 0x108. The maps are cleared by copies of atMap::Clear from 0x8234BC30 on. */
parManager::~parManager() {
    m_inputs.Clear();
    m_outputs.Clear();
    for (decltype(m_structures)::Iterator it(m_structures); !it.IsAtEnd(); it.Next()) {
        parStructure*& structure = *it->m_value;
        delete structure;
        structure = nullptr;
    }
    m_structures.Clear();
}

/** rage::parManager::LoadTree @ 0x8234B968 | size: 0xB8 */
parTree* parManager::LoadTree(fiStream* stream) {
    int32_t type;
    uint32_t magic;
    FindFileType(stream, type, magic);
    const Input* const input = m_inputs.Find(type);
    return input != nullptr ? input->m_load(stream, magic) : nullptr;
}

/** rage::parManager::SaveTree @ 0x8234BA20 | size: 0x70 — the compiler made a version for TYPE_RBF only. */
bool parManager::SaveTree(fiStream* stream, const parTree* tree, FileType type) {
    const Output* const output = m_outputs.Find(type);
    return output != nullptr && output->m_save(stream, tree);
}

/** rage::parManager::FindFileType @ 0x8234BA90 | size: 0x130 — a file that nothing recognizes is taken for XML. */
void parManager::FindFileType(fiStream* stream, int32_t& type, uint32_t& magic) {
    fiStream_Read(stream, &magic, sizeof(magic));
    for (decltype(m_inputs)::Iterator it(m_inputs); !it.IsAtEnd(); it.Next()) {
        if (it->m_key != TYPE_XML && it->m_value.m_recognize(magic)) {
            type = it->m_key;
            return;
        }
    }
    type = TYPE_XML;
}

/** rage::parManager::FindStructure @ 0x8234BBC0 | size: 0x70 */
parStructure* parManager::FindStructure(const char* name) const {
    if (name[0] == '_' && name[1] == '_') {
        name += 2;
    }
    parStructure** const* const structure = m_structures.Find(name);
    return structure != nullptr && *structure != nullptr ? **structure : nullptr;
}

/** rage::parManager::LoadObject @ 0x82123F18 | size: 0x90 — the structure must be known. */
bool parManager::LoadObject(fiStream* stream, void** object) {
    parTree* const tree = LoadTree(stream);
    const parTreeNode* const root = tree->m_root;
    parStructure* const structure = FindStructure(root->GetName());
    void* const instance = structure->m_create();
    structure->ResetMembers(instance);
    *object = instance;
    structure->Load(root, instance);
    delete tree;
    return true;
}

/** rage::parManager::LoadStructure @ 0x8221ED38 | size: 0x90 */
bool parManager::LoadStructure(const char* name, const char* extension, parStructure* structure) {
    fiStream* const stream = fiStream_OpenAll(&g_assetManager, name, extension, false, true);
    if (stream == nullptr) {
        return false;
    }
    parTree* const tree = LoadTree(stream);
    structure->Load(tree->m_root, nullptr);
    delete tree;
    fiStream_Close(stream);
    return true;
}

} // namespace rage
