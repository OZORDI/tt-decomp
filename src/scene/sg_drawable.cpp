/**
 * sg_drawable.cpp — sgRMDrawable, a node that draws one model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "sg_drawable.hpp"

#include <new>

#include "rage/data/resource_map.hpp"
#include "rage/data/xml_field_types.hpp"
#include "rage/rmcore/rmc_drawable.hpp"

extern "C" void rage_free(void* memory);  // @ 0x820C00C0

sgRMDrawable::sgRMDrawable() {
    for (int row = 0; row < 3; ++row) {
        phVec4& axis = m_matrix.row[row];
        axis.x = row == 0 ? 1.0f : 0.0f;
        axis.y = row == 1 ? 1.0f : 0.0f;
        axis.z = row == 2 ? 1.0f : 0.0f;
    }
    m_matrix.row[3] = {};
}

/** sgRMDrawable::sgRMDrawable @ 0x823D8F90 | size: 0xB4 (was lvlTableTop_8F90_p45) */
sgRMDrawable::sgRMDrawable(const rage::ResourceMap& map)
    : sgNode(map), m_matrix(m_matrix), m_pName(m_pName), m_pDrawable(m_pDrawable) {
    rage::Relocate(m_pName, map);
    rage::RelocateObject(m_pDrawable, map);
}

/** sgRMDrawable::~sgRMDrawable @ 0x823D8E30 | size: 0x74 */
sgRMDrawable::~sgRMDrawable() {
    rage_free(m_pName);
}

/** sgRMDrawable::GetName @ 0x823D8F80 | size: 0xC */
const char* sgRMDrawable::GetName() const {
    return "RMCoreNode";
}

/** sgRMDrawable::GetTypeName @ 0x823D8D18 | size: 0xC */
const char* sgRMDrawable::GetTypeName() const {
    return "sgRMDrawable";
}

/** sgRMDrawable::IsType @ 0x823D8DF8 | size: 0x38 */
bool sgRMDrawable::IsType(uint32_t typeId) const {
    return typeId == TYPE_SG_RM_DRAWABLE || sgNode::IsType(typeId);
}

/** sgRMDrawable::RegisterFields @ 0x823D8F18 | size: 0x64 */
void sgRMDrawable::RegisterFields() {
    RegisterSerializedField(this, "name", &m_pName, &g_stringFieldType, 0);
    RegisterSerializedField(this, "matrix", &m_matrix, &g_matrixFieldType, 0);
}

/** sgRMDrawable::Draw @ 0x823D8EA8 | size: 0x6C */
void sgRMDrawable::Draw() {
    if (m_pDrawable != nullptr) {
        m_pDrawable->Draw(reinterpret_cast<const rage::cmMatrix34&>(GetMatrix()), 0, 0, nullptr);
    }
}

/** sgRMDrawable::GetMatrix @ 0x823D8CD0 | size: 0x8 */
phMat44& sgRMDrawable::GetMatrix() {
    return m_matrix;
}

/** sgRMDrawable::SetMatrix @ 0x823D8CD8 | size: 0x40 */
void sgRMDrawable::SetMatrix(const phMat44& matrix) {
    m_matrix = matrix;
}
