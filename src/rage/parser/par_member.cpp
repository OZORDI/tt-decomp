/**
 * par_member.cpp — members with simple values and texts
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cmath>
#include <cstring>
#include <string>

#include "rage/par_structure.hpp"
#include "rage/rage_allocator.h"
#include "rage/rage_string.h"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0, empty in the shipped game

namespace rage {

namespace {

constexpr const char* COMPONENT_NAMES[] = {"x", "y", "z", "w"};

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
    const parMemberSimpleData& data = *static_cast<const parMemberSimpleData*>(m_data);
    switch (GetType()) {
        case PAR_MEMBER_BOOL:
            Field<bool>(instance) = fabsf(data.m_default) > 0.001f;
            break;
        case PAR_MEMBER_INT8:
            Field<int8_t>(instance) = static_cast<int8_t>(static_cast<int32_t>(data.m_default));
            break;
        case PAR_MEMBER_UINT8:
            Field<uint8_t>(instance) = static_cast<uint8_t>(static_cast<int64_t>(data.m_default));
            break;
        case PAR_MEMBER_INT16:
            Field<int16_t>(instance) = static_cast<int16_t>(static_cast<int32_t>(data.m_default));
            break;
        case PAR_MEMBER_UINT16:
            Field<uint16_t>(instance) = static_cast<uint16_t>(static_cast<int64_t>(data.m_default));
            break;
        case PAR_MEMBER_INT:
            Field<int32_t>(instance) = static_cast<int32_t>(data.m_default);
            break;
        case PAR_MEMBER_UINT:
            Field<uint32_t>(instance) = static_cast<uint32_t>(static_cast<int64_t>(data.m_default));
            break;
        case PAR_MEMBER_FLOAT:
            Field<float>(instance) = data.m_default;
            break;
        case PAR_MEMBER_VECTOR2: {
            float* const vector = &Field<float>(instance);
            vector[0] = vector[1] = data.m_default;
            break;
        }
        case PAR_MEMBER_VECTOR3:
        case PAR_MEMBER_VECTOR4: {
            float* const vector = &Field<float>(instance);
            vector[0] = vector[1] = vector[2] = vector[3] = data.m_default;
            break;
        }
        case PAR_MEMBER_STRING:
        case PAR_MEMBER_STRUCT:
        case PAR_MEMBER_ARRAY:
            rage_DebugLog("Invalid type for simple member");
            break;
    }
}

/** rage::parMemberSimple::SaveToTree @ 0x8234FA48 | size: 0x400 */
parTreeNode* parMemberSimple::SaveToTree(void* instance) {
    switch (GetType()) {
        case PAR_MEMBER_BOOL: {
            const bool& field = Field<bool>(instance);
            const char* const name = GetName();
            const bool value = field;
            parTreeNode* const node = new parTreeNode;
            node->SetName(name, false);
            node->AddAttribute("value", value, false);
            return node;
        }
        case PAR_MEMBER_INT8: {
            const int8_t& field = Field<int8_t>(instance);
            return parTreeNode::CreateInt(GetName(), field);
        }
        case PAR_MEMBER_UINT8: {
            const uint8_t& field = Field<uint8_t>(instance);
            return parTreeNode::CreateInt(GetName(), field);
        }
        case PAR_MEMBER_INT16: {
            const int16_t& field = Field<int16_t>(instance);
            return parTreeNode::CreateInt(GetName(), field);
        }
        case PAR_MEMBER_UINT16: {
            const uint16_t& field = Field<uint16_t>(instance);
            return parTreeNode::CreateInt(GetName(), field);
        }
        case PAR_MEMBER_INT:
        case PAR_MEMBER_UINT: {
            const int32_t& field = Field<int32_t>(instance);
            return parTreeNode::CreateInt(GetName(), field);
        }
        case PAR_MEMBER_FLOAT: {
            const float& field = Field<float>(instance);
            return parTreeNode::CreateFloat(GetName(), field);
        }
        case PAR_MEMBER_VECTOR2: {
            const float* const vector = &Field<float>(instance);
            return parTreeNode::CreateVector2(GetName(), vector);
        }
        case PAR_MEMBER_VECTOR3: {
            const float* const vector = &Field<float>(instance);
            return parTreeNode::CreateVector3(GetName(), vector);
        }
        case PAR_MEMBER_VECTOR4: {
            const float* const vector = &Field<float>(instance);
            return parTreeNode::CreateVector4(GetName(), vector);
        }
        case PAR_MEMBER_STRING:
        case PAR_MEMBER_STRUCT:
        case PAR_MEMBER_ARRAY:
            rage_DebugLog("Invalid type for simple member");
            break;
    }
    return nullptr;
}

