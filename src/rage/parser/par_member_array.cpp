/**
 * par_member_array.cpp — members that are arrays
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <algorithm>
#include <cstring>

#include "rage/par_structure.hpp"

extern "C" void rage_DebugLog(const char* format, ...);     // @ 0x8240E6D0

namespace rage {

namespace {

/** What "content" is for an array of numbers. Null for elements that get a child each. */
const char* GetContentName(parMemberType type) {
    switch (type) {
        case PAR_MEMBER_INT8:
        case PAR_MEMBER_UINT8:
            return "char_array";
        case PAR_MEMBER_INT16:
        case PAR_MEMBER_UINT16:
            return "short_array";
        case PAR_MEMBER_INT:
        case PAR_MEMBER_UINT:
            return "int_array";
        case PAR_MEMBER_FLOAT:
            return "float_array";
        case PAR_MEMBER_VECTOR2:
            return "vector2_array";
        case PAR_MEMBER_VECTOR3:
            return "vector3_array";
        case PAR_MEMBER_VECTOR4:
            return "vector4_array";
        default:
            return nullptr;
    }
}

/** The ways to keep a pointer and a count. The original is 8 bytes for all of them. */
template <class Count> struct CountedArray {
    void* m_elements;
    Count m_count;
};
struct ArrayRange {
    char* m_begin;
    char* m_end;
};

template <class Count> void ReadCountedArray(const void* field, void*& elements, uint32_t& count) {
    const CountedArray<Count>& array = *static_cast<const CountedArray<Count>*>(field);
    count = array.m_count;
    elements = count != 0 ? array.m_elements : nullptr;
}

} // namespace

/** rage::parMemberArray::~parMemberArray @ 0x8234E0D8 | size: 0x60 */
parMemberArray::~parMemberArray() {
    delete m_element;
}

/** rage::parMemberArray::IsFixedSize @ 0x8234E058 | size: 0x30 */
bool parMemberArray::IsFixedSize() const {
    const uint8_t storage = m_data->m_subType;
    return storage == PAR_ARRAY_FIXED_OFFSET || storage == PAR_ARRAY_FIXED || storage == PAR_ARRAY_FIXED_POINTER;
}

/** rage::parMemberArray::GetElements @ 0x8234E138 | size: 0x238 */
void parMemberArray::GetElements(void* instance, void*& elements, uint32_t& count) const {
    elements = nullptr;
    count = 0;
    const parMemberArrayData& data = GetData();
    switch (data.m_subType) {
        case PAR_ARRAY_AT_ARRAY:
            ReadCountedArray<uint16_t>(GetField(instance), elements, count);
            break;
        case PAR_ARRAY_FIXED_COUNTED:
            rage_DebugLog("atFixedArray is currently broken");
            elements = GetField(instance);
            count = *reinterpret_cast<const uint32_t*>(static_cast<const char*>(elements) + 0x10000);
            break;
        case PAR_ARRAY_FIXED:
            elements = GetField(instance);
            count = data.m_count;
            break;
        case PAR_ARRAY_FIXED_POINTER:
            elements = *static_cast<void**>(GetField(instance));
            count = data.m_count;
            break;
        case PAR_ARRAY_FIXED_OFFSET:
            elements = reinterpret_cast<void*>(data.m_offset + reinterpret_cast<uintptr_t>(instance));
            count = data.m_count;
            break;
        case PAR_ARRAY_VECTOR: {
            const ArrayRange& range = *static_cast<const ArrayRange*>(GetField(instance));
            count = static_cast<uint32_t>(range.m_end - range.m_begin) / data.m_elementSize;
            elements = count != 0 ? range.m_begin : nullptr;
            break;
        }
        case PAR_ARRAY_COUNT8:
            ReadCountedArray<uint8_t>(GetField(instance), elements, count);
            break;
        case PAR_ARRAY_COUNT32:
            ReadCountedArray<uint32_t>(GetField(instance), elements, count);
            break;
    }
}

/** Points the element member to an element; its "instance" is then the first element. Inlined by the original. */
void parMemberArray::SelectElement(uint32_t index) {
    m_element->SetOffset(static_cast<uintptr_t>(GetData().m_elementSize) * index);
}

/** Sets default values from the element `first` on. Inlined by the original. */
void parMemberArray::ResetElements(uint32_t first, void* elements) {
    for (int i = static_cast<int>(first); i < static_cast<int>(GetData().m_count); ++i) {
        SelectElement(static_cast<uint32_t>(i));
        m_element->Reset(elements);
    }
}

/** rage::parMemberArray::SaveToTree @ 0x8234E370 | size: 0x398 */
parTreeNode* parMemberArray::SaveToTree(void* instance) {
    parTreeNode* const node = new parTreeNode;
    node->SetName(GetName(), false);

    void* elements;
    uint32_t count;
    GetElements(instance, elements, count);

    const char* const contentName = GetContentName(GetData().m_element->m_type);
    if (contentName != nullptr) {
        node->AddAttribute("content", contentName, true, true);
        node->SetData(elements, GetData().m_elementSize * count);
    } else {
        for (int i = static_cast<int>(count) - 1; i >= 0; --i) {
            SelectElement(static_cast<uint32_t>(i));
            m_element->SaveToTree(elements)->InsertAsChildOf(node);
        }
    }
    return node;
}

/**
 * rage::parMemberArray::Load @ 0x8234E708 | size: 0x380
 *
 * Numbers may be in the data of the node or in one child each. Elements that the node does not have
 * get their default values if the size of the array is fixed.
 */
void parMemberArray::Load(const parTreeNode* node, void* instance) {
    const parMemberArrayData& data = GetData();
    const bool isInData =
        GetContentName(data.m_element->m_type) != nullptr && node->m_hasData && node->m_child == nullptr;

    uint32_t newCount = 0;
    if (isInData) {
        newCount = node->m_dataSize / data.m_elementSize;
    } else {
        for (const parTreeNode* child = node->m_child; child != nullptr; child = child->m_next) {
            ++newCount;
        }
    }

    switch (data.m_subType) {
        case PAR_ARRAY_AT_ARRAY:
        case PAR_ARRAY_COUNT8:
        case PAR_ARRAY_COUNT32:
        case PAR_ARRAY_FIXED_POINTER:
        case PAR_ARRAY_VECTOR:
            data.m_resize(GetField(instance), newCount);
            break;
    }

    void* elements;
    uint32_t count;
    GetElements(instance, elements, count);

    if (isInData) {
        const uint32_t size = data.m_elementSize * count;
        memcpy(elements, node->m_data, std::min(node->m_dataSize, size));
        if (IsFixedSize() && node->m_dataSize < size) {
            ResetElements(node->m_dataSize / data.m_elementSize, elements);
        }
        return;
    }

    uint32_t index = 0;
    for (const parTreeNode* child = node->m_child; child != nullptr; child = child->m_next) {
        SelectElement(index);
        m_element->Reset(elements);
        m_element->Load(child, elements);
        ++index;
        if (IsFixedSize() && index == data.m_count) {
            break;
        }
    }
    if (IsFixedSize()) {
        ResetElements(index, elements);
    }
}

} // namespace rage
