/**
 * par_member.cpp — members with simple values and texts
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cmath>
#include <cstring>
#include <string>

#include "rage/par_structure.hpp"

extern "C" char* rage_strDuplicate(const char* text);   // @ 0x820C29E0
extern "C" void rage_free(void* memory);                // @ 0x820C00C0

namespace rage {

namespace {

constexpr const char* COMPONENT_NAMES[] = {"x", "y", "z", "w"};

/** Writes a number of the type and size of an integer member. */
void StoreInt(void* field, parMemberType type, int32_t value) {
    switch (type) {
        case PAR_MEMBER_INT8:
        case PAR_MEMBER_UINT8:
            *static_cast<int8_t*>(field) = static_cast<int8_t>(value);
            break;
        case PAR_MEMBER_INT16:
        case PAR_MEMBER_UINT16:
            *static_cast<int16_t*>(field) = static_cast<int16_t>(value);
            break;
        default:
            *static_cast<int32_t*>(field) = value;
            break;
    }
}

/** Replaces a text by a copy of another. @ 0x820CEC58 | size: 0x4C */
void SetText(char*& destination, const char* text) {
    char* const copy = rage_strDuplicate(text);
    rage_free(destination);
    destination = copy;
}

} // namespace

/** rage::parMember::Create @ 0x8234CFD0 | size: 0x148 */
parMember* parMember::Create(parMemberData* data) {
    switch (data->m_type) {
        case PAR_MEMBER_BOOL:
        case PAR_MEMBER_INT8:
        case PAR_MEMBER_UINT8:
        case PAR_MEMBER_INT16:
        case PAR_MEMBER_UINT16:
        case PAR_MEMBER_INT:
        case PAR_MEMBER_UINT:
        case PAR_MEMBER_FLOAT:
        case PAR_MEMBER_VECTOR2:
        case PAR_MEMBER_VECTOR3:
        case PAR_MEMBER_VECTOR4:
            return new parMemberSimple(static_cast<parMemberSimpleData*>(data));
        case PAR_MEMBER_STRING:
            return new parMemberString(data);
        case PAR_MEMBER_STRUCT:
            return new parMemberStruct(static_cast<parMemberStructData*>(data));
        case PAR_MEMBER_ARRAY: {
            parMemberArrayData* const arrayData = static_cast<parMemberArrayData*>(data);
            return new parMemberArray(arrayData, Create(arrayData->m_element));
        }
    }
    return nullptr;
}

/** rage::parMemberSimple::~parMemberSimple @ 0x8234F6F0 | size: 0x88 — other members never free their data. */
parMemberSimple::~parMemberSimple() {
    if (!HasFlag(PAR_MEMBER_IS_STATIC) && m_data != nullptr) {
        rage_free(const_cast<char*>(m_data->m_name));
        rage_free(m_data);
    }
}

/** rage::parMemberSimple::Reset @ 0x8234F778 | size: 0x2D0 */
void parMemberSimple::Reset(void* instance) {
    const float value = static_cast<const parMemberSimpleData*>(m_data)->m_default;
    void* const field = GetField(instance);
    const parMemberType type = GetType();
    switch (type) {
        case PAR_MEMBER_BOOL:
            *static_cast<bool*>(field) = fabsf(value) > 0.001f;
            break;
        case PAR_MEMBER_INT8:
        case PAR_MEMBER_INT16:
        case PAR_MEMBER_INT:
            StoreInt(field, type, static_cast<int32_t>(value));
            break;
        case PAR_MEMBER_UINT8:
        case PAR_MEMBER_UINT16:
        case PAR_MEMBER_UINT:
            StoreInt(field, type, static_cast<int32_t>(static_cast<int64_t>(value)));
            break;
        case PAR_MEMBER_FLOAT:
            *static_cast<float*>(field) = value;
            break;
        case PAR_MEMBER_VECTOR2:
        case PAR_MEMBER_VECTOR3:
        case PAR_MEMBER_VECTOR4: {
            const int count = type == PAR_MEMBER_VECTOR2 ? 2 : 4;
            for (int i = 0; i < count; ++i) {
                static_cast<float*>(field)[i] = value;
            }
            break;
        }
        default:
            break;
    }
}

