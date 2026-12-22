/**
 * swf_instance.cpp — rage::swfINSTANCE, an object on the display list
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "swf_internal.hpp"

namespace rage {

// ===========================================================================
// swfINSTANCE — Flash display object instance
// ===========================================================================

/**
 * swfINSTANCE::~swfINSTANCE() @ 0x823FB600 | size: 0x70
 *
 * Destructor. Cleans up a Flash display object instance and unlinks it
 * from the instance pool.
 */
swfINSTANCE::~swfINSTANCE() {
    swfInstance_Cleanup(this);
}

void swfINSTANCE_ScalarDestructor(swfINSTANCE* obj, int flags) {
    swfInstance_Cleanup(obj);

    if (flags & 0x1) {
        if (obj) {
            // Unlink from global instance pool
            void* pool = g_swfInstancePool;  // SDA offset 19536
            void* tail = *((void**)((char*)pool + 12));
            *((void**)((char*)obj + 0)) = tail;

            uint16_t count = *((uint16_t*)((char*)pool + 6));
            *((uint16_t*)((char*)pool + 6)) = count + 1;
            *((void**)((char*)pool + 12)) = obj;
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// swfINSTANCE — Flash display list instance (MovieClip)
//
// Memory layout (key fields):
//   +0x00: vtable          +0x04: m_pDefinition (swfFILE/sprite def)
//   +0x48: m_pActionList    +0xA0: m_pSprite (child sprite/shape)
//   +0xA4: m_currentFrame   +0xA6: m_depth
//   +0xA8: m_clipDepth      +0xAA: m_bIsPlaying (bool)
//   +0xAB: m_bDirty         +0xAC: m_bVisible
//   +0xB0: m_pParent        +0xB4: m_pChildList
//   +0xB8: m_pNextSibling
// ─────────────────────────────────────────────────────────────────────────────

/**
 * swfINSTANCE::GotoFrame @ 0x823FB7A8 | size: 0xF8
 *
 * Advances the timeline to target frame, executing frame commands along
 * the way. If the target is past the last frame, wraps to 0 and clears
 * all child instances' dirty flags. On each frame step, executes the
 * frame's command list (DoAction tags) if skipActions==0.
 */
void swfINSTANCE::GotoFrame(uint16_t targetFrame, uint8_t skipActions) {
    void* def = SwfGetDefinition(this);
    uint16_t totalFrames = SwfGetTotalFrames(def);

    if (targetFrame >= totalFrames) return;

    uint16_t& currentFrame = SwfCurrentFrameRef(this);
    uint16_t curFrame = currentFrame;
    if (curFrame == targetFrame) return;

    while (curFrame != targetFrame) {
        uint16_t nextFrame = (currentFrame + 1) & 0xFFFF;
        uint16_t maxFrames = SwfGetTotalFrames(SwfGetDefinition(this));

        if (nextFrame >= maxFrames) {
            for (swfINSTANCE* child = SwfChildList(this); child; child = SwfNextSibling(child)) {
                SwfWrapResetFlagRef(child) = 0;
            }
            nextFrame = 0;
        }
        currentFrame = nextFrame;

        if (skipActions == 0) {
            void* curDef2 = SwfGetDefinition(this);
            uint16_t frameIdx = currentFrame;
            void* frameTable = SwfGetFrameTable(curDef2);
            void* cmdList = *(void**)((char*)frameTable + frameIdx * 8 + 4);
            while (cmdList) {
                typedef void (*ExecFunc)(void*, swfINSTANCE*);
                void** cmdVtable = *(void***)cmdList;
                ExecFunc exec = (ExecFunc)cmdVtable[2];
                exec(cmdList, this);
                cmdList = *(void**)((char*)cmdList + 12);
            }
        } else {
            void* curDef2 = SwfGetDefinition(this);
            typedef void (*DefExecFunc)(void*, swfINSTANCE*);
            void** defVtable = *(void***)curDef2;
            DefExecFunc defExec = (DefExecFunc)defVtable[2];
            defExec(curDef2, this);
        }

        curFrame = currentFrame;
    }
}

/**
 * swfINSTANCE::NextFrame @ 0x823FB8A0 | size: 0x80
 *
 * Advances to next frame with wrapping. Saves and restores the
 * m_bIsPlaying flag, calling GotoFrame with play=true.
 */
void swfINSTANCE::NextFrame(void* context) {
    uint16_t curFrame = SwfCurrentFrameRef(this);
    uint16_t nextFrame = (curFrame + 1) & 0xFFFF;
    uint16_t maxFrames = SwfGetTotalFrames(SwfGetDefinition(this));

    if (nextFrame >= maxFrames) {
        nextFrame = 0;
    }

    uint8_t& isPlaying = SwfIsPlayingRef(this);
    uint8_t savedPlaying = isPlaying;
    isPlaying = 1;

    this->GotoFrame(nextFrame, (uint8_t)(uintptr_t)context);

    isPlaying = savedPlaying;
}

/**
 * swfINSTANCE::PrevFrame @ 0x823FB920 | size: 0x50
 *
 * Goes to previous frame. If at frame 0, wraps to last frame.
 * Calls GotoFrame (vtable slot 1) with stop flag.
 */
void swfINSTANCE::PrevFrame() {
    uint16_t curFrame = SwfCurrentFrameRef(this);

    if (curFrame == 0) {
        uint16_t maxFrames = SwfGetTotalFrames(SwfGetDefinition(this));
        uint16_t lastFrame = (maxFrames + 0x10000 - 1) & 0xFFFF;
        this->GotoFrame(lastFrame, 0);
    } else {
        uint16_t prevFrame = (curFrame + 0x10000 - 1) & 0xFFFF;
        this->GotoFrame(prevFrame, 0);
    }
}

/**
 * swfINSTANCE::MarkDirty @ 0x823FB760 | size: 0x48
 *
 * Sets the dirty flag (+171) to 1. If the parent sprite at +176 exists
 * and its definition type byte is not 2 (shape), calls the sprite's
 * Advance method (vtable slot 4).
 */
void swfINSTANCE::MarkDirty() {
    *(uint8_t*)((char*)this + 171) = 1;  // m_bDirty = true

    // Parent is another display-list instance (swfINSTANCE).
    swfINSTANCE* parentSprite = *(swfINSTANCE**)((char*)this + 176);
    if (!parentSprite) return;

    void* memberTable = *(void**)((char*)this + 4);
    if (!memberTable) return;

    uint8_t defType = *(uint8_t*)((char*)memberTable + 4);
    if (defType == 2) return;  // shapes don't need advance

    // Call parent's MarkDirty (virtual slot 4) via virtual dispatch
    parentSprite->MarkDirty();
}

/**
 * swfINSTANCE::SetVisible @ 0x823FB150 | size: 0x8
 *
 * Sets the visibility flag at +172 to true.
 */
void swfINSTANCE::SetVisible() {
    *(uint8_t*)((char*)this + 172) = 1;
}

/**
 * swfINSTANCE::EnumerateMembers @ 0x823FED18 | size: 0xBC
 *
 * Recursively enumerates all members: calls EnumerateMembers (vtable
 * slot 6) on the next sibling (+184), child list (+180), and sprite
 * (+160). Also walks the action list at +72, setting bit 0 of each
 * node's flags (+12).
 */
void swfINSTANCE::EnumerateMembers() {
    // Enumerate next sibling (another swfINSTANCE on the display list)
    swfINSTANCE* sibling = *(swfINSTANCE**)((char*)this + 184);
    if (sibling) {
        sibling->EnumerateMembers();
    }

    // Enumerate child list (head of children, also a swfINSTANCE)
    swfINSTANCE* childList = *(swfINSTANCE**)((char*)this + 180);
    if (childList) {
        childList->EnumerateMembers();
    }

    // Enumerate attached sprite/definition at +160.
    // This is a swfSCRIPTOBJECT-derived resource (sprite definition).
    swfSCRIPTOBJECT* sprite = *(swfSCRIPTOBJECT**)((char*)this + 160);
    if (sprite) {
        sprite->EnumerateMembers();
    }

    // Walk action list and set the visited bit without clobbering the next link.
    void* actionNode = *(void**)((char*)this + 72);
    while (actionNode) {
        void* nextNode = *(void**)((char*)actionNode + 12);
        *(uint32_t*)((char*)actionNode + 12) = ((uint32_t)(uintptr_t)nextNode) | SWF_ACTION_NODE_VISITED_BIT;
        actionNode = nextNode;
    }
}

/**
 * swfINSTANCE::GetMemberCount @ 0x823FB160 | size: 0x28
 *
 * Returns member count by delegating to the sprite at +160.
 * If no sprite, returns 0.
 */
int swfINSTANCE::GetMemberCount() {
    swfSCRIPTOBJECT* sprite = *(swfSCRIPTOBJECT**)((char*)this + 160);
    if (!sprite) return 0;

    // Virtual GetMemberCount (slot 8) via virtual dispatch
    return sprite->GetMemberCount();
}

/**
 * swfINSTANCE::VisitMembers @ 0x823FBF98 | size: 0x28
 *
 * Delegates to sprite at +160's VisitMembers (vtable slot 9).
 * If no sprite, returns 0.
 */
int swfINSTANCE::VisitMembers() {
    swfSCRIPTOBJECT* sprite = *(swfSCRIPTOBJECT**)((char*)this + 160);
    if (!sprite) return 0;

    // Virtual VisitMembers (slot 9) via virtual dispatch
    return sprite->VisitMembers();
}

// swfINSTANCE overrides for Flash display object properties:
// slot 10 = GetMember (770 lines — dispatches "this", "_parent", "_root", textColor,
//          _name, _width, _height, _xscale, _yscale, _alpha, _rotation, _x, _y, etc.)
bool swfINSTANCE::GetMember(const char* name, void* result) {
    // Full body @ 0x823FB970 is a 770-line property dispatcher that fans
    // out to "this", "_parent", "_root", textColor, _name, _width,
    // _height, _xscale, _yscale, _alpha, _rotation, _x, _y and friends
    // before falling back to the script-object base. Pending dedicated
    // lift; forwarding to base keeps non-display lookups working today.
    return swfSCRIPTOBJECT::GetMember(name, result);
}

// slot 11 = SetMember (736 lines — handles _x, _y, _xscale, _yscale, _alpha,
//          _rotation, _name, __texturename, __drawcallback, textColor, _visible, etc.)
void swfINSTANCE::SetMember(const char* name, void* value) {
    // Full body @ 0x823FC1A8 (736 lines) mirrors GetMember on the write side:
    // _x, _y, _xscale, _yscale, _alpha, _rotation, _name, __texturename,
    // __drawcallback, textColor, _visible, etc. Pending dedicated lift;
    // forwarding to the script-object base covers plain member writes.
    swfSCRIPTOBJECT::SetMember(name, value);
}

// slot 12 = DeleteMember (same as base — no special display property handling)
void swfINSTANCE::DeleteMember(const char* name) {
    swfSCRIPTOBJECT::DeleteMember(name);
}

// slot 13 = Invoke (dispatches gotoAndPlay, gotoAndStop, play, nextFrame, prevFrame,
//          getBytesLoaded, getBytesTotal, attachMovie + falls through to base)
void swfINSTANCE::Invoke(const char* methodName, void* args, int argCount, void* outResult) {
    // Full body @ 0x823FE500 dispatches gotoAndPlay, gotoAndStop, play,
    // nextFrame, prevFrame, getBytesLoaded, getBytesTotal, attachMovie,
    // then falls through to the script-object base. Pending dedicated
    // lift; base Invoke handles the non-display-list AS methods.
    swfSCRIPTOBJECT::Invoke(methodName, args, argCount, outResult);
}

// ── swfINSTANCE::FindOrCreateChildByDepth @ 0x823FC908 size:0x144 ──
// Looks up a child instance by 16-bit depth key (+164/+166/+168/+176/+184).
// Allocates from g_swfInstancePool when missing. Pending full decomp.
void swfINSTANCE::FindOrCreateChildByDepth() {}

}  // namespace rage
