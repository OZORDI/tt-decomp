/**
 * char_view_camera.hpp — camera of the character viewer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "game/camera/pong_camera.hpp"
#include "game/char_view.hpp"
#include "rage/audio/aud_control.hpp"

/**
 * charViewCS  [vtable @ 0x820362C0]
 *
 * The second camera of pongCameraMgr. It stands on a line through the
 * character at a distance and height the sticks change. What it calls the
 * rotation is not applied to it but to the character.
 */
class charViewCS : public camBaseCS {
public:
    enum View {
        VIEW_FAR = 0,
        VIEW_NEAR = 1,      // the only view in which the sticks have an effect
        VIEW_TO_NEAR = 2,
        VIEW_TO_FAR = 3,
    };
    static constexpr int kAllControllers = 4;

    charViewCS();                                   //      @ 0x8216BC48
    ~charViewCS() override = default;               // [0]  @ 0x8216BD20
    virtual void RegisterFields(void* pParser);     // [3]  @ 0x8216DBB8
    virtual void PostLoad();                        // [4]  @ 0x8216DCB0 (was ApplyFields)
    virtual const char* GetDirectory() const;       // [6]  @ 0x8216DB00
    virtual const char* GetFileType() const;        // [7]  @ 0x82177840 (was GetName)
    void Reset() override {}                        // [8]  empty
    void Update() override;                         // [9]  @ 0x8216C200
    // Slot 10 moves the camera here; the name is that of the base class.
    void ApplyToViewport() override;                // [10] @ 0x8216BED0
    virtual void Translate(const rage::cmVec4* pOffset);    // [11] @ 0x8216DB88

    using camBaseCS::SetView;
    /** Starts a view, with every value at its start value. @ 0x8216BD88 */
    void SetView(View view);

    /** Starts moving to the near or far view. @ 0x8216C178 */
    void StartTransition(View view);

    // The next two belong to the base class, which only reserves the space.
    rage::cmMatrix34        m_matrix50;                 // +0x50  second matrix, moved along by Translate
    const rage::cmMatrix34* m_pTarget = nullptr;        // +0x90  its translation is added to the position
    float                   m_unkB0 = 0.0f;             // +0xB0
    bool                    m_isTimeWarpIgnored = true; // +0xB4  "IgnoreTimeWarp"
    float                   m_values[CHAR_VIEW_AXIS_COUNT] = {};        // +0xC0
    float                   m_startValues[CHAR_VIEW_AXIS_COUNT] = {};   // +0xDC  written by StartTransition
    charViewData*           m_pSettings = nullptr;      // +0xF8
    int32_t                 m_controller = kAllControllers;             // +0xFC
    float                   m_speeds[CHAR_VIEW_AXIS_COUNT] = {};        // +0x100
    int32_t                 m_view = VIEW_FAR;          // +0x11C  View
    float                   m_transitionTime = 0.0f;    // +0x120
    rage::audControl        m_sound;                    // +0x124  played while the camera moves

private:
    float GetTimeStep() const;                          // expanded inline
    float GetZoomFraction() const;                      // expanded inline
    void ReadController(int controller);                // @ 0x8216BF18
    void Accelerate(float input, int axis);             // @ 0x8216C100
    void UpdateValues(float timeStep);                  // part of Update
    void UpdateMatrix();                                // part of Update
    void UpdateSound();                                 // @ 0x8216C710
};
