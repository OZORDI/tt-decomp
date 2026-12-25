/**
 * par_member_struct.cpp — members that are structures or pointers to structures
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstring>

#include "rage/par_manager.hpp"
#include "rage/par_structure.hpp"

namespace rage {

namespace {

bool IsNull(const parAttribute& name) {
    return strcmp(name.GetString(), "NULL") == 0;
}

/** What the release build kept of the checks: the condition is worked out, and nobody looks at it. */
void Check(bool /*condition*/) {}

} // namespace

bool parMemberStruct::IsReference() const {
    return GetSubType() == parMemberStructData::REFERENCE;
}

/** rage::parMemberStruct::GetStructure @ 0x8234EA88 | size: 0x88 — the one that the member was declared with. */
parStructure* parMemberStruct::GetStructure() const {
    return HasFlag(PAR_MEMBER_HAS_STRUCTURE) ? GetData().m_structure
                                             : g_parManager->FindStructure(GetData().m_structureName);
}

/** rage::parMemberStruct::GetInstanceStructure @ 0x8234EB10 | size: 0xBC — null for a null pointer. */
parStructure* parMemberStruct::GetInstanceStructure(void* instance) const {
    parStructure* const structure = GetStructure();
    if (!HasFlag(PAR_MEMBER_IS_POINTER)) {
        return structure;
    }
    const void* const object = *static_cast<void**>(GetField(instance));
    if (object == nullptr) {
        return nullptr;
    }
    parStructure* const instanceStructure = structure->m_getStructure(object);
    Check(HasFlag(PAR_MEMBER_IS_POINTER));
    return instanceStructure;
}

/**
 * rage::parMemberStruct::SaveToTree @ 0x8234EBD0 | size: 0x340
 *
 * A reference only gets the attribute "ref" with a name. Other pointers get the attribute "type" with
 * the name of the structure.
 */
parTreeNode* parMemberStruct::SaveToTree(void* instance) {
    parTreeNode* const node = new parTreeNode;
    node->SetName(GetName(), false);

    void* const object =
        HasFlag(PAR_MEMBER_IS_POINTER) ? *static_cast<void**>(GetField(instance)) : GetField(instance);
    if (HasFlag(PAR_MEMBER_IS_POINTER)) {
        if (IsReference()) {
            if (object == nullptr && !HasFlag(PAR_MEMBER_NAMES_NULL)) {
                node->AddAttribute("ref", "NULL", false, false);
            } else {
                node->AddAttribute("ref", GetData().m_getReferenceName(object), false, true);
            }
            return node;
        }
        if (object == nullptr) {
            node->AddAttribute("type", "NULL", false, false);
            return node;
        }
    }

    parStructure* const structure = GetInstanceStructure(instance);
    node->m_version = structure->m_version;
    if (HasFlag(PAR_MEMBER_IS_POINTER) && !IsReference() && object != nullptr) {
        node->AddAttribute("type", structure->m_name, true, true);
    }
    Check(HasFlag(PAR_MEMBER_IS_POINTER) || GetFlags() != 0);   // which flag the second one was is lost
    structure->SaveMembers(object, node);
    return node;
}

/** rage::parMemberStruct::Load @ 0x8234EF10 | size: 0x1E0 — an object that exists is loaded again. */
void parMemberStruct::Load(const parTreeNode* node, void* instance) {
    if (!HasFlag(PAR_MEMBER_IS_POINTER)) {
        GetStructure()->Load(node, GetField(instance));
        return;
    }

    void*& object = *static_cast<void**>(GetField(instance));
    if (IsReference()) {
        const parAttribute* const name = node->FindAttribute("ref");
        const bool isNull = name == nullptr || (!HasFlag(PAR_MEMBER_NAMES_NULL) && IsNull(*name));
        object = isNull ? nullptr : GetData().m_findReference(name->GetString());
        return;
    }
    if (object == nullptr) {
        object = CreateInstance(node, instance);
        if (object == nullptr) {
            return;
        }
    }
    GetInstanceStructure(instance)->Load(node, object);
}

/** rage::parMemberStruct::Reset @ 0x8234F0F0 | size: 0x98 */
void parMemberStruct::Reset(void* instance) {
    const bool isPointer = HasFlag(PAR_MEMBER_IS_POINTER);
    void* const field = GetField(instance);
    if (isPointer) {
        *static_cast<void**>(field) = nullptr;
    } else {
        GetStructure()->ResetMembers(field);
    }
}

/**
 * rage::parMemberStruct::CreateInstance @ 0x8234F188 | size: 0x1D8
 *
 * Creates an object of the structure that the attribute "type" names, and puts it into the instance.
 * The attribute must exist, and unless there is a function for unknown types, the structure too; the
 * original does not check it either.
 */
void* parMemberStruct::CreateInstance(const parTreeNode* node, void* instance) {
    if (!HasFlag(PAR_MEMBER_IS_POINTER)) {
        return GetField(instance);
    }
    const parAttribute* const type = node->FindAttribute("type");
    if (IsNull(*type)) {
        return nullptr;
    }

    GetStructure();     // only the search is left of what the original did with it
    Check(HasFlag(PAR_MEMBER_IS_POINTER));
    parStructure* const structure = g_parManager->FindStructure(type->GetString());
    void* object;
    if ((GetData().m_flags & PAR_MEMBER_CAN_CREATE) != 0 && structure == nullptr && GetData().m_createFromNode != nullptr) {
        object = GetData().m_createFromNode(node);
    } else {
        object = structure->m_create();
        structure->ResetMembers(object);
    }
    *static_cast<void**>(GetField(instance)) = object;
    return *static_cast<void**>(GetField(instance));
}

} // namespace rage
