/**
 * parMemberSimple.cpp — rage::parMemberSimple — scalar and vector fields
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage_par_internal.hpp"

#include <cmath>

using namespace rage_par_internal;

namespace {

/** Value types returned by virtual slot 5. 11..13 are valid but not simple. */
enum ValueType : std::uint32_t {
    VALUE_BOOL = 0,
    VALUE_INT8 = 1,
    VALUE_UINT8 = 2,
    VALUE_INT16 = 3,
    VALUE_UINT16 = 4,
    VALUE_INT32 = 5,
    VALUE_UINT32 = 6,
    VALUE_FLOAT = 7,
    VALUE_VECTOR2 = 8,
    VALUE_VECTOR3 = 9,
    VALUE_VECTOR4 = 10,
};

using GetWordFn = Address32 (*)(rage::parMemberSimple*);

std::uint32_t GetValueType(rage::parMemberSimple* member) {
    return GetParMemberVirtual<GetWordFn>(member, 5)(member);
}

void* GetMemberName(rage::parMemberSimple* member) {
    return ResolveAddress<void>(GetParMemberVirtual<GetWordFn>(member, 1)(member));
}

/** Virtual slot 2 is the member's offset inside the object. */
void* GetField(rage::parMemberSimple* member, std::uint32_t object) {
    return ResolveAddress<void>(GetParMemberVirtual<GetWordFn>(member, 2)(member) + object);
}

void StoreInteger(void* field, std::uint32_t valueType, std::int32_t value) {
    switch (valueType) {
        case VALUE_INT8:
        case VALUE_UINT8:
            *static_cast<std::uint8_t*>(field) = static_cast<std::uint8_t>(value);
            break;
        case VALUE_INT16:
        case VALUE_UINT16:
            *static_cast<std::uint16_t*>(field) = static_cast<std::uint16_t>(value);
            break;
        default:
            *static_cast<std::int32_t*>(field) = value;
            break;
    }
}

/** An integer attribute, or a string attribute parsed as one; otherwise 0. */
std::int32_t GetAttributeInt(void* attribute) {
    const std::uint8_t type = static_cast<std::uint8_t*>(attribute)[8];
    if (type == 1) {
        return *reinterpret_cast<std::int32_t*>(static_cast<std::uint8_t*>(attribute) + 4);
    }
    if (type == 0) {
        return std::atoi(*reinterpret_cast<const char**>(static_cast<std::uint8_t*>(attribute) + 4));
    }
    return 0;
}

}  // namespace

