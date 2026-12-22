/**
 * pong_ball_node.cpp — The ball's scene node
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_ball_internal.hpp"

using namespace pongGuest;

extern uint32_t g_activeBallNodePtr;           // @ 0x82606570

extern "C" void rage_free(void* memory);           // @ 0x820C00C0
extern void gmBallNode_DestructBase(void* node);  // @ 0x823D90A0  destructor of the base class

/** gmBallNode::DeletingDestructor @ 0x82280B18 | size: 0x80 */
gmBallNode* gmBallNode::DeletingDestructor(int flags) {
    m_pVtable  = 0x820571DC;
    m_pVtableB = 0x82057288;
    m_pVtableC = 0x82027B34;  // the original first stores the class's own vtable here
    gmBallNode_DestructBase(this);
    if (flags & 1)
        rage_free(this);
    return this;
}

/** Destructor entry for the base at +0x80. gmBallNode_SecondaryDtorThunk @ 0x82282498 | size: 0x8 */
gmBallNode* gmBallNode_SecondaryDtorThunk(void* baseC, int flags) {
    return reinterpret_cast<gmBallNode*>(static_cast<uint8_t*>(baseC) - 0x80)->DeletingDestructor(flags);
}

/**
 * gmBallNode_TertiaryDtorThunk @ 0x82281CF8 | size: 0x14
 *
 * Slot 0 of the vtable at +0x60. Calls slot 0 of the object at +0x1C of that
 * base with whatever the caller passed as further arguments.
 */
void gmBallNode_TertiaryDtorThunk(void* baseB, uint32_t argument) {
    CallVirtual(ReadGuestPtr<void>(baseB, 0x1C), 0, argument);
}

/** gmBallNode::GetTypeName @ 0x82280940 | size: 0xC */
const char* gmBallNode::GetTypeName() {
    return "gmBallNode";  // @ 0x820570A0
}

/**
 * gmBallNode::IsType @ 0x822808E8 | size: 0x58
 *
 * A type id is the address of a variable that holds it. The first is this
 * class's or a base class's, as are the others; which is which is not known.
 */
bool gmBallNode::IsType(uint32_t typeId) {
    switch (typeId) {
    case 0x825C4954:
    case 0x825C2D74:
    case 0x825C2D78:
    case 0x825C93D0:
        return true;
    default:
        return false;
    }
}

/**
 * gmBallNode::Reset @ 0x82281368 | size: 0xA0
 *
 * Clears the pointer to the ball object, frees what the node owns and clears
 * the pointer to the active node. The fields keep their old values.
 */
void gmBallNode::Reset() {
    *GuestPtr<uint32_t>(g_gameBallStatePtr) = 0;
    for (uint32_t buffer : m_pBuffers)
        rage_free(GuestPtr<void>(buffer));

    if (m_unkB8 != 0)
        CallVirtual(GuestPtr<void>(m_unkB8 + 0x10), 0, 1);
    if (m_unkBC != 0)
        CallVirtual(GuestPtr<void>(m_unkBC), 0, 1);
    g_activeBallNodePtr = 0;
}