/**
 * rage::parMemberSimple::Load @ 0x8234FE48 | size: 0x390
 *
 * The attributes must exist, the original does not check it either.
 */
void parMemberSimple::Load(const parTreeNode* node, void* instance) {
    const parMemberType type = GetType();
    switch (type) {
        case PAR_MEMBER_BOOL: {
            const bool value = node->FindAttribute("value")->GetBool();
            Field<bool>(instance) = value;
            break;
        }
        case PAR_MEMBER_INT8:
        case PAR_MEMBER_UINT8: {
            const int32_t value = node->FindAttribute("value")->GetInt();
            Field<int8_t>(instance) = static_cast<int8_t>(value);
            break;
        }
        case PAR_MEMBER_INT16:
        case PAR_MEMBER_UINT16: {
            const int32_t value = node->FindAttribute("value")->GetInt();
            Field<int16_t>(instance) = static_cast<int16_t>(value);
            break;
        }
        case PAR_MEMBER_INT:
        case PAR_MEMBER_UINT: {
            const int32_t value = node->FindAttribute("value")->GetInt();
            Field<int32_t>(instance) = value;
            break;
        }
        case PAR_MEMBER_FLOAT: {
            const float value = node->FindAttribute("value")->GetFloat();
            Field<float>(instance) = value;
            break;
        }
        case PAR_MEMBER_VECTOR2:
        case PAR_MEMBER_VECTOR3:
        case PAR_MEMBER_VECTOR4: {
            float* const vector = &Field<float>(instance);
            const int count = type - PAR_MEMBER_VECTOR2 + 2;
            for (int i = 0; i < count; ++i) {
                vector[i] = node->FindAttribute(COMPONENT_NAMES[i])->GetFloat();
            }
            break;
        }
        case PAR_MEMBER_STRING:
        case PAR_MEMBER_STRUCT:
        case PAR_MEMBER_ARRAY:
            rage_DebugLog("Invalid type for simple member");
            break;
    }
}

/** rage::parMemberString::Reset @ 0x8234F360 | size: 0xA8 — strings that are objects are not changed. */
void parMemberString::Reset(void* instance) {
    if (GetSubType() != CHARACTERS) {
        return;
    }
    if (HasFlag(PAR_MEMBER_IS_POINTER)) {
        *static_cast<char**>(GetField(instance)) = nullptr;
    } else {
        *static_cast<char*>(GetField(instance)) = '\0';
    }
}

/** rage::parMemberString::SaveToTree @ 0x8234F408 | size: 0x138 */
parTreeNode* parMemberString::SaveToTree(void* instance) {
    const char* text = nullptr;
    switch (GetSubType()) {
        case CHARACTERS:
            text = HasFlag(PAR_MEMBER_IS_POINTER) ? *static_cast<const char* const*>(GetField(instance))
                                                 : static_cast<const char*>(GetField(instance));
            break;
        case STD_STRING:
            text = static_cast<const std::string*>(GetField(instance))->c_str();
            break;
        case CONST_STRING:
            text = *static_cast<const char* const*>(GetField(instance));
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
    switch (GetSubType()) {
        case CHARACTERS: {
            const bool isPointer = HasFlag(PAR_MEMBER_IS_POINTER);
            char* text = static_cast<char*>(GetField(instance));
            if (isPointer) {
                char** const field = reinterpret_cast<char**>(text);
                text = new char[node->m_dataSize + 1];
                *field = text;
            }
            memcpy(text, node->m_data, node->m_dataSize);
            text[node->m_dataSize] = '\0';
            break;
        }
        case STD_STRING:
            static_cast<std::string*>(GetField(instance))->assign(node->m_data, node->m_dataSize);
            break;
        case CONST_STRING:
            rage_strReplace(static_cast<char**>(GetField(instance)), node->m_data);
            break;
    }
}

} // namespace rage