namespace rage {

// ═════════════════════════════════════════════════════════════════════════════
// rage::parMemberSimple Implementation
// ═════════════════════════════════════════════════════════════════════════════

/**
 * parMemberSimple::~parMemberSimple() @ 0x8234CA38 | size: 0x50
 * Destructor with optional self-free (vtable slot 0)
 */
void* parMemberSimple::Destroy(uint32_t freeSelf) {
    parMember_Destructor();

    if (freeSelf & 0x1) {
        rage_free(this);
    }

    return this;
}

/**
 * parMemberSimple::vfn_1 @ 0x8234F690 | size: 0xC
 * Get type identifier from member descriptor (vtable slot 1)
 */
uint32_t parMemberSimple::GetType() const {
    return m_pMemberDesc->m_typeId;
}

/**
 * parMemberSimple::vfn_2 @ 0x8234F6A0 | size: 0xC
 * Get default value from member descriptor (vtable slot 2)
 */
uint32_t parMemberSimple::GetSize() const {
    return m_pMemberDesc->m_defaultValue;
}

/**
 * parMemberSimple::vfn_3 @ 0x8234F6B0 | size: 0xC
 * Set default value in member descriptor (vtable slot 3)
 */
void parMemberSimple::SetType(uint32_t value) {
    m_pMemberDesc->m_defaultValue = value;
}

/**
 * parMemberSimple::vfn_4 @ 0x8234F6C0 | size: 0xC
 * Get data type from member descriptor (vtable slot 4)
 */
uint16_t parMemberSimple::GetAlignment() const {
    return m_pMemberDesc->m_dataType;
}

/**
 * parMemberSimple::vfn_5 @ 0x8234F6D0 | size: 0xC
 * Get data format flags from member descriptor (vtable slot 5)
 */
uint8_t parMemberSimple::GetFlags() const {
    return m_pMemberDesc->m_formatFlags;
}

/**
 * parMemberSimple::vfn_10 @ 0x8234F6E0 | size: 0xC
 * Get additional flags from member descriptor (vtable slot 10)
 */
uint8_t parMemberSimple::GetCategory() const {
    return m_pMemberDesc->m_additionalFlags;
}

/**
 * parMemberSimple::vfn_8 @ 0x8234F778 | size: 0x2D0
 *
 * Writes the descriptor's default (a float, converted to the member's type)
 * to the field. Unsigned types convert through a 64-bit integer.
 */
void parMemberSimple::ResetToDefault(uint32_t memberOffset) {
    const uint32_t valueType = GetValueType(this);
    if (valueType > VALUE_VECTOR4) {
        return;
    }
    const float defaultValue = m_pMemberDesc->m_defaultValueFloat;
    void* field = GetField(this, memberOffset);

    switch (valueType) {
        case VALUE_BOOL:
            *static_cast<uint8_t*>(field) = std::fabs(defaultValue) > 0.001f;
            break;
        case VALUE_INT8:
        case VALUE_INT16:
        case VALUE_INT32:
            StoreInteger(field, valueType, static_cast<int32_t>(defaultValue));
            break;
        case VALUE_UINT8:
        case VALUE_UINT16:
        case VALUE_UINT32:
            StoreInteger(field, valueType, static_cast<int32_t>(static_cast<int64_t>(defaultValue)));
            break;
        case VALUE_FLOAT:
            *static_cast<float*>(field) = defaultValue;
            break;
        case VALUE_VECTOR2:
        case VALUE_VECTOR3:
        case VALUE_VECTOR4: {
            // Vector3 members occupy a full 16 bytes and all four are written.
            const int count = valueType == VALUE_VECTOR2 ? 2 : 4;
            for (int i = 0; i < count; ++i) {
                static_cast<float*>(field)[i] = defaultValue;
            }
            break;
        }
    }
}

/**
 * parMemberSimple::vfn_6 @ 0x8234FA48 | size: 0x400
 *
 * Returns a new node named after the member and holding the field's value.
 */
cmOperator* parMemberSimple::CreateOperator(uint32_t memberOffset) {
    const uint32_t valueType = GetValueType(this);
    if (valueType > VALUE_VECTOR4) {
        return nullptr;
    }
    const void* field = GetField(this, memberOffset);
    void* name = GetMemberName(this);

    void* node = nullptr;
    switch (valueType) {
        case VALUE_BOOL: {
            const uint8_t value = *static_cast<const uint8_t*>(field);
            node = rage_Alloc(sizeof(cmOperatorArrayPayload32));
            InitializeArrayOperator(static_cast<cmOperatorArrayPayload32*>(node));
            cmOperator_SetName(node, name, 0);
            cmOperator_SetBool(node, "value", value);
            break;
        }
        case VALUE_INT8:
            node = cmOperator_CreateInt(name, *static_cast<const int8_t*>(field), 0);
            break;
        case VALUE_UINT8:
            node = cmOperator_CreateInt(name, *static_cast<const uint8_t*>(field), 0);
            break;
        case VALUE_INT16:
            node = cmOperator_CreateInt(name, *static_cast<const int16_t*>(field), 0);
            break;
        case VALUE_UINT16:
            node = cmOperator_CreateInt(name, *static_cast<const uint16_t*>(field), 0);
            break;
        case VALUE_INT32:
        case VALUE_UINT32:
            node = cmOperator_CreateInt(name, *static_cast<const int32_t*>(field), 0);
            break;
        case VALUE_FLOAT:
            node = cmOperator_CreateFloat(name, *static_cast<const float*>(field));
            break;
        case VALUE_VECTOR2:
            node = cmOperator_CreateVector2(name, static_cast<const float*>(field));
            break;
        case VALUE_VECTOR3:
            node = cmOperator_CreateVector3(name, static_cast<const float*>(field));
            break;
        case VALUE_VECTOR4:
            node = cmOperator_CreateVector4(name, static_cast<const float*>(field));
            break;
    }
    return static_cast<cmOperator*>(node);
}

/**
 * parMemberSimple::vfn_7 @ 0x8234FE48 | size: 0x390
 *
 * Reads the field from a node: attribute "value" for scalars, attributes "x"
 * to "w" for vectors. The attributes must exist; the original does not check.
 */
void parMemberSimple::ApplyOperator(const cmOperator* pValueOperator, uint32_t memberOffset) {
    const uint32_t valueType = GetValueType(this);

    switch (valueType) {
        case VALUE_BOOL: {
            const bool value = cmOperator_GetBool(cmOperator_FindChild(pValueOperator, "value"));
            *static_cast<uint8_t*>(GetField(this, memberOffset)) = value;
            break;
        }
        case VALUE_INT8:
        case VALUE_UINT8:
        case VALUE_INT16:
        case VALUE_UINT16:
        case VALUE_INT32:
        case VALUE_UINT32: {
            const int32_t value = GetAttributeInt(cmOperator_FindChild(pValueOperator, "value"));
            StoreInteger(GetField(this, memberOffset), valueType, value);
            break;
        }
        case VALUE_FLOAT: {
            const float value = cmOperator_GetFloat(cmOperator_FindChild(pValueOperator, "value"));
            *static_cast<float*>(GetField(this, memberOffset)) = value;
            break;
        }
        case VALUE_VECTOR2:
        case VALUE_VECTOR3:
        case VALUE_VECTOR4: {
            static const char* const COMPONENT_NAMES[] = {"x", "y", "z", "w"};
            float* field = static_cast<float*>(GetField(this, memberOffset));
            const uint32_t count = valueType - VALUE_VECTOR2 + 2;
            for (uint32_t i = 0; i < count; ++i) {
                field[i] = cmOperator_GetFloat(cmOperator_FindChild(pValueOperator, COMPONENT_NAMES[i]));
            }
            break;
        }
        default:
            break;
    }
}

} // namespace rage
