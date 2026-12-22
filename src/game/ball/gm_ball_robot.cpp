/**
 * gm_ball_robot.cpp — The robot that serves balls in practice
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_ball_internal.hpp"

#include <cstring>

using namespace pongGuest;

extern void* g_render_obj_ptr;                      // @ 0x8260668C  list of characters at +0x14

extern "C" void rage_free(void* memory);                // @ 0x820C00C0
extern void* rage_Alloc(uint32_t size);             // @ 0x820DEC88
extern void audControl_Destructor(void* control);   // @ 0x82161568
extern void* mfMotionClipRAGE_B8D8_g(void* registry, const char* name, unsigned int unused1,
                                     unsigned int unused2);  // @ 0x8214B8D8  finds a bone by name
extern void atSingleton_B3F8_g(void* frame, void* clip, uint32_t unk1, uint32_t unk2,
                               uint32_t unk3);      // @ 0x8224B3F8  copies the clip's track list
namespace rage {
void ReleaseSingleton(void* object);                // @ 0x821A9420  rage::xmlNode destructor body
}

namespace {

constexpr uint16_t kEventInit       = 0x817;
constexpr uint16_t kEventDeactivate = 0x25;

/** crAnimFrame, 16 bytes; only cleared here. */
struct AnimFrame {
    uint32_t m_pVtable;            // +0x00
    uint32_t m_unk04;              // +0x04
    uint32_t m_unk08;              // +0x08
    uint16_t m_unk0C;              // +0x0C
    uint16_t m_unk0E;              // +0x0E
};
static_assert(sizeof(AnimFrame) == 0x10, "AnimFrame size");
constexpr uint32_t kAnimFrameVtable = 0x8204FCBC;

/** Character list: name at +0x14, next at +0xB8. */
uint32_t FindCharacter(uint32_t node, const char* name) {
    for (; node != 0; node = FieldAt<uint32_t>(GuestPtr<void>(node), 0xB8)) {
        if (std::strcmp(name, ReadGuestPtr<const char>(GuestPtr<void>(node), 0x14)) == 0)
            break;
    }
    return node;
}

/** Clip list: clip at +0x00 with its name at +0x20, next at +0x80. */
uint32_t FindClip(uint32_t node, const char* name) {
    for (; node != 0; node = FieldAt<uint32_t>(GuestPtr<void>(node), 0x80)) {
        const uint32_t clip = FieldAt<uint32_t>(GuestPtr<void>(node), 0);
        if (std::strcmp(name, ReadGuestPtr<const char>(GuestPtr<void>(clip), 0x20)) == 0)
            return clip;
    }
    return 0;
}

}  // namespace

/** gmBallRobot::DeletingDestructor @ 0x821120A8 | size: 0xB8 */
gmBallRobot* gmBallRobot::DeletingDestructor(int flags) {
    m_pVtable  = 0x82032338;
    m_pVtableB = 0x82032344;
    if (m_pOwnedObject != 0)
        CallVirtual(GuestPtr<void>(m_pOwnedObject), 0, 1);

    FieldAt<uint32_t>(m_sound, 0) = 0x82035594;
    audControl_Destructor(m_sound);
    rage::ReleaseSingleton(m_node);
    m_pVtableB = 0x82027B34;
    m_pVtable  = 0x820276C4;
    if (flags & 1)
        rage_free(this);
    return this;
}

/** gmBallRobot::DestructorThunk @ 0x821129C8 | size: 0x8 — entry for the base at +0x04 */
gmBallRobot* gmBallRobot::DestructorThunk(void* baseB, int flags) {
    return reinterpret_cast<gmBallRobot*>(static_cast<uint8_t*>(baseB) - 4)->DeletingDestructor(flags);
}

/**
 * gmBallRobot::HandleEvent @ 0x82112160 | size: 0x20C
 *
 * Event 0x817 looks up the robot's character, reload clip and launcher bone,
 * once. Event 0x25 deactivates the robot.
 */
void gmBallRobot::HandleEvent(const uint16_t* event) {
    if (*event == kEventDeactivate) {
        m_isActive = 0;
        return;
    }
    if (*event != kEventInit || !g_render_obj_ptr || m_pCharacter != 0)
        return;

    m_pCharacter = FindCharacter(FieldAt<uint32_t>(g_render_obj_ptr, 0x14), "robot");
    if (m_pCharacter == 0)
        return;
    const void* character = GuestPtr<void>(m_pCharacter);
    m_pAnimationData = FieldAt<uint32_t>(character, 0x1C);
    m_pReloadClip    = FindClip(FieldAt<uint32_t>(character, 0x94), "robot_reload");

    AnimFrame* frame = static_cast<AnimFrame*>(rage_Alloc(sizeof(AnimFrame)));
    if (frame)
        *frame = { kAnimFrameVtable, 0, 0, 0, 0 };
    m_pAnimFrame = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame));
    atSingleton_B3F8_g(frame, GuestPtr<void>(m_pReloadClip), 1, 0, 0);

    const void* animation = GuestPtr<void>(m_pAnimationData);
    const void* bone = mfMotionClipRAGE_B8D8_g(ReadGuestPtr<void>(animation, 0x04), "launcher00", 0, 0);
    const uint32_t boneIndex = FieldAt<uint16_t>(bone, 0x14);
    m_pLauncherA = FieldAt<uint32_t>(animation, 0x0C) + boneIndex * 80;
    m_pLauncherB = FieldAt<uint32_t>(animation, 0x14) + boneIndex * 64;
}
