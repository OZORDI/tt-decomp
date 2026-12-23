/**
 * ph_joint_misnamed.cpp — containers that an earlier pass named after joints.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * None of them belongs to rage::phJoint; their classes are not known.
 */

#include <cstring>

#include "ph_physics.hpp"

/** Up to eight 0x40-byte entries. Not a joint; its class is not known. */
struct EntryBlock {
    struct Entry {
        phVec4  m_unk00;      // +0x00
        phVec4  m_unk10;      // +0x10
        phVec4  m_unk20;      // +0x20
        float   m_unk30;      // +0x30
        float   m_unk34;      // +0x34
        uint8_t m_unk38;      // +0x38
        uint8_t m_unk39;      // +0x39
        uint8_t m_unk3A;      // +0x3A
        uint8_t m_unk3B[5];
    } m_entries[8];
    float   m_unk200[4];      // +0x200
    int16_t m_count;          // +0x210
    int16_t m_unk212;         // +0x212
    uint8_t m_unk214[0x0C];
};
static_assert(sizeof(EntryBlock::Entry) == 0x40 && sizeof(EntryBlock) == 0x220, "EntryBlock");

/**
 * @ 0x82154628 | size: 0xB0 (was phJoint3Dof_ResetAllJoints)
 * Sets default values in the used entries. The second argument is not read.
 * w of the three vectors is not set in the original; here it is 0.
 */
void EntryBlock_Reset(void* self, int unused) {
    (void)unused;
    EntryBlock* block = static_cast<EntryBlock*>(self);
    for (int i = 0; i < block->m_count; i++) {
        EntryBlock::Entry& entry = block->m_entries[i];
        entry.m_unk00 = {0.0f, -1.0f, 0.0f, 0.0f};
        entry.m_unk10 = phSplat(0.0f);
        entry.m_unk20 = phSplat(0.0f);
        entry.m_unk30 = 1.0f;
        entry.m_unk34 = 100.0f;
        entry.m_unk39 = 1;
        entry.m_unk3A = 0;
    }
    block->m_unk200[0] = 0.25f;
    block->m_unk200[1] = 0.25f;
    block->m_unk200[2] = 0.25f;
    block->m_unk200[3] = 1.0f;
}

/**
 * @ 0x821DC4F8 | size: 0x64 (was phJoint3Dof_C4F8_w)
 * Constructs four blocks of three used entries. The original also runs an
 * empty constructor (0x8240E6D0) on every entry.
 */
void* EntryBlocks_Constructor(void* self) {
    EntryBlock* blocks = static_cast<EntryBlock*>(self);
    for (int i = 0; i < 4; i++) {
        blocks[i].m_count = 3;
        blocks[i].m_unk212 = 3;
        EntryBlock_Reset(&blocks[i], -1);
    }
    return self;
}

/**
 * @ 0x822CE7C8 | size: 0x8C (was phJoint3Dof_E7C8_2h)
 * Resets matrix `index` of the array at +0x70 (w of the axis rows is left
 * alone) and the four vectors at +0xF0. The class of the object is not known.
 */
void Object_ResetMatrix70(void* self, uint32_t index) {
    uint8_t* object = static_cast<uint8_t*>(self);
    phMat44* matrix = reinterpret_cast<phMat44*>(object + 0x70) + index;
    matrix->row[0] = {1.0f, 0.0f, 0.0f, matrix->row[0].w};
    matrix->row[1] = {0.0f, 1.0f, 0.0f, matrix->row[1].w};
    matrix->row[2] = {0.0f, 0.0f, 1.0f, matrix->row[2].w};
    matrix->row[3] = phSplat(0.0f);
    memset(object + 0xF0, 0, 0x40);
}
