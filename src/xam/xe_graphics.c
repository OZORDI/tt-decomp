/**
 * xe_graphics.c - creation of the object that g_animState points to
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Part of the game, not of the Xbox libraries. Drawing code applies the matrix
 * if m_unk18 is set.
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

void* rage_Alloc(uint32_t byteCount);   /* operator new @ 0x820DEC88 (was xe_EC88) */
extern void* g_animState;               /* @ 0x826063C4 */

typedef struct AnimState {
    uint32_t m_unk00;           /* +0x00  2 */
    uint32_t m_unk04;           /* +0x04  2 */
    float    m_unk08;           /* +0x08  1.5, a variable @ 0x825C9C8C */
    float    m_unk0C;           /* +0x0C  10, a variable @ 0x825C8A50 */
    uint8_t  m_unk10[8];        /* +0x10  not initialised */
    uint8_t  m_unk18;           /* +0x18 */
    uint8_t  m_unk19[7];
    float    m_matrix[4][4];    /* +0x20  the last column of rows 0 to 2 is not initialised */
    uint32_t m_unk60;           /* +0x60  not initialised */
    uint32_t m_unk64[5];        /* +0x64 */
    int32_t  m_unk78;           /* +0x78  -1 */
    uint32_t m_unk7C;           /* +0x7C  not initialised */
} AnimState;
_Static_assert(offsetof(AnimState, m_unk64) == 0x64 && sizeof(AnimState) == 0x80, "layout");

/** xe_E420 @ 0x8213E420 | size: 0x100 */
void xe_E420(void)
{
    AnimState* const state = (AnimState*)rage_Alloc(sizeof(AnimState));
    g_animState = state;
    if (state == NULL) {
        return;
    }

    state->m_unk00 = 2;
    state->m_unk04 = 2;
    state->m_unk08 = 1.5f;
    state->m_unk0C = 10.0f;
    state->m_unk18 = 0;
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            state->m_matrix[row][column] = row == column ? 1.0f : 0.0f;
        }
    }
    memset(state->m_matrix[3], 0, sizeof(state->m_matrix[3]));
    memset(state->m_unk64, 0, sizeof(state->m_unk64));
    state->m_unk78 = -1;
}