/** rage::parMemberSimple::SaveToTree @ 0x8234FA48 | size: 0x400 */
parTreeNode* parMemberSimple::SaveToTree(void* instance) {
    const void* const field = GetField(instance);
    switch (GetType()) {
        case PAR_MEMBER_BOOL: {
            parTreeNode* const node = new parTreeNode;
            node->SetName(GetName(), false);
            node->AddAttribute("value", *static_cast<const bool*>(field), false);
            return node;
        }
        case PAR_MEMBER_INT8:
            return parTreeNode::CreateInt(GetName(), *static_cast<const int8_t*>(field));
        case PAR_MEMBER_UINT8:
            return parTreeNode::CreateInt(GetName(), *static_cast<const uint8_t*>(field));
        case PAR_MEMBER_INT16:
            return parTreeNode::CreateInt(GetName(), *static_cast<const int16_t*>(field));
        case PAR_MEMBER_UINT16:
            return parTreeNode::CreateInt(GetName(), *static_cast<const uint16_t*>(field));
        case PAR_MEMBER_INT:
        case PAR_MEMBER_UINT:
            return parTreeNode::CreateInt(GetName(), *static_cast<const int32_t*>(field));
        case PAR_MEMBER_FLOAT:
            return parTreeNode::CreateFloat(GetName(), *static_cast<const float*>(field));
        case PAR_MEMBER_VECTOR2:
            return parTreeNode::CreateVector2(GetName(), static_cast<const float*>(field));
        case PAR_MEMBER_VECTOR3:
            return parTreeNode::CreateVector3(GetName(), static_cast<const float*>(field));
        case PAR_MEMBER_VECTOR4:
            return parTreeNode::CreateVector4(GetName(), static_cast<const float*>(field));
        default:
            return nullptr;
    }
}

/**
 * rage::parMemberSimple::Load @ 0x8234FE48 | size: 0x390
 *
 * The attributes must exist, the original does not check it either.
 */
void parMemberSimple::Load(const parTreeNode* node, void* instance) {
    void* const field = GetField(instance);
    const parMemberType type = GetType();
    switch (type) {
        case PAR_MEMBER_BOOL:
            *static_cast<bool*>(field) = node->FindAttribute("value")->GetBool();
            break;
        case PAR_MEMBER_INT8:
        case PAR_MEMBER_UINT8:
        case PAR_MEMBER_INT16:
        case PAR_MEMBER_UINT16:
        case PAR_MEMBER_INT:
        case PAR_MEMBER_UINT:
            StoreInt(field, type, node->FindAttribute("value")->GetInt());
            break;
        case PAR_MEMBER_FLOAT:
            *static_cast<float*>(field) = node->FindAttribute("value")->GetFloat();
            break;
        case PAR_MEMBER_VECTOR2:
        case PAR_MEMBER_VECTOR3:
        case PAR_MEMBER_VECTOR4: {
            const int count = type - PAR_MEMBER_VECTOR2 + 2;
            for (int i = 0; i < count; ++i) {
                static_cast<float*>(field)[i] = node->FindAttribute(COMPONENT_NAMES[i])->GetFloat();
            }
            break;
        }
        default:
            break;
    }
}

/** rage::parMemberString::Reset @ 0x8234F360 | size: 0xA8 — strings that are objects are not changed. */
void parMemberString::Reset(void* instance) {
    if (GetSubType() != CHARACTERS) {
        return;
    }
    void* const field = GetField(instance);
    if (HasFlag(PAR_MEMBER_IS_POINTER)) {
        *static_cast<char**>(field) = nullptr;
    } else {
        *static_cast<char*>(field) = '\0';
    }
}

/** rage::parMemberString::SaveToTree @ 0x8234F408 | size: 0x138 */
parTreeNode* parMemberString::SaveToTree(void* instance) {
    const void* const field = GetField(instance);
    const char* text = nullptr;
    switch (GetSubType()) {
        case CHARACTERS:
            text = HasFlag(PAR_MEMBER_IS_POINTER) ? *static_cast<const char* const*>(field)
                                                 : static_cast<const char*>(field);
            break;
        case STD_STRING:
            text = static_cast<const std::string*>(field)->c_str();
            break;
        case CONST_STRING:
            text = *static_cast<const char* const*>(field);
            break;
    }
    return parTreeNode::CreateString(GetName(), text);
}

/**
 * rage::parMemberString::Load @ 0x8234F540 | size: 0x150
 *
 * The size of the characters in the instance is not known, so it is not checked. A pointer gets new
 * memory; the text that it had is not freed. For CONST_STRING the data must have a terminator, which
 * it has after loading a file.
 */
void parMemberString::Load(const parTreeNode* node, void* instance) {
    void* const field = GetField(instance);
    switch (GetSubType()) {
        case CHARACTERS: {
            char* text = static_cast<char*>(field);
            if (HasFlag(PAR_MEMBER_IS_POINTER)) {
                text = new char[node->m_dataSize + 1];
                *static_cast<char**>(field) = text;
            }
            memcpy(text, node->m_data, node->m_dataSize);
            text[node->m_dataSize] = '\0';
            break;
        }
        case STD_STRING:
            static_cast<std::string*>(field)->assign(node->m_data, node->m_dataSize);
            break;
        case CONST_STRING:
            SetText(*static_cast<char**>(field), node->m_data);
            break;
    }
}

} // namespace rage
