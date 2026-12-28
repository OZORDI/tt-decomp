/**
 * sg_drawable.hpp — sgRMDrawable, a node that draws one model
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "physics/ph_bound_layout.hpp"
#include "platform/layout.h"
#include "sg_node.hpp"

namespace rage {
class rmcDrawable;
}
using rage::rmcDrawable;

/** sgRMDrawable — [vtable @ 0x82071C6C], 0x60 bytes */
class sgRMDrawable : public sgNode {
public:
    /** Expanded inline in the original. The fourth components of the axes are not set. */
    sgRMDrawable();
    /** For an object in a resource file. @ 0x823D8F90 */
    explicit sgRMDrawable(const rage::ResourceMap& map);
    ~sgRMDrawable() override;                               // [0]  @ 0x823D8E30

    const char* GetName() const override;                   // [19] @ 0x823D8F80
    bool IsType(uint32_t typeId) const override;            // [20] @ 0x823D8DF8
    void AddValues() override;                         // [21] @ 0x823D8F18
    const char* GetTypeName() const override;               // [22] @ 0x823D8D18
    void Draw() override;                                   // [29] @ 0x823D8EA8
    virtual phMat44& GetMatrix();                           // [31] @ 0x823D8CD0
    virtual void SetMatrix(const phMat44& matrix);          // [32] @ 0x823D8CD8

    alignas(kMatrixAlignment) phMat44 m_matrix;  // +0x10  "matrix"
    char*        m_pName = nullptr;     // +0x50  "name", owned
    rmcDrawable* m_pDrawable = nullptr; // +0x54  may be null
    uint8_t      m_padding[8];          // +0x58
};
TT_ASSERT_SIZE(sgRMDrawable, 0x60);
