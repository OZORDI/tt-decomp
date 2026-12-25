/**
 * par_structure.cpp — descriptions of data structures, which load them from a tree and save them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/par_structure.hpp"

#include <cstring>

namespace rage {

namespace {

// The functors that a structure starts with. The compiler merged them with other empty functions.
void* CreateNothing() { return nullptr; }                                               // @ 0x8210CAF8
parStructure* GetNoStructure(const void*) { return nullptr; }                           // @ 0x8210CAF8
void OnLoadNode(const parTreeNode*) {}                                                  // @ 0x8240E6D0
void OnSaveNode(parTreeNode*) {}                                                        // @ 0x8240E6D0
void OnInstance() {}                                                                    // @ 0x8240E6D0
void OnReserved(void*) {}                                                                // @ 0x8240E6D0
void OnMember(const parTreeNode*, parMember*, void*) {}                                 // @ 0x8240E6D0

/** Calls a hook of the structure and of all its base structures. Inlined by the original. */
template <class Hook, class... Args>
void CallHooks(parStructure* structure, Hook parStructure::*hook, void* instance, Args... args) {
    for (; structure != nullptr; structure = structure->m_base) {
        Hook& functor = structure->*hook;
        if (functor) {
            functor.SetObject(instance);
            functor(args...);
        }
    }
}

} // namespace

/** rage::parStructure::parStructure @ 0x8234CAD0 | size: 0x310 */
parStructure::parStructure()
    : m_create(CreateNothing), m_getStructure(GetNoStructure), m_preLoad(OnLoadNode), m_postLoad(OnInstance),
      m_preSave(OnInstance), m_postSave(OnSaveNode), m_reservedHookAfterSave(OnReserved), m_reservedHookBeforeSet(OnReserved), m_preSet(OnMember),
      m_postSet(OnMember) {}

/** rage::parStructure::~parStructure @ 0x8234CE30 | size: 0xC0 */
parStructure::~parStructure() {
    for (int i = 0; i < m_members.GetCount(); ++i) {
        delete m_members[i];
    }
}

/** rage::parStructure::SetMembers @ 0x8234CEF0 | size: 0xE0 */
void parStructure::SetMembers(parMemberData* const* list) {
    uint16_t count = 0;
    while (list[count] != nullptr) {
        ++count;
    }
    m_members.Create(count);
    for (int i = 0; list[i] != nullptr; ++i) {
        m_members.Append() = parMember::Create(list[i]);
    }
}

/** rage::parStructure::BuildTree @ 0x8234D118 | size: 0xF8 */
parTreeNode* parStructure::BuildTree() {
    parTreeNode* const node = new parTreeNode;
    node->SetName(m_name, true);
    node->m_version = m_version;
    SaveMembers(nullptr, node);
    return node;
}

/** rage::parStructure::SaveMembers @ 0x8234D210 | size: 0x138 — the members of the base structure come first. */
void parStructure::SaveMembers(void* instance, parTreeNode* node) {
    CallHooks(this, &parStructure::m_preSave, instance);
    for (int i = m_members.GetCount() - 1; i >= 0; --i) {
        m_members[i]->SaveToTree(instance)->InsertAsChildOf(node);
    }
    if (m_base != nullptr) {
        m_base->SaveMembers(instance, node);
    }
    CallHooks(this, &parStructure::m_postSave, instance, node);
}

/**
 * rage::parStructure::Load @ 0x8234D348 | size: 0x2D8
 *
 * The base structures are loaded first. The search for the child of a member begins behind the child of
 * the member before it, so the usual case, the order in which the members were saved, is fast.
 */
void parStructure::Load(const parTreeNode* node, void* instance) {
    CallHooks(this, &parStructure::m_preLoad, instance, node);

    parStructure* structures[16];       // the original does not check the number either
    int structureCount = 0;
    for (parStructure* structure = this; structure != nullptr; structure = structure->m_base) {
        structures[structureCount++] = structure;
    }

    const parTreeNode* const firstChild = node->m_child;
    const parTreeNode* start = firstChild;
    if (firstChild != nullptr) {
        for (int i = structureCount - 1; i >= 0; --i) {
            parStructure* const structure = structures[i];
            for (int j = 0; j < structure->m_members.GetCount(); ++j) {
                parMember* const member = structure->m_members[j];
                const parTreeNode* child = start;
                bool isFound = strcmp(child->GetName(), member->GetName()) == 0;
                while (!isFound) {
                    child = child->m_next != nullptr ? child->m_next : firstChild;
                    if (child == start) {
                        break;
                    }
                    isFound = strcmp(child->GetName(), member->GetName()) == 0;
                }

                if (isFound) {
                    void* const field = member->GetField(instance);
                    CallHooks(this, &parStructure::m_preSet, instance, child, member, field);
                    member->Load(child, instance);
                    CallHooks(this, &parStructure::m_postSet, instance, child, member, field);
                }
                start = start->m_next != nullptr ? start->m_next : firstChild;
            }
        }
    }

    CallHooks(this, &parStructure::m_postLoad, instance);
}

/** rage::parStructure::ResetMembers @ 0x8234D620 | size: 0x60 */
void parStructure::ResetMembers(void* instance) {
    for (int i = 0; i < m_members.GetCount(); ++i) {
        m_members[i]->Reset(instance);
    }
}

/** Inlined by the original, also in the constructor of pongSaveFile. */
parRTStructure::parRTStructure() {
    m_members.Create(MAX_MEMBERS);
}

/** rage::parRTStructure::parRTStructure @ 0x8234D680 | size: 0x68 */
parRTStructure::parRTStructure(const char* name) : parRTStructure() {
    m_name = name;
}

/** Copies the name of the next member. Inlined by the original. */
const char* parRTStructure::CopyName(const char* name) {
    return strcpy(m_names[m_members.GetCount()], name);
}

/** rage::parRTStructure::AddMember @ 0x8234D7C8 | size: 0xF8 */
void parRTStructure::AddMember(const char* name, int /*unused*/, void* value, parMemberType type) {
    parMemberSimpleData& data = m_memberData[m_members.GetCount()].m_simple;
    data.m_name = CopyName(name);
    data.m_offset = reinterpret_cast<uintptr_t>(value);
    data.m_type = type;
    data.m_default = 0.0f;
    data.m_flags = PAR_MEMBER_IS_STATIC;
    data.m_subType = 0;
    m_members.Append() = new parMemberSimple(&data);
}

/** rage::parRTStructure::AddStructure @ 0x8234D6E8 | size: 0xE0 */
parMember* parRTStructure::AddStructure(const char* name, parStructure* structure) {
    parMemberStructData& data = m_memberData[m_members.GetCount()].m_struct;
    data.m_name = CopyName(name);
    data.m_structure = structure;
    data.m_offset = 0;
    data.m_flags = PAR_MEMBER_HAS_STRUCTURE;
    data.m_type = PAR_MEMBER_STRUCT;
    data.m_subType = 0;
    data.m_structureName = nullptr;
    parMember* const member = new parMemberStruct(&data);
    m_members.Append() = member;
    return member;
}

} // namespace rage
